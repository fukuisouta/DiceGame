#include "pch.h"
#include "AdvanceGamePlayScene.h"
#include "Network/NetworkPackets.h"
#include <Mouse.h>
#include <Keyboard.h>
#include <algorithm>

using namespace DirectX;
using namespace DirectX::SimpleMath;

namespace AdvanceStyleConstants
{
    constexpr float DUPLICATE_DICE_OFFSET_X = 1.8f;

    constexpr float CARD_WIDTH = 100.0f;
    constexpr float CARD_HEIGHT = 150.0f;
    constexpr float CARD_SPACING = 16.0f;
    constexpr float HAND_START_X = 20.0f;
    constexpr float HAND_MARGIN_BOTTOM = 20.0f;
    constexpr float HOVER_OFFSET_Y = 12.0f;

    constexpr float TOOLTIP_BG_WIDTH = 260.0f;
    constexpr float TOOLTIP_LINE_HEIGHT = 26.0f;
    constexpr float TOOLTIP_MARGIN_Y = 16.0f;
    constexpr float TOOLTIP_PADDING_X = 12.0f;
    constexpr float TOOLTIP_PADDING_Y = 10.0f;
    constexpr float TOOLTIP_TEXT_STEP_Y = 24.0f;
    constexpr float TOOLTIP_MIN_MARGIN = 10.0f;
    constexpr float TOOLTIP_OFFSET_Y = 8.0f;
    constexpr size_t DESCRIPTION_CHUNK_SIZE = 10;

    constexpr float DEBUG_TEXT_POS_X = 10.0f;
    constexpr float DEBUG_TEXT_POS_Y = 35.0f;
}

bool AdvanceGamePlayScene::IsMyTurn(GameContext& gameContext) const
{
    if (!gameContext.networkManager.IsConnected())
        return true;

    PlayerType currentTurn = m_gameLogic.GetCurrentTurn();
    uint8_t assignedRole = gameContext.networkManager.GetAssignedPlayerType();

    if (assignedRole == 1)
        return (currentTurn == PlayerType::Player1);
    if (assignedRole == 2)
        return (currentTurn == PlayerType::Player2);

    return false;
}

void AdvanceGamePlayScene::OnModeEnter(GameContext& gameContext)
{
    m_gameLogic.SetAdvanceMode(true);
    m_skillManager.Initialize(gameContext.deviceResources.GetD3DDevice());
    m_skillManager.InitializeHandCards();

    if (gameContext.networkManager.IsConnected())
    {
        uint8_t assignedRole = gameContext.networkManager.GetAssignedPlayerType();
        m_isClient = (assignedRole == 2);
        m_myPlayerType = m_isClient ? PlayerType::Player2 : PlayerType::Player1;

        AddLog(m_isClient ? L"【2P(赤) / GUEST】として接続中（アドバンスモード）"
                          : L"【1P(青) / HOST】として接続中（アドバンスモード）");
    }
    else
    {
        m_isClient = false;
        m_myPlayerType = PlayerType::Player1;
    }

    gameContext.networkManager.SetOnSkillUse(
        [this, &gameContext](uint8_t skillType, int targetX, int targetY)
        {
            SkillType st = static_cast<SkillType>(skillType);
            bool hasMoved = m_movementController.HasMovedThisTurn();
            PlayerType enemyPlayerType =
                (m_myPlayerType == PlayerType::Player1) ? PlayerType::Player2 : PlayerType::Player1;

            m_skillManager.ProcessRemoteSkillClick(st, this, m_gameLogic, hasMoved, enemyPlayerType, targetX, targetY);

            if (gameContext.networkManager.GetAssignedPlayerType() == 1)
            {
                SendHostWorldSync(gameContext);
            }
        });
}

void AdvanceGamePlayScene::OnModeUpdate(float dt, GameContext& gameContext)
{
    if (gameContext.networkManager.IsConnected() && m_movementController.HasMovedThisTurn() &&
        m_gameLogic.GetRemainingSteps() <= 0 && !m_gameLogic.IsAnyPieceMoving())
    {
        if (gameContext.networkManager.GetAssignedPlayerType() == 1)
        {
            SendHostWorldSync(gameContext);
        }

        gameContext.networkManager.SendEndTurn();

        if (IsMyTurn(gameContext))
        {
            m_gameLogic.ForceEndTurn();
        }
        ResetMoveState();
    }

    if (gameContext.networkManager.IsConnected() && !IsMyTurn(gameContext))
    {
        m_movementController.Reset();
    }

    PlayerType currentTurn = m_gameLogic.GetCurrentTurn();

    if (m_gameLogic.GetRemainingSteps() <= 0)
    {
        m_skillManager.SetDoubleRollActive(false);
    }

    if (currentTurn == PlayerType::Player2 && !gameContext.networkManager.IsConnected())
    {
        bool hasMoved = m_movementController.HasMovedThisTurn();
        m_skillManager.ProcessAISkillLogic(dt, this, m_gameLogic, hasMoved);
    }

    if (IsMyTurn(gameContext) && !m_gameLogic.IsWaitingForRoll())
    {
        auto mouseState = DirectX::Mouse::Get().GetState();
        static DirectX::Mouse::ButtonStateTracker mouseTracker;
        mouseTracker.Update(mouseState);

        bool hasMoved = m_movementController.HasMovedThisTurn();
        auto& handCards = m_skillManager.GetHandCards();

        for (auto& card : handCards)
        {
            card.isHovered = (mouseState.x >= card.rect.left && mouseState.x <= card.rect.right &&
                              mouseState.y >= card.rect.top && mouseState.y <= card.rect.bottom);

            if (card.isHovered && !card.isUsed &&
                mouseTracker.leftButton == DirectX::Mouse::ButtonStateTracker::PRESSED)
            {
                if (card.type == SkillType::Revive && !m_gameLogic.HasDeadPiece(m_myPlayerType))
                    continue;

                m_particleManager.SpawnClickParticles(static_cast<float>(mouseState.x),
                                                      static_cast<float>(mouseState.y),
                                                      AdvanceSceneConstants::CLICK_PARTICLE_COUNT);

                m_skillManager.ProcessPlayerSkillClick(card, this, m_gameLogic, hasMoved, m_myPlayerType);

                if (gameContext.networkManager.IsConnected() && card.type != SkillType::Revive)
                {
                    gameContext.networkManager.SendSkillUse(static_cast<uint8_t>(card.type));
                    if (gameContext.networkManager.GetAssignedPlayerType() == 1)
                    {
                        SendHostWorldSync(gameContext);
                    }
                }
            }
        }
    }
}

bool AdvanceGamePlayScene::IsModeSelectingTarget() const
{
    return m_skillManager.IsReviveSelecting();
}

void AdvanceGamePlayScene::OnModeGridClicked(int gridX, int gridY, GameContext& gameContext)
{
    if (!m_skillManager.IsReviveSelecting())
        return;

    int minY = m_isClient ? AdvanceSceneConstants::P2_REVIVE_GRID_Y_MIN : AdvanceSceneConstants::P1_REVIVE_GRID_Y_MIN;
    int maxY = m_isClient ? AdvanceSceneConstants::P2_REVIVE_GRID_Y_MAX : AdvanceSceneConstants::P1_REVIVE_GRID_Y_MAX;

    if (gridX >= 0 && gridX < DiceBattleGame::BOARD_WIDTH && gridY >= minY && gridY <= maxY)
    {
        if (m_skillManager.ExecuteReviveSkill(gridX, gridY, this, m_gameLogic, m_myPlayerType))
        {
            if (gameContext.networkManager.IsConnected())
            {
                gameContext.networkManager.SendSkillUse(static_cast<uint8_t>(SkillType::Revive), gridX, gridY);
                if (gameContext.networkManager.GetAssignedPlayerType() == 1)
                {
                    SendHostWorldSync(gameContext);
                }
            }
        }
    }
}

void AdvanceGamePlayScene::OnModeRender2D(ID3D11DeviceContext* context, float screenWidth, float screenHeight,
                                          GameContext& gameContext)
{
    auto& debugRenderer = gameContext.debugRenderer;

    if (gameContext.networkManager.IsConnected() && !IsMyTurn(gameContext))
    {
        debugRenderer.DrawText({screenWidth * 0.5f - AdvanceSceneConstants::THINKING_TEXT_POS_X_OFFSET,
                                AdvanceSceneConstants::THINKING_TEXT_POS_Y},
                               Vector4(1.0f, 0.8f, 0.2f, 1.0f), L"【あいての思考・操作中...】");
    }

    if (m_skillManager.IsReviveSelecting())
    {
        debugRenderer.DrawText({AdvanceStyleConstants::DEBUG_TEXT_POS_X, AdvanceStyleConstants::DEBUG_TEXT_POS_Y},
                               L"自陣2行の空きマスを選択して駒を蘇生してください");
    }

    if (m_skillManager.IsDoubleRollActive() && m_gameLogic.GetRemainingSteps() > 0)
    {
        if (const auto* stepDice = m_gameLogic.GetStepDiceInstance())
        {
            Matrix view =
                Matrix::CreateLookAt(m_cameraManager.GetEye(), m_cameraManager.GetTarget(), Vector3(0.0f, 1.0f, 0.0f));
            Matrix proj = Matrix::CreatePerspectiveFieldOfView(
                XMConvertToRadians(GamePlayBaseConstants::FOV_ANGLE_Y), screenWidth / screenHeight,
                GamePlayBaseConstants::NEAR_PLANE, GamePlayBaseConstants::FAR_PLANE);
            Matrix duplicateWorld =
                stepDice->GetWorldMatrix() *
                Matrix::CreateTranslation(AdvanceStyleConstants::DUPLICATE_DICE_OFFSET_X, 0.0f, 0.0f);
            stepDice->Render(context, gameContext.commonStates, duplicateWorld, view, proj);
        }
    }

    auto* texBatch = m_uiController.GetTextureBatch();
    auto* texEffect = m_uiController.GetTextureEffect();
    auto* texLayout = m_uiController.GetTextureInputLayout();
    auto* colorBatch = m_uiController.GetColorBatch();
    auto* colorEffect = m_uiController.GetColorEffect();
    auto* colorLayout = m_uiController.GetColorInputLayout();

    if (!texBatch || !texEffect || !colorBatch || !colorEffect)
        return;

    context->OMSetBlendState(gameContext.commonStates.AlphaBlend(), nullptr, 0xFFFFFFFF);
    context->OMSetDepthStencilState(gameContext.commonStates.DepthNone(), 0);
    context->RSSetState(gameContext.commonStates.CullNone());

    Matrix orthoProj = Matrix::CreateOrthographicOffCenter(0.0f, screenWidth, screenHeight, 0.0f, 0.0f, 1.0f);
    texEffect->SetWorld(Matrix::Identity);
    texEffect->SetView(Matrix::Identity);
    texEffect->SetProjection(orthoProj);
    colorEffect->SetWorld(Matrix::Identity);
    colorEffect->SetView(Matrix::Identity);
    colorEffect->SetProjection(orthoProj);

    auto& handCards = m_skillManager.GetHandCards();
    bool hasMoved = m_movementController.HasMovedThisTurn();
    bool hasDead = m_gameLogic.HasDeadPiece(m_myPlayerType);
    bool canReRoll = (m_gameLogic.GetRemainingSteps() > 0 && !hasMoved);

    auto IsCardUsable = [&](const auto& card) -> bool
    {
        if (card.isUsed)
            return false;
        if (card.type == SkillType::Revive && !hasDead)
            return false;
        if (card.type == SkillType::ReRoll && !canReRoll)
            return false;
        return true;
    };

    float cardWidth = AdvanceStyleConstants::CARD_WIDTH;
    float cardHeight = AdvanceStyleConstants::CARD_HEIGHT;
    float handStartY = screenHeight - cardHeight - AdvanceStyleConstants::HAND_MARGIN_BOTTOM;

    // 1. スキルカードテクスチャ描画
    context->IASetInputLayout(texLayout);
    for (size_t i = 0; i < handCards.size(); ++i)
    {
        auto& card = handCards[i];
        bool usable = IsCardUsable(card);
        float cx = AdvanceStyleConstants::HAND_START_X + i * (cardWidth + AdvanceStyleConstants::CARD_SPACING);
        float cy = handStartY - ((card.isHovered && usable) ? AdvanceStyleConstants::HOVER_OFFSET_Y : 0.0f);

        card.rect = {static_cast<LONG>(cx), static_cast<LONG>(cy), static_cast<LONG>(cx + cardWidth),
                     static_cast<LONG>(cy + cardHeight)};

        if (card.texture)
        {
            texEffect->SetTexture(card.texture.Get());
            texEffect->Apply(context);
            texBatch->Begin();
            texBatch->DrawTriangle(VertexPositionTexture(Vector3(cx, cy, 0.0f), Vector2(0.0f, 0.0f)),
                                   VertexPositionTexture(Vector3(cx + cardWidth, cy, 0.0f), Vector2(1.0f, 0.0f)),
                                   VertexPositionTexture(Vector3(cx, cy + cardHeight, 0.0f), Vector2(0.0f, 1.0f)));
            texBatch->DrawTriangle(
                VertexPositionTexture(Vector3(cx, cy + cardHeight, 0.0f), Vector2(0.0f, 1.0f)),
                VertexPositionTexture(Vector3(cx + cardWidth, cy, 0.0f), Vector2(1.0f, 0.0f)),
                VertexPositionTexture(Vector3(cx + cardWidth, cy + cardHeight, 0.0f), Vector2(1.0f, 1.0f)));
            texBatch->End();
        }
    }

    // 2. 使用不可カード暗転マスク & ツールチップ描画
    context->IASetInputLayout(colorLayout);
    colorEffect->Apply(context);

    colorBatch->Begin();
    Vector4 maskColor(0.0f, 0.0f, 0.0f, 0.65f);
    for (const auto& card : handCards)
    {
        if (!IsCardUsable(card))
        {
            float cx = static_cast<float>(card.rect.left);
            float cy = static_cast<float>(card.rect.top);
            colorBatch->DrawTriangle(VertexPositionColor(Vector3(cx, cy, 0.0f), maskColor),
                                     VertexPositionColor(Vector3(cx + cardWidth, cy, 0.0f), maskColor),
                                     VertexPositionColor(Vector3(cx, cy + cardHeight, 0.0f), maskColor));
            colorBatch->DrawTriangle(VertexPositionColor(Vector3(cx, cy + cardHeight, 0.0f), maskColor),
                                     VertexPositionColor(Vector3(cx + cardWidth, cy, 0.0f), maskColor),
                                     VertexPositionColor(Vector3(cx + cardWidth, cy + cardHeight, 0.0f), maskColor));
        }
    }
    colorBatch->End();

    for (const auto& card : handCards)
    {
        if (!card.isHovered || !IsCardUsable(card))
            continue;

        std::vector<std::wstring> lines = {L"【" + card.name + L"】"};
        for (size_t p = 0; p < card.description.length(); p += AdvanceStyleConstants::DESCRIPTION_CHUNK_SIZE)
            lines.push_back(card.description.substr(p, AdvanceStyleConstants::DESCRIPTION_CHUNK_SIZE));

        float bgW = AdvanceStyleConstants::TOOLTIP_BG_WIDTH;
        float bgH = static_cast<float>(lines.size()) * AdvanceStyleConstants::TOOLTIP_LINE_HEIGHT +
                    AdvanceStyleConstants::TOOLTIP_MARGIN_Y;
        float tooltipX = std::clamp(static_cast<float>(card.rect.left), AdvanceStyleConstants::TOOLTIP_MIN_MARGIN,
                                    screenWidth - bgW);
        float tooltipY = static_cast<float>(card.rect.top) - bgH - AdvanceStyleConstants::TOOLTIP_OFFSET_Y;
        if (tooltipY < AdvanceStyleConstants::TOOLTIP_MIN_MARGIN)
            tooltipY = static_cast<float>(card.rect.bottom) + AdvanceStyleConstants::TOOLTIP_OFFSET_Y;

        colorEffect->Apply(context);
        colorBatch->Begin();
        Vector4 bgCol(0.05f, 0.05f, 0.05f, 0.90f);
        colorBatch->DrawTriangle(VertexPositionColor(Vector3(tooltipX, tooltipY, 0.0f), bgCol),
                                 VertexPositionColor(Vector3(tooltipX + bgW, tooltipY, 0.0f), bgCol),
                                 VertexPositionColor(Vector3(tooltipX, tooltipY + bgH, 0.0f), bgCol));
        colorBatch->DrawTriangle(VertexPositionColor(Vector3(tooltipX, tooltipY + bgH, 0.0f), bgCol),
                                 VertexPositionColor(Vector3(tooltipX + bgW, tooltipY, 0.0f), bgCol),
                                 VertexPositionColor(Vector3(tooltipX + bgW, tooltipY + bgH, 0.0f), bgCol));
        colorBatch->End();

        for (size_t l = 0; l < lines.size(); ++l)
        {
            debugRenderer.DrawText({tooltipX + AdvanceStyleConstants::TOOLTIP_PADDING_X,
                                    tooltipY + AdvanceStyleConstants::TOOLTIP_PADDING_Y +
                                        (l * AdvanceStyleConstants::TOOLTIP_TEXT_STEP_Y)},
                                   lines[l].c_str());
        }
    }

    texEffect->SetWorld(Matrix::Identity);
    texEffect->SetView(Matrix::Identity);
    texEffect->SetProjection(Matrix::Identity);
    colorEffect->SetWorld(Matrix::Identity);
    colorEffect->SetView(Matrix::Identity);
    colorEffect->SetProjection(Matrix::Identity);
    context->OMSetDepthStencilState(gameContext.commonStates.DepthDefault(), 0);
}