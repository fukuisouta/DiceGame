//--------------------------------------------------------------------------------------
// File: AdvanceModeCoordinator.cpp
// 作成者: 福井爽太
// 概要: アドバンスモード固有の進行・オンライン同期・スキル入力・カードUI描画を統括するコーディネータークラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "AdvanceModeCoordinator.h"
#include "../Base/GamePlaySceneBase.h"
#include "Network/NetworkPackets.h"
#include <algorithm>

bool AdvanceModeCoordinator::IsMyTurn(const GameContext& gameContext, const DiceBattleGame& gameLogic) const
{
    if (!gameContext.networkManager.IsConnected())
    {
        return true;
    }

    const PlayerType currentTurn = gameLogic.GetCurrentTurn();
    const uint8_t assignedRole = gameContext.networkManager.GetAssignedPlayerType();
    return (assignedRole == AdvanceCoordinatorConstants::PLAYER_ROLE_FIRST && currentTurn == PlayerType::Player1) ||
           (assignedRole == AdvanceCoordinatorConstants::PLAYER_ROLE_SECOND && currentTurn == PlayerType::Player2);
}

bool AdvanceModeCoordinator::IsCardUsable(const SkillCard& card, const DiceBattleGame& gameLogic, bool hasMoved) const
{
    if (card.isUsed)
    {
        return false;
    }
    if (card.type == SkillType::Revive && !gameLogic.HasDeadPiece(m_myPlayerType))
    {
        return false;
    }
    if (card.type == SkillType::ReRoll && !(gameLogic.GetRemainingSteps() > 0 && !hasMoved))
    {
        return false;
    }
    return true;
}

void AdvanceModeCoordinator::InitializeNetworkRole(const GameContext& gameContext, GamePlaySceneBase& scene)
{
    if (gameContext.networkManager.IsConnected())
    {
        const uint8_t assignedRole = gameContext.networkManager.GetAssignedPlayerType();
        m_isClient = (assignedRole == AdvanceCoordinatorConstants::PLAYER_ROLE_SECOND);
        m_myPlayerType = m_isClient ? PlayerType::Player2 : PlayerType::Player1;

        scene.AddLog(m_isClient ? L"【2P(赤) / GUEST】として接続中（アドバンスモード）"
                                : L"【1P(青) / HOST】として接続中（アドバンスモード）");
    }
    else
    {
        m_isClient = false;
        m_myPlayerType = PlayerType::Player1;
    }
}

void AdvanceModeCoordinator::BindRemoteSkillCallback(GameContext& gameContext, GamePlaySceneBase& scene,
                                                     DiceBattleGame& gameLogic,
                                                     const PieceMovementController& movementController,
                                                     NetworkSyncCoordinator& syncCoordinator)
{
    gameContext.networkManager.SetOnSkillUse(
        [this, &gameContext, &scene, &gameLogic, &movementController, &syncCoordinator](uint8_t skillType, int targetX,
                                                                                        int targetY)
        {
            const SkillType st = static_cast<SkillType>(skillType);
            const bool hasMoved = movementController.HasMovedThisTurn();
            const PlayerType enemyPlayerType =
                (m_myPlayerType == PlayerType::Player1) ? PlayerType::Player2 : PlayerType::Player1;

            m_skillManager.ProcessRemoteSkillClick(st, &scene, gameLogic, hasMoved, enemyPlayerType, targetX, targetY);

            if (gameContext.networkManager.GetAssignedPlayerType() == AdvanceCoordinatorConstants::PLAYER_ROLE_FIRST)
            {
                syncCoordinator.SendHostWorldSync(gameContext, gameLogic);
            }
        });
}

void AdvanceModeCoordinator::OnEnter(GameContext& gameContext, GamePlaySceneBase& scene, DiceBattleGame& gameLogic,
                                     PieceMovementController& movementController,
                                     NetworkSyncCoordinator& syncCoordinator)
{
    gameLogic.SetAdvanceMode(true);
    m_skillManager.Initialize(gameContext.deviceResources.GetD3DDevice());
    m_skillManager.InitializeHandCards();

    InitializeNetworkRole(gameContext, scene);
    BindRemoteSkillCallback(gameContext, scene, gameLogic, movementController, syncCoordinator);
}

void AdvanceModeCoordinator::Update(float dt, GameContext& gameContext, GamePlaySceneBase& scene,
                                    DiceBattleGame& gameLogic, PieceMovementController& movementController,
                                    NetworkSyncCoordinator& syncCoordinator, ParticleManager& particleManager)
{
    UpdateOnlineTurnSync(gameContext, scene, gameLogic, movementController, syncCoordinator);

    if (gameLogic.GetRemainingSteps() <= 0)
    {
        m_skillManager.SetDoubleRollActive(false);
    }

    const bool hasMoved = movementController.HasMovedThisTurn();

    if (gameLogic.GetCurrentTurn() == PlayerType::Player2 && !gameContext.networkManager.IsConnected())
    {
        m_skillManager.ProcessAISkillLogic(dt, &scene, gameLogic, hasMoved);
    }

    if (IsMyTurn(gameContext, gameLogic) && !gameLogic.IsWaitingForRoll())
    {
        UpdatePlayerSkillInput(gameContext, scene, gameLogic, hasMoved, syncCoordinator, particleManager);
    }
}

void AdvanceModeCoordinator::UpdateOnlineTurnSync(GameContext& gameContext, GamePlaySceneBase& scene,
                                                  DiceBattleGame& gameLogic,
                                                  PieceMovementController& movementController,
                                                  const NetworkSyncCoordinator& syncCoordinator) const
{
    if (!gameContext.networkManager.IsConnected())
    {
        return;
    }

    if (movementController.HasMovedThisTurn() && gameLogic.GetRemainingSteps() <= 0 && !gameLogic.IsAnyPieceMoving())
    {
        if (gameContext.networkManager.GetAssignedPlayerType() == AdvanceCoordinatorConstants::PLAYER_ROLE_FIRST)
        {
            syncCoordinator.SendHostWorldSync(gameContext, gameLogic);
        }

        gameContext.networkManager.SendEndTurn();

        if (IsMyTurn(gameContext, gameLogic))
        {
            gameLogic.ForceEndTurn();
        }
        scene.ResetMoveState();
    }

    if (!IsMyTurn(gameContext, gameLogic))
    {
        movementController.Reset();
    }
}

void AdvanceModeCoordinator::UpdatePlayerSkillInput(GameContext& gameContext, GamePlaySceneBase& scene,
                                                    DiceBattleGame& gameLogic, bool hasMoved,
                                                    const NetworkSyncCoordinator& syncCoordinator,
                                                    ParticleManager& particleManager)
{
    const DirectX::Mouse::State mouseState = DirectX::Mouse::Get().GetState();
    m_mouseTracker.Update(mouseState);

    for (auto& card : m_skillManager.GetHandCards())
    {
        card.isHovered = (mouseState.x >= card.rect.left && mouseState.x <= card.rect.right &&
                          mouseState.y >= card.rect.top && mouseState.y <= card.rect.bottom);

        if (!card.isHovered || card.isUsed || m_mouseTracker.leftButton != DirectX::Mouse::ButtonStateTracker::PRESSED)
        {
            continue;
        }

        if (card.type == SkillType::Revive && !gameLogic.HasDeadPiece(m_myPlayerType))
        {
            continue;
        }

        particleManager.SpawnClickParticles(static_cast<float>(mouseState.x), static_cast<float>(mouseState.y),
                                            AdvanceCoordinatorConstants::CLICK_PARTICLE_COUNT);

        m_skillManager.ProcessPlayerSkillClick(card, &scene, gameLogic, hasMoved, m_myPlayerType);

        if (gameContext.networkManager.IsConnected() && card.type != SkillType::Revive)
        {
            gameContext.networkManager.SendSkillUse(static_cast<uint8_t>(card.type));
            if (gameContext.networkManager.GetAssignedPlayerType() == AdvanceCoordinatorConstants::PLAYER_ROLE_FIRST)
            {
                syncCoordinator.SendHostWorldSync(gameContext, gameLogic);
            }
        }
    }
}

void AdvanceModeCoordinator::OnGridClicked(int gridX, int gridY, GameContext& gameContext, GamePlaySceneBase& scene,
                                           DiceBattleGame& gameLogic, NetworkSyncCoordinator& syncCoordinator)
{
    if (!m_skillManager.IsReviveSelecting())
    {
        return;
    }

    const int minY = m_isClient ? AdvanceCoordinatorConstants::P2_REVIVE_GRID_Y_MIN
                                : AdvanceCoordinatorConstants::P1_REVIVE_GRID_Y_MIN;
    const int maxY = m_isClient ? AdvanceCoordinatorConstants::P2_REVIVE_GRID_Y_MAX
                                : AdvanceCoordinatorConstants::P1_REVIVE_GRID_Y_MAX;

    if (gridX < 0 || gridX >= DiceBattleGame::BOARD_WIDTH || gridY < minY || gridY > maxY)
    {
        return;
    }

    if (m_skillManager.ExecuteReviveSkill(gridX, gridY, &scene, gameLogic, m_myPlayerType))
    {
        if (gameContext.networkManager.IsConnected())
        {
            gameContext.networkManager.SendSkillUse(static_cast<uint8_t>(SkillType::Revive), gridX, gridY);
            if (gameContext.networkManager.GetAssignedPlayerType() == AdvanceCoordinatorConstants::PLAYER_ROLE_FIRST)
            {
                syncCoordinator.SendHostWorldSync(gameContext, gameLogic);
            }
        }
    }
}

void AdvanceModeCoordinator::Render2D(ID3D11DeviceContext* context, float screenWidth, float screenHeight,
                                      GameContext& gameContext, const DiceBattleGame& gameLogic,
                                      const PieceMovementController& movementController,
                                      const CameraManager& cameraManager, const GamePlayUIController& uiController)
{
    if (gameContext.networkManager.IsConnected() && !IsMyTurn(gameContext, gameLogic))
    {
        const float textPosX = (screenWidth * AdvanceCoordinatorConstants::SCREEN_CENTER_RATIO) -
                               AdvanceCoordinatorConstants::THINKING_TEXT_POS_X_OFFSET;
        gameContext.debugRenderer.DrawText({textPosX, AdvanceCoordinatorConstants::THINKING_TEXT_POS_Y},
                                           DirectX::SimpleMath::Vector4(1.0f, 0.8f, 0.2f, 1.0f),
                                           L"【あいての思考・操作中...】");
    }

    if (m_skillManager.IsReviveSelecting())
    {
        gameContext.debugRenderer.DrawText(
            {AdvanceCoordinatorConstants::DEBUG_TEXT_POS_X, AdvanceCoordinatorConstants::DEBUG_TEXT_POS_Y},
            L"自陣2行の空きマスを選択して駒を蘇生してください");
    }

    RenderDuplicateDice(context, screenWidth, screenHeight, gameContext, gameLogic, cameraManager);
    RenderHandCards(context, screenWidth, screenHeight, gameContext, gameLogic, movementController.HasMovedThisTurn(),
                    uiController);
}

void AdvanceModeCoordinator::RenderDuplicateDice(ID3D11DeviceContext* context, float screenWidth, float screenHeight,
                                                 GameContext& gameContext, const DiceBattleGame& gameLogic,
                                                 const CameraManager& cameraManager) const
{
    if (!m_skillManager.IsDoubleRollActive() || gameLogic.GetRemainingSteps() <= 0)
    {
        return;
    }

    const auto* stepDice = gameLogic.GetStepDiceInstance();
    if (!stepDice)
    {
        return;
    }

    const DirectX::SimpleMath::Matrix view = cameraManager.GetViewMatrix();
    const DirectX::SimpleMath::Matrix proj = cameraManager.GetProjectionMatrix(screenWidth, screenHeight);
    const DirectX::SimpleMath::Matrix duplicateWorld =
        stepDice->GetWorldMatrix() * DirectX::SimpleMath::Matrix::CreateTranslation(
                                         AdvanceCoordinatorConstants::DUPLICATE_DICE_OFFSET_X, 0.0f, 0.0f);
    stepDice->Render(context, gameContext.commonStates, duplicateWorld, view, proj);
}

void AdvanceModeCoordinator::RenderCardTextures(ID3D11DeviceContext* context, float screenHeight,
                                                const DiceBattleGame& gameLogic, bool hasMoved,
                                                const GamePlayUIController& uiController)
{
    auto* texBatch = uiController.GetTextureBatch();
    auto* texEffect = uiController.GetTextureEffect();
    auto* texLayout = uiController.GetTextureInputLayout();

    auto& handCards = m_skillManager.GetHandCards();
    const float cardW = AdvanceCoordinatorConstants::CARD_WIDTH;
    const float cardH = AdvanceCoordinatorConstants::CARD_HEIGHT;
    const float handStartY = screenHeight - cardH - AdvanceCoordinatorConstants::HAND_MARGIN_BOTTOM;

    context->IASetInputLayout(texLayout);
    for (size_t i = 0; i < handCards.size(); ++i)
    {
        SkillCard& card = handCards[i];
        const bool usable = IsCardUsable(card, gameLogic, hasMoved);
        const float cx =
            AdvanceCoordinatorConstants::HAND_START_X + i * (cardW + AdvanceCoordinatorConstants::CARD_SPACING);
        const float cy = handStartY - ((card.isHovered && usable) ? AdvanceCoordinatorConstants::HOVER_OFFSET_Y : 0.0f);

        card.rect = {static_cast<LONG>(cx), static_cast<LONG>(cy), static_cast<LONG>(cx + cardW),
                     static_cast<LONG>(cy + cardH)};

        if (card.texture)
        {
            texEffect->SetTexture(card.texture.Get());
            texEffect->Apply(context);
            texBatch->Begin();
            texBatch->DrawTriangle(DirectX::VertexPositionTexture(DirectX::SimpleMath::Vector3(cx, cy, 0.0f),
                                                                  DirectX::SimpleMath::Vector2(0.0f, 0.0f)),
                                   DirectX::VertexPositionTexture(DirectX::SimpleMath::Vector3(cx + cardW, cy, 0.0f),
                                                                  DirectX::SimpleMath::Vector2(1.0f, 0.0f)),
                                   DirectX::VertexPositionTexture(DirectX::SimpleMath::Vector3(cx, cy + cardH, 0.0f),
                                                                  DirectX::SimpleMath::Vector2(0.0f, 1.0f)));
            texBatch->DrawTriangle(
                DirectX::VertexPositionTexture(DirectX::SimpleMath::Vector3(cx, cy + cardH, 0.0f),
                                               DirectX::SimpleMath::Vector2(0.0f, 1.0f)),
                DirectX::VertexPositionTexture(DirectX::SimpleMath::Vector3(cx + cardW, cy, 0.0f),
                                               DirectX::SimpleMath::Vector2(1.0f, 0.0f)),
                DirectX::VertexPositionTexture(DirectX::SimpleMath::Vector3(cx + cardW, cy + cardH, 0.0f),
                                               DirectX::SimpleMath::Vector2(1.0f, 1.0f)));
            texBatch->End();
        }
    }
}

void AdvanceModeCoordinator::RenderCardMasks(ID3D11DeviceContext* context, const DiceBattleGame& gameLogic,
                                             bool hasMoved, const GamePlayUIController& uiController) const
{
    auto* colorBatch = uiController.GetColorBatch();
    auto* colorEffect = uiController.GetColorEffect();
    auto* colorLayout = uiController.GetColorInputLayout();

    const float cardW = AdvanceCoordinatorConstants::CARD_WIDTH;
    const float cardH = AdvanceCoordinatorConstants::CARD_HEIGHT;

    context->IASetInputLayout(colorLayout);
    colorEffect->Apply(context);
    colorBatch->Begin();
    const DirectX::SimpleMath::Vector4 maskColor(0.0f, 0.0f, 0.0f, 0.65f);
    for (const auto& card : m_skillManager.GetHandCards())
    {
        if (!IsCardUsable(card, gameLogic, hasMoved))
        {
            const float cx = static_cast<float>(card.rect.left);
            const float cy = static_cast<float>(card.rect.top);
            colorBatch->DrawTriangle(
                DirectX::VertexPositionColor(DirectX::SimpleMath::Vector3(cx, cy, 0.0f), maskColor),
                DirectX::VertexPositionColor(DirectX::SimpleMath::Vector3(cx + cardW, cy, 0.0f), maskColor),
                DirectX::VertexPositionColor(DirectX::SimpleMath::Vector3(cx, cy + cardH, 0.0f), maskColor));
            colorBatch->DrawTriangle(
                DirectX::VertexPositionColor(DirectX::SimpleMath::Vector3(cx, cy + cardH, 0.0f), maskColor),
                DirectX::VertexPositionColor(DirectX::SimpleMath::Vector3(cx + cardW, cy, 0.0f), maskColor),
                DirectX::VertexPositionColor(DirectX::SimpleMath::Vector3(cx + cardW, cy + cardH, 0.0f), maskColor));
        }
    }
    colorBatch->End();
}

void AdvanceModeCoordinator::RenderHandCards(ID3D11DeviceContext* context, float screenWidth, float screenHeight,
                                             GameContext& gameContext, const DiceBattleGame& gameLogic, bool hasMoved,
                                             const GamePlayUIController& uiController)
{
    auto* texBatch = uiController.GetTextureBatch();
    auto* texEffect = uiController.GetTextureEffect();
    auto* colorBatch = uiController.GetColorBatch();
    auto* colorEffect = uiController.GetColorEffect();

    if (!texBatch || !texEffect || !colorBatch || !colorEffect)
    {
        return;
    }

    context->OMSetBlendState(gameContext.commonStates.AlphaBlend(), nullptr, 0xFFFFFFFF);
    context->OMSetDepthStencilState(gameContext.commonStates.DepthNone(), 0);
    context->RSSetState(gameContext.commonStates.CullNone());

    const DirectX::SimpleMath::Matrix orthoProj =
        DirectX::SimpleMath::Matrix::CreateOrthographicOffCenter(0.0f, screenWidth, screenHeight, 0.0f, 0.0f, 1.0f);
    texEffect->SetWorld(DirectX::SimpleMath::Matrix::Identity);
    texEffect->SetView(DirectX::SimpleMath::Matrix::Identity);
    texEffect->SetProjection(orthoProj);
    colorEffect->SetWorld(DirectX::SimpleMath::Matrix::Identity);
    colorEffect->SetView(DirectX::SimpleMath::Matrix::Identity);
    colorEffect->SetProjection(orthoProj);

    RenderCardTextures(context, screenHeight, gameLogic, hasMoved, uiController);
    RenderCardMasks(context, gameLogic, hasMoved, uiController);

    for (const auto& card : m_skillManager.GetHandCards())
    {
        if (card.isHovered && IsCardUsable(card, gameLogic, hasMoved))
        {
            RenderCardTooltip(context, screenWidth, gameContext, card, uiController);
        }
    }

    texEffect->SetWorld(DirectX::SimpleMath::Matrix::Identity);
    texEffect->SetView(DirectX::SimpleMath::Matrix::Identity);
    texEffect->SetProjection(DirectX::SimpleMath::Matrix::Identity);
    colorEffect->SetWorld(DirectX::SimpleMath::Matrix::Identity);
    colorEffect->SetView(DirectX::SimpleMath::Matrix::Identity);
    colorEffect->SetProjection(DirectX::SimpleMath::Matrix::Identity);
    context->OMSetDepthStencilState(gameContext.commonStates.DepthDefault(), 0);
}

void AdvanceModeCoordinator::RenderCardTooltip(ID3D11DeviceContext* context, float screenWidth,
                                               GameContext& gameContext, const SkillCard& card,
                                               const GamePlayUIController& uiController) const
{
    auto* colorBatch = uiController.GetColorBatch();
    auto* colorEffect = uiController.GetColorEffect();

    std::vector<std::wstring> lines = {L"【" + card.name + L"】"};
    for (size_t p = 0; p < card.description.length(); p += AdvanceCoordinatorConstants::DESCRIPTION_CHUNK_SIZE)
    {
        lines.push_back(card.description.substr(p, AdvanceCoordinatorConstants::DESCRIPTION_CHUNK_SIZE));
    }

    const float bgW = AdvanceCoordinatorConstants::TOOLTIP_BG_WIDTH;
    const float bgH = static_cast<float>(lines.size()) * AdvanceCoordinatorConstants::TOOLTIP_LINE_HEIGHT +
                      AdvanceCoordinatorConstants::TOOLTIP_MARGIN_Y;
    const float tooltipX = std::clamp(static_cast<float>(card.rect.left),
                                      AdvanceCoordinatorConstants::TOOLTIP_MIN_MARGIN, screenWidth - bgW);
    float tooltipY = static_cast<float>(card.rect.top) - bgH - AdvanceCoordinatorConstants::TOOLTIP_OFFSET_Y;
    if (tooltipY < AdvanceCoordinatorConstants::TOOLTIP_MIN_MARGIN)
    {
        tooltipY = static_cast<float>(card.rect.bottom) + AdvanceCoordinatorConstants::TOOLTIP_OFFSET_Y;
    }

    colorEffect->Apply(context);
    colorBatch->Begin();
    const DirectX::SimpleMath::Vector4 bgCol(0.05f, 0.05f, 0.05f, 0.90f);
    colorBatch->DrawTriangle(
        DirectX::VertexPositionColor(DirectX::SimpleMath::Vector3(tooltipX, tooltipY, 0.0f), bgCol),
        DirectX::VertexPositionColor(DirectX::SimpleMath::Vector3(tooltipX + bgW, tooltipY, 0.0f), bgCol),
        DirectX::VertexPositionColor(DirectX::SimpleMath::Vector3(tooltipX, tooltipY + bgH, 0.0f), bgCol));
    colorBatch->DrawTriangle(
        DirectX::VertexPositionColor(DirectX::SimpleMath::Vector3(tooltipX, tooltipY + bgH, 0.0f), bgCol),
        DirectX::VertexPositionColor(DirectX::SimpleMath::Vector3(tooltipX + bgW, tooltipY, 0.0f), bgCol),
        DirectX::VertexPositionColor(DirectX::SimpleMath::Vector3(tooltipX + bgW, tooltipY + bgH, 0.0f), bgCol));
    colorBatch->End();

    for (size_t l = 0; l < lines.size(); ++l)
    {
        gameContext.debugRenderer.DrawText({tooltipX + AdvanceCoordinatorConstants::TOOLTIP_PADDING_X,
                                            tooltipY + AdvanceCoordinatorConstants::TOOLTIP_PADDING_Y +
                                                (l * AdvanceCoordinatorConstants::TOOLTIP_TEXT_STEP_Y)},
                                           lines[l].c_str());
    }
}