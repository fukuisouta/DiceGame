//--------------------------------------------------------------------------------------
// File: GifTexture.cpp
// 作成者: 福井爽太
// 概要: WICを使用してアニメーションGIFの全フレームを読み込み、時間経過でテクスチャを切り替えるクラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "GifTexture.h"
#include <WICTextureLoader.h>

// ============================================================================
// GIFデコード・テクスチャ生成用定数
// ============================================================================
namespace GifTextureStyleConstants
{
    constexpr UINT BYTES_PER_PIXEL_RGBA = 4;                         // 32bpp RGBA の1ピクセルあたりバイト数
    constexpr UINT TEXTURE_MIP_LEVELS = 1;                           // 2D UI用なのでミップマップは1枚のみ
    constexpr UINT TEXTURE_ARRAY_SIZE = 1;                           // 単一テクスチャ
    constexpr UINT TEXTURE_SAMPLE_COUNT = 1;                         // MSAA無効
    constexpr float GIF_DELAY_UNIT_TO_SECONDS = 0.01f;               // GIF規格の遅延単位（1/100秒）を秒へ変換
    constexpr float MIN_VALID_FRAME_DELAY = 0.001f;                  // 0秒指定などの異常値を弾く最小閾値（秒）
    constexpr const wchar_t* METADATA_DELAY_PATH = L"/grhctl/Delay"; // GIFフレーム遅延時間のメタデータパス
}

//--------------------------------------------------------------------------------------
// 1フレーム分のWICデコード結果からD3D11テクスチャとSRVを生成
//--------------------------------------------------------------------------------------
Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>
GifTexture::CreateFrameTexture(ID3D11Device* device, IWICImagingFactory* wicFactory, IWICBitmapFrameDecode* frameDecode)
{
    // GIF固有のインデックスカラー等をそのまま扱わず、D3D11で扱いやすい32bpp RGBAへ統一変換する
    Microsoft::WRL::ComPtr<IWICFormatConverter> formatConverter = nullptr;
    if (FAILED(wicFactory->CreateFormatConverter(&formatConverter)))
    {
        return nullptr;
    }

    if (FAILED(formatConverter->Initialize(frameDecode, GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr,
                                           0.0, WICBitmapPaletteTypeCustom)))
    {
        return nullptr;
    }

    UINT width = 0;
    UINT height = 0;
    if (FAILED(formatConverter->GetSize(&width, &height)) || width == 0 || height == 0)
    {
        return nullptr;
    }

    const UINT rowPitch = width * GifTextureStyleConstants::BYTES_PER_PIXEL_RGBA;
    std::vector<BYTE> pixelBuffer(static_cast<size_t>(rowPitch) * height, 0);
    if (FAILED(
            formatConverter->CopyPixels(nullptr, rowPitch, static_cast<UINT>(pixelBuffer.size()), pixelBuffer.data())))
    {
        return nullptr;
    }

    D3D11_TEXTURE2D_DESC textureDesc = {};
    textureDesc.Width = width;
    textureDesc.Height = height;
    textureDesc.MipLevels = GifTextureStyleConstants::TEXTURE_MIP_LEVELS;
    textureDesc.ArraySize = GifTextureStyleConstants::TEXTURE_ARRAY_SIZE;
    textureDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    textureDesc.SampleDesc.Count = GifTextureStyleConstants::TEXTURE_SAMPLE_COUNT;
    textureDesc.Usage = D3D11_USAGE_DEFAULT;
    textureDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

    D3D11_SUBRESOURCE_DATA initialData = {};
    initialData.pSysMem = pixelBuffer.data();
    initialData.SysMemPitch = rowPitch;

    Microsoft::WRL::ComPtr<ID3D11Texture2D> texture2D = nullptr;
    if (FAILED(device->CreateTexture2D(&textureDesc, &initialData, &texture2D)))
    {
        return nullptr;
    }

    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> shaderResourceView = nullptr;
    if (FAILED(device->CreateShaderResourceView(texture2D.Get(), nullptr, &shaderResourceView)))
    {
        return nullptr;
    }

    return shaderResourceView;
}

//--------------------------------------------------------------------------------------
// GIFメタデータから1フレームの表示遅延時間（秒）を抽出
//--------------------------------------------------------------------------------------
float GifTexture::ExtractFrameDelaySeconds(IWICBitmapFrameDecode* frameDecode)
{
    float delaySeconds = GifTextureConstants::DEFAULT_FRAME_DELAY_SECONDS;
    Microsoft::WRL::ComPtr<IWICMetadataQueryReader> metadataReader = nullptr;

    if (SUCCEEDED(frameDecode->GetMetadataQueryReader(&metadataReader)))
    {
        PROPVARIANT propertyValue = {};
        PropVariantInit(&propertyValue);

        if (SUCCEEDED(metadataReader->GetMetadataByName(GifTextureStyleConstants::METADATA_DELAY_PATH, &propertyValue)))
        {
            if (propertyValue.vt == VT_UI2)
            {
                delaySeconds =
                    static_cast<float>(propertyValue.uiVal) * GifTextureStyleConstants::GIF_DELAY_UNIT_TO_SECONDS;

                // 0秒指定のGIFでフレームが瞬間送りされないよう、デフォルト遅延へフォールバックする
                if (delaySeconds <= GifTextureStyleConstants::MIN_VALID_FRAME_DELAY)
                {
                    delaySeconds = GifTextureConstants::DEFAULT_FRAME_DELAY_SECONDS;
                }
            }
        }

        PropVariantClear(&propertyValue);
    }

    return delaySeconds;
}

//--------------------------------------------------------------------------------------
// GIFファイルから全フレームを読み込み
//--------------------------------------------------------------------------------------
bool GifTexture::LoadFromFile(ID3D11Device* device, const std::wstring& filePath)
{
    m_frames.clear();
    m_currentFrameIndex = 0;
    m_frameTimer = 0.0f;

    Microsoft::WRL::ComPtr<IWICImagingFactory> wicFactory = nullptr;
    HRESULT result =
        CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wicFactory));
    if (FAILED(result))
    {
        return false;
    }

    Microsoft::WRL::ComPtr<IWICBitmapDecoder> decoder = nullptr;
    result = wicFactory->CreateDecoderFromFilename(filePath.c_str(), nullptr, GENERIC_READ,
                                                   WICDecodeMetadataCacheOnLoad, &decoder);
    if (FAILED(result))
    {
        return false;
    }

    UINT frameCount = 0;
    decoder->GetFrameCount(&frameCount);
    if (frameCount == 0)
    {
        return false;
    }

    for (UINT frameIndex = 0; frameIndex < frameCount; ++frameIndex)
    {
        Microsoft::WRL::ComPtr<IWICBitmapFrameDecode> frameDecode = nullptr;
        if (FAILED(decoder->GetFrame(frameIndex, &frameDecode)) || !frameDecode)
        {
            continue;
        }

        const Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> frameTexture =
            CreateFrameTexture(device, wicFactory.Get(), frameDecode.Get());
        if (!frameTexture)
        {
            continue;
        }

        const float delaySeconds = ExtractFrameDelaySeconds(frameDecode.Get());
        m_frames.push_back({frameTexture, delaySeconds});
    }

    return !m_frames.empty();
}

//--------------------------------------------------------------------------------------
// 経過時間に応じたアニメーションフレーム更新
//--------------------------------------------------------------------------------------
void GifTexture::Update(float deltaTime)
{
    if (m_frames.empty())
    {
        return;
    }

    m_frameTimer += deltaTime;
    const float currentFrameDelay = m_frames[m_currentFrameIndex].delaySeconds;

    if (m_frameTimer >= currentFrameDelay)
    {
        // リセット(0.0f)ではなく超過分を持ち越すことで、フレーム落ち時も再生テンポがズレにくくする
        m_frameTimer -= currentFrameDelay;
        m_currentFrameIndex = (m_currentFrameIndex + 1) % m_frames.size();
    }
}

//--------------------------------------------------------------------------------------
// 現在フレームのテクスチャSRV取得
//--------------------------------------------------------------------------------------
ID3D11ShaderResourceView* GifTexture::GetCurrentTexture() const
{
    if (m_frames.empty())
    {
        return nullptr;
    }
    return m_frames[m_currentFrameIndex].texture.Get();
}