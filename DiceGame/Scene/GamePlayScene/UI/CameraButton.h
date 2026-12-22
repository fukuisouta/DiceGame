//--------------------------------------------------------------------------------------
// File: CameraButton.h
// 作成者: 福井爽太
// 概要: カメラ切替UIボタンのテクスチャ管理・配置矩形計算・ホバー判定・描画を行うクラス
//--------------------------------------------------------------------------------------
#pragma once

#include <algorithm>
#include <d3d11.h>
#include <wrl/client.h>
#include <CommonStates.h>
#include <Effects.h>
#include <Mouse.h>
#include <PrimitiveBatch.h>
#include <SimpleMath.h>
#include <VertexTypes.h>
#include "Framework/ObjectData.h"

// ============================================================================
// カメラ切替UIボタン管理クラス
// ============================================================================
class CameraButton
{
public:
    CameraButton() = default;
    ~CameraButton() = default;

    /// @brief テクスチャ読み込みおよび初期化を行う
    /// @param device Direct3D11デバイスポインタ
    void Initialize(ID3D11Device* device);

    /// @brief JSON配置オブジェクトからスクリーン座標のボタン矩形を算出して設定する
    /// @param obj 配置オブジェクト構造体
    /// @param orthoWidth 正射影幅
    /// @param orthoHeight 正射影高さ
    /// @param screenWidth 画面幅（px）
    /// @param screenHeight 画面高さ（px）
    void SetFromPlacedObject(const PlacedObject& obj, float orthoWidth, float orthoHeight, float screenWidth,
                             float screenHeight);

    /// @brief 外部から直接ボタンの矩形領域（位置・サイズ）を設定する
    /// @param rect 設定するRECT構造体
    void SetRect(const RECT& rect)
    {
        m_rect = rect;
        m_isCustomRectSet = true;
    }

    /// @brief 毎フレームのホバー判定更新を行う
    /// @param mouseState マウス状態
    /// @param screenWidth 画面幅（px）
    /// @param screenHeight 画面高さ（px）
    /// @param isDiceViewerOpen ダイスビューワー表示中フラグ
    void Update(const DirectX::Mouse::State& mouseState, float screenWidth, float screenHeight, bool isDiceViewerOpen);

    /// @brief ボタンの2Dテクスチャ矩形を描画する
    /// @param context デバイスコンテキスト
    /// @param primitiveBatch 描画バッチ
    /// @param effect ベーシックエフェクト
    /// @param inputLayout 入力レイアウト
    void Render(ID3D11DeviceContext* context, DirectX::PrimitiveBatch<DirectX::VertexPositionTexture>* primitiveBatch,
                DirectX::BasicEffect* effect, ID3D11InputLayout* inputLayout);

    /// @brief ボタンにマウスがホバーしているかを返す
    /// @return ホバー中であれば true
    bool IsHovered() const
    {
        return m_isHovered;
    }

    /// @brief ボタンの矩形判定領域を取得する
    /// @return RECT参照
    const RECT& GetRect() const
    {
        return m_rect;
    }

private:
    /// @brief カスタム矩形が未設定の場合にデフォルトのボタン矩形領域を設定する
    void EnsureDefaultRect();

    /// @brief 指定したスクリーン座標・サイズでテクスチャ付き2D矩形を描画する
    static void DrawTexturedQuad(DirectX::PrimitiveBatch<DirectX::VertexPositionTexture>* primitiveBatch, float x,
                                 float y, float width, float height);

private:
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_texture = nullptr; // ボタンテクスチャ参照
    RECT m_rect = {0, 0, 0, 0};                                           // ボタン判定領域
    bool m_isHovered = false;                                             // ホバー状態フラグ
    bool m_isCustomRectSet = false;                                       // カスタム矩形設定済みフラグ
};