//--------------------------------------------------------------------------------------
// File: NetworkSyncCoordinator.cpp
// 作成者: 福井爽太
// 概要: オンライン対戦時のネットワーク送受信コールバック・盤面正本同期を一元管理するクラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "NetworkSyncCoordinator.h"
#include <string>
#include "DiceBattleGame.h"
#include "FirstTurnController.h"
#include "GameContext.h"
#include "GameLogManager.h"
#include "PieceMovementController.h"
#include "TurnManager.h"

// ============================================================================
// ネットワーク同期定数定義
// ============================================================================
namespace
{
    constexpr uint8_t PLAYER_ROLE_HOST = 1;           // ホスト（1P）のロール番号
    constexpr uint8_t PLAYER_ROLE_GUEST = 2;          // ゲスト（2P）のロール番号
    constexpr int DEFAULT_FALLBACK_STEPS = 1;         // ダイス待機中に移動パケットを受けた際のフォールバック歩数
    constexpr float YOUR_TURN_NOTICE_DURATION = 1.5f; // 自ターン開始バナーの表示時間（秒）
}

void NetworkSyncCoordinator::LogTurnCompletionIfNeeded(int prevTurnCount, const DiceBattleGame& gameLogic,
                                                       GameLogManager& logManager)
{
    const int nowTurnCount = gameLogic.GetCurrentTurnCount();
    if (nowTurnCount > prevTurnCount && !gameLogic.IsGameOver())
    {
        logManager.AddLogFormat(L"【%d / %d手完了】陣地 青:%dマス vs 赤:%dマス", nowTurnCount,
                                DiceBattleConstants::MAX_TURNS, gameLogic.GetPaintedTileCount(PlayerType::Player1),
                                gameLogic.GetPaintedTileCount(PlayerType::Player2));
    }
}

void NetworkSyncCoordinator::HandleOnDiceResult(GameContext& gameContext, DiceBattleGame& gameLogic,
                                                GameLogManager& logManager, PieceMovementController& movementController,
                                                int steps)
{
    const bool isHost = (gameContext.networkManager.GetAssignedPlayerType() == PLAYER_ROLE_HOST);
    const PlayerType myPlayerType = isHost ? PlayerType::Player1 : PlayerType::Player2;

    if (gameLogic.GetCurrentTurn() == myPlayerType)
    {
        return;
    }

    if (gameLogic.IsAnyPieceMoving())
    {
        gameLogic.FinishAllPieceAnimations();
    }

    gameLogic.StartTurnWithSteps(steps);
    gameLogic.ClearJustLandedSteps();
    movementController.Reset();
    logManager.AddLogFormat(L"あいてがダイスを振り\n【%d】が出ました！", steps);
}

void NetworkSyncCoordinator::HandleOnMovePiece(GameContext& gameContext, DiceBattleGame& gameLogic,
                                               GameLogManager& logManager, PieceMovementController& movementController,
                                               TurnManager& turnManager, int fromX, int fromY, int toX, int toY) const
{
    const bool isHost = (gameContext.networkManager.GetAssignedPlayerType() == PLAYER_ROLE_HOST);

    // ダイス演出の完了前に移動パケットが到着した場合は即座に出目を確定させて整合性を保つ
    if (gameLogic.IsWaitingForRoll())
    {
        const int pendingSteps = gameLogic.GetTargetFixedSteps();
        gameLogic.SetDiceResultImmediately(pendingSteps > 0 ? pendingSteps : DEFAULT_FALLBACK_STEPS);
    }

    if (gameLogic.IsAnyPieceMoving())
    {
        gameLogic.FinishAllPieceAnimations();
    }

    const int prevTurnCount = gameLogic.GetCurrentTurnCount();

    std::wstring noticeText = {};
    float noticeTimer = 0.0f;
    movementController.ExecuteMove(fromX, fromY, toX, toY, true, gameLogic, logManager, &gameContext, noticeText,
                                   noticeTimer);
    if (!noticeText.empty())
    {
        turnManager.TriggerNotice(noticeText, noticeTimer);
    }

    LogTurnCompletionIfNeeded(prevTurnCount, gameLogic, logManager);

    if (isHost)
    {
        SendHostWorldSync(gameContext, gameLogic);
    }
}

void NetworkSyncCoordinator::HandleOnEndTurn(GameContext& gameContext, DiceBattleGame& gameLogic,
                                             GameLogManager& logManager, PieceMovementController& movementController,
                                             TurnManager& turnManager, bool& hasClickedRollThisTurn) const
{
    const bool isHost = (gameContext.networkManager.GetAssignedPlayerType() == PLAYER_ROLE_HOST);
    const PlayerType myPlayerType = isHost ? PlayerType::Player1 : PlayerType::Player2;

    if (gameLogic.IsAnyPieceMoving())
    {
        gameLogic.FinishAllPieceAnimations();
    }
    hasClickedRollThisTurn = false;

    if (gameLogic.GetCurrentTurn() != myPlayerType)
    {
        const int prevTurnCount = gameLogic.GetCurrentTurnCount();
        gameLogic.ForceEndTurn();
        movementController.Reset();

        LogTurnCompletionIfNeeded(prevTurnCount, gameLogic, logManager);

        if (!gameLogic.IsGameOver())
        {
            turnManager.TriggerNotice(L"YOUR TURN", YOUR_TURN_NOTICE_DURATION, &logManager);
        }
    }

    if (isHost)
    {
        SendHostWorldSync(gameContext, gameLogic);
    }
}

void NetworkSyncCoordinator::HandleOnWorldSync(GameContext& gameContext, DiceBattleGame& gameLogic,
                                               const MsgWorldSync& syncPkt)
{
    const bool isHost = (gameContext.networkManager.GetAssignedPlayerType() == PLAYER_ROLE_HOST);
    if (isHost)
    {
        return;
    }

    if (!gameLogic.IsAnyPieceMoving())
    {
        gameLogic.ApplyWorldSyncFromHost(syncPkt);
    }
}

void NetworkSyncCoordinator::BindCallbacks(GameContext& gameContext, const Dependencies& deps)
{
    DiceBattleGame* gameLogic = deps.gameLogic;
    FirstTurnController* firstTurnController = deps.firstTurnController;
    GameLogManager* logManager = deps.logManager;
    PieceMovementController* movementController = deps.movementController;
    TurnManager* turnManager = deps.turnManager;
    bool* hasClickedRollThisTurn = deps.hasClickedRollThisTurn;

    if (!gameLogic || !firstTurnController || !logManager || !movementController || !turnManager ||
        !hasClickedRollThisTurn)
    {
        return;
    }

    // 1. サーバーからの先攻決定結果を受信するコールバック
    gameContext.networkManager.SetOnFirstTurnResult(
        [firstTurnController](int p1Roll, int p2Roll, uint8_t firstPlayer)
        { firstTurnController->OnReceiveResult(p1Roll, p2Roll, firstPlayer); });

    // 2. 相手がダイスを振った際の結果受信コールバック
    gameContext.networkManager.SetOnDiceResult(
        [&gameContext, gameLogic, logManager, movementController](int steps)
        { HandleOnDiceResult(gameContext, *gameLogic, *logManager, *movementController, steps); });

    // 3. 相手がコマを動かした際の受信コールバック
    gameContext.networkManager.SetOnMovePiece(
        [this, &gameContext, gameLogic, logManager, movementController, turnManager](int fX, int fY, int tX, int tY)
        {
            HandleOnMovePiece(gameContext, *gameLogic, *logManager, *movementController, *turnManager, fX, fY, tX, tY);
        });

    // 4. 相手からターン終了パケットを受信したら確実にターンを切り替える
    gameContext.networkManager.SetOnEndTurn(
        [this, &gameContext, gameLogic, logManager, movementController, turnManager, hasClickedRollThisTurn]()
        {
            HandleOnEndTurn(gameContext, *gameLogic, *logManager, *movementController, *turnManager,
                            *hasClickedRollThisTurn);
        });

    // 5. ゲスト(2P)専用：ホスト(1P)からの正本盤面を適用
    gameContext.networkManager.SetOnWorldSync([&gameContext, gameLogic](const MsgWorldSync& syncPkt)
                                              { HandleOnWorldSync(gameContext, *gameLogic, syncPkt); });
}

void NetworkSyncCoordinator::SendHostWorldSync(GameContext& gameContext, const DiceBattleGame& gameLogic) const
{
    if (!gameContext.networkManager.IsConnected())
    {
        return;
    }
    if (gameContext.networkManager.GetAssignedPlayerType() != PLAYER_ROLE_HOST)
    {
        return;
    }

    MsgWorldSync syncPkt = {};
    gameLogic.BuildWorldSyncPacket(syncPkt);
    gameContext.networkManager.SendPacket(&syncPkt, sizeof(syncPkt));
}

void NetworkSyncCoordinator::ProcessJustLandedDice(GameContext& gameContext, DiceBattleGame& gameLogic,
                                                   GameLogManager& logManager) const
{
    const int landedSteps = gameLogic.GetJustLandedSteps();
    if (landedSteps <= 0)
    {
        return;
    }

    const bool isPlayer2 = (gameContext.networkManager.IsConnected() &&
                            gameContext.networkManager.GetAssignedPlayerType() == PLAYER_ROLE_GUEST);
    const PlayerType myPlayerType = isPlayer2 ? PlayerType::Player2 : PlayerType::Player1;

    if (gameLogic.GetCurrentTurn() == myPlayerType)
    {
        logManager.AddLogFormat(L"あなたのダイス：【%d】が出ました！", landedSteps);
        if (gameContext.networkManager.IsConnected())
        {
            gameContext.networkManager.SendDiceResult(landedSteps);
        }
    }
    gameLogic.ClearJustLandedSteps();
}