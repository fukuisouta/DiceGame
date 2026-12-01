//--------------------------------------------------------------------------------------
// File: GameJudgeManager.cpp
// 作成者: 福井爽太
// 概要: 勝敗判定・結果ログ出力・ゲーム終了時のリザルトダイアログ操作および描画を制御するマネージャークラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "GameJudgeManager.h"
#include "GameLogManager.h"
#include "ImaseLib/DebugRenderer.h"

namespace JudgeStyleConstants
{
    constexpr float HALF_SCALE = 0.5f;         // センタリング算出用係数
    constexpr float DIALOG_WIDTH = 400.0f;     // ダイアログ幅
    constexpr float DIALOG_HEIGHT = 260.0f;    // ダイアログ高さ
    constexpr float BUTTON_WIDTH = 220.0f;     // ボタン幅
    constexpr float BUTTON_HEIGHT = 45.0f;     // ボタン高さ
    constexpr float BUTTON_Y1_OFFSET = 110.0f; // 1つ目のボタンYオフセット
    constexpr float BUTTON_Y2_OFFSET = 175.0f; // 2つ目のボタンYオフセット

    constexpr float TEXT_TITLE_Y = 30.0f;         // タイトルテキストY位置
    constexpr float TEXT_OFFSET_DEFAULT = 130.0f; // タイトルデフォルトXオフセット
    constexpr float TEXT_OFFSET_WIN = 135.0f;     // YOU WIN Xオフセット
    constexpr float TEXT_OFFSET_LOSE = 125.0f;    // YOU LOSE Xオフセット
    constexpr float TEXT_OFFSET_DRAW = 155.0f;    // DRAW Xオフセット
    constexpr float BUTTON_TEXT_X_OFFSET = 75.0f; // ボタン内テキストXオフセット
    constexpr float BUTTON_TEXT_Y_OFFSET = 12.0f; // ボタン内テキストYオフセット
}

void GameJudgeManager::Initialize(ID3D11Device* device, ID3D11DeviceContext* context)
{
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

    m_resultState = ResultState::None;
    m_selectIndex = JudgeConstants::INDEX_RETRY;
}

void GameJudgeManager::LogGameResult(const DiceBattleGame& gameLogic, GameLogManager* logManager) const
{
    if (!logManager)
    {
        return;
    }

    if (gameLogic.GetCurrentTurnCount() >= DiceBattleConstants::MAX_TURNS)
    {
        logManager->AddLogFormat(L"20手経過！陣地判定【青:%dマス vs 赤:%dマス】",
                                 gameLogic.GetPaintedTileCount(PlayerType::Player1),
                                 gameLogic.GetPaintedTileCount(PlayerType::Player2));
    }

    if (m_resultState == ResultState::Draw)
    {
        logManager->AddLog(L"GAME END : DRAW");
    }
    else if (m_resultState == ResultState::Win)
    {
        logManager->AddLog(L"GAME END : YOU WIN");
    }
    else if (m_resultState == ResultState::Lose)
    {
        logManager->AddLog(L"GAME END : YOU LOSE");
    }
}

void GameJudgeManager::JudgeGame(const DiceBattleGame& gameLogic, PlayerType myPlayerType, GameLogManager* logManager)
{
    if (!gameLogic.IsGameOver())
    {
        m_resultState = ResultState::None;
        return;
    }

    const bool wasAlreadyOver = IsGameOver();

    if (gameLogic.IsDraw())
    {
        m_resultState = ResultState::Draw;
    }
    else if (gameLogic.GetWinner() == myPlayerType)
    {
        m_resultState = ResultState::Win;
    }
    else
    {
        m_resultState = ResultState::Lose;
    }

    // 決着がついた瞬間に1度だけ結果ログを出力
    if (!wasAlreadyOver)
    {
        LogGameResult(gameLogic, logManager);
    }
}

GameJudgeManager::Action GameJudgeManager::Update(const DirectX::Mouse::State& mouseState,
                                                  const DirectX::Mouse::ButtonStateTracker& mouseTracker,
                                                  const DirectX::Keyboard::KeyboardStateTracker& kbTracker)
{
    if (!IsGameOver())
    {
        return Action::None;
    }

    m_isRetryHovered = (mouseState.x >= m_retryButtonRect.left && mouseState.x <= m_retryButtonRect.right &&
                        mouseState.y >= m_retryButtonRect.top && mouseState.y <= m_retryButtonRect.bottom);
    m_isTitleHovered = (mouseState.x >= m_titleButtonRect.left && mouseState.x <= m_titleButtonRect.right &&
                        mouseState.y >= m_titleButtonRect.top && mouseState.y <= m_titleButtonRect.bottom);

    if (m_isRetryHovered)
    {
        m_selectIndex = JudgeConstants::INDEX_RETRY;
    }
    if (m_isTitleHovered)
    {
        m_selectIndex = JudgeConstants::INDEX_TITLE;
    }

    if (kbTracker.IsKeyPressed(DirectX::Keyboard::Keys::Up) || kbTracker.IsKeyPressed(DirectX::Keyboard::Keys::W))
    {
        m_selectIndex = JudgeConstants::INDEX_RETRY;
    }
    if (kbTracker.IsKeyPressed(DirectX::Keyboard::Keys::Down) || kbTracker.IsKeyPressed(DirectX::Keyboard::Keys::S))
    {
        m_selectIndex = JudgeConstants::INDEX_TITLE;
    }

    const bool isClicked = (mouseTracker.leftButton == DirectX::Mouse::ButtonStateTracker::PRESSED) &&
                           (m_isRetryHovered || m_isTitleHovered);
    const bool isEnterPressed = kbTracker.IsKeyPressed(DirectX::Keyboard::Keys::Enter) ||
                                kbTracker.IsKeyPressed(DirectX::Keyboard::Keys::Space);

    if (isClicked || isEnterPressed)
    {
        return (m_selectIndex == JudgeConstants::INDEX_RETRY) ? Action::Retry : Action::GoToTitle;
    }

    return Action::None;
}

bool GameJudgeManager::HandleDebugShortcuts(const DirectX::Keyboard::State& kbState,
                                            const DirectX::Keyboard::KeyboardStateTracker& kbTracker)
{
    const bool isCtrlPressed = kbState.IsKeyDown(DirectX::Keyboard::Keys::LeftControl) ||
                               kbState.IsKeyDown(DirectX::Keyboard::Keys::RightControl);
    if (!isCtrlPressed)
    {
        return false;
    }

    if (kbTracker.IsKeyPressed(DirectX::Keyboard::Keys::W))
    {
        SetResult(ResultState::Win);
        return true;
    }
    if (kbTracker.IsKeyPressed(DirectX::Keyboard::Keys::M))
    {
        SetResult(ResultState::Lose);
        return true;
    }
    return false;
}

bool GameJudgeManager::EvaluateOrUpdate(const DiceBattleGame& gameLogic, PlayerType myPlayerType, bool isAnimating,
                                        const DirectX::Mouse::State& mouseState,
                                        const DirectX::Mouse::ButtonStateTracker& mouseTracker,
                                        const DirectX::Keyboard::KeyboardStateTracker& kbTracker,
                                        GameLogManager* logManager, Action& outAction)
{
    outAction = Action::None;

    if (IsGameOver())
    {
        outAction = Update(mouseState, mouseTracker, kbTracker);
        return true;
    }

    if (!isAnimating)
    {
        JudgeGame(gameLogic, myPlayerType, logManager);
        return IsGameOver();
    }

    return false;
}

void GameJudgeManager::DrawQuad2D(float x, float y, float w, float h, const DirectX::SimpleMath::Vector4& color)
{
    const DirectX::VertexPositionColor v0(DirectX::SimpleMath::Vector3(x, y, 0.0f), color);
    const DirectX::VertexPositionColor v1(DirectX::SimpleMath::Vector3(x + w, y, 0.0f), color);
    const DirectX::VertexPositionColor v2(DirectX::SimpleMath::Vector3(x, y + h, 0.0f), color);
    const DirectX::VertexPositionColor v3(DirectX::SimpleMath::Vector3(x + w, y + h, 0.0f), color);
    m_colorPrimitiveBatch->DrawTriangle(v0, v1, v2);
    m_colorPrimitiveBatch->DrawTriangle(v2, v1, v3);
}

void GameJudgeManager::RenderDialogBoxes(float screenWidth, float screenHeight, float dialogX, float dialogY)
{
    const DirectX::SimpleMath::Vector4 overlayBgColor(0.0f, 0.0f, 0.0f, 0.75f);
    const DirectX::SimpleMath::Vector4 dialogBgColor(0.12f, 0.12f, 0.18f, 0.95f);
    const DirectX::SimpleMath::Vector4 selectedBtnColor(0.9f, 0.7f, 0.1f, 0.9f);
    const DirectX::SimpleMath::Vector4 normalBtnColor(0.3f, 0.35f, 0.45f, 0.8f);

    DrawQuad2D(0.0f, 0.0f, screenWidth, screenHeight, overlayBgColor);
    DrawQuad2D(dialogX, dialogY, JudgeStyleConstants::DIALOG_WIDTH, JudgeStyleConstants::DIALOG_HEIGHT, dialogBgColor);

    const float btnW = JudgeStyleConstants::BUTTON_WIDTH;
    const float btnH = JudgeStyleConstants::BUTTON_HEIGHT;
    const float btnX = dialogX + (JudgeStyleConstants::DIALOG_WIDTH - btnW) * JudgeStyleConstants::HALF_SCALE;
    const float btnY1 = dialogY + JudgeStyleConstants::BUTTON_Y1_OFFSET;
    const float btnY2 = dialogY + JudgeStyleConstants::BUTTON_Y2_OFFSET;

    m_retryButtonRect = {static_cast<LONG>(btnX), static_cast<LONG>(btnY1), static_cast<LONG>(btnX + btnW),
                         static_cast<LONG>(btnY1 + btnH)};
    m_titleButtonRect = {static_cast<LONG>(btnX), static_cast<LONG>(btnY2), static_cast<LONG>(btnX + btnW),
                         static_cast<LONG>(btnY2 + btnH)};

    const DirectX::SimpleMath::Vector4 col1 =
        (m_selectIndex == JudgeConstants::INDEX_RETRY) ? selectedBtnColor : normalBtnColor;
    const DirectX::SimpleMath::Vector4 col2 =
        (m_selectIndex == JudgeConstants::INDEX_TITLE) ? selectedBtnColor : normalBtnColor;

    DrawQuad2D(btnX, btnY1, btnW, btnH, col1);
    DrawQuad2D(btnX, btnY2, btnW, btnH, col2);
}

void GameJudgeManager::RenderDialogText(Imase::DebugRenderer& debugRenderer, float dialogX, float dialogY) const
{
    const wchar_t* resultStr = L"";
    float textOffsetX = JudgeStyleConstants::TEXT_OFFSET_DEFAULT;

    switch (m_resultState)
    {
        case ResultState::Win:
            resultStr = L"YOU WIN";
            textOffsetX = JudgeStyleConstants::TEXT_OFFSET_WIN;
            break;
        case ResultState::Lose:
            resultStr = L"YOU LOSE...";
            textOffsetX = JudgeStyleConstants::TEXT_OFFSET_LOSE;
            break;
        case ResultState::Draw:
            resultStr = L"DRAW";
            textOffsetX = JudgeStyleConstants::TEXT_OFFSET_DRAW;
            break;
        default:
            break;
    }

    const float btnX = dialogX + (JudgeStyleConstants::DIALOG_WIDTH - JudgeStyleConstants::BUTTON_WIDTH) *
                                     JudgeStyleConstants::HALF_SCALE;
    const float btnY1 = dialogY + JudgeStyleConstants::BUTTON_Y1_OFFSET;
    const float btnY2 = dialogY + JudgeStyleConstants::BUTTON_Y2_OFFSET;

    debugRenderer.DrawText({dialogX + textOffsetX, dialogY + JudgeStyleConstants::TEXT_TITLE_Y}, DirectX::Colors::White,
                           resultStr);
    debugRenderer.DrawText(
        {btnX + JudgeStyleConstants::BUTTON_TEXT_X_OFFSET, btnY1 + JudgeStyleConstants::BUTTON_TEXT_Y_OFFSET},
        DirectX::Colors::White, L"RETRY");
    debugRenderer.DrawText(
        {btnX + JudgeStyleConstants::BUTTON_TEXT_X_OFFSET, btnY2 + JudgeStyleConstants::BUTTON_TEXT_Y_OFFSET},
        DirectX::Colors::White, L"TITLE");
}

void GameJudgeManager::Render(ID3D11DeviceContext* context, const DirectX::CommonStates& states,
                              Imase::DebugRenderer& debugRenderer, float screenWidth, float screenHeight)
{
    if (!IsGameOver() || !m_colorPrimitiveBatch || !m_colorEffect || !m_colorInputLayout)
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

    const float dialogX = (screenWidth - JudgeStyleConstants::DIALOG_WIDTH) * JudgeStyleConstants::HALF_SCALE;
    const float dialogY = (screenHeight - JudgeStyleConstants::DIALOG_HEIGHT) * JudgeStyleConstants::HALF_SCALE;

    m_colorEffect->Apply(context);
    m_colorPrimitiveBatch->Begin();
    RenderDialogBoxes(screenWidth, screenHeight, dialogX, dialogY);
    m_colorPrimitiveBatch->End();

    RenderDialogText(debugRenderer, dialogX, dialogY);
}