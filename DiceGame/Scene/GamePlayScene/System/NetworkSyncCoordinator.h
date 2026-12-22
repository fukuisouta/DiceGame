//--------------------------------------------------------------------------------------
// File: NetworkSyncCoordinator.h
// 作成者: 福井爽太
// 概要: オンライン対戦時のネットワーク送受信コールバック・盤面正本同期を一元管理するクラス
//--------------------------------------------------------------------------------------
#pragma once

#include <cstdint>
#include "Network/NetworkPackets.h"

struct GameContext;
class DiceBattleGame;
class FirstTurnController;
class GameLogManager;
class PieceMovementController;
class TurnManager;

// ============================================================================
// オンライン対戦ネットワーク同期コーディネータークラス
// ============================================================================
class NetworkSyncCoordinator
{
public:
    struct Dependencies
    {
        DiceBattleGame* gameLogic = nullptr;
        FirstTurnController* firstTurnController = nullptr;
        GameLogManager* logManager = nullptr;
        PieceMovementController* movementController = nullptr;
        TurnManager* turnManager = nullptr;
        bool* hasClickedRollThisTurn = nullptr;
    };

    NetworkSyncCoordinator() = default;
    ~NetworkSyncCoordinator() = default;

    /// @brief 各種受信コールバック（先攻決定・出目・移動・ターン終了・盤面同期）を登録する
    void BindCallbacks(GameContext& gameContext, const Dependencies& deps);

    /// @brief ホスト(1P)の正本盤面状態をゲスト(2P)へ一括送信する
    void SendHostWorldSync(GameContext& gameContext, const DiceBattleGame& gameLogic) const;

    /// @brief ダイス着地直後の結果ログ出力・通信送信・着地フラグクリアを一括処理する
    void ProcessJustLandedDice(GameContext& gameContext, DiceBattleGame& gameLogic, GameLogManager& logManager) const;

private:
    /// @brief 手数が進行した場合に陣地マス数の経過ログを出力する
    static void LogTurnCompletionIfNeeded(int prevTurnCount, const DiceBattleGame& gameLogic,
                                          GameLogManager& logManager);

    /// @brief 相手プレイヤーのダイス結果受信時の盤面・ログ反映処理
    static void HandleOnDiceResult(GameContext& gameContext, DiceBattleGame& gameLogic, GameLogManager& logManager,
                                   PieceMovementController& movementController, int steps);

    /// @brief 相手プレイヤーのコマ移動受信時の移動実行・ログ出力・ホスト同期処理
    void HandleOnMovePiece(GameContext& gameContext, DiceBattleGame& gameLogic, GameLogManager& logManager,
                           PieceMovementController& movementController, TurnManager& turnManager, int fromX, int fromY,
                           int toX, int toY) const;

    /// @brief 相手プレイヤーのターン終了受信時の手番切替・通知・ホスト同期処理
    void HandleOnEndTurn(GameContext& gameContext, DiceBattleGame& gameLogic, GameLogManager& logManager,
                         PieceMovementController& movementController, TurnManager& turnManager,
                         bool& hasClickedRollThisTurn) const;

    /// @brief ゲスト(2P)側でホスト(1P)からの正本盤面データを受信・適用する
    static void HandleOnWorldSync(GameContext& gameContext, DiceBattleGame& gameLogic, const MsgWorldSync& syncPkt);
};