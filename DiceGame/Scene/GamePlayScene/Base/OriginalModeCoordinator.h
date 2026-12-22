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

// ============================================================================
// オリジナルモード固有定数定義
// ============================================================================
namespace OriginalModeConstants
{
    constexpr uint8_t PLAYER_ROLE_FIRST = 1;             // プレイヤー1（ホスト/先攻）ロール番号
    constexpr uint8_t PLAYER_ROLE_SECOND = 2;            // プレイヤー2（ゲスト/後攻）ロール番号
    constexpr float SCREEN_CENTER_RATIO = 0.5f;          // 画面中央座標算出用比率
    constexpr float THINKING_TEXT_POS_X_OFFSET = 110.0f; // 思考中テキストのX座標オフセット（中央寄せ用）
    constexpr float THINKING_TEXT_POS_Y = 20.0f;         // 思考中テキストの画面上端からのY位置
}

// ============================================================================
// オリジナルモード進行統括コーディネータークラス
// ============================================================================
class OriginalModeCoordinator
{
public:
    OriginalModeCoordinator() = default;
    ~OriginalModeCoordinator() = default;

    /// @brief シーン開始時の接続ロール確認・ログ出力を行う
    void OnEnter(GameContext& gameContext, GameLogManager& logManager) const;

    /// @brief 毎フレームのターン終了同期および操作状態更新を行う
    void Update(GameContext& gameContext, DiceBattleGame& gameLogic, PieceMovementController& movementController,
                const NetworkSyncCoordinator& syncCoordinator) const;

    /// @brief 相手ターン中のステータス表示を2D描画する
    void Render2D(float screenWidth, GameContext& gameContext, const DiceBattleGame& gameLogic) const;

private:
    /// @brief 現在ローカルプレイヤーの操作ターンであるかを判定する
    bool IsMyTurn(const GameContext& gameContext, const DiceBattleGame& gameLogic) const;

    /// @brief コマ移動完了後のワールド同期送信およびターン終了通知を実行する
    void ProcessTurnCompletion(GameContext& gameContext, DiceBattleGame& gameLogic,
                               PieceMovementController& movementController,
                               const NetworkSyncCoordinator& syncCoordinator) const;
};