//--------------------------------------------------------------------------------------
// File: AdvanceModeCoordinator.h
// 作成者: 福井爽太
// 概要: アドバンスモード（陣地色塗り＋スコア判定ルール）の進行・オンライン同期・HUD描画を統括するコーディネーター
//--------------------------------------------------------------------------------------
#pragma once

#include <d3d11.h>
#include <cstdint>
#include "../System/DiceBattleGame.h"

struct GameContext;
class GamePlaySceneBase;
class PieceMovementController;
class NetworkSyncCoordinator;
class ParticleManager;
class CameraManager;
class GamePlayUIController;

// アドバンスモード固有定数定義
namespace AdvanceCoordinatorConstants
{
    constexpr uint8_t PLAYER_ROLE_FIRST = 1;    // プレイヤー1（ホスト/先攻）ロール番号
    constexpr uint8_t PLAYER_ROLE_SECOND = 2;   // プレイヤー2（ゲスト/後攻）ロール番号
    constexpr float SCREEN_CENTER_RATIO = 0.5f; // 画面中央座標算出用比率
    constexpr float THINKING_TEXT_POS_X_OFFSET = 120.0f;
    constexpr float THINKING_TEXT_POS_Y = 20.0f;
}

// アドバンスモード固有の進行・オンライン同期・HUD描画を統括するコーディネーター
class AdvanceModeCoordinator
{
public:
    AdvanceModeCoordinator() = default;
    ~AdvanceModeCoordinator() = default;

    // シーン開始時のモード設定・ロール判定を行う関数
    void OnEnter(GameContext& gameContext, GamePlaySceneBase& scene, DiceBattleGame& gameLogic,
                 PieceMovementController& movementController, NetworkSyncCoordinator& syncCoordinator);

    // 毎フレームのオンライン同期更新を行う関数
    void Update(float dt, GameContext& gameContext, GamePlaySceneBase& scene, DiceBattleGame& gameLogic,
                PieceMovementController& movementController, NetworkSyncCoordinator& syncCoordinator,
                ParticleManager& particleManager);

    // モード固有の盤面クリック入力を処理する関数（スキル撤廃後は未使用）
    void OnGridClicked(int gridX, int gridY, GameContext& gameContext, GamePlaySceneBase& scene,
                       DiceBattleGame& gameLogic, NetworkSyncCoordinator& syncCoordinator);

    // アドバンスモード固有の2D HUDを描画する関数
    void Render2D(ID3D11DeviceContext* context, float screenWidth, float screenHeight, GameContext& gameContext,
                  const DiceBattleGame& gameLogic, const PieceMovementController& movementController,
                  const CameraManager& cameraManager, const GamePlayUIController& uiController);

    // モード固有のターゲット選択中かどうかを返す関数
    bool IsSelectingTarget() const
    {
        return false;
    }

private:
    // 接続状態に応じてローカルプレイヤーのロールおよびログを初期化する関数
    void InitializeNetworkRole(const GameContext& gameContext, GamePlaySceneBase& scene);

    // 現在ローカルプレイヤーの操作ターンであるかを判定する関数
    bool IsMyTurn(const GameContext& gameContext, const DiceBattleGame& gameLogic) const;

    // オンライン対戦時のターン終了同期およびリセット処理を行う関数
    void UpdateOnlineTurnSync(GameContext& gameContext, GamePlaySceneBase& scene, DiceBattleGame& gameLogic,
                              PieceMovementController& movementController,
                              const NetworkSyncCoordinator& syncCoordinator) const;

private:
    PlayerType m_myPlayerType = PlayerType::Player1;
    bool m_isClient = false;
};