//--------------------------------------------------------------------------------------
// File: AdvanceModeCoordinator.h
// 作成者: 福井爽太
// 概要: アドバンスモード（陣地色塗り＋スコア判定ルール）の進行・オンライン同期・HUD描画を統括するコーディネーター
//--------------------------------------------------------------------------------------
#pragma once

#include <cstdint>
#include <d3d11.h>
#include "../System/DiceBattleGame.h"

struct GameContext;
class GamePlaySceneBase;
class PieceMovementController;
class NetworkSyncCoordinator;
class ParticleManager;
class CameraManager;
class GamePlayUIController;

// ============================================================================
// アドバンスモード固有定数定義
// ============================================================================
namespace AdvanceCoordinatorConstants
{
    constexpr uint8_t PLAYER_ROLE_FIRST = 1;             // プレイヤー1（ホスト/先攻）ロール番号
    constexpr uint8_t PLAYER_ROLE_SECOND = 2;            // プレイヤー2（ゲスト/後攻）ロール番号
    constexpr float SCREEN_CENTER_RATIO = 0.5f;          // 画面中央座標算出用比率
    constexpr float THINKING_TEXT_POS_X_OFFSET = 120.0f; // 思考中テキストのX座標オフセット（中央寄せ用）
    constexpr float THINKING_TEXT_POS_Y = 20.0f;         // 思考中テキストの画面上端からのY位置
}

// ============================================================================
// アドバンスモード固有の進行・オンライン同期・HUD描画を統括するコーディネーター
// ============================================================================
class AdvanceModeCoordinator
{
public:
    AdvanceModeCoordinator() = default;
    ~AdvanceModeCoordinator() = default;

    /// @brief シーン開始時のモード有効化・接続ロール判定・案内ログ出力を行う
    void OnEnter(GameContext& gameContext, GamePlaySceneBase& scene, DiceBattleGame& gameLogic,
                 PieceMovementController& movementController, NetworkSyncCoordinator& syncCoordinator);

    /// @brief 毎フレームのオンラインターン同期更新を行う
    void Update(float deltaTime, GameContext& gameContext, GamePlaySceneBase& scene, DiceBattleGame& gameLogic,
                PieceMovementController& movementController, NetworkSyncCoordinator& syncCoordinator,
                ParticleManager& particleManager);

    /// @brief モード固有の盤面クリック入力を処理する（スキル撤廃後は未使用）
    void OnGridClicked(int gridX, int gridY, GameContext& gameContext, GamePlaySceneBase& scene,
                       DiceBattleGame& gameLogic, NetworkSyncCoordinator& syncCoordinator);

    /// @brief アドバンスモード固有の2D HUD（相手思考中ステータス表示）を描画する
    void Render2D(ID3D11DeviceContext* context, float screenWidth, float screenHeight, GameContext& gameContext,
                  const DiceBattleGame& gameLogic, const PieceMovementController& movementController,
                  const CameraManager& cameraManager, const GamePlayUIController& uiController);

    /// @brief モード固有のターゲット選択中かどうかを返す（スキル撤廃後のため常に false）
    bool IsSelectingTarget() const
    {
        return false;
    }

private:
    /// @brief 接続状態に応じてローカルプレイヤーのロールおよび開始ログを初期化する
    void InitializeNetworkRole(const GameContext& gameContext, GamePlaySceneBase& scene);

    /// @brief 現在ローカルプレイヤーの操作ターンであるかを判定する
    bool IsMyTurn(const GameContext& gameContext, const DiceBattleGame& gameLogic) const;

    /// @brief オンライン対戦時のターン終了同期および操作状態リセットを実行する
    void UpdateOnlineTurnSync(GameContext& gameContext, GamePlaySceneBase& scene, DiceBattleGame& gameLogic,
                              PieceMovementController& movementController,
                              const NetworkSyncCoordinator& syncCoordinator) const;

private:
    PlayerType m_myPlayerType = PlayerType::Player1; // ローカルプレイヤーが担当する側（1P/2P）
    bool m_isClient = false;                         // ゲスト（2P）接続中フラグ
};