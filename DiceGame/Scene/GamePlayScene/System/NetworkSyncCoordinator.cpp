#include "pch.h"
#include "NetworkSyncCoordinator.h"
#include "GameContext.h"
#include "DiceBattleGame.h"
#include "FirstTurnController.h"
#include "GameLogManager.h"
#include "PieceMovementController.h"
#include "TurnManager.h"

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
        {
            bool isHost = (gameContext.networkManager.GetAssignedPlayerType() == 1);
            PlayerType myPlayerType = isHost ? PlayerType::Player1 : PlayerType::Player2;

            if (gameLogic->GetCurrentTurn() == myPlayerType)
            {
                return;
            }

            if (gameLogic->IsAnyPieceMoving())
            {
                gameLogic->FinishAllPieceAnimations();
            }
            gameLogic->StartTurnWithSteps(steps);
            gameLogic->ClearJustLandedSteps();
            movementController->Reset();
            logManager->AddLogFormat(L"あいてがダイスを振り\n【%d】が出ました！", steps);
        });

    // 3. 相手がコマを動かした際の受信コールバック
    gameContext.networkManager.SetOnMovePiece(
        [this, &gameContext, gameLogic, logManager, movementController, turnManager](int fX, int fY, int tX, int tY)
        {
            bool isHost = (gameContext.networkManager.GetAssignedPlayerType() == 1);

            if (gameLogic->IsWaitingForRoll())
            {
                int pendingSteps = gameLogic->GetTargetFixedSteps();
                gameLogic->SetDiceResultImmediately(pendingSteps > 0 ? pendingSteps : 1);
            }

            if (gameLogic->IsAnyPieceMoving())
            {
                gameLogic->FinishAllPieceAnimations();
            }

            int prevTurnCount = gameLogic->GetCurrentTurnCount();

            std::wstring noticeText;
            float noticeTimer = 0.0f;
            movementController->ExecuteMove(fX, fY, tX, tY, true, *gameLogic, *logManager, &gameContext, noticeText,
                                            noticeTimer);
            if (!noticeText.empty())
            {
                turnManager->TriggerNotice(noticeText, noticeTimer);
            }

            int nowTurnCount = gameLogic->GetCurrentTurnCount();
            if (nowTurnCount > prevTurnCount && !gameLogic->IsGameOver())
            {
                logManager->AddLogFormat(L"【%d / %d手完了】陣地 青:%dマス vs 赤:%dマス", nowTurnCount,
                                         DiceBattleConstants::MAX_TURNS,
                                         gameLogic->GetPaintedTileCount(PlayerType::Player1),
                                         gameLogic->GetPaintedTileCount(PlayerType::Player2));
            }

            if (isHost)
            {
                SendHostWorldSync(gameContext, *gameLogic);
            }
        });

    // 4. 相手からターン終了パケットを受信したら確実にターンを切り替える
    gameContext.networkManager.SetOnEndTurn(
        [this, &gameContext, gameLogic, logManager, movementController, turnManager, hasClickedRollThisTurn]()
        {
            bool isHost = (gameContext.networkManager.GetAssignedPlayerType() == 1);
            PlayerType myPlayerType = isHost ? PlayerType::Player1 : PlayerType::Player2;

            if (gameLogic->IsAnyPieceMoving())
            {
                gameLogic->FinishAllPieceAnimations();
            }
            *hasClickedRollThisTurn = false;

            if (gameLogic->GetCurrentTurn() != myPlayerType)
            {
                int prevTurnCount = gameLogic->GetCurrentTurnCount();
                gameLogic->ForceEndTurn();
                movementController->Reset();

                int nowTurnCount = gameLogic->GetCurrentTurnCount();
                if (nowTurnCount > prevTurnCount && !gameLogic->IsGameOver())
                {
                    logManager->AddLogFormat(L"【%d / %d手完了】陣地 青:%dマス vs 赤:%dマス", nowTurnCount,
                                             DiceBattleConstants::MAX_TURNS,
                                             gameLogic->GetPaintedTileCount(PlayerType::Player1),
                                             gameLogic->GetPaintedTileCount(PlayerType::Player2));
                }

                if (!gameLogic->IsGameOver())
                {
                    turnManager->TriggerNotice(L"YOUR TURN", 1.5f, logManager);
                }
            }

            if (isHost)
            {
                SendHostWorldSync(gameContext, *gameLogic);
            }
        });

    // 5. ゲスト(2P)専用：ホスト(1P)からの正本盤面を適用
    gameContext.networkManager.SetOnWorldSync(
        [&gameContext, gameLogic](const MsgWorldSync& syncPkt)
        {
            bool isHost = (gameContext.networkManager.GetAssignedPlayerType() == 1);
            if (isHost)
            {
                return;
            }

            if (!gameLogic->IsAnyPieceMoving())
            {
                gameLogic->ApplyWorldSyncFromHost(syncPkt);
            }
        });
}

void NetworkSyncCoordinator::SendHostWorldSync(GameContext& gameContext, const DiceBattleGame& gameLogic) const
{
    if (!gameContext.networkManager.IsConnected())
        return;
    if (gameContext.networkManager.GetAssignedPlayerType() != 1)
        return;

    MsgWorldSync syncPkt{};
    gameLogic.BuildWorldSyncPacket(syncPkt);
    gameContext.networkManager.SendPacket(&syncPkt, sizeof(syncPkt));
}