//--------------------------------------------------------------------------------------
// File: GifTexture.cpp
// 作成者: 福井爽太
// 概要: WICを使用してアニメーションGIFの全フレームを読み込み、時間経過でテクスチャを切り替えるクラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "GifTexture.h"
#include <WICTextureLoader.h>

namespace GifTextureStyleConstants
{
    constexpr UINT BYTES_PER_PIXEL_RGBA = 4;                         // 32bpp RGBAの1ピクセルあたりバイト数
    constexpr UINT TEXTURE_MIP_LEVELS = 1;                           // テクスチャミップレベル数
    constexpr UINT TEXTURE_ARRAY_SIZE = 1;                           // テクスチャ配列サイズ
    constexpr UINT TEXTURE_SAMPLE_COUNT = 1;                         // マルチサンプル数
    constexpr float GIF_DELAY_UNIT_TO_SECONDS = 0.01f;               // GIF遅延単位（1/100秒）から秒への変換係数
    constexpr float MIN_VALID_FRAME_DELAY = 0.001f;                  // 有効とみなす最小フレーム遅延（秒）
    constexpr const wchar_t* METADATA_DELAY_PATH = L"/grhctl/Delay"; // GIFフレーム遅延メタデータパス
}

Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>
GifTexture::CreateFrameTexture(ID3D11Device* device, IWICImagingFactory* wicFactory, IWICBitmapFrameDecode* frameDecode)
{
    Microsoft::WRL::ComPtr<IWICFormatConverter> converter = nullptr;
    if (FAILED(wicFactory->CreateFormatConverter(&converter)))
    {
        return nullptr;
    }

    if (FAILED(converter->Initialize(frameDecode, GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0.0,
                                     WICBitmapPaletteTypeCustom)))
    {
        return nullptr;
    }

    UINT width = 0;
    UINT height = 0;
    if (FAILED(converter->GetSize(&width, &height)) || width == 0 || height == 0)
    {
        return nullptr;
    }

    const UINT rowPitch = width * GifTextureStyleConstants::BYTES_PER_PIXEL_RGBA;
    std::vector<BYTE> buffer(static_cast<size_t>(rowPitch) * height, 0);
    if (FAILED(converter->CopyPixels(nullptr, rowPitch, static_cast<UINT>(buffer.size()), buffer.data())))
    {
        return nullptr;
    }

    D3D11_TEXTURE2D_DESC desc = {};
    desc.Width = width;
    desc.Height = height;
    desc.MipLevels = GifTextureStyleConstants::TEXTURE_MIP_LEVELS;
    desc.ArraySize = GifTextureStyleConstants::TEXTURE_ARRAY_SIZE;
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.SampleDesc.Count = GifTextureStyleConstants::TEXTURE_SAMPLE_COUNT;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

    D3D11_SUBRESOURCE_DATA initData = {};
    initData.pSysMem = buffer.data();
    initData.SysMemPitch = rowPitch;

    Microsoft::WRL::ComPtr<ID3D11Texture2D> tex2D = nullptr;
    if (FAILED(device->CreateTexture2D(&desc, &initData, &tex2D)))
    {
        return nullptr;
    }

    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> srv = nullptr;
    if (FAILED(device->CreateShaderResourceView(tex2D.Get(), nullptr, &srv)))
    {
        return nullptr;
    }

    return srv;
}

float GifTexture::ExtractFrameDelaySeconds(IWICBitmapFrameDecode* frameDecode)
{
    float delay = GifTextureConstants::DEFAULT_FRAME_DELAY_SECONDS;
    Microsoft::WRL::ComPtr<IWICMetadataQueryReader> metadataReader = nullptr;

    if (SUCCEEDED(frameDecode->GetMetadataQueryReader(&metadataReader)))
    {
        PROPVARIANT propValue = {};
        PropVariantInit(&propValue);

        if (SUCCEEDED(metadataReader->GetMetadataByName(GifTextureStyleConstants::METADATA_DELAY_PATH, &propValue)))
        {
            if (propValue.vt == VT_UI2)
            {
                delay = static_cast<float>(propValue.uiVal) * GifTextureStyleConstants::GIF_DELAY_UNIT_TO_SECONDS;
                if (delay <= GifTextureStyleConstants::MIN_VALID_FRAME_DELAY)
                {
                    delay = GifTextureConstants::DEFAULT_FRAME_DELAY_SECONDS;
                }
            }
        }
        PropVariantClear(&propValue);
    }

    return delay;
}

bool GifTexture::LoadFromFile(ID3D11Device* device, const std::wstring& filePath)
{
    m_frames.clear();
    m_currentFrameIndex = 0;
    m_frameTimer = 0.0f;

    Microsoft::WRL::ComPtr<IWICImagingFactory> wicFactory = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wicFactory));
    if (FAILED(hr))
    {
        return false;
    }

    Microsoft::WRL::ComPtr<IWICBitmapDecoder> decoder = nullptr;
    hr = wicFactory->CreateDecoderFromFilename(filePath.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnLoad,
                                               &decoder);
    if (FAILED(hr))
    {
        return false;
    }

    UINT frameCount = 0;
    decoder->GetFrameCount(&frameCount);
    if (frameCount == 0)
    {
        return false;
    }

    for (UINT i = 0; i < frameCount; ++i)
    {
        Microsoft::WRL::ComPtr<IWICBitmapFrameDecode> frameDecode = nullptr;
        if (FAILED(decoder->GetFrame(i, &frameDecode)) || !frameDecode)
        {
            continue;
        }

        const Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> srv =
            CreateFrameTexture(device, wicFactory.Get(), frameDecode.Get());
        if (!srv)
        {
            continue;
        }

        const float delay = ExtractFrameDelaySeconds(frameDecode.Get());
        m_frames.push_back({srv, delay});
    }

    return !m_frames.empty();
}

void GifTexture::Update(float dt)
{
    if (m_frames.empty())
    {
        return;
    }

    m_frameTimer += dt;
    if (m_frameTimer >= m_frames[m_currentFrameIndex].delaySeconds)
    {
        m_frameTimer -= m_frames[m_currentFrameIndex].delaySeconds;
        m_currentFrameIndex = (m_currentFrameIndex + 1) % m_frames.size();
    }
}

ID3D11ShaderResourceView* GifTexture::GetCurrentTexture() const
{
    if (m_frames.empty())
    {
        return nullptr;
    }
    return m_frames[m_currentFrameIndex].texture.Get();
}