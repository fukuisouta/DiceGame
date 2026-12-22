//--------------------------------------------------------------------------------------
// File: AdvanceModeCoordinator.cpp
// 作成者: 福井爽太
// 概要: アドバンスモード（陣地色塗り＋スコア判定ルール）の進行・オンライン同期・HUD描画の実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "AdvanceModeCoordinator.h"
#include "../Base/GamePlaySceneBase.h"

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

void AdvanceModeCoordinator::InitializeNetworkRole(const GameContext& gameContext, GamePlaySceneBase& scene)
{
    if (gameContext.networkManager.IsConnected())
    {
        const uint8_t assignedRole = gameContext.networkManager.GetAssignedPlayerType();
        m_isClient = (assignedRole == AdvanceCoordinatorConstants::PLAYER_ROLE_SECOND);
        m_myPlayerType = m_isClient ? PlayerType::Player2 : PlayerType::Player1;

        scene.AddLog(m_isClient ? L"【2P(赤) / GUEST】として接続中（アドバンスモード：陣地塗りルール）"
                                : L"【1P(青) / HOST】として接続中（アドバンスモード：陣地塗りルール）");
    }
    else
    {
        m_isClient = false;
        m_myPlayerType = PlayerType::Player1;
        scene.AddLog(L"【アドバンスモード】王撃破 または 30手終了時の陣地＆撃破スコアで勝敗決定！");
    }
}

void AdvanceModeCoordinator::OnEnter(GameContext& gameContext, GamePlaySceneBase& scene, DiceBattleGame& gameLogic,
                                     PieceMovementController& movementController,
                                     NetworkSyncCoordinator& syncCoordinator)
{
    (void)movementController;
    (void)syncCoordinator;

    // アドバンスモード（陣地塗り・スコア判定有効）をセットして初期マス塗装を反映
    gameLogic.SetAdvanceMode(true);
    InitializeNetworkRole(gameContext, scene);
}

void AdvanceModeCoordinator::Update(float dt, GameContext& gameContext, GamePlaySceneBase& scene,
                                    DiceBattleGame& gameLogic, PieceMovementController& movementController,
                                    NetworkSyncCoordinator& syncCoordinator, ParticleManager& particleManager)
{
    (void)dt;
    (void)particleManager;
    UpdateOnlineTurnSync(gameContext, scene, gameLogic, movementController, syncCoordinator);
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

void AdvanceModeCoordinator::OnGridClicked(int gridX, int gridY, GameContext& gameContext, GamePlaySceneBase& scene,
                                           DiceBattleGame& gameLogic, NetworkSyncCoordinator& syncCoordinator)
{
    (void)gridX;
    (void)gridY;
    (void)gameContext;
    (void)scene;
    (void)gameLogic;
    (void)syncCoordinator;
}

void AdvanceModeCoordinator::Render2D(ID3D11DeviceContext* context, float screenWidth, float screenHeight,
                                      GameContext& gameContext, const DiceBattleGame& gameLogic,
                                      const PieceMovementController& movementController,
                                      const CameraManager& cameraManager, const GamePlayUIController& uiController)
{
    (void)context;
    (void)screenHeight;
    (void)movementController;
    (void)cameraManager;
    (void)uiController;

    if (gameContext.networkManager.IsConnected() && !IsMyTurn(gameContext, gameLogic))
    {
        const float textPosX = (screenWidth * AdvanceCoordinatorConstants::SCREEN_CENTER_RATIO) -
                               AdvanceCoordinatorConstants::THINKING_TEXT_POS_X_OFFSET;
        gameContext.debugRenderer.DrawText({textPosX, AdvanceCoordinatorConstants::THINKING_TEXT_POS_Y},
                                           DirectX::SimpleMath::Vector4(1.0f, 0.8f, 0.2f, 1.0f),
                                           L"【あいての思考・操作中...】");
    }
}