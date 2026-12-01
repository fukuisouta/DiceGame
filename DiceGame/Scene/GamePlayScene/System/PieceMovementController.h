//--------------------------------------------------------------------------------------
// File: PieceMovementController.h
// 作成者: 福井爽太
// 概要: プレイヤーのコマ選択・移動可能マス判定・方向入力・移動実行およびログ出力を制御するクラス
//--------------------------------------------------------------------------------------
#pragma once

#include <vector>
#include <string>
#include <functional>
#include <cstdint>
#include <d3d11.h>
#include <SimpleMath.h>
#include <Mouse.h>
#include <Keyboard.h>
#include "DiceBattleGame.h"
#include "MovableTileCalculator.h"

class GameLogManager;
class GamePlayUIController;
class CameraManager;
class GridField;
class ParticleManager;
struct GameContext;

// コマ移動制御用定数定義
namespace MovementConstants
{
    constexpr int UNSELECTED_INDEX = -1;     // 未選択状態を示す座標インデックス
    constexpr uint8_t PLAYER_ROLE_GUEST = 2; // ゲスト（2P）のロール番号
}

// プレイヤーのコマ選択および移動実行コントローラークラス
class PieceMovementController
{
public:
    PieceMovementController() = default;
    ~PieceMovementController() = default;

    // 選択座標およびターン内移動済みフラグを初期状態へリセットする関数
    void Reset();

    // ターン中のダイスロールボタン・盤面レイキャスト・コマ操作入力を統括更新する関数
    void UpdateTurnInput(GameContext& gameContext, const DirectX::Mouse::State& mouseState,
                         const DirectX::Mouse::ButtonStateTracker& mouseTracker,
                         const DirectX::Keyboard::KeyboardStateTracker& kbTracker,
                         const DirectX::Keyboard::State& kbState, float screenWidth, float screenHeight, bool isPlayer2,
                         PlayerType myPlayerType, DiceBattleGame& gameLogic, GameLogManager& logManager,
                         const GamePlayUIController& uiController, const CameraManager& cameraManager,
                         const GridField& field, ParticleManager& particleManager, bool& hasClickedRollThisTurn,
                         bool isModeSelectingTarget, const std::function<void(int, int)>& onModeGridClicked);

    // コマ選択および移動入力（盤面クリック・方向ボタン・WASD/矢印キー）を更新する関数
    void Update(const DirectX::Mouse::State& mouseState, const DirectX::Mouse::ButtonStateTracker& mouseTracker,
                const DirectX::Keyboard::KeyboardStateTracker& kbTracker, const DirectX::Keyboard::State& kbState,
                DiceBattleGame& gameLogic, GameLogManager& logManager, const GamePlayUIController& uiController,
                int hoveredGridX, int hoveredGridY, bool isClient, PlayerType myPlayerType, bool isCtrlPressed,
                GameContext* gameContext);

    // 指定座標間のコマ移動・守護ブロック判定・ログ出力・ネットワーク送信を実行する関数
    bool ExecuteMove(int fromX, int fromY, int toX, int toY, bool isNetworkReceived, DiceBattleGame& gameLogic,
                     GameLogManager& logManager, GameContext* gameContext, std::wstring& outNoticeText,
                     float& outNoticeTimer);

    int GetSelectedX() const
    {
        return m_selectedX;
    }

    int GetSelectedY() const
    {
        return m_selectedY;
    }

    int GetCursorX() const
    {
        return m_cursorX;
    }

    int GetCursorY() const
    {
        return m_cursorY;
    }

    bool HasMovedThisTurn() const
    {
        return m_hasMovedThisTurn;
    }

    void SetSelected(int x, int y)
    {
        m_selectedX = x;
        m_selectedY = y;
    }

    void SetCursor(int x, int y)
    {
        m_cursorX = x;
        m_cursorY = y;
    }

    // 現在選択中コマの移動可能マス一覧を取得する関数
    std::vector<MovableTileInfo> GetMovableTiles(const DiceBattleGame& gameLogic) const;

private:
    // 相手の「守護」によって攻撃が防がれた際の歩数消費・通知生成を行う関数
    void HandleShieldBlock(DiceBattleGame& gameLogic, GameLogManager& logManager, std::wstring& outNoticeText,
                           float& outNoticeTimer) const;

    // 移動または戦闘結果に応じた行動ログを出力する関数
    void LogMoveResult(int fromX, int fromY, int toX, int toY, PlayerType currentTurn, bool hadEnemyAtTarget,
                       bool atkIsKing, bool defIsKing, int atkFace, int defFace, const DiceBattleGame& gameLogic,
                       GameLogManager& logManager, const GameContext* gameContext) const;

    // 指定マスが現在選択中コマの移動可能マス一覧に含まれるかを判定する関数
    bool IsTileMovable(int targetX, int targetY, const DiceBattleGame& gameLogic) const;

    // 盤面クリックによる自コマ選択切替または直接移動入力を処理する関数
    void HandleBoardClick(int hoveredGridX, int hoveredGridY, PlayerType myPlayerType, DiceBattleGame& gameLogic,
                          GameLogManager& logManager, GameContext* gameContext);

    // UI方向ボタンおよびキーボード（WASD/矢印キー）から移動方向ベクトルを取得する関数
    void GetDirectionalInput(const DirectX::Mouse::ButtonStateTracker& mouseTracker,
                             const DirectX::Keyboard::KeyboardStateTracker& kbTracker,
                             const GamePlayUIController& uiController, bool isClient, bool isCtrlPressed,
                             int& outMoveDx, int& outMoveDy) const;

private:
    int m_cursorX = MovementConstants::UNSELECTED_INDEX;
    int m_cursorY = MovementConstants::UNSELECTED_INDEX;
    int m_selectedX = MovementConstants::UNSELECTED_INDEX;
    int m_selectedY = MovementConstants::UNSELECTED_INDEX;
    bool m_hasMovedThisTurn = false;
};