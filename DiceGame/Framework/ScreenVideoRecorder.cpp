//--------------------------------------------------------------------------------------
// File: ScreenVideoRecorder.cpp
// 作成者: 福井爽太
// 概要: Windows Media Foundation と WASAPI ループバックを用いて D3D11 バックバッファと
//       システム音声を同期して MP4 動画として保存する実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "ScreenVideoRecorder.h"

#include <ksmedia.h>
#include <mferror.h>
#include <algorithm>
#include <cmath>
#include <cstring>

#pragma comment(lib, "mfplat.lib")
#pragma comment(lib, "mfreadwrite.lib")
#pragma comment(lib, "mfuuid.lib")
#pragma comment(lib, "ole32.lib")

// ============================================================================
// 動画・音声エンコードおよびタイマーに関する定数定義
// ============================================================================
namespace
{
    constexpr UINT32 VIDEO_BITRATE = 12'000'000;                      // H.264 映像ビットレート（12 Mbps：高画質録画用）
    constexpr UINT32 AUDIO_BITRATE = 192'000;                         // AAC 音声ビットレート（192 kbps）
    constexpr UINT32 OUTPUT_PCM_BITS = 16;                            // SinkWriter入力用PCMビット深度（16bit）
    constexpr uint32_t MAX_AUDIO_CHANNELS = 2;                        // 最大ステレオ2ch（AACエンコーダ互換性のため）
    constexpr LONGLONG HNS_PER_SECOND = 10'000'000LL;                 // 1秒 = 10,000,000（Media Foundationの100ns単位）
    constexpr REFERENCE_TIME WASAPI_BUFFER_DURATION = HNS_PER_SECOND; // WASAPI共有リングバッファ長（1秒分）
    constexpr DWORD AUDIO_POLL_INTERVAL_MS = 5;                       // 音声パケット待機時のポーリング間隔（5ミリ秒）
}

//--------------------------------------------------------------------------------------
// デストラクタ：録画中のまま破棄されてもMP4ファイルを正常に確定保存する（RAII）
//--------------------------------------------------------------------------------------
ScreenVideoRecorder::~ScreenVideoRecorder()
{
    StopRecording();
}

//--------------------------------------------------------------------------------------
// 録画開始からの経過時間（100ナノ秒単位）を算出する
// 映像スレッドと音声スレッドの双方がこの共通時計を参照することで音ズレを防止する
//--------------------------------------------------------------------------------------
LONGLONG ScreenVideoRecorder::GetElapsedTimestamp100ns() const
{
    LARGE_INTEGER now = {};
    QueryPerformanceCounter(&now);
    const LONGLONG elapsed = now.QuadPart - m_qpcStart.QuadPart;
    return (elapsed * HNS_PER_SECOND) / m_qpcFreq.QuadPart;
}

//--------------------------------------------------------------------------------------
// 録画開始：映像ストリーム・音声キャプチャを構築して書き込みを開始する
//--------------------------------------------------------------------------------------
bool ScreenVideoRecorder::StartRecording(ID3D11Device* device, ID3D11Texture2D* backBuffer,
                                         const std::wstring& outputFilePath, uint32_t fps)
{
    if (m_isRecording.load() || !device || !backBuffer || fps == 0)
    {
        return false;
    }

    // バックバッファから解像度とピクセルフォーマットを取得
    D3D11_TEXTURE2D_DESC bbDesc = {};
    backBuffer->GetDesc(&bbDesc);
    if (bbDesc.Width == 0 || bbDesc.Height == 0)
    {
        return false;
    }

    // Media Foundation プラットフォームの初期化
    if (FAILED(MFStartup(MF_VERSION)))
    {
        return false;
    }
    m_mfInitialized = true;

    m_width = bbDesc.Width;
    m_height = bbDesc.Height;
    m_fps = fps;
    m_rtVideoFrameDuration = HNS_PER_SECOND / static_cast<LONGLONG>(fps);
    m_lastVideoTimestamp = -1;

    // 1. GPU->CPU転送用ステージングテクスチャとH.264映像ストリームの構築
    if (!CreateStagingTexture(device, bbDesc.Format) || !SetupVideoStream(outputFilePath))
    {
        StopRecording();
        return false;
    }

    // 2. WASAPIループバック音声の初期化（再生デバイス不在等の環境では映像のみ録画へフォールバック）
    m_hasAudioStream = InitializeAudioCapture();
    if (!m_hasAudioStream)
    {
        ShutdownAudioCapture();
    }

    // 3. SinkWriterの書き込みセッション開始と基準タイマーのセット
    if (FAILED(m_sinkWriter->BeginWriting()))
    {
        StopRecording();
        return false;
    }

    QueryPerformanceFrequency(&m_qpcFreq);
    QueryPerformanceCounter(&m_qpcStart);
    m_isRecording.store(true);

    // 4. 音声ストリームが有効な場合はキャプチャ開始および専用スレッド起動
    if (m_hasAudioStream && m_audioClient)
    {
        m_audioClient->Start();
        m_audioThread = std::thread(&ScreenVideoRecorder::AudioCaptureThreadProc, this);
    }

    return true;
}

//--------------------------------------------------------------------------------------
// 録画終了：音声スレッド合流後にSinkWriterをFinalizeしてMP4ファイルを確定させる
//--------------------------------------------------------------------------------------
void ScreenVideoRecorder::StopRecording()
{
    // atomicフラグをfalseへ切り替え、音声スレッドのループ終了を促す
    const bool wasRecording = m_isRecording.exchange(false);

    if (m_audioThread.joinable())
    {
        m_audioThread.join();
    }

    ShutdownAudioCapture();

    // SinkWriterのFinalize()を呼び出してMP4のmoovアトム（メタデータ）を書き込む
    {
        std::lock_guard<std::mutex> lock(m_sinkWriterMutex);
        if (m_sinkWriter)
        {
            if (wasRecording)
            {
                m_sinkWriter->Finalize();
            }
            m_sinkWriter.Reset();
        }
    }

    m_stagingTexture.Reset();

    if (m_mfInitialized)
    {
        MFShutdown();
        m_mfInitialized = false;
    }
}

//--------------------------------------------------------------------------------------
// GPUバックバッファをCPUで読み取るためのステージングテクスチャ生成
//--------------------------------------------------------------------------------------
bool ScreenVideoRecorder::CreateStagingTexture(ID3D11Device* device, DXGI_FORMAT format)
{
    D3D11_TEXTURE2D_DESC stagingDesc = {};
    stagingDesc.Width = m_width;
    stagingDesc.Height = m_height;
    stagingDesc.MipLevels = 1;
    stagingDesc.ArraySize = 1;
    stagingDesc.Format = format;
    stagingDesc.SampleDesc.Count = 1;
    stagingDesc.Usage = D3D11_USAGE_STAGING;
    stagingDesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;

    return SUCCEEDED(device->CreateTexture2D(&stagingDesc, nullptr, m_stagingTexture.ReleaseAndGetAddressOf()));
}

//--------------------------------------------------------------------------------------
// SinkWriter生成およびH.264映像ストリーム（入出力メディアタイプ）の設定
//--------------------------------------------------------------------------------------
bool ScreenVideoRecorder::SetupVideoStream(const std::wstring& outputFilePath)
{
    // ハードウェアエンコーダ（GPU支援）を有効化してSinkWriterを生成
    Microsoft::WRL::ComPtr<IMFAttributes> attributes;
    MFCreateAttributes(attributes.GetAddressOf(), 1);
    attributes->SetUINT32(MF_READWRITE_ENABLE_HARDWARE_TRANSFORMS, TRUE);

    if (FAILED(MFCreateSinkWriterFromURL(outputFilePath.c_str(), nullptr, attributes.Get(),
                                         m_sinkWriter.ReleaseAndGetAddressOf())))
    {
        return false;
    }

    // 出力メディアタイプ設定（MP4コンテナ内のH.264ストリーム）
    Microsoft::WRL::ComPtr<IMFMediaType> mediaTypeOut;
    MFCreateMediaType(mediaTypeOut.GetAddressOf());
    mediaTypeOut->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
    mediaTypeOut->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_H264);
    mediaTypeOut->SetUINT32(MF_MT_AVG_BITRATE, VIDEO_BITRATE);
    mediaTypeOut->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive);
    MFSetAttributeSize(mediaTypeOut.Get(), MF_MT_FRAME_SIZE, m_width, m_height);
    MFSetAttributeRatio(mediaTypeOut.Get(), MF_MT_FRAME_RATE, m_fps, 1);
    MFSetAttributeRatio(mediaTypeOut.Get(), MF_MT_PIXEL_ASPECT_RATIO, 1, 1);

    if (FAILED(m_sinkWriter->AddStream(mediaTypeOut.Get(), &m_videoStreamIndex)))
    {
        return false;
    }

    // 入力メディアタイプ設定（D3D11バックバッファからコピーする32bit BGRAデータ）
    Microsoft::WRL::ComPtr<IMFMediaType> mediaTypeIn;
    MFCreateMediaType(mediaTypeIn.GetAddressOf());
    mediaTypeIn->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
    mediaTypeIn->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_RGB32);
    mediaTypeIn->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive);
    MFSetAttributeSize(mediaTypeIn.Get(), MF_MT_FRAME_SIZE, m_width, m_height);
    MFSetAttributeRatio(mediaTypeIn.Get(), MF_MT_FRAME_RATE, m_fps, 1);
    MFSetAttributeRatio(mediaTypeIn.Get(), MF_MT_PIXEL_ASPECT_RATIO, 1, 1);

    return SUCCEEDED(m_sinkWriter->SetInputMediaType(m_videoStreamIndex, mediaTypeIn.Get(), nullptr));
}

//--------------------------------------------------------------------------------------
// 毎フレームのバックバッファキャプチャ処理
//--------------------------------------------------------------------------------------
void ScreenVideoRecorder::CaptureFrame(ID3D11DeviceContext* context, ID3D11Texture2D* backBuffer)
{
    if (!m_isRecording.load() || !context || !backBuffer || !m_stagingTexture || !m_sinkWriter)
    {
        return;
    }

    // Media Foundationはタイムスタンプの厳密な単調増加を要求するため、同一時刻を回避
    LONGLONG sampleTime = GetElapsedTimestamp100ns();
    if (sampleTime <= m_lastVideoTimestamp)
    {
        sampleTime = m_lastVideoTimestamp + 1;
    }
    m_lastVideoTimestamp = sampleTime;

    // GPUのバックバッファをCPU読み取り可能なステージングテクスチャへコピーしてMap
    context->CopyResource(m_stagingTexture.Get(), backBuffer);

    D3D11_MAPPED_SUBRESOURCE mapped = {};
    if (FAILED(context->Map(m_stagingTexture.Get(), 0, D3D11_MAP_READ, 0, &mapped)))
    {
        return;
    }

    WriteVideoFrame(static_cast<const BYTE*>(mapped.pData), mapped.RowPitch, sampleTime);
    context->Unmap(m_stagingTexture.Get(), 0);
}

//--------------------------------------------------------------------------------------
// マップ済み映像フレームの書き込み（Y軸反転コピー＋IMFSample送信）
//--------------------------------------------------------------------------------------
bool ScreenVideoRecorder::WriteVideoFrame(const BYTE* mappedData, UINT rowPitch, LONGLONG sampleTime)
{
    const DWORD rowBytes = m_width * 4;
    const DWORD bufferSize = rowBytes * m_height;

    Microsoft::WRL::ComPtr<IMFMediaBuffer> mediaBuffer;
    if (FAILED(MFCreateMemoryBuffer(bufferSize, mediaBuffer.GetAddressOf())))
    {
        return false;
    }

    BYTE* dstData = nullptr;
    if (FAILED(mediaBuffer->Lock(&dstData, nullptr, nullptr)))
    {
        return false;
    }

    // D3D11（左上原点）とMedia Foundation RGB32（左下原点・ボトムアップ）の上下反転を吸収してコピー
    for (uint32_t y = 0; y < m_height; ++y)
    {
        const BYTE* srcRow = mappedData + (m_height - 1 - y) * rowPitch;
        BYTE* dstRow = dstData + y * rowBytes;
        std::memcpy(dstRow, srcRow, rowBytes);
    }

    mediaBuffer->Unlock();
    mediaBuffer->SetCurrentLength(bufferSize);

    Microsoft::WRL::ComPtr<IMFSample> sample;
    if (FAILED(MFCreateSample(sample.GetAddressOf())))
    {
        return false;
    }

    sample->AddBuffer(mediaBuffer.Get());
    sample->SetSampleTime(sampleTime);
    sample->SetSampleDuration(m_rtVideoFrameDuration);

    // 音声スレッドとSinkWriterを共有しているためミューテックスで排他制御
    std::lock_guard<std::mutex> lock(m_sinkWriterMutex);
    if (!m_sinkWriter || !m_isRecording.load())
    {
        return false;
    }

    return SUCCEEDED(m_sinkWriter->WriteSample(m_videoStreamIndex, sample.Get()));
}

//--------------------------------------------------------------------------------------
// WASAPI ループバック音声キャプチャの初期化
//--------------------------------------------------------------------------------------
bool ScreenVideoRecorder::InitializeAudioCapture()
{
    // Windows既定のオーディオ出力デバイス（スピーカー・ヘッドホン）を取得
    Microsoft::WRL::ComPtr<IMMDeviceEnumerator> enumerator;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                                IID_PPV_ARGS(enumerator.GetAddressOf()))))
    {
        return false;
    }

    Microsoft::WRL::ComPtr<IMMDevice> device;
    if (FAILED(enumerator->GetDefaultAudioEndpoint(eRender, eConsole, device.GetAddressOf())))
    {
        return false;
    }

    if (FAILED(device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr,
                                reinterpret_cast<void**>(m_audioClient.GetAddressOf()))))
    {
        return false;
    }

    if (FAILED(m_audioClient->GetMixFormat(&m_mixFormat)) || !m_mixFormat)
    {
        return false;
    }

    // ワーカースレッドでm_mixFormatポインタを直接参照しないよう、必要なフォーマット情報をキャッシュ
    m_audioSampleRate = m_mixFormat->nSamplesPerSec;
    m_audioChannels = (std::min)(static_cast<uint32_t>(m_mixFormat->nChannels), MAX_AUDIO_CHANNELS);
    m_audioBitsPerSample = OUTPUT_PCM_BITS;
    m_srcChannels = m_mixFormat->nChannels;
    m_srcBytesPerSample = m_mixFormat->wBitsPerSample / 8;
    m_srcIsFloatFormat =
        (m_mixFormat->wFormatTag == WAVE_FORMAT_IEEE_FLOAT) ||
        (m_mixFormat->wFormatTag == WAVE_FORMAT_EXTENSIBLE &&
         reinterpret_cast<const WAVEFORMATEXTENSIBLE*>(m_mixFormat)->SubFormat == KSDATAFORMAT_SUBTYPE_IEEE_FLOAT);

    // AUDCLNT_STREAMFLAGS_LOOPBACK を指定して出力音声のループバック録音を有効化
    if (FAILED(m_audioClient->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_LOOPBACK, WASAPI_BUFFER_DURATION,
                                         0, m_mixFormat, nullptr)))
    {
        return false;
    }

    if (FAILED(m_audioClient->GetService(IID_PPV_ARGS(m_audioCaptureClient.GetAddressOf()))))
    {
        return false;
    }

    return SetupAudioStream();
}

//--------------------------------------------------------------------------------------
// SinkWriterへのAAC音声ストリーム登録
//--------------------------------------------------------------------------------------
bool ScreenVideoRecorder::SetupAudioStream()
{
    // 出力メディアタイプ設定（AAC）
    Microsoft::WRL::ComPtr<IMFMediaType> audioTypeOut;
    MFCreateMediaType(audioTypeOut.GetAddressOf());
    audioTypeOut->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
    audioTypeOut->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_AAC);
    audioTypeOut->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, m_audioBitsPerSample);
    audioTypeOut->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, m_audioSampleRate);
    audioTypeOut->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, m_audioChannels);
    audioTypeOut->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, AUDIO_BITRATE / 8);

    if (FAILED(m_sinkWriter->AddStream(audioTypeOut.Get(), &m_audioStreamIndex)))
    {
        return false;
    }

    // 入力メディアタイプ設定（16bit リニアPCM）
    const UINT32 blockAlign = m_audioChannels * (m_audioBitsPerSample / 8);
    const UINT32 avgBytesPerSec = m_audioSampleRate * blockAlign;

    Microsoft::WRL::ComPtr<IMFMediaType> audioTypeIn;
    MFCreateMediaType(audioTypeIn.GetAddressOf());
    audioTypeIn->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
    audioTypeIn->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM);
    audioTypeIn->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, m_audioBitsPerSample);
    audioTypeIn->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, m_audioSampleRate);
    audioTypeIn->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, m_audioChannels);
    audioTypeIn->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, blockAlign);
    audioTypeIn->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, avgBytesPerSec);

    return SUCCEEDED(m_sinkWriter->SetInputMediaType(m_audioStreamIndex, audioTypeIn.Get(), nullptr));
}

//--------------------------------------------------------------------------------------
// 音声キャプチャリソースの解放
//--------------------------------------------------------------------------------------
void ScreenVideoRecorder::ShutdownAudioCapture()
{
    if (m_audioClient)
    {
        m_audioClient->Stop();
    }
    m_audioCaptureClient.Reset();
    m_audioClient.Reset();

    if (m_mixFormat)
    {
        CoTaskMemFree(m_mixFormat);
        m_mixFormat = nullptr;
    }
    m_hasAudioStream = false;
}

//--------------------------------------------------------------------------------------
// 音声キャプチャ専用スレッドのメインループ
//--------------------------------------------------------------------------------------
void ScreenVideoRecorder::AudioCaptureThreadProc()
{
    const HRESULT hrCom = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    std::vector<int16_t> pcmBuffer;

    while (m_isRecording.load())
    {
        UINT32 packetLength = 0;
        if (FAILED(m_audioCaptureClient->GetNextPacketSize(&packetLength)))
        {
            break;
        }

        // 到着パケットがなければ短時間スリープしてCPU負荷を抑える
        if (packetLength == 0)
        {
            Sleep(AUDIO_POLL_INTERVAL_MS);
            continue;
        }

        // 溜まっている全音声パケットを連続処理
        while (packetLength > 0 && m_isRecording.load())
        {
            BYTE* data = nullptr;
            UINT32 numFramesAvailable = 0;
            DWORD flags = 0;

            if (FAILED(m_audioCaptureClient->GetBuffer(&data, &numFramesAvailable, &flags, nullptr, nullptr)))
            {
                break;
            }

            if (numFramesAvailable > 0)
            {
                // パケット再生時間分だけ遡った時刻を開始タイムスタンプとして算出
                const LONGLONG duration100ns = (static_cast<LONGLONG>(numFramesAvailable) * HNS_PER_SECOND) /
                                               static_cast<LONGLONG>(m_audioSampleRate);
                const LONGLONG sampleTime = (std::max)(0LL, GetElapsedTimestamp100ns() - duration100ns);

                ConvertToPcm16(data, numFramesAvailable, flags, pcmBuffer);
                WriteAudioSample(pcmBuffer, sampleTime, duration100ns);
            }

            m_audioCaptureClient->ReleaseBuffer(numFramesAvailable);
            if (FAILED(m_audioCaptureClient->GetNextPacketSize(&packetLength)))
            {
                break;
            }
        }
    }

    if (SUCCEEDED(hrCom))
    {
        CoUninitialize();
    }
}

//--------------------------------------------------------------------------------------
// システムミキサー音声フォーマットから16bitステレオPCMへの変換
//--------------------------------------------------------------------------------------
void ScreenVideoRecorder::ConvertToPcm16(const BYTE* srcData, UINT32 frameCount, DWORD bufferFlags,
                                         std::vector<int16_t>& outPcm) const
{
    outPcm.resize(static_cast<size_t>(frameCount) * m_audioChannels);

    // 無音フラグ（AUDCLNT_BUFFERFLAGS_SILENT）が立っている場合はゼロ埋め無音データを出力
    if ((bufferFlags & AUDCLNT_BUFFERFLAGS_SILENT) != 0 || srcData == nullptr)
    {
        std::fill(outPcm.begin(), outPcm.end(), static_cast<int16_t>(0));
        return;
    }

    for (UINT32 f = 0; f < frameCount; ++f)
    {
        for (uint32_t ch = 0; ch < m_audioChannels; ++ch)
        {
            // モノラル入力時は左チャンネル(0)を左右へ複製、多チャンネル入力時はL/R(0,1)を抽出
            const uint32_t srcCh = (ch < m_srcChannels) ? ch : 0;
            const BYTE* samplePtr = srcData + (f * m_srcChannels + srcCh) * m_srcBytesPerSample;
            int16_t outSample = 0;

            if (m_srcIsFloatFormat && m_srcBytesPerSample == 4)
            {
                // 32bit IEEE Float [-1.0, +1.0] -> 16bit signed PCM [-32767, +32767]
                float v = 0.0f;
                std::memcpy(&v, samplePtr, sizeof(float));
                v = (std::max)(-1.0f, (std::min)(1.0f, v));
                outSample = static_cast<int16_t>(std::lrintf(v * 32767.0f));
            }
            else if (!m_srcIsFloatFormat && m_srcBytesPerSample == 2)
            {
                // 16bit PCM はそのままコピー
                std::memcpy(&outSample, samplePtr, sizeof(int16_t));
            }
            else if (!m_srcIsFloatFormat && m_srcBytesPerSample == 4)
            {
                // 32bit 整数PCMは上位16bitを抽出
                int32_t v32 = 0;
                std::memcpy(&v32, samplePtr, sizeof(int32_t));
                outSample = static_cast<int16_t>(v32 >> 16);
            }

            outPcm[f * m_audioChannels + ch] = outSample;
        }
    }
}

//--------------------------------------------------------------------------------------
// 変換済み16bit PCMサンプルのSinkWriterへの書き込み
//--------------------------------------------------------------------------------------
void ScreenVideoRecorder::WriteAudioSample(const std::vector<int16_t>& pcmBuffer, LONGLONG sampleTime,
                                           LONGLONG duration100ns)
{
    const DWORD byteLength = static_cast<DWORD>(pcmBuffer.size() * sizeof(int16_t));
    if (byteLength == 0)
    {
        return;
    }

    Microsoft::WRL::ComPtr<IMFMediaBuffer> mediaBuffer;
    if (FAILED(MFCreateMemoryBuffer(byteLength, mediaBuffer.GetAddressOf())))
    {
        return;
    }

    BYTE* dstData = nullptr;
    if (FAILED(mediaBuffer->Lock(&dstData, nullptr, nullptr)))
    {
        return;
    }

    std::memcpy(dstData, pcmBuffer.data(), byteLength);
    mediaBuffer->Unlock();
    mediaBuffer->SetCurrentLength(byteLength);

    Microsoft::WRL::ComPtr<IMFSample> sample;
    if (FAILED(MFCreateSample(sample.GetAddressOf())))
    {
        return;
    }

    sample->AddBuffer(mediaBuffer.Get());
    sample->SetSampleTime(sampleTime);
    sample->SetSampleDuration(duration100ns);

    std::lock_guard<std::mutex> lock(m_sinkWriterMutex);
    if (m_sinkWriter && m_isRecording.load())
    {
        m_sinkWriter->WriteSample(m_audioStreamIndex, sample.Get());
    }
}