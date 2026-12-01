//--------------------------------------------------------------------------------------
// File: GifTexture.h
// 作成者: 福井爽太
// 概要: WICを使用してアニメーションGIFの全フレームを読み込み、時間経過でテクスチャを切り替えるクラス
//--------------------------------------------------------------------------------------
#pragma once

#include <d3d11.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <vector>
#include <string>

// GIFテクスチャ用定数定義
namespace GifTextureConstants
{
    constexpr float DEFAULT_FRAME_DELAY_SECONDS = 0.1f; // フレーム遅延時間のデフォルト値（秒）
}

// GIFアニメーションの1フレーム分のテクスチャと表示時間を保持する構造体
struct GifFrame
{
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> texture = nullptr;    // フレームのシェーダーリソースビュー
    float delaySeconds = GifTextureConstants::DEFAULT_FRAME_DELAY_SECONDS; // このフレームの表示時間（秒）
};

// アニメーションGIFを読み込み、フレームアニメーション更新および現在フレーム取得を行うクラス
class GifTexture
{
public:
    GifTexture() = default;
    ~GifTexture() = default;

    // 指定されたGIFファイルから全フレームをデコードしてD3D11テクスチャを生成する関数
    // 引数 device: Direct3D11デバイス, filePath: GIFファイルのワイド文字列パス
    // 戻り値: 1フレーム以上の読み込みに成功した場合 true
    bool LoadFromFile(ID3D11Device* device, const std::wstring& filePath);

    // 経過時間に応じてアニメーションの再生フレームを更新する関数
    // 引数 dt: デルタタイム（秒）
    void Update(float dt);

    // 現在表示すべきフレームのシェーダーリソースビューを取得する関数
    // 戻り値: 現在のフレームテクスチャポインタ（未ロード時は nullptr）
    ID3D11ShaderResourceView* GetCurrentTexture() const;

private:
    // 1フレーム分のビットマップデコード結果からD3D11テクスチャとSRVを生成するヘルパー関数
    static Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>
    CreateFrameTexture(ID3D11Device* device, IWICImagingFactory* wicFactory, IWICBitmapFrameDecode* frameDecode);

    // 1フレーム分のGIFメタデータから表示遅延時間（秒）を取得するヘルパー関数
    static float ExtractFrameDelaySeconds(IWICBitmapFrameDecode* frameDecode);

private:
    std::vector<GifFrame> m_frames = {}; // デコード済みフレーム配列
    size_t m_currentFrameIndex = 0;      // 現在再生中のフレームインデックス
    float m_frameTimer = 0.0f;           // 現在フレームの経過時間タイマー（秒）
};