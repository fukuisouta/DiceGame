//--------------------------------------------------------------------------------------
// File: ScreenVideoRecorder.h
// 作成者: 福井爽太
// 概要: Windows Media Foundation と WASAPI ループバックを用いて D3D11 バックバッファと
//       システム音声を同期して MP4 動画として保存するクラス
//--------------------------------------------------------------------------------------
#pragma once

#include <d3d11.h>
#include <wrl/client.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mmdeviceapi.h>
#include <audioclient.h>

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

// ============================================================================
// ゲーム画面・音声同時録画クラス（MP4出力）
// D3D11のバックバッファ映像（H.264）とWASAPIループバック音声（AAC）を
// 高精度タイマー（QueryPerformanceCounter）基準の共通タイムスタンプで同期し、
// SinkWriter 経由で単一の MP4 ファイルへリアルタイムエンコードする
// ============================================================================
class ScreenVideoRecorder
{
public:
    ScreenVideoRecorder() = default;
    ~ScreenVideoRecorder();

    // スレッド・COMリソースを管理するRAIIクラスのためコピー・代入を禁止
    ScreenVideoRecorder(const ScreenVideoRecorder&) = delete;
    ScreenVideoRecorder& operator=(const ScreenVideoRecorder&) = delete;

    // ------------------------------------------------------------------------
    // 録画ライフサイクル操作
    // ------------------------------------------------------------------------

    /// @brief 映像・音声ストリームを初期化し、MP4ファイルへの録画を開始する
    /// @param device Direct3D 11 デバイス
    /// @param backBuffer 録画対象のスワップチェーンバックバッファ
    /// @param outputFilePath 出力先MP4ファイルのワイド文字列パス
    /// @param fps 目標フレームレート（デフォルト: 60fps）
    /// @return 録画開始に成功した場合 true
    bool StartRecording(ID3D11Device* device, ID3D11Texture2D* backBuffer, const std::wstring& outputFilePath,
                        uint32_t fps = 60);

    /// @brief 現在のバックバッファ内容をCPUへ転送し、1フレーム分の映像サンプルとして書き込む
    /// @note メイン描画ループの末尾（Present直前）で毎フレーム呼び出す
    /// @param context Direct3D 11 デバイスコンテキスト
    /// @param backBuffer 現在のバックバッファテクスチャ
    void CaptureFrame(ID3D11DeviceContext* context, ID3D11Texture2D* backBuffer);

    /// @brief 音声スレッドを安全に停止し、MP4ファイルのヘッダ・インデックスを確定保存（Finalize）する
    void StopRecording();

    /// @brief 現在録画中かどうかをスレッドセーフに取得する
    bool IsRecording() const
    {
        return m_isRecording.load();
    }

private:
    // ------------------------------------------------------------------------
    // 映像ストリーム初期化・書き込みヘルパー
    // ------------------------------------------------------------------------

    /// @brief GPUのバックバッファをCPUから読み取るためのSTAGINGテクスチャを作成する
    bool CreateStagingTexture(ID3D11Device* device, DXGI_FORMAT format);

    /// @brief SinkWriterとH.264映像ストリーム（出力H.264 / 入力RGB32）を構築する
    bool SetupVideoStream(const std::wstring& outputFilePath);

    /// @brief マップ済みピクセルデータを上下反転してIMFSampleへ格納し、SinkWriterへ書き込む
    bool WriteVideoFrame(const BYTE* mappedData, UINT rowPitch, LONGLONG sampleTime);

    // ------------------------------------------------------------------------
    // 音声キャプチャ初期化・ワーカースレッド処理ヘルパー
    // ------------------------------------------------------------------------

    /// @brief 既定の再生デバイスからWASAPIループバックキャプチャを初期化する
    bool InitializeAudioCapture();

    /// @brief SinkWriterに音声ストリーム（出力AAC / 入力16bit PCM）を追加する
    bool SetupAudioStream();

    /// @brief WASAPIクライアントを停止し、関連COMリソースとフォーマット構造体を解放する
    void ShutdownAudioCapture();

    /// @brief バックグラウンドスレッドでWASAPIパケットをポーリングし続けるメインループ
    void AudioCaptureThreadProc();

    /// @brief システムミキサー音声（32bit Float / 16bit・32bit PCM）を16bit PCMへ変換する
    void ConvertToPcm16(const BYTE* srcData, UINT32 frameCount, DWORD bufferFlags, std::vector<int16_t>& outPcm) const;

    /// @brief 変換済み16bit PCMバッファをIMFSampleへ格納し、映像と共通のSinkWriterへ書き込む
    void WriteAudioSample(const std::vector<int16_t>& pcmBuffer, LONGLONG sampleTime, LONGLONG duration100ns);

    // ------------------------------------------------------------------------
    // 共通時間計測ユーティリティ
    // ------------------------------------------------------------------------

    /// @brief 録画開始時点（m_qpcStart）からの経過時間をMedia Foundation基準（100ナノ秒単位）で返す
    LONGLONG GetElapsedTimestamp100ns() const;

private:
    // --- 録画状態・解像度設定 ---
    std::atomic<bool> m_isRecording = false; // 録画中フラグ（音声スレッドと共有するためatomic）
    bool m_mfInitialized = false;            // MFStartupが正常に呼ばれたかの管理フラグ
    uint32_t m_width = 0;                    // 録画映像の横幅（px）
    uint32_t m_height = 0;                   // 録画映像の高さ（px）
    uint32_t m_fps = 60;                     // 録画フレームレート

    // --- 映像・音声同期用タイムスタンプ管理（100ナノ秒単位） ---
    LARGE_INTEGER m_qpcFreq = {};        // 高精度タイマー周波数
    LARGE_INTEGER m_qpcStart = {};       // 録画開始時の基準カウンタ値
    LONGLONG m_rtVideoFrameDuration = 0; // 1フレームあたりの標準表示時間（100ns単位）
    LONGLONG m_lastVideoTimestamp = -1;  // 直前に書き込んだ映像タイムスタンプ（単調増加保証用）

    // --- Media Foundation エンコーダ関連 ---
    DWORD m_videoStreamIndex = 0;                             // SinkWriter内の映像ストリーム番号
    DWORD m_audioStreamIndex = 0;                             // SinkWriter内の音声ストリーム番号
    bool m_hasAudioStream = false;                            // 音声ストリームが有効に初期化されたか
    std::mutex m_sinkWriterMutex;                             // 映像スレッドと音声スレッドからの同時書き込み排他制御
    Microsoft::WRL::ComPtr<IMFSinkWriter> m_sinkWriter;       // MP4マルチプレクサ＆ハードウェアエンコーダ
    Microsoft::WRL::ComPtr<ID3D11Texture2D> m_stagingTexture; // GPU->CPU転送用ステージングテクスチャ

    // --- WASAPI ループバック音声キャプチャ関連 ---
    Microsoft::WRL::ComPtr<IAudioClient> m_audioClient;               // WASAPIオーディオクライアント
    Microsoft::WRL::ComPtr<IAudioCaptureClient> m_audioCaptureClient; // ループバックパケット取得インターフェース
    WAVEFORMATEX* m_mixFormat = nullptr;                              // システムミキサーのネイティブ音声フォーマット
    std::thread m_audioThread;                                        // 音声キャプチャ専用ワーカースレッド

    // --- キャッシュ済み音声フォーマット情報（ワーカースレッドでのポインタ競合防止用） ---
    uint32_t m_audioSampleRate = 48000; // 出力サンプリングレート（Hz）
    uint32_t m_audioChannels = 2;       // 出力チャンネル数（最大2chステレオ）
    uint32_t m_audioBitsPerSample = 16; // 出力ビット深度（16bit PCM）
    uint32_t m_srcChannels = 2;         // システムミキサーの入力チャンネル数
    uint32_t m_srcBytesPerSample = 4;   // システムミキサーの1サンプルあたりバイト数
    bool m_srcIsFloatFormat = true;     // 入力音声が32bit浮動小数点（IEEE Float）形式か
};