//--------------------------------------------------------------------------------------
// File: DiceViewerController.cpp
// 作成者: 福井爽太
// 概要: ダイスチェック画面（ビューワー）のモーダル表示・2D/3D描画および開閉制御クラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "DiceViewerController.h"
#include "Dice/Dice.h"
#include "GamePlayUIController.h"
#include "ImaseLib/DebugRenderer.h"

// ============================================================================
// ビューワーコントローラー描画スタイル定数定義
// ============================================================================
namespace ViewerControllerStyleConstants
{
    constexpr float RESET_BTN_OFFSET_RIGHT = 270.0f; // リセットボタン右端オフセット（px）
    constexpr float RESET_BTN_WIDTH = 120.0f;        // リセットボタン幅（px）
    constexpr float CLOSE_BTN_OFFSET_RIGHT = 130.0f; // 閉じるボタン右端オフセット（px）
    constexpr float CLOSE_BTN_WIDTH = 120.0f;        // 閉じるボタン幅（px）
    constexpr float BTN_TOP_Y = 30.0f;               // ボタン上端Y座標（px）
    constexpr float BTN_BOTTOM_Y = 70.0f;            // ボタン下端Y座標（px）

    constexpr float TITLE_TEXT_POS_X = 30.0f;         // タイトルテキストX座標（px）
    constexpr float TITLE_TEXT_POS_Y = 30.0f;         // タイトルテキストY座標（px）
    constexpr float HELP_TEXT_POS_X = 30.0f;          // 操作説明テキストX座標（px）
    constexpr float HELP_TEXT_POS_Y = 60.0f;          // 操作説明テキストY座標（px）
    constexpr float RESET_TEXT_OFFSET_RIGHT = 250.0f; // リセットラベル右端オフセット（px）
    constexpr float CLOSE_TEXT_OFFSET_RIGHT = 100.0f; // 閉じるラベル右端オフセット（px）
    constexpr float BTN_TEXT_POS_Y = 40.0f;           // ボタンラベルY座標（px）
}

void DiceViewerController::Initialize(ID3D11Device* device, ID3D11DeviceContext* context, float aspectRatio)
{
    m_diceViewer.Initialize(aspectRatio);
    m_colorPrimitiveBatch = std::make_unique<DirectX::PrimitiveBatch<DirectX::VertexPositionColor>>(context);
    m_colorEffect = std::make_unique<DirectX::BasicEffect>(device);
    m_colorEffect->SetTextureEnabled(false);
    m_colorEffect->SetVertexColorEnabled(true);

    const void* colorByteCode = nullptr;
    size_t colorByteCodeLength = 0;
    m_colorEffect->GetVertexShaderBytecode(&colorByteCode, &colorByteCodeLength);
    device->CreateInputLayout(DirectX::VertexPositionColor::InputElements,
                              DirectX::VertexPositionColor::InputElementCount, colorByteCode, colorByteCodeLength,
                              m_colorInputLayout.ReleaseAndGetAddressOf());
}

void DiceViewerController::Open(Dice* targetDice)
{
    m_diceViewer.Open();
    if (targetDice)
    {
        m_diceViewer.ResetCameraWithRotation(targetDice->GetRotation());
    }
    else
    {
        m_diceViewer.ResetCamera();
    }
}

bool DiceViewerController::Update(float dt, const DirectX::Mouse::State& mouseState,
                                  const DirectX::Mouse::ButtonStateTracker& mouseTracker,
                                  const DirectX::Keyboard::KeyboardStateTracker& kbTracker,
                                  const GamePlayUIController& uiController, Dice* targetDice, float screenWidth,
                                  float screenHeight)
{
    if (!IsOpen())
    {
        if (uiController.IsDiceCheckBtnHovered() &&
            mouseTracker.leftButton == DirectX::Mouse::ButtonStateTracker::PRESSED)
        {
            Open(targetDice);
            return true;
        }
        return false;
    }

    m_diceViewer.SetAspectRatio(screenWidth / screenHeight);
    m_diceViewer.Update(mouseState, dt);

    if (mouseTracker.leftButton == DirectX::Mouse::ButtonStateTracker::PRESSED)
    {
        if (uiController.IsDiceCheckCloseHovered())
        {
            Close();
            return true;
        }
        if (uiController.IsDiceCheckResetHovered())
        {
            if (targetDice)
            {
                m_diceViewer.ResetCameraWithRotation(targetDice->GetRotation());
            }
            else
            {
                m_diceViewer.ResetCamera();
            }
        }
    }

    if (kbTracker.IsKeyPressed(DirectX::Keyboard::Keys::Escape))
    {
        Close();
        return true;
    }

    return true;
}

void DiceViewerController::DrawColoredBox(const RECT& rect, const DirectX::SimpleMath::Vector4& color)
{
    const float left = static_cast<float>(rect.left);
    const float right = static_cast<float>(rect.right);
    const float top = static_cast<float>(rect.top);
    const float bottom = static_cast<float>(rect.bottom);

    const DirectX::VertexPositionColor v0(DirectX::SimpleMath::Vector3(left, top, 0.0f), color);
    const DirectX::VertexPositionColor v1(DirectX::SimpleMath::Vector3(right, top, 0.0f), color);
    const DirectX::VertexPositionColor v2(DirectX::SimpleMath::Vector3(left, bottom, 0.0f), color);
    const DirectX::VertexPositionColor v3(DirectX::SimpleMath::Vector3(right, bottom, 0.0f), color);
    m_colorPrimitiveBatch->DrawTriangle(v0, v1, v2);
    m_colorPrimitiveBatch->DrawTriangle(v2, v1, v3);
}

void DiceViewerController::RenderOverlayUI(ID3D11DeviceContext* context, DirectX::CommonStates& states,
                                           const GamePlayUIController& uiController, float screenWidth,
                                           float screenHeight)
{
    if (!m_colorPrimitiveBatch || !m_colorEffect || !m_colorInputLayout)
    {
        return;
    }

    const DirectX::SimpleMath::Matrix orthoProj =
        DirectX::SimpleMath::Matrix::CreateOrthographicOffCenter(0.0f, screenWidth, screenHeight, 0.0f, 0.0f, 1.0f);

    m_colorEffect->SetWorld(DirectX::SimpleMath::Matrix::Identity);
    m_colorEffect->SetView(DirectX::SimpleMath::Matrix::Identity);
    m_colorEffect->SetProjection(orthoProj);

    context->IASetInputLayout(m_colorInputLayout.Get());
    context->OMSetBlendState(states.AlphaBlend(), nullptr, 0xFFFFFFFF);
    context->OMSetDepthStencilState(states.DepthNone(), 0);
    context->RSSetState(states.CullNone());

    m_colorEffect->Apply(context);
    m_colorPrimitiveBatch->Begin();

    const RECT screenRect = {0, 0, static_cast<LONG>(screenWidth), static_cast<LONG>(screenHeight)};
    const DirectX::SimpleMath::Vector4 bgCol(0.0f, 0.0f, 0.0f, 0.75f);
    DrawColoredBox(screenRect, bgCol);

    const LONG resetLeft = static_cast<LONG>(screenWidth - ViewerControllerStyleConstants::RESET_BTN_OFFSET_RIGHT);
    const LONG resetRight = static_cast<LONG>(resetLeft + ViewerControllerStyleConstants::RESET_BTN_WIDTH);
    const RECT resetRect = {resetLeft, static_cast<LONG>(ViewerControllerStyleConstants::BTN_TOP_Y), resetRight,
                            static_cast<LONG>(ViewerControllerStyleConstants::BTN_BOTTOM_Y)};

    const LONG closeLeft = static_cast<LONG>(screenWidth - ViewerControllerStyleConstants::CLOSE_BTN_OFFSET_RIGHT);
    const LONG closeRight = static_cast<LONG>(closeLeft + ViewerControllerStyleConstants::CLOSE_BTN_WIDTH);
    const RECT closeRect = {closeLeft, static_cast<LONG>(ViewerControllerStyleConstants::BTN_TOP_Y), closeRight,
                            static_cast<LONG>(ViewerControllerStyleConstants::BTN_BOTTOM_Y)};

    const DirectX::SimpleMath::Vector4 resetCol = uiController.IsDiceCheckResetHovered()
                                                      ? DirectX::SimpleMath::Vector4(0.8f, 0.8f, 0.2f, 0.9f)
                                                      : DirectX::SimpleMath::Vector4(0.4f, 0.4f, 0.4f, 0.8f);
    const DirectX::SimpleMath::Vector4 closeCol = uiController.IsDiceCheckCloseHovered()
                                                      ? DirectX::SimpleMath::Vector4(0.9f, 0.3f, 0.3f, 0.9f)
                                                      : DirectX::SimpleMath::Vector4(0.6f, 0.2f, 0.2f, 0.8f);

    DrawColoredBox(resetRect, resetCol);
    DrawColoredBox(closeRect, closeCol);
    m_colorPrimitiveBatch->End();
}

void DiceViewerController::RenderOverlayTexts(Imase::DebugRenderer& debugRenderer, float screenWidth)
{
    debugRenderer.DrawText(
        {ViewerControllerStyleConstants::TITLE_TEXT_POS_X, ViewerControllerStyleConstants::TITLE_TEXT_POS_Y},
        DirectX::Colors::White, L"【ダイスチェックモード】");
    debugRenderer.DrawText(
        {ViewerControllerStyleConstants::HELP_TEXT_POS_X, ViewerControllerStyleConstants::HELP_TEXT_POS_Y},
        DirectX::Colors::White, L"ドラッグ: 自由回転 | ホイール: 拡大・縮小");
    debugRenderer.DrawText({screenWidth - ViewerControllerStyleConstants::RESET_TEXT_OFFSET_RIGHT,
                            ViewerControllerStyleConstants::BTN_TEXT_POS_Y},
                           DirectX::Colors::White, L"リセット");
    debugRenderer.DrawText({screenWidth - ViewerControllerStyleConstants::CLOSE_TEXT_OFFSET_RIGHT,
                            ViewerControllerStyleConstants::BTN_TEXT_POS_Y},
                           DirectX::Colors::White, L"閉じる");
}

void DiceViewerController::RenderTargetDice(ID3D11DeviceContext* context, DirectX::CommonStates& states,
                                            Dice* targetDice) const
{
    if (!targetDice)
    {
        return;
    }

    const DirectX::SimpleMath::Matrix viewerView = m_diceViewer.GetViewMatrix();
    const DirectX::SimpleMath::Matrix viewerProj = m_diceViewer.GetProjectionMatrix();
    const DirectX::SimpleMath::Matrix viewerWorld = m_diceViewer.GetWorldMatrix();
    targetDice->Render(context, states, viewerWorld, viewerView, viewerProj);
}

void DiceViewerController::Render(ID3D11DeviceContext* context, DirectX::CommonStates& states,
                                  Imase::DebugRenderer& debugRenderer, const GamePlayUIController& uiController,
                                  Dice* targetDice, float screenWidth, float screenHeight)
{
    if (!IsOpen())
    {
        return;
    }

    RenderOverlayUI(context, states, uiController, screenWidth, screenHeight);
    RenderOverlayTexts(debugRenderer, screenWidth);

    context->OMSetDepthStencilState(states.DepthDefault(), 0);
    RenderTargetDice(context, states, targetDice);
}