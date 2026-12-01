#pragma once

struct GameContext;
class DiceBattleGame;
class FirstTurnController;
class GameLogManager;
class PieceMovementController;
class TurnManager;

// オンライン対戦時のネットワーク送受信コールバック・盤面正本同期を一元管理するクラス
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

    // 各種受信コールバック（先攻決定・出目・移動・ターン終了・盤面同期）をネットワークマネージャーへ登録する
    void BindCallbacks(GameContext& gameContext, const Dependencies& deps);

    // ホスト(1P)の正本盤面状態をゲスト(2P)へ一括送信する
    void SendHostWorldSync(GameContext& gameContext, const DiceBattleGame& gameLogic) const;
};