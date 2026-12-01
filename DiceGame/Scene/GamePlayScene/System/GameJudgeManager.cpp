#include "pch.h"
#include "GameJudgeManager.h"
#include "GameLogManager.h"
#include "ImaseLib/DebugRenderer.h"

using namespace DirectX;
using namespace DirectX::SimpleMath;

namespace JudgeStyleConstants
{
    constexpr float DIALOG_WIDTH = 400.0f;     // ダイアログ幅
    constexpr float DIALOG_HEIGHT = 260.0f;    // ダイアログ高さ
    constexpr float BUTTON_WIDTH = 220.0f;     // ボタン幅
    constexpr float BUTTON_HEIGHT = 45.0f;     // ボタン高さ
    constexpr float BUTTON_Y1_OFFSET = 110.0f; // 1つ目のボタンYオフセット
    constexpr float BUTTON_Y2_OFFSET = 175.0f; // 2つ目のボタンYオフセット

    constexpr float TEXT_TITLE_Y = 30.0f;         // タイトルテキストY位置
    constexpr float BUTTON_TEXT_X_OFFSET = 75.0f; // ボタン内テキストXオフセット
    constexpr float BUTTON_TEXT_Y_OFFSET = 12.0f; // ボタン内テキストYオフセット
}

void GameJudgeManager::Initialize(ID3D11Device* device, ID3D11DeviceContext* context)
{
    m_colorPrimitiveBatch = std::make_unique<PrimitiveBatch<VertexPositionColor>>(context);
    m_colorEffect = std::make_unique<BasicEffect>(device);
    m_colorEffect->SetTextureEnabled(false);
    m_colorEffect->SetVertexColorEnabled(true);

    void const* colorByteCode = nullptr;
    size_t colorByteCodeLength = 0;
    m_colorEffect->GetVertexShaderBytecode(&colorByteCode, &colorByteCodeLength);
    device->CreateInputLayout(VertexPositionColor::InputElements, VertexPositionColor::InputElementCount, colorByteCode,
                              colorByteCodeLength, m_colorInputLayout.ReleaseAndGetAddressOf());

    m_resultState = ResultState::None;
    m_selectIndex = JudgeConstants::INDEX_RETRY;
}

void GameJudgeManager::JudgeGame(const DiceBattleGame& gameLogic, PlayerType myPlayerType, GameLogManager* logManager)
{
    if (!gameLogic.IsGameOver())
    {
        m_resultState = ResultState::None;
        return;
    }

    bool wasAlreadyOver = IsGameOver();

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
    if (!wasAlreadyOver && logManager)
    {
        if (gameLogic.GetCurrentTurnCount() >= DiceBattleConstants::MAX_TURNS)
        {
            logManager->AddLogFormat(L"20手経過！陣地判定【青:%dマス vs 赤:%dマス】",
                                     gameLogic.GetPaintedTileCount(PlayerType::Player1),
                                     gameLogic.GetPaintedTileCount(PlayerType::Player2));
        }

        if (m_resultState == ResultState::Draw)
            logManager->AddLog(L"GAME END : DRAW");
        else if (m_resultState == ResultState::Win)
            logManager->AddLog(L"GAME END : YOU WIN");
        else if (m_resultState == ResultState::Lose)
            logManager->AddLog(L"GAME END : YOU LOSE");
    }
}

GameJudgeManager::Action GameJudgeManager::Update(const Mouse::State& mouseState,
                                                  const Mouse::ButtonStateTracker& mouseTracker,
                                                  const Keyboard::KeyboardStateTracker& kbTracker)
{
    if (!IsGameOver())
        return Action::None;

    m_isRetryHovered = (mouseState.x >= m_retryButtonRect.left && mouseState.x <= m_retryButtonRect.right &&
                        mouseState.y >= m_retryButtonRect.top && mouseState.y <= m_retryButtonRect.bottom);
    m_isTitleHovered = (mouseState.x >= m_titleButtonRect.left && mouseState.x <= m_titleButtonRect.right &&
                        mouseState.y >= m_titleButtonRect.top && mouseState.y <= m_titleButtonRect.bottom);

    if (m_isRetryHovered)
        m_selectIndex = JudgeConstants::INDEX_RETRY;
    if (m_isTitleHovered)
        m_selectIndex = JudgeConstants::INDEX_TITLE;

    if (kbTracker.IsKeyPressed(Keyboard::Keys::Up) || kbTracker.IsKeyPressed(Keyboard::Keys::W))
        m_selectIndex = JudgeConstants::INDEX_RETRY;
    if (kbTracker.IsKeyPressed(Keyboard::Keys::Down) || kbTracker.IsKeyPressed(Keyboard::Keys::S))
        m_selectIndex = JudgeConstants::INDEX_TITLE;

    bool isClicked =
        (mouseTracker.leftButton == Mouse::ButtonStateTracker::PRESSED) && (m_isRetryHovered || m_isTitleHovered);
    bool isEnterPressed =
        kbTracker.IsKeyPressed(Keyboard::Keys::Enter) || kbTracker.IsKeyPressed(Keyboard::Keys::Space);

    if (isClicked || isEnterPressed)
    {
        return (m_selectIndex == JudgeConstants::INDEX_RETRY) ? Action::Retry : Action::GoToTitle;
    }

    return Action::None;
}

void GameJudgeManager::Render(ID3D11DeviceContext* context, const CommonStates& states,
                              Imase::DebugRenderer& debugRenderer, float screenWidth, float screenHeight)
{
    if (!IsGameOver() || !m_colorPrimitiveBatch || !m_colorEffect || !m_colorInputLayout)
        return;

    Matrix orthoProj = Matrix::CreateOrthographicOffCenter(0.0f, screenWidth, screenHeight, 0.0f, 0.0f, 1.0f);

    m_colorEffect->SetWorld(Matrix::Identity);
    m_colorEffect->SetView(Matrix::Identity);
    m_colorEffect->SetProjection(orthoProj);

    context->IASetInputLayout(m_colorInputLayout.Get());
    context->OMSetBlendState(states.AlphaBlend(), nullptr, 0xFFFFFFFF);
    context->OMSetDepthStencilState(states.DepthNone(), 0);
    context->RSSetState(states.CullNone());

    m_colorEffect->Apply(context);
    m_colorPrimitiveBatch->Begin();

    VertexPositionColor bg0(Vector3(0.0f, 0.0f, 0.0f), Vector4(0.0f, 0.0f, 0.0f, 0.75f));
    VertexPositionColor bg1(Vector3(screenWidth, 0.0f, 0.0f), Vector4(0.0f, 0.0f, 0.0f, 0.75f));
    VertexPositionColor bg2(Vector3(0.0f, screenHeight, 0.0f), Vector4(0.0f, 0.0f, 0.0f, 0.75f));
    VertexPositionColor bg3(Vector3(screenWidth, screenHeight, 0.0f), Vector4(0.0f, 0.0f, 0.0f, 0.75f));
    m_colorPrimitiveBatch->DrawTriangle(bg0, bg1, bg2);
    m_colorPrimitiveBatch->DrawTriangle(bg2, bg1, bg3);

    float dialogW = JudgeStyleConstants::DIALOG_WIDTH;
    float dialogH = JudgeStyleConstants::DIALOG_HEIGHT;
    float dialogX = (screenWidth - dialogW) * 0.5f;
    float dialogY = (screenHeight - dialogH) * 0.5f;

    VertexPositionColor dlg0(Vector3(dialogX, dialogY, 0.0f), Vector4(0.12f, 0.12f, 0.18f, 0.95f));
    VertexPositionColor dlg1(Vector3(dialogX + dialogW, dialogY, 0.0f), Vector4(0.12f, 0.12f, 0.18f, 0.95f));
    VertexPositionColor dlg2(Vector3(dialogX, dialogY + dialogH, 0.0f), Vector4(0.12f, 0.12f, 0.18f, 0.95f));
    VertexPositionColor dlg3(Vector3(dialogX + dialogW, dialogY + dialogH, 0.0f), Vector4(0.12f, 0.12f, 0.18f, 0.95f));
    m_colorPrimitiveBatch->DrawTriangle(dlg0, dlg1, dlg2);
    m_colorPrimitiveBatch->DrawTriangle(dlg2, dlg1, dlg3);

    float btnW = JudgeStyleConstants::BUTTON_WIDTH;
    float btnH = JudgeStyleConstants::BUTTON_HEIGHT;
    float btnX = dialogX + (dialogW - btnW) * 0.5f;
    float btnY1 = dialogY + JudgeStyleConstants::BUTTON_Y1_OFFSET;
    float btnY2 = dialogY + JudgeStyleConstants::BUTTON_Y2_OFFSET;

    m_retryButtonRect = {static_cast<LONG>(btnX), static_cast<LONG>(btnY1), static_cast<LONG>(btnX + btnW),
                         static_cast<LONG>(btnY1 + btnH)};
    m_titleButtonRect = {static_cast<LONG>(btnX), static_cast<LONG>(btnY2), static_cast<LONG>(btnX + btnW),
                         static_cast<LONG>(btnY2 + btnH)};

    Vector4 col1 = (m_selectIndex == JudgeConstants::INDEX_RETRY) ? Vector4(0.9f, 0.7f, 0.1f, 0.9f)
                                                                  : Vector4(0.3f, 0.35f, 0.45f, 0.8f);
    Vector4 col2 = (m_selectIndex == JudgeConstants::INDEX_TITLE) ? Vector4(0.9f, 0.7f, 0.1f, 0.9f)
                                                                  : Vector4(0.3f, 0.35f, 0.45f, 0.8f);

    auto DrawBox = [&](float x, float y, float w, float h, Vector4 col)
    {
        VertexPositionColor v0(Vector3(x, y, 0.0f), col);
        VertexPositionColor v1(Vector3(x + w, y, 0.0f), col);
        VertexPositionColor v2(Vector3(x, y + h, 0.0f), col);
        VertexPositionColor v3(Vector3(x + w, y + h, 0.0f), col);
        m_colorPrimitiveBatch->DrawTriangle(v0, v1, v2);
        m_colorPrimitiveBatch->DrawTriangle(v2, v1, v3);
    };

    DrawBox(btnX, btnY1, btnW, btnH, col1);
    DrawBox(btnX, btnY2, btnW, btnH, col2);
    m_colorPrimitiveBatch->End();

    const wchar_t* resultStr = L"";
    float textOffsetX = 130.0f;

    switch (m_resultState)
    {
        case ResultState::Win:
            resultStr = L"YOU WIN";
            textOffsetX = 135.0f;
            break;
        case ResultState::Lose:
            resultStr = L"YOU LOSE...";
            textOffsetX = 125.0f;
            break;
        case ResultState::Draw:
            resultStr = L"DRAW";
            textOffsetX = 155.0f;
            break;
        default:
            break;
    }

    debugRenderer.DrawText({dialogX + textOffsetX, dialogY + JudgeStyleConstants::TEXT_TITLE_Y}, Colors::White,
                           resultStr);
    debugRenderer.DrawText(
        {btnX + JudgeStyleConstants::BUTTON_TEXT_X_OFFSET, btnY1 + JudgeStyleConstants::BUTTON_TEXT_Y_OFFSET},
        Colors::White, L"RETRY");
    debugRenderer.DrawText(
        {btnX + JudgeStyleConstants::BUTTON_TEXT_X_OFFSET, btnY2 + JudgeStyleConstants::BUTTON_TEXT_Y_OFFSET},
        Colors::White, L"TITLE");
}