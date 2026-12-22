//--------------------------------------------------------------------------------------
// File: GameJudgeManager.cpp
// 作成者: 福井爽太
// 概要: 勝敗判定・結果ログ出力・ゲーム終了時のリザルトダイアログ操作および描画を制御するマネージャークラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "GameJudgeManager.h"
#include <cwchar>
#include "GameLogManager.h"
#include "ImaseLib/DebugRenderer.h"

// ============================================================================
// リザルトダイアログ描画スタイル定数定義
// ============================================================================
namespace JudgeStyleConstants
{
    constexpr float HALF_SCALE = 0.5f;
    constexpr float DIALOG_WIDTH = 520.0f;
    constexpr float DIALOG_HEIGHT = 360.0f;
    constexpr float BUTTON_WIDTH = 220.0f;
    constexpr float BUTTON_HEIGHT = 45.0f;
    constexpr float BUTTON_Y1_OFFSET = 215.0f;
    constexpr float BUTTON_Y2_OFFSET = 275.0f;

    constexpr float TEXT_TITLE_Y = 25.0f;
    constexpr float TEXT_FORMULA_P1_Y = 75.0f;
    constexpr float TEXT_FORMULA_P2_Y = 108.0f;
    constexpr float TEXT_COMPARE_Y = 148.0f;
    constexpr float TEXT_FORMULA_X = 45.0f;

    constexpr float TEXT_OFFSET_DEFAULT = 190.0f;
    constexpr float TEXT_OFFSET_WIN = 195.0f;
    constexpr float TEXT_OFFSET_LOSE = 185.0f;
    constexpr float TEXT_OFFSET_DRAW = 220.0f;
    constexpr float BUTTON_TEXT_X_OFFSET = 75.0f;
    constexpr float BUTTON_TEXT_Y_OFFSET = 12.0f;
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
    m_p1FormulaText.clear();
    m_p2FormulaText.clear();
    m_compareText.clear();
}

//--------------------------------------------------------------------------------------
// 決着理由・スコア内訳構築およびログ出力
//--------------------------------------------------------------------------------------
void GameJudgeManager::BuildScoreBreakdown(const DiceBattleGame& gameLogic)
{
    const bool isTurnLimit = (gameLogic.GetCurrentTurnCount() >= DiceBattleConstants::MAX_TURNS);

    // アドバンスモードでターン上限到達時のみ陣地塗り＋キルポイントのスコア計算を行う
    if (isTurnLimit && gameLogic.IsAdvanceMode())
    {
        const int p1Tiles = gameLogic.GetPaintedTileCount(PlayerType::Player1);
        const int p1Kills = gameLogic.GetKillCount(PlayerType::Player1);
        const int p1Total = gameLogic.GetTotalScore(PlayerType::Player1);

        const int p2Tiles = gameLogic.GetPaintedTileCount(PlayerType::Player2);
        const int p2Kills = gameLogic.GetKillCount(PlayerType::Player2);
        const int p2Total = gameLogic.GetTotalScore(PlayerType::Player2);

        wchar_t buf1[128] = {};
        std::swprintf(buf1, _countof(buf1), L"1P(BLUE): %d + (%d x %d) = %d pt", p1Tiles, p1Kills,
                      DiceBattleConstants::POINTS_PER_KILL, p1Total);
        m_p1FormulaText = buf1;

        wchar_t buf2[128] = {};
        std::swprintf(buf2, _countof(buf2), L"2P(RED) : %d + (%d x %d) = %d pt", p2Tiles, p2Kills,
                      DiceBattleConstants::POINTS_PER_KILL, p2Total);
        m_p2FormulaText = buf2;

        wchar_t bufCmp[128] = {};
        if (p1Total > p2Total)
        {
            std::swprintf(bufCmp, _countof(bufCmp), L"JUDGE: %d pt > %d pt -> 1P WIN", p1Total, p2Total);
        }
        else if (p2Total > p1Total)
        {
            std::swprintf(bufCmp, _countof(bufCmp), L"JUDGE: %d pt < %d pt -> 2P WIN", p1Total, p2Total);
        }
        else
        {
            std::swprintf(bufCmp, _countof(bufCmp), L"JUDGE: %d pt = %d pt -> DRAW", p1Total, p2Total);
        }
        m_compareText = bufCmp;
        return;
    }

    // オリジナルモード、または早期決着時は王撃破・残存歩兵数で決着理由を表示する
    bool p1KingAlive = false;
    bool p2KingAlive = false;
    int p1PawnCount = 0;
    int p2PawnCount = 0;

    for (const auto& piece : gameLogic.GetPieces())
    {
        if (!piece.isActive)
        {
            continue;
        }
        if (piece.owner == PlayerType::Player1)
        {
            if (piece.type == PieceType::King)
            {
                p1KingAlive = true;
            }
            else
            {
                p1PawnCount++;
            }
        }
        else
        {
            if (piece.type == PieceType::King)
            {
                p2KingAlive = true;
            }
            else
            {
                p2PawnCount++;
            }
        }
    }

    wchar_t buf1[128] = {};
    std::swprintf(buf1, _countof(buf1), L"1P(BLUE): KING %s / PAWN %d", p1KingAlive ? L"ALIVE" : L"DEFEATED",
                  p1PawnCount);
    m_p1FormulaText = buf1;

    wchar_t buf2[128] = {};
    std::swprintf(buf2, _countof(buf2), L"2P(RED) : KING %s / PAWN %d", p2KingAlive ? L"ALIVE" : L"DEFEATED",
                  p2PawnCount);
    m_p2FormulaText = buf2;

    if (isTurnLimit)
    {
        if (gameLogic.IsDraw())
        {
            m_compareText = L"TURN LIMIT: PAWN EQUAL -> DRAW";
        }
        else if (gameLogic.GetWinner() == PlayerType::Player1)
        {
            m_compareText = L"TURN LIMIT: 1P MORE PAWNS -> 1P WIN";
        }
        else
        {
            m_compareText = L"TURN LIMIT: 2P MORE PAWNS -> 2P WIN";
        }
    }
    else if (gameLogic.IsDraw())
    {
        m_compareText = L"REASON: BOTH ANNIHILATED -> DRAW";
    }
    else if (!p1KingAlive)
    {
        m_compareText = L"REASON: 1P KING DEFEATED -> 2P WIN";
    }
    else if (!p2KingAlive)
    {
        m_compareText = L"REASON: 2P KING DEFEATED -> 1P WIN";
    }
    else if (p1PawnCount == 0)
    {
        m_compareText = L"REASON: 1P ALL PAWNS LOST -> 2P WIN";
    }
    else if (p2PawnCount == 0)
    {
        m_compareText = L"REASON: 2P ALL PAWNS LOST -> 1P WIN";
    }
    else
    {
        m_compareText = (gameLogic.GetWinner() == PlayerType::Player1) ? L"REASON: KNOCKOUT -> 1P WIN"
                                                                       : L"REASON: KNOCKOUT -> 2P WIN";
    }
}

void GameJudgeManager::LogGameResult(const DiceBattleGame& gameLogic, GameLogManager* logManager) const
{
    (void)gameLogic;
    if (!logManager)
    {
        return;
    }

    logManager->AddLog(m_p1FormulaText);
    logManager->AddLog(m_p2FormulaText);
    logManager->AddLog(m_compareText);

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

    // 決着直後の1フレームのみ内訳構築とログ出力を行う
    if (!wasAlreadyOver)
    {
        BuildScoreBreakdown(gameLogic);
        LogGameResult(gameLogic, logManager);
    }
}

//--------------------------------------------------------------------------------------
// 入力更新・デバッグショートカット
//--------------------------------------------------------------------------------------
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

//--------------------------------------------------------------------------------------
// リザルトダイアログ描画処理
//--------------------------------------------------------------------------------------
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
    const DirectX::SimpleMath::Vector4 scorePanelColor(0.07f, 0.08f, 0.13f, 0.95f);
    const DirectX::SimpleMath::Vector4 selectedBtnColor(0.9f, 0.7f, 0.1f, 0.9f);
    const DirectX::SimpleMath::Vector4 normalBtnColor(0.3f, 0.35f, 0.45f, 0.8f);

    DrawQuad2D(0.0f, 0.0f, screenWidth, screenHeight, overlayBgColor);
    DrawQuad2D(dialogX, dialogY, JudgeStyleConstants::DIALOG_WIDTH, JudgeStyleConstants::DIALOG_HEIGHT, dialogBgColor);
    DrawQuad2D(dialogX + 25.0f, dialogY + 62.0f, JudgeStyleConstants::DIALOG_WIDTH - 50.0f, 125.0f, scorePanelColor);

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
    DirectX::XMVECTORF32 titleColor = DirectX::Colors::White;

    switch (m_resultState)
    {
        case ResultState::Win:
            resultStr = L"YOU WIN!";
            textOffsetX = JudgeStyleConstants::TEXT_OFFSET_WIN;
            titleColor = DirectX::Colors::Gold;
            break;
        case ResultState::Lose:
            resultStr = L"YOU LOSE...";
            textOffsetX = JudgeStyleConstants::TEXT_OFFSET_LOSE;
            titleColor = DirectX::Colors::OrangeRed;
            break;
        case ResultState::Draw:
            resultStr = L"DRAW";
            textOffsetX = JudgeStyleConstants::TEXT_OFFSET_DRAW;
            titleColor = DirectX::Colors::LightSkyBlue;
            break;
        default:
            break;
    }

    const float btnX = dialogX + (JudgeStyleConstants::DIALOG_WIDTH - JudgeStyleConstants::BUTTON_WIDTH) *
                                     JudgeStyleConstants::HALF_SCALE;
    const float btnY1 = dialogY + JudgeStyleConstants::BUTTON_Y1_OFFSET;
    const float btnY2 = dialogY + JudgeStyleConstants::BUTTON_Y2_OFFSET;

    debugRenderer.DrawText({dialogX + textOffsetX, dialogY + JudgeStyleConstants::TEXT_TITLE_Y}, titleColor, resultStr);
    debugRenderer.DrawText(
        {dialogX + JudgeStyleConstants::TEXT_FORMULA_X, dialogY + JudgeStyleConstants::TEXT_FORMULA_P1_Y},
        DirectX::Colors::DeepSkyBlue, m_p1FormulaText.c_str());
    debugRenderer.DrawText(
        {dialogX + JudgeStyleConstants::TEXT_FORMULA_X, dialogY + JudgeStyleConstants::TEXT_FORMULA_P2_Y},
        DirectX::Colors::Salmon, m_p2FormulaText.c_str());
    debugRenderer.DrawText(
        {dialogX + JudgeStyleConstants::TEXT_FORMULA_X, dialogY + JudgeStyleConstants::TEXT_COMPARE_Y},
        DirectX::Colors::Yellow, m_compareText.c_str());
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