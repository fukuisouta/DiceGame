//--------------------------------------------------------------------------------------
// File: CameraButton.cpp
// 作成者: 福井爽太
// 概要: カメラ切替UIボタンのテクスチャ管理・配置矩形計算・ホバー判定・描画を行うクラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "CameraButton.h"
#include <WICTextureLoader.h>

// ============================================================================
// カメラボタン用スタイル定数定義
// ============================================================================
namespace CameraButtonStyleConstants
{
    constexpr const wchar_t* TEX_PATH_JPG = L"Resources/Textures/CAMERA.jpg"; // カメラボタンテクスチャ（JPG）
    constexpr const wchar_t* TEX_PATH_PNG =
        L"Resources/Textures/CAMERA.png"; // カメラボタンテクスチャ（PNGフォールバック）

    constexpr float DEFAULT_MARGIN = 20.0f;     // デフォルト余白（px）
    constexpr float DEFAULT_TOP_BTN_W = 180.0f; // デフォルトの隣接ボタン幅（px）
    constexpr float DEFAULT_GAP_X = 15.0f;      // 隣接ボタンとの横間隔（px）
    constexpr float DEFAULT_BTN_WIDTH = 130.0f; // デフォルトボタン幅（px）
    constexpr float DEFAULT_BTN_HEIGHT = 60.0f; // デフォルトボタン高さ（px）
    constexpr float HALF_SCALE = 0.5f;          // 中心位置算出係数
    constexpr float NORMAL_SCALE = 1.0f;        // 通常時スケール
    constexpr float HOVER_SCALE = 1.05f;        // ホバー時拡大スケール
}

void CameraButton::Initialize(ID3D11Device* device)
{
    const HRESULT hr = DirectX::CreateWICTextureFromFile(device, CameraButtonStyleConstants::TEX_PATH_JPG, nullptr,
                                                         m_texture.ReleaseAndGetAddressOf());
    if (FAILED(hr))
    {
        DirectX::CreateWICTextureFromFile(device, CameraButtonStyleConstants::TEX_PATH_PNG, nullptr,
                                          m_texture.ReleaseAndGetAddressOf());
    }
}

void CameraButton::SetFromPlacedObject(const PlacedObject& obj, float orthoWidth, float orthoHeight, float screenWidth,
                                       float screenHeight)
{
    const float leftW = obj.position.x - (obj.scale.x * CameraButtonStyleConstants::HALF_SCALE);
    const float rightW = obj.position.x + (obj.scale.x * CameraButtonStyleConstants::HALF_SCALE);
    const float topW = obj.position.y + (obj.scale.y * CameraButtonStyleConstants::HALF_SCALE);
    const float bottomW = obj.position.y - (obj.scale.y * CameraButtonStyleConstants::HALF_SCALE);

    // 正射影ワールド座標をスクリーン左上原点座標へ変換する
    const float x1 = (CameraButtonStyleConstants::HALF_SCALE - leftW / orthoWidth) * screenWidth;
    const float x2 = (CameraButtonStyleConstants::HALF_SCALE - rightW / orthoWidth) * screenWidth;
    const float y1 = (CameraButtonStyleConstants::HALF_SCALE - topW / orthoHeight) * screenHeight;
    const float y2 = (CameraButtonStyleConstants::HALF_SCALE - bottomW / orthoHeight) * screenHeight;

    m_rect.left = static_cast<LONG>((std::min)(x1, x2));
    m_rect.right = static_cast<LONG>((std::max)(x1, x2));
    m_rect.top = static_cast<LONG>((std::min)(y1, y2));
    m_rect.bottom = static_cast<LONG>((std::max)(y1, y2));
    m_isCustomRectSet = true;
}

void CameraButton::EnsureDefaultRect()
{
    if (m_isCustomRectSet || m_rect.left != 0 || m_rect.right != 0)
    {
        return;
    }

    const float margin = CameraButtonStyleConstants::DEFAULT_MARGIN;
    const float topBtnW = CameraButtonStyleConstants::DEFAULT_TOP_BTN_W;
    const float camX = margin + topBtnW + CameraButtonStyleConstants::DEFAULT_GAP_X;
    m_rect = {static_cast<LONG>(camX), static_cast<LONG>(margin),
              static_cast<LONG>(camX + CameraButtonStyleConstants::DEFAULT_BTN_WIDTH),
              static_cast<LONG>(margin + CameraButtonStyleConstants::DEFAULT_BTN_HEIGHT)};
}

void CameraButton::Update(const DirectX::Mouse::State& mouseState, float screenWidth, float screenHeight,
                          bool isDiceViewerOpen)
{
    (void)screenWidth;
    (void)screenHeight;

    if (isDiceViewerOpen)
    {
        m_isHovered = false;
        return;
    }

    EnsureDefaultRect();

    m_isHovered = (mouseState.x >= m_rect.left && mouseState.x <= m_rect.right && mouseState.y >= m_rect.top &&
                   mouseState.y <= m_rect.bottom);
}

void CameraButton::DrawTexturedQuad(DirectX::PrimitiveBatch<DirectX::VertexPositionTexture>* primitiveBatch, float x,
                                    float y, float width, float height)
{
    const DirectX::VertexPositionTexture v0(DirectX::SimpleMath::Vector3(x, y, 0.0f),
                                            DirectX::SimpleMath::Vector2(0.0f, 0.0f));
    const DirectX::VertexPositionTexture v1(DirectX::SimpleMath::Vector3(x + width, y, 0.0f),
                                            DirectX::SimpleMath::Vector2(1.0f, 0.0f));
    const DirectX::VertexPositionTexture v2(DirectX::SimpleMath::Vector3(x, y + height, 0.0f),
                                            DirectX::SimpleMath::Vector2(0.0f, 1.0f));
    const DirectX::VertexPositionTexture v3(DirectX::SimpleMath::Vector3(x + width, y + height, 0.0f),
                                            DirectX::SimpleMath::Vector2(1.0f, 1.0f));
    primitiveBatch->DrawTriangle(v0, v1, v2);
    primitiveBatch->DrawTriangle(v2, v1, v3);
}

void CameraButton::Render(ID3D11DeviceContext* context,
                          DirectX::PrimitiveBatch<DirectX::VertexPositionTexture>* primitiveBatch,
                          DirectX::BasicEffect* effect, ID3D11InputLayout* inputLayout)
{
    if (!m_texture || !primitiveBatch || !effect || !inputLayout)
    {
        return;
    }

    const float baseW = static_cast<float>(m_rect.right - m_rect.left);
    const float baseH = static_cast<float>(m_rect.bottom - m_rect.top);
    const float scale =
        m_isHovered ? CameraButtonStyleConstants::HOVER_SCALE : CameraButtonStyleConstants::NORMAL_SCALE;

    const float bWidth = baseW * scale;
    const float bHeight = baseH * scale;

    // 中心基準で拡大縮小するため、増分の半分だけ左上座標を補正する
    const float btnX = static_cast<float>(m_rect.left) - (bWidth - baseW) * CameraButtonStyleConstants::HALF_SCALE;
    const float btnY = static_cast<float>(m_rect.top) - (bHeight - baseH) * CameraButtonStyleConstants::HALF_SCALE;

    context->IASetInputLayout(inputLayout);
    effect->SetTexture(m_texture.Get());
    effect->Apply(context);

    primitiveBatch->Begin();
    DrawTexturedQuad(primitiveBatch, btnX, btnY, bWidth, bHeight);
    primitiveBatch->End();
}