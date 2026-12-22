//--------------------------------------------------------------------------------------
// File: OriginalModeCoordinator.cpp
// 作成者: 福井爽太
// 概要: オリジナルモード固有のオンライン同期・ターン進行・HUD描画を制御するコーディネータークラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "OriginalModeCoordinator.h"
#include "DiceBattleGame.h"
#include "GameContext.h"
#include "GameLogManager.h"
#include "NetworkSyncCoordinator.h"
#include "PieceMovementController.h"

//--------------------------------------------------------------------------------------
// ローカルプレイヤーの操作ターン判定
//--------------------------------------------------------------------------------------
bool OriginalModeCoordinator::IsMyTurn(const GameContext& gameContext, const DiceBattleGame& gameLogic) const
{
    if (!gameContext.networkManager.IsConnected())
    {
        return true;
    }

    const PlayerType currentTurn = gameLogic.GetCurrentTurn();
    const uint8_t assignedRole = gameContext.networkManager.GetAssignedPlayerType();
    return (assignedRole == OriginalModeConstants::PLAYER_ROLE_FIRST && currentTurn == PlayerType::Player1) ||
           (assignedRole == OriginalModeConstants::PLAYER_ROLE_SECOND && currentTurn == PlayerType::Player2);
}

//--------------------------------------------------------------------------------------
// 接続ロールに応じた開始ログ出力
//--------------------------------------------------------------------------------------
void OriginalModeCoordinator::OnEnter(GameContext& gameContext, GameLogManager& logManager) const
{
    if (!gameContext.networkManager.IsConnected())
    {
        return;
    }

    const uint8_t assignedRole = gameContext.networkManager.GetAssignedPlayerType();
    if (assignedRole == OriginalModeConstants::PLAYER_ROLE_FIRST)
    {
        logManager.AddLog(L"【1P(青) / HOST】として接続（ホスト中心同期モード）");
    }
    else if (assignedRole == OriginalModeConstants::PLAYER_ROLE_SECOND)
    {
        logManager.AddLog(L"【2P(赤) / GUEST】として接続（ホスト中心同期モード）");
    }
}

//--------------------------------------------------------------------------------------
// ターン完了時のワールド同期・ターン終了通知
//--------------------------------------------------------------------------------------
void OriginalModeCoordinator::ProcessTurnCompletion(GameContext& gameContext, DiceBattleGame& gameLogic,
                                                    PieceMovementController& movementController,
                                                    const NetworkSyncCoordinator& syncCoordinator) const
{
    // ホストが正本となる盤面状態を先送りしてからターン終了を通知する
    if (gameContext.networkManager.GetAssignedPlayerType() == OriginalModeConstants::PLAYER_ROLE_FIRST)
    {
        syncCoordinator.SendHostWorldSync(gameContext, gameLogic);
    }

    gameContext.networkManager.SendEndTurn();

    if (IsMyTurn(gameContext, gameLogic))
    {
        gameLogic.ForceEndTurn();
    }
    movementController.Reset();
}

void OriginalModeCoordinator::Update(GameContext& gameContext, DiceBattleGame& gameLogic,
                                     PieceMovementController& movementController,
                                     const NetworkSyncCoordinator& syncCoordinator) const
{
    if (!gameContext.networkManager.IsConnected())
    {
        return;
    }

    if (movementController.HasMovedThisTurn() && gameLogic.GetRemainingSteps() <= 0 && !gameLogic.IsAnyPieceMoving())
    {
        ProcessTurnCompletion(gameContext, gameLogic, movementController, syncCoordinator);
    }

    if (!IsMyTurn(gameContext, gameLogic))
    {
        movementController.Reset();
    }
}

void OriginalModeCoordinator::Render2D(float screenWidth, GameContext& gameContext,
                                       const DiceBattleGame& gameLogic) const
{
    if (gameContext.networkManager.IsConnected() && !IsMyTurn(gameContext, gameLogic))
    {
        const float textPosX = (screenWidth * OriginalModeConstants::SCREEN_CENTER_RATIO) -
                               OriginalModeConstants::THINKING_TEXT_POS_X_OFFSET;
        gameContext.debugRenderer.DrawText({textPosX, OriginalModeConstants::THINKING_TEXT_POS_Y},
                                           DirectX::SimpleMath::Vector4(1.0f, 0.8f, 0.2f, 1.0f),
                                           L"【あいての思考・操作中...】");
    }
}