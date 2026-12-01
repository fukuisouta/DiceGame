//--------------------------------------------------------------------------------------
// File: AdvanceModeCoordinator.h
// 作成者: 福井爽太
// 概要: アドバンスモード固有の進行・オンライン同期・スキル入力・カードUI描画を統括するコーディネータークラス
//--------------------------------------------------------------------------------------
#pragma once

#include <d3d11.h>
#include <cstdint>
#include <Mouse.h>
#include "SkillManager.h"

struct GameContext;
class GamePlaySceneBase;
class DiceBattleGame;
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
    constexpr int P1_REVIVE_GRID_Y_MIN = 6;
    constexpr int P1_REVIVE_GRID_Y_MAX = 7;
    constexpr int P2_REVIVE_GRID_Y_MIN = 0;
    constexpr int P2_REVIVE_GRID_Y_MAX = 1;
    constexpr size_t CLICK_PARTICLE_COUNT = 15;

    constexpr float DUPLICATE_DICE_OFFSET_X = 1.8f;

    constexpr float CARD_WIDTH = 100.0f;
    constexpr float CARD_HEIGHT = 150.0f;
    constexpr float CARD_SPACING = 16.0f;
    constexpr float HAND_START_X = 20.0f;
    constexpr float HAND_MARGIN_BOTTOM = 20.0f;
    constexpr float HOVER_OFFSET_Y = 12.0f;

    constexpr float TOOLTIP_BG_WIDTH = 260.0f;
    constexpr float TOOLTIP_LINE_HEIGHT = 26.0f;
    constexpr float TOOLTIP_MARGIN_Y = 16.0f;
    constexpr float TOOLTIP_PADDING_X = 12.0f;
    constexpr float TOOLTIP_PADDING_Y = 10.0f;
    constexpr float TOOLTIP_TEXT_STEP_Y = 24.0f;
    constexpr float TOOLTIP_MIN_MARGIN = 10.0f;
    constexpr float TOOLTIP_OFFSET_Y = 8.0f;
    constexpr size_t DESCRIPTION_CHUNK_SIZE = 10;

    constexpr float DEBUG_TEXT_POS_X = 10.0f;
    constexpr float DEBUG_TEXT_POS_Y = 35.0f;
}

// アドバンスモード固有の進行・スキル入力・カードUI描画を統括するコーディネーター
class AdvanceModeCoordinator
{
public:
    AdvanceModeCoordinator() = default;
    ~AdvanceModeCoordinator() = default;

    // シーン開始時のスキル初期化・ロール判定・ネットワークコールバック設定を行う関数
    void OnEnter(GameContext& gameContext, GamePlaySceneBase& scene, DiceBattleGame& gameLogic,
                 PieceMovementController& movementController, NetworkSyncCoordinator& syncCoordinator);

    // 毎フレームのオンライン同期・AIスキル思考・プレイヤーカード入力更新を行う関数
    void Update(float dt, GameContext& gameContext, GamePlaySceneBase& scene, DiceBattleGame& gameLogic,
                PieceMovementController& movementController, NetworkSyncCoordinator& syncCoordinator,
                ParticleManager& particleManager);

    // 蘇生スキルターゲット選択中の盤面クリック入力を処理する関数
    void OnGridClicked(int gridX, int gridY, GameContext& gameContext, GamePlaySceneBase& scene,
                       DiceBattleGame& gameLogic, NetworkSyncCoordinator& syncCoordinator);

    // アドバンスモード固有の2D HUD・複製ダイス・手札カード・ツールチップを描画する関数
    void Render2D(ID3D11DeviceContext* context, float screenWidth, float screenHeight, GameContext& gameContext,
                  const DiceBattleGame& gameLogic, const PieceMovementController& movementController,
                  const CameraManager& cameraManager, const GamePlayUIController& uiController);

    // 現在蘇生スキル等の盤面ターゲット選択中かどうかを返す関数
    bool IsSelectingTarget() const
    {
        return m_skillManager.IsReviveSelecting();
    }

private:
    // 接続状態に応じてローカルプレイヤーのロールおよびログを初期化する関数
    void InitializeNetworkRole(const GameContext& gameContext, GamePlaySceneBase& scene);

    // リモートからのスキル使用通知受信コールバックを登録する関数
    void BindRemoteSkillCallback(GameContext& gameContext, GamePlaySceneBase& scene, DiceBattleGame& gameLogic,
                                 const PieceMovementController& movementController,
                                 NetworkSyncCoordinator& syncCoordinator);

    // 現在ローカルプレイヤーの操作ターンであるかを判定する関数
    bool IsMyTurn(const GameContext& gameContext, const DiceBattleGame& gameLogic) const;

    // 指定したスキルカードが現在の盤面状況で使用可能かを判定する関数
    bool IsCardUsable(const SkillCard& card, const DiceBattleGame& gameLogic, bool hasMoved) const;

    // オンライン対戦時のターン終了同期およびリセット処理を行う関数
    void UpdateOnlineTurnSync(GameContext& gameContext, GamePlaySceneBase& scene, DiceBattleGame& gameLogic,
                              PieceMovementController& movementController,
                              const NetworkSyncCoordinator& syncCoordinator) const;

    // マウスによる手札カードのホバー・クリック発動入力を処理する関数
    void UpdatePlayerSkillInput(GameContext& gameContext, GamePlaySceneBase& scene, DiceBattleGame& gameLogic,
                                bool hasMoved, const NetworkSyncCoordinator& syncCoordinator,
                                ParticleManager& particleManager);

    // ダブルロール発動中の複製ステップダイスを3D描画する関数
    void RenderDuplicateDice(ID3D11DeviceContext* context, float screenWidth, float screenHeight,
                             GameContext& gameContext, const DiceBattleGame& gameLogic,
                             const CameraManager& cameraManager) const;

    // 手札カード全体のレイアウト計算・テクスチャ・マスク・ツールチップ描画を統括する関数
    void RenderHandCards(ID3D11DeviceContext* context, float screenWidth, float screenHeight, GameContext& gameContext,
                         const DiceBattleGame& gameLogic, bool hasMoved, const GamePlayUIController& uiController);

    // 手札カードのテクスチャ本体を描画する関数
    void RenderCardTextures(ID3D11DeviceContext* context, float screenHeight, const DiceBattleGame& gameLogic,
                            bool hasMoved, const GamePlayUIController& uiController);

    // 使用不可状態のカードに対する暗転オーバーレイマスクを描画する関数
    void RenderCardMasks(ID3D11DeviceContext* context, const DiceBattleGame& gameLogic, bool hasMoved,
                         const GamePlayUIController& uiController) const;

    // ホバー中スキルカードの説明文ツールチップを描画する関数
    void RenderCardTooltip(ID3D11DeviceContext* context, float screenWidth, GameContext& gameContext,
                           const SkillCard& card, const GamePlayUIController& uiController) const;

private:
    SkillManager m_skillManager = {};
    DirectX::Mouse::ButtonStateTracker m_mouseTracker = {};
    PlayerType m_myPlayerType = PlayerType::Player1;
    bool m_isClient = false;
};