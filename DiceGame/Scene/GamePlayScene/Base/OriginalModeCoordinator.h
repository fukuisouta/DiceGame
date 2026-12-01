//--------------------------------------------------------------------------------------
// File: OriginalModeCoordinator.h
// 作成者: 福井爽太
// 概要: オリジナルモード固有のオンライン同期・ターン進行・HUD描画を制御するコーディネータークラス
//--------------------------------------------------------------------------------------
#pragma once

#include <cstdint>

struct GameContext;
class DiceBattleGame;
class GameLogManager;
class PieceMovementController;
class NetworkSyncCoordinator;

// オリジナルモード固有定数定義
namespace OriginalModeConstants
{
    constexpr uint8_t PLAYER_ROLE_FIRST = 1;             // プレイヤー1（ホスト/先攻）ロール番号
    constexpr uint8_t PLAYER_ROLE_SECOND = 2;            // プレイヤー2（ゲスト/後攻）ロール番号
    constexpr float SCREEN_CENTER_RATIO = 0.5f;          // 画面中央座標算出用比率
    constexpr float THINKING_TEXT_POS_X_OFFSET = 110.0f; // 思考中テキストのX座標オフセット
    constexpr float THINKING_TEXT_POS_Y = 20.0f;         // 思考中テキストのY座標
}

// オリジナルモード進行統括コーディネータークラス
class OriginalModeCoordinator
{
public:
    OriginalModeCoordinator() = default;
    ~OriginalModeCoordinator() = default;

    // シーン開始時の接続ロールログ出力を行う関数
    void OnEnter(GameContext& gameContext, GameLogManager& logManager) const;

    // 毎フレームのターン終了同期および操作状態更新を行う関数
    void Update(GameContext& gameContext, DiceBattleGame& gameLogic, PieceMovementController& movementController,
                const NetworkSyncCoordinator& syncCoordinator) const;

    // 相手ターン中のステータス表示を2D描画する関数
    void Render2D(float screenWidth, GameContext& gameContext, const DiceBattleGame& gameLogic) const;

private:
    // 現在ローカルプレイヤーの操作ターンであるかを判定する関数
    bool IsMyTurn(const GameContext& gameContext, const DiceBattleGame& gameLogic) const;

    // コマ移動完了後のワールド同期送信およびターン終了通知を実行する関数
    void ProcessTurnCompletion(GameContext& gameContext, DiceBattleGame& gameLogic,
                               PieceMovementController& movementController,
                               const NetworkSyncCoordinator& syncCoordinator) const;
};