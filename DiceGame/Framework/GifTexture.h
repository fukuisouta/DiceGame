//--------------------------------------------------------------------------------------
// File: GifTexture.h
// 作成者: 福井爽太
// 概要: WICを使用してアニメーションGIFの全フレームを読み込み、時間経過でテクスチャを切り替えるクラス
//--------------------------------------------------------------------------------------
#pragma once

#include <d3d11.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <string>
#include <vector>

// ============================================================================
// GIFテクスチャ再生用定数定義
// ============================================================================
namespace GifTextureConstants
{
    constexpr float DEFAULT_FRAME_DELAY_SECONDS = 0.1f; // メタデータ欠損・0秒指定時に使う安全用の表示時間（秒）
}

// ============================================================================
// GIFアニメーションの1フレーム分のデータ
// ============================================================================
struct GifFrame
{
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> texture = nullptr;    // フレーム描画用のSRV
    float delaySeconds = GifTextureConstants::DEFAULT_FRAME_DELAY_SECONDS; // このフレームを表示する秒数
};

// ============================================================================
// アニメーションGIFのデコード・フレーム更新・現在テクスチャ取得クラス
// ============================================================================
class GifTexture
{
public:
    GifTexture() = default;
    ~GifTexture() = default;

    /// @brief 指定したGIFファイルから全フレームをデコードし、D3D11テクスチャとして保持する
    /// @param device Direct3D 11 デバイス
    /// @param filePath GIFファイルのワイド文字列パス
    /// @return 1フレーム以上の読み込みに成功した場合 true
    bool LoadFromFile(ID3D11Device* device, const std::wstring& filePath);

    /// @brief 経過時間に応じて現在表示するフレームインデックスを進める
    /// @param deltaTime 前フレームからの経過時間（秒）
    void Update(float deltaTime);

    /// @brief 現在表示すべきフレームのシェーダーリソースビューを取得する
    /// @return 現在のフレームテクスチャ（未ロード時は nullptr）
    ID3D11ShaderResourceView* GetCurrentTexture() const;

private:
    /// @brief WICの1フレームデコード結果を32bit RGBAへ変換し、D3D11テクスチャ・SRVを作成する
    static Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>
    CreateFrameTexture(ID3D11Device* device, IWICImagingFactory* wicFactory, IWICBitmapFrameDecode* frameDecode);

    /// @brief GIFフレームのメタデータ（/grhctl/Delay）から表示遅延時間（秒）を取り出す
    static float ExtractFrameDelaySeconds(IWICBitmapFrameDecode* frameDecode);

private:
    std::vector<GifFrame> m_frames = {}; // デコード済みの全アニメーションフレーム
    size_t m_currentFrameIndex = 0;      // 現在表示しているフレーム番号
    float m_frameTimer = 0.0f;           // 現在フレームでの経過時間（秒）
};