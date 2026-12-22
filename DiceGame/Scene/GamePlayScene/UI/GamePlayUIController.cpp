//--------------------------------------------------------------------------------------
// File: GamePlayUIController.cpp
// 作成者: 福井爽太
// 概要: ゲームプレイ中のUIボタン描画・ホバー判定・JSONレイアウト管理およびデバッグ配置調整クラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "GamePlayUIController.h"
#include <algorithm>
#include <WICTextureLoader.h>
#include "CameraManager.h"
#include "Framework/ParticleManager.h"
#include "GameLogManager.h"
#include "ImaseLib/DebugRenderer.h"

// ============================================================================
// UI操作・表示スタイル定数定義
// ============================================================================
namespace UIControllerStyleConstants
{
    constexpr const wchar_t* TEX_PATH_ROLL_DICE = L"Resources/Textures/RollDice.png";   // ダイス振りボタン画像パス
    constexpr const wchar_t* TEX_PATH_DICE_CHECK = L"Resources/Textures/DiceCheck.png"; // ダイス確認ボタン画像パス
    constexpr const wchar_t* TEX_PATH_LOG = L"Resources/Textures/LOG.png";              // ログ開閉ボタン画像パス
    constexpr const wchar_t* TEX_PATH_ARROW_UP = L"Resources/Textures/Flont.png";       // 上矢印ボタン画像パス
    constexpr const wchar_t* TEX_PATH_ARROW_DOWN = L"Resources/Textures/Back.png";      // 下矢印ボタン画像パス
    constexpr const wchar_t* TEX_PATH_ARROW_LEFT = L"Resources/Textures/Left.png";      // 左矢印ボタン画像パス
    constexpr const wchar_t* TEX_PATH_ARROW_RIGHT = L"Resources/Textures/Right.png";    // 右矢印ボタン画像パス
    constexpr const char* UI_LAYOUT_JSON_PATH = "Resources/Data/ui_layout.json";        // UIレイアウトJSONパス

    constexpr float MOVE_SPEED_NORMAL = 2.0f;          // デバッグUI調整の通常移動速度（px/フレーム）
    constexpr float MOVE_SPEED_FAST = 10.0f;           // デバッグUI調整の高速移動速度（Shift併用）
    constexpr float MIN_BUTTON_SIZE = 10.0f;           // デバッグ調整での最小ボタン幅（px）
    constexpr float DEFAULT_ASPECT_RATIO = 0.5f;       // 幅0時のフォールバック縦横比
    constexpr float NORMAL_SCALE = 1.0f;               // 通常時スケール
    constexpr float HALF_SCALE = 0.5f;                 // 中心位置算出係数
    constexpr float BUTTON_SCALE_HOVER_NORMAL = 1.05f; // 通常ボタンホバー拡大倍率
    constexpr float BUTTON_SCALE_HOVER_ROLL = 1.08f;   // ダイス振りボタンホバー拡大倍率
    constexpr float ARROW_SCALE_HOVER = 1.1f;          // 矢印ボタンホバー拡大倍率
    constexpr float ARROW_CENTER_X_OFFSET = 160.0f;    // 矢印群中心Xオフセット（px）
    constexpr float ARROW_CENTER_Y_OFFSET = 180.0f;    // 矢印群中心Yオフセット（px）
    constexpr float ARROW_SPACING_FACTOR = 0.85f;      // 矢印配置オフセット係数
    constexpr float RELATIVE_CORNER_THRESHOLD = 0.99f; // 右端・下端判定の相対比率閾値
    constexpr size_t BUTTON_CLICK_PARTICLES = 10;      // ボタン押下時の発生パーティクル数

    constexpr LONG VIEWER_BTN_Y_TOP = 30;           // ビューワー用ボタン上端Y（px）
    constexpr LONG VIEWER_BTN_Y_BOTTOM = 70;        // ビューワー用ボタン下端Y（px）
    constexpr LONG VIEWER_RESET_OFFSET_RIGHT = 270; // ビューワーリセットボタン右端オフセット（px）
    constexpr LONG VIEWER_RESET_WIDTH = 120;        // ビューワーリセットボタン幅（px）
    constexpr LONG VIEWER_CLOSE_OFFSET_RIGHT = 130; // ビューワー閉じるボタン右端オフセット（px）
    constexpr LONG VIEWER_CLOSE_WIDTH = 120;        // ビューワー閉じるボタン幅（px）

    // ターン通知オーバーレイスタイル定数
    constexpr float NOTICE_TEXT_X_RATIO = 0.5f;    // ターン通知表示位置X比率
    constexpr float NOTICE_TEXT_Y_RATIO = 0.35f;   // ターン通知表示位置Y比率
    constexpr float NOTICE_TEXT_CHAR_WIDTH = 8.0f; // ターン通知テキスト1文字幅推定（px）
    constexpr float NOTICE_BG_PADDING_TOP = 10.0f; // ターン通知帯の上余白（px）
    constexpr float NOTICE_BG_PADDING_BTM = 30.0f; // ターン通知帯の下余白（px）
    constexpr float NOTICE_BG_ALPHA = 0.8f;        // ターン通知帯の不透明度
}

void GamePlayUIController::InitializeRenderResources(ID3D11Device* device, ID3D11DeviceContext* context)
{
    m_primitiveBatch = std::make_unique<DirectX::PrimitiveBatch<DirectX::VertexPositionTexture>>(context);
    m_effect = std::make_unique<DirectX::BasicEffect>(device);
    m_effect->SetTextureEnabled(true);
    m_effect->SetVertexColorEnabled(false);

    const void* texByteCode = nullptr;
    size_t texByteCodeLen = 0;
    m_effect->GetVertexShaderBytecode(&texByteCode, &texByteCodeLen);
    device->CreateInputLayout(DirectX::VertexPositionTexture::InputElements,
                              DirectX::VertexPositionTexture::InputElementCount, texByteCode, texByteCodeLen,
                              m_textureInputLayout.ReleaseAndGetAddressOf());

    m_colorPrimitiveBatch = std::make_unique<DirectX::PrimitiveBatch<DirectX::VertexPositionColor>>(context);
    m_colorEffect = std::make_unique<DirectX::BasicEffect>(device);
    m_colorEffect->SetTextureEnabled(false);
    m_colorEffect->SetVertexColorEnabled(true);

    const void* colByteCode = nullptr;
    size_t colByteCodeLen = 0;
    m_colorEffect->GetVertexShaderBytecode(&colByteCode, &colByteCodeLen);
    device->CreateInputLayout(DirectX::VertexPositionColor::InputElements,
                              DirectX::VertexPositionColor::InputElementCount, colByteCode, colByteCodeLen,
                              m_colorInputLayout.ReleaseAndGetAddressOf());
}

void GamePlayUIController::LoadButtonTextures(ID3D11Device* device)
{
    DirectX::CreateWICTextureFromFile(device, UIControllerStyleConstants::TEX_PATH_ROLL_DICE, nullptr,
                                      m_rollDiceButtonTexture.ReleaseAndGetAddressOf());
    DirectX::CreateWICTextureFromFile(device, UIControllerStyleConstants::TEX_PATH_DICE_CHECK, nullptr,
                                      m_diceCheckButtonTexture.ReleaseAndGetAddressOf());
    DirectX::CreateWICTextureFromFile(device, UIControllerStyleConstants::TEX_PATH_LOG, nullptr,
                                      m_logButtonTexture.ReleaseAndGetAddressOf());

    m_cameraButton.Initialize(device);

    DirectX::CreateWICTextureFromFile(device, UIControllerStyleConstants::TEX_PATH_ARROW_UP, nullptr,
                                      m_arrowUpTexture.ReleaseAndGetAddressOf());
    DirectX::CreateWICTextureFromFile(device, UIControllerStyleConstants::TEX_PATH_ARROW_DOWN, nullptr,
                                      m_arrowDownTexture.ReleaseAndGetAddressOf());
    DirectX::CreateWICTextureFromFile(device, UIControllerStyleConstants::TEX_PATH_ARROW_LEFT, nullptr,
                                      m_arrowLeftTexture.ReleaseAndGetAddressOf());
    DirectX::CreateWICTextureFromFile(device, UIControllerStyleConstants::TEX_PATH_ARROW_RIGHT, nullptr,
                                      m_arrowRightTexture.ReleaseAndGetAddressOf());
}

void GamePlayUIController::FitLayoutAspectRatio(ID3D11ShaderResourceView* srv, UIButtonLayout& layout)
{
    if (!srv)
    {
        return;
    }

    Microsoft::WRL::ComPtr<ID3D11Resource> res = nullptr;
    srv->GetResource(res.GetAddressOf());
    Microsoft::WRL::ComPtr<ID3D11Texture2D> tex2D = nullptr;
    if (SUCCEEDED(res.As(&tex2D)))
    {
        D3D11_TEXTURE2D_DESC desc = {};
        tex2D->GetDesc(&desc);
        if (desc.Width > 0 && desc.Height > 0)
        {
            const float aspect = static_cast<float>(desc.Height) / static_cast<float>(desc.Width);
            layout.height = layout.width * aspect;
        }
    }
}

void GamePlayUIController::Initialize(ID3D11Device* device, ID3D11DeviceContext* context)
{
    InitializeRenderResources(device, context);
    LoadButtonTextures(device);
    LoadLayoutFromJson(UIControllerStyleConstants::UI_LAYOUT_JSON_PATH);

    FitLayoutAspectRatio(m_diceCheckButtonTexture.Get(), m_diceCheckLayout);
    FitLayoutAspectRatio(m_logButtonTexture.Get(), m_logLayout);
    FitLayoutAspectRatio(m_rollDiceButtonTexture.Get(), m_rollLayout);
}

void GamePlayUIController::UpdateDebugAdjustment(const DirectX::Keyboard::KeyboardStateTracker& kbTracker,
                                                 const DirectX::Keyboard::State& kbState)
{
    if (kbTracker.IsKeyPressed(DirectX::Keyboard::Keys::F5))
    {
        if (SaveLayoutToJson())
        {
            OutputDebugStringA("[UIController] UI Layout successfully saved to Resources/Data/ui_layout.json\n");
        }
    }

    // F1押下ごとに調整対象ボタンを循環切替する
    if (kbTracker.IsKeyPressed(DirectX::Keyboard::Keys::F1))
    {
        if (m_debugTarget == UIDebugTarget::None)
        {
            m_debugTarget = UIDebugTarget::DiceCheck;
        }
        else if (m_debugTarget == UIDebugTarget::DiceCheck)
        {
            m_debugTarget = UIDebugTarget::Camera;
        }
        else if (m_debugTarget == UIDebugTarget::Camera)
        {
            m_debugTarget = UIDebugTarget::Log;
        }
        else if (m_debugTarget == UIDebugTarget::Log)
        {
            m_debugTarget = UIDebugTarget::RollDice;
        }
        else
        {
            m_debugTarget = UIDebugTarget::None;
        }
    }

    if (m_debugTarget == UIDebugTarget::None)
    {
        return;
    }

    UIButtonLayout* targetLayout = nullptr;
    if (m_debugTarget == UIDebugTarget::DiceCheck)
    {
        targetLayout = &m_diceCheckLayout;
    }
    else if (m_debugTarget == UIDebugTarget::Camera)
    {
        targetLayout = &m_cameraLayout;
    }
    else if (m_debugTarget == UIDebugTarget::Log)
    {
        targetLayout = &m_logLayout;
    }
    else if (m_debugTarget == UIDebugTarget::RollDice)
    {
        targetLayout = &m_rollLayout;
    }

    if (!targetLayout)
    {
        return;
    }

    const float moveSpeed =
        kbState.LeftShift ? UIControllerStyleConstants::MOVE_SPEED_FAST : UIControllerStyleConstants::MOVE_SPEED_NORMAL;

    if (kbState.IsKeyDown(DirectX::Keyboard::Keys::Left))
    {
        targetLayout->marginX -= moveSpeed;
    }
    if (kbState.IsKeyDown(DirectX::Keyboard::Keys::Right))
    {
        targetLayout->marginX += moveSpeed;
    }
    if (kbState.IsKeyDown(DirectX::Keyboard::Keys::Up))
    {
        targetLayout->marginY -= moveSpeed;
    }
    if (kbState.IsKeyDown(DirectX::Keyboard::Keys::Down))
    {
        targetLayout->marginY += moveSpeed;
    }

    const float aspect = (targetLayout->width > 0.0f) ? (targetLayout->height / targetLayout->width)
                                                      : UIControllerStyleConstants::DEFAULT_ASPECT_RATIO;

    if (kbState.IsKeyDown(DirectX::Keyboard::Keys::PageUp))
    {
        targetLayout->width += moveSpeed;
        targetLayout->height = targetLayout->width * aspect;
    }
    if (kbState.IsKeyDown(DirectX::Keyboard::Keys::PageDown))
    {
        targetLayout->width = (std::max)(UIControllerStyleConstants::MIN_BUTTON_SIZE, targetLayout->width - moveSpeed);
        targetLayout->height = targetLayout->width * aspect;
    }
}

void GamePlayUIController::UpdateViewerButtonStates(const DirectX::Mouse::State& mouseState, float screenWidth)
{
    const LONG resetLeft = static_cast<LONG>(screenWidth - UIControllerStyleConstants::VIEWER_RESET_OFFSET_RIGHT);
    const LONG resetRight = static_cast<LONG>(resetLeft + UIControllerStyleConstants::VIEWER_RESET_WIDTH);
    m_btnDiceCheckResetRect = {resetLeft, UIControllerStyleConstants::VIEWER_BTN_Y_TOP, resetRight,
                               UIControllerStyleConstants::VIEWER_BTN_Y_BOTTOM};

    const LONG closeLeft = static_cast<LONG>(screenWidth - UIControllerStyleConstants::VIEWER_CLOSE_OFFSET_RIGHT);
    const LONG closeRight = static_cast<LONG>(closeLeft + UIControllerStyleConstants::VIEWER_CLOSE_WIDTH);
    m_btnDiceCheckCloseRect = {closeLeft, UIControllerStyleConstants::VIEWER_BTN_Y_TOP, closeRight,
                               UIControllerStyleConstants::VIEWER_BTN_Y_BOTTOM};

    m_isDiceCheckCloseHovered =
        (mouseState.x >= m_btnDiceCheckCloseRect.left && mouseState.x <= m_btnDiceCheckCloseRect.right &&
         mouseState.y >= m_btnDiceCheckCloseRect.top && mouseState.y <= m_btnDiceCheckCloseRect.bottom);
    m_isDiceCheckResetHovered =
        (mouseState.x >= m_btnDiceCheckResetRect.left && mouseState.x <= m_btnDiceCheckResetRect.right &&
         mouseState.y >= m_btnDiceCheckResetRect.top && mouseState.y <= m_btnDiceCheckResetRect.bottom);

    m_isDiceCheckBtnHovered = false;
}

void GamePlayUIController::Update(const DirectX::Mouse::State& mouseState, float screenWidth, float screenHeight,
                                  bool isClient, PlayerType currentTurn, PlayerType myPlayerType, bool isWaitingForRoll,
                                  int remainingSteps, bool isAnyPieceMoving, bool isDiceViewerOpen, bool isGameOver,
                                  bool isLogButtonHovered, bool isSelected, RECT& outLogButtonRect)
{
    (void)isClient;
    (void)isWaitingForRoll;
    (void)remainingSteps;
    (void)isAnyPieceMoving;
    (void)isGameOver;
    (void)isLogButtonHovered;
    (void)isSelected;

    const float camX = screenWidth * m_cameraLayout.relX + m_cameraLayout.marginX;
    const float camY = screenHeight * m_cameraLayout.relY + m_cameraLayout.marginY;
    const RECT camRect = {static_cast<LONG>(camX), static_cast<LONG>(camY),
                          static_cast<LONG>(camX + m_cameraLayout.width),
                          static_cast<LONG>(camY + m_cameraLayout.height)};

    m_cameraButton.SetRect(camRect);
    m_cameraButton.Update(mouseState, screenWidth, screenHeight, isDiceViewerOpen);

    if (isDiceViewerOpen)
    {
        UpdateViewerButtonStates(mouseState, screenWidth);
        return;
    }

    const float dcX = screenWidth * m_diceCheckLayout.relX + m_diceCheckLayout.marginX;
    const float dcY = screenHeight * m_diceCheckLayout.relY + m_diceCheckLayout.marginY;
    m_btnDiceCheckRect = {static_cast<LONG>(dcX), static_cast<LONG>(dcY),
                          static_cast<LONG>(dcX + m_diceCheckLayout.width),
                          static_cast<LONG>(dcY + m_diceCheckLayout.height)};

    m_isDiceCheckBtnHovered = (mouseState.x >= m_btnDiceCheckRect.left && mouseState.x <= m_btnDiceCheckRect.right &&
                               mouseState.y >= m_btnDiceCheckRect.top && mouseState.y <= m_btnDiceCheckRect.bottom);

    float logX = screenWidth * m_logLayout.relX + m_logLayout.marginX;
    if (m_logLayout.relX >= UIControllerStyleConstants::RELATIVE_CORNER_THRESHOLD)
    {
        logX -= m_logLayout.width;
    }
    const float logY = screenHeight * m_logLayout.relY + m_logLayout.marginY;

    outLogButtonRect = {static_cast<LONG>(logX), static_cast<LONG>(logY), static_cast<LONG>(logX + m_logLayout.width),
                        static_cast<LONG>(logY + m_logLayout.height)};

    if (currentTurn == myPlayerType)
    {
        m_isRollButtonHovered = (mouseState.x >= m_rollButtonRect.left && mouseState.x <= m_rollButtonRect.right &&
                                 mouseState.y >= m_rollButtonRect.top && mouseState.y <= m_rollButtonRect.bottom);
        m_isUpHovered = (mouseState.x >= m_btnUpRect.left && mouseState.x <= m_btnUpRect.right &&
                         mouseState.y >= m_btnUpRect.top && mouseState.y <= m_btnUpRect.bottom);
        m_isDownHovered = (mouseState.x >= m_btnDownRect.left && mouseState.x <= m_btnDownRect.right &&
                           mouseState.y >= m_btnDownRect.top && mouseState.y <= m_btnDownRect.bottom);
        m_isLeftHovered = (mouseState.x >= m_btnLeftRect.left && mouseState.x <= m_btnLeftRect.right &&
                           mouseState.y >= m_btnLeftRect.top && mouseState.y <= m_btnLeftRect.bottom);
        m_isRightHovered = (mouseState.x >= m_btnRightRect.left && mouseState.x <= m_btnRightRect.right &&
                            mouseState.y >= m_btnRightRect.top && mouseState.y <= m_btnRightRect.bottom);
    }
}

void GamePlayUIController::HandleGlobalButtons(const DirectX::Mouse::State& mouseState,
                                               const DirectX::Mouse::ButtonStateTracker& mouseTracker,
                                               GameLogManager& logManager, CameraManager& cameraManager,
                                               ParticleManager& particleManager)
{
    if (mouseTracker.leftButton != DirectX::Mouse::ButtonStateTracker::PRESSED)
    {
        return;
    }

    if (logManager.IsButtonHovered())
    {
        logManager.ToggleWindow();
        particleManager.SpawnClickParticles(static_cast<float>(mouseState.x), static_cast<float>(mouseState.y),
                                            UIControllerStyleConstants::BUTTON_CLICK_PARTICLES);
    }

    if (IsCameraBtnHovered())
    {
        cameraManager.ToggleView();
        particleManager.SpawnClickParticles(static_cast<float>(mouseState.x), static_cast<float>(mouseState.y),
                                            UIControllerStyleConstants::BUTTON_CLICK_PARTICLES);
    }
}

void GamePlayUIController::DrawTextureButton(ID3D11DeviceContext* context, ID3D11ShaderResourceView* tex,
                                             const RECT& rect, bool isHovered, float hoverScale)
{
    if (!tex)
    {
        return;
    }

    const float baseW = static_cast<float>(rect.right - rect.left);
    const float baseH = static_cast<float>(rect.bottom - rect.top);
    const float scale = isHovered ? hoverScale : UIControllerStyleConstants::NORMAL_SCALE;

    const float bWidth = baseW * scale;
    const float bHeight = baseH * scale;

    // 中心基準で拡大縮小するため、増分の半分だけ左上座標を補正する
    const float btnX = static_cast<float>(rect.left) - (bWidth - baseW) * UIControllerStyleConstants::HALF_SCALE;
    const float btnY = static_cast<float>(rect.top) - (bHeight - baseH) * UIControllerStyleConstants::HALF_SCALE;

    context->IASetInputLayout(m_textureInputLayout.Get());
    m_effect->SetTexture(tex);
    m_effect->Apply(context);

    m_primitiveBatch->Begin();
    const DirectX::VertexPositionTexture v0(DirectX::SimpleMath::Vector3(btnX, btnY, 0.0f),
                                            DirectX::SimpleMath::Vector2(0.0f, 0.0f));
    const DirectX::VertexPositionTexture v1(DirectX::SimpleMath::Vector3(btnX + bWidth, btnY, 0.0f),
                                            DirectX::SimpleMath::Vector2(1.0f, 0.0f));
    const DirectX::VertexPositionTexture v2(DirectX::SimpleMath::Vector3(btnX, btnY + bHeight, 0.0f),
                                            DirectX::SimpleMath::Vector2(0.0f, 1.0f));
    const DirectX::VertexPositionTexture v3(DirectX::SimpleMath::Vector3(btnX + bWidth, btnY + bHeight, 0.0f),
                                            DirectX::SimpleMath::Vector2(1.0f, 1.0f));
    m_primitiveBatch->DrawTriangle(v0, v1, v2);
    m_primitiveBatch->DrawTriangle(v2, v1, v3);
    m_primitiveBatch->End();
}

void GamePlayUIController::DrawArrowButton(ID3D11DeviceContext* context, ID3D11ShaderResourceView* tex, bool isHovered,
                                           float baseW, float baseH, float cx, float cy, RECT& outRect)
{
    const float scale =
        isHovered ? UIControllerStyleConstants::ARROW_SCALE_HOVER : UIControllerStyleConstants::NORMAL_SCALE;
    const float btnW = baseW * scale;
    const float btnH = baseH * scale;
    const float x = cx - btnW * UIControllerStyleConstants::HALF_SCALE;
    const float y = cy - btnH * UIControllerStyleConstants::HALF_SCALE;

    outRect = {static_cast<LONG>(x), static_cast<LONG>(y), static_cast<LONG>(x + btnW), static_cast<LONG>(y + btnH)};

    if (tex)
    {
        context->IASetInputLayout(m_textureInputLayout.Get());
        m_effect->SetTexture(tex);
        m_effect->Apply(context);

        m_primitiveBatch->Begin();
        const DirectX::VertexPositionTexture v0(DirectX::SimpleMath::Vector3(x, y, 0.0f),
                                                DirectX::SimpleMath::Vector2(0.0f, 0.0f));
        const DirectX::VertexPositionTexture v1(DirectX::SimpleMath::Vector3(x + btnW, y, 0.0f),
                                                DirectX::SimpleMath::Vector2(1.0f, 0.0f));
        const DirectX::VertexPositionTexture v2(DirectX::SimpleMath::Vector3(x, y + btnH, 0.0f),
                                                DirectX::SimpleMath::Vector2(0.0f, 1.0f));
        const DirectX::VertexPositionTexture v3(DirectX::SimpleMath::Vector3(x + btnW, y + btnH, 0.0f),
                                                DirectX::SimpleMath::Vector2(1.0f, 1.0f));
        m_primitiveBatch->DrawTriangle(v0, v1, v2);
        m_primitiveBatch->DrawTriangle(v2, v1, v3);
        m_primitiveBatch->End();
    }
}

void GamePlayUIController::DrawDebugHighlight(ID3D11DeviceContext* context, const RECT& rect)
{
    context->IASetInputLayout(m_colorInputLayout.Get());
    m_colorEffect->Apply(context);

    m_colorPrimitiveBatch->Begin();
    const DirectX::SimpleMath::Vector4 col(1.0f, 1.0f, 0.0f, 0.8f);
    const float l = static_cast<float>(rect.left);
    const float t = static_cast<float>(rect.top);
    const float r = static_cast<float>(rect.right);
    const float b = static_cast<float>(rect.bottom);

    const DirectX::VertexPositionColor p0(DirectX::SimpleMath::Vector3(l, t, 0.0f), col);
    const DirectX::VertexPositionColor p1(DirectX::SimpleMath::Vector3(r, t, 0.0f), col);
    const DirectX::VertexPositionColor p2(DirectX::SimpleMath::Vector3(r, b, 0.0f), col);
    const DirectX::VertexPositionColor p3(DirectX::SimpleMath::Vector3(l, b, 0.0f), col);

    m_colorPrimitiveBatch->DrawLine(p0, p1);
    m_colorPrimitiveBatch->DrawLine(p1, p2);
    m_colorPrimitiveBatch->DrawLine(p2, p3);
    m_colorPrimitiveBatch->DrawLine(p3, p0);
    m_colorPrimitiveBatch->End();
}

void GamePlayUIController::Render(ID3D11DeviceContext* context, const DirectX::CommonStates& states,
                                  ID3D11Device* device, float screenWidth, float screenHeight, PlayerType currentTurn,
                                  PlayerType myPlayerType, bool isWaitingForRoll, int remainingSteps,
                                  bool isDiceViewerOpen, bool isGameOver, bool isDraw, PlayerType winnerPlayer,
                                  const std::wstring& turnNoticeText, float turnNoticeTimer, bool isLogButtonHovered,
                                  const RECT& logRect)
{
    (void)device;
    (void)isDraw;
    (void)winnerPlayer;
    (void)turnNoticeText;
    (void)turnNoticeTimer;

    const DirectX::SimpleMath::Matrix orthoProj =
        DirectX::SimpleMath::Matrix::CreateOrthographicOffCenter(0.0f, screenWidth, screenHeight, 0.0f, 0.0f, 1.0f);

    context->OMSetBlendState(states.AlphaBlend(), nullptr, 0xFFFFFFFF);
    context->OMSetDepthStencilState(states.DepthNone(), 0);
    context->RSSetState(states.CullNone());

    m_effect->SetWorld(DirectX::SimpleMath::Matrix::Identity);
    m_effect->SetView(DirectX::SimpleMath::Matrix::Identity);
    m_effect->SetProjection(orthoProj);

    m_colorEffect->SetWorld(DirectX::SimpleMath::Matrix::Identity);
    m_colorEffect->SetView(DirectX::SimpleMath::Matrix::Identity);
    m_colorEffect->SetProjection(orthoProj);

    if (!isDiceViewerOpen && !isGameOver)
    {
        DrawTextureButton(context, m_diceCheckButtonTexture.Get(), m_btnDiceCheckRect, m_isDiceCheckBtnHovered,
                          UIControllerStyleConstants::BUTTON_SCALE_HOVER_NORMAL);
        m_cameraButton.Render(context, m_primitiveBatch.get(), m_effect.get(), m_textureInputLayout.Get());
        DrawTextureButton(context, m_logButtonTexture.Get(), logRect, isLogButtonHovered,
                          UIControllerStyleConstants::BUTTON_SCALE_HOVER_NORMAL);
    }

    const bool canControlPiece = (currentTurn == myPlayerType) && !isWaitingForRoll && (remainingSteps > 0);
    if (canControlPiece && !isDiceViewerOpen)
    {
        const float arrowCenterX = screenWidth * m_arrowRelX - UIControllerStyleConstants::ARROW_CENTER_X_OFFSET;
        const float arrowCenterY = screenHeight * m_arrowRelY - UIControllerStyleConstants::ARROW_CENTER_Y_OFFSET;

        const float buttonSize = m_arrowButtonSize;
        const float offsetDistance = buttonSize * UIControllerStyleConstants::ARROW_SPACING_FACTOR + m_arrowSpacing;

        DrawArrowButton(context, m_arrowUpTexture.Get(), m_isUpHovered, buttonSize, buttonSize, arrowCenterX,
                        arrowCenterY - offsetDistance, m_btnUpRect);
        DrawArrowButton(context, m_arrowDownTexture.Get(), m_isDownHovered, buttonSize, buttonSize, arrowCenterX,
                        arrowCenterY + offsetDistance, m_btnDownRect);
        DrawArrowButton(context, m_arrowLeftTexture.Get(), m_isLeftHovered, buttonSize, buttonSize,
                        arrowCenterX - offsetDistance, arrowCenterY, m_btnLeftRect);
        DrawArrowButton(context, m_arrowRightTexture.Get(), m_isRightHovered, buttonSize, buttonSize,
                        arrowCenterX + offsetDistance, arrowCenterY, m_btnRightRect);
    }

    const bool canRoll = (currentTurn == myPlayerType && !isWaitingForRoll && !isGameOver && remainingSteps == 0);
    if (canRoll && m_rollDiceButtonTexture && !isDiceViewerOpen)
    {
        const float baseWidth = m_rollLayout.width;
        const float baseHeight = m_rollLayout.height;

        float btnX = screenWidth * m_rollLayout.relX + m_rollLayout.marginX;
        if (m_rollLayout.relX >= UIControllerStyleConstants::RELATIVE_CORNER_THRESHOLD)
        {
            btnX -= baseWidth;
        }
        float btnY = screenHeight * m_rollLayout.relY + m_rollLayout.marginY;
        if (m_rollLayout.relY >= UIControllerStyleConstants::RELATIVE_CORNER_THRESHOLD)
        {
            btnY -= baseHeight;
        }

        m_rollButtonRect = {static_cast<LONG>(btnX), static_cast<LONG>(btnY), static_cast<LONG>(btnX + baseWidth),
                            static_cast<LONG>(btnY + baseHeight)};
        DrawTextureButton(context, m_rollDiceButtonTexture.Get(), m_rollButtonRect, m_isRollButtonHovered,
                          UIControllerStyleConstants::BUTTON_SCALE_HOVER_ROLL);
    }

    if (m_debugTarget == UIDebugTarget::DiceCheck)
    {
        DrawDebugHighlight(context, m_btnDiceCheckRect);
    }
    else if (m_debugTarget == UIDebugTarget::Camera)
    {
        DrawDebugHighlight(context, m_cameraButton.GetRect());
    }
    else if (m_debugTarget == UIDebugTarget::Log)
    {
        DrawDebugHighlight(context, logRect);
    }
    else if (m_debugTarget == UIDebugTarget::RollDice)
    {
        DrawDebugHighlight(context, m_rollButtonRect);
    }
}

void GamePlayUIController::RenderTurnNotice(ID3D11DeviceContext* context, const DirectX::CommonStates& states,
                                            Imase::DebugRenderer& debugRenderer, float screenWidth, float screenHeight,
                                            const std::wstring& noticeText)
{
    if (!m_colorPrimitiveBatch || !m_colorEffect)
    {
        return;
    }

    const float textX = (screenWidth * UIControllerStyleConstants::NOTICE_TEXT_X_RATIO) -
                        (static_cast<float>(noticeText.length()) * UIControllerStyleConstants::NOTICE_TEXT_CHAR_WIDTH);
    const float textY = screenHeight * UIControllerStyleConstants::NOTICE_TEXT_Y_RATIO;

    context->OMSetBlendState(states.AlphaBlend(), nullptr, 0xFFFFFFFF);
    context->OMSetDepthStencilState(states.DepthNone(), 0);
    context->RSSetState(states.CullNone());

    const DirectX::SimpleMath::Matrix orthoProj =
        DirectX::SimpleMath::Matrix::CreateOrthographicOffCenter(0.0f, screenWidth, screenHeight, 0.0f, 0.0f, 1.0f);
    m_colorEffect->SetWorld(DirectX::SimpleMath::Matrix::Identity);
    m_colorEffect->SetView(DirectX::SimpleMath::Matrix::Identity);
    m_colorEffect->SetProjection(orthoProj);

    context->IASetInputLayout(m_colorInputLayout.Get());
    m_colorEffect->Apply(context);

    m_colorPrimitiveBatch->Begin();
    const DirectX::SimpleMath::Vector4 bgCol(0.0f, 0.0f, 0.0f, UIControllerStyleConstants::NOTICE_BG_ALPHA);
    const DirectX::VertexPositionColor bgV0(
        DirectX::SimpleMath::Vector3(0.0f, textY - UIControllerStyleConstants::NOTICE_BG_PADDING_TOP, 0.0f), bgCol);
    const DirectX::VertexPositionColor bgV1(
        DirectX::SimpleMath::Vector3(screenWidth, textY - UIControllerStyleConstants::NOTICE_BG_PADDING_TOP, 0.0f),
        bgCol);
    const DirectX::VertexPositionColor bgV2(
        DirectX::SimpleMath::Vector3(0.0f, textY + UIControllerStyleConstants::NOTICE_BG_PADDING_BTM, 0.0f), bgCol);
    const DirectX::VertexPositionColor bgV3(
        DirectX::SimpleMath::Vector3(screenWidth, textY + UIControllerStyleConstants::NOTICE_BG_PADDING_BTM, 0.0f),
        bgCol);
    m_colorPrimitiveBatch->DrawTriangle(bgV0, bgV1, bgV2);
    m_colorPrimitiveBatch->DrawTriangle(bgV2, bgV1, bgV3);
    m_colorPrimitiveBatch->End();

    debugRenderer.DrawText({textX, textY}, DirectX::Colors::White, noticeText.c_str());

    m_colorEffect->SetWorld(DirectX::SimpleMath::Matrix::Identity);
    m_colorEffect->SetView(DirectX::SimpleMath::Matrix::Identity);
    m_colorEffect->SetProjection(DirectX::SimpleMath::Matrix::Identity);
    context->OMSetDepthStencilState(states.DepthDefault(), 0);
}