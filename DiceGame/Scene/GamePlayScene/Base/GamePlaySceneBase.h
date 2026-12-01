//--------------------------------------------------------------------------------------
// File: GamePlaySceneBase.h
// 作成者: 福井爽太
// 概要: ゲームプレイシーン（Original / Advance）の共通進行・初期化・更新・描画を統括する基底クラス
//--------------------------------------------------------------------------------------
#pragma once

#include <array>
#include <memory>
#include <vector>
#include <string>
#include <cwchar>
#include <cstdarg>
#include <wrl/client.h>
#include <Mouse.h>
#include <Keyboard.h>

#include "ImaseLib/SceneManager.h"
#include "GameContext.h"
#include "../SceneId.h"
#include "DiceBattleGame.h"
#include "DiceBattleAI.h"
#include "GridField.h"
#include "PieceDropAnimator.h"
#include "FirstTurnController.h"
#include "NetworkSyncCoordinator.h"
#include "SceneEnvironmentRenderer.h"
#include "KnockbackEffectManager.h"
#include "GameLogManager.h"
#include "Framework/ParticleManager.h"
#include "MovableTileCalculator.h"
#include "CameraManager.h"
#include "GamePlayUIController.h"
#include "GameJudgeManager.h"
#include "PieceMovementController.h"
#include "TurnManager.h"
#include "DiceViewerController.h"
#include "Framework/SoundManager.h"

class Dice;

namespace GamePlayBaseConstants
{
    constexpr float DEFAULT_GRID_CELL_SIZE = 2.0f;         // グリッド1マスのサイズ
    constexpr float DEFAULT_AI_THINK_DELAY = 1.0f;         // AIの思考ディレイ時間（秒）
    constexpr float DEFAULT_NOTICE_DURATION = 1.5f;        // ターン通知の標準表示時間（秒）
    constexpr float GAME_START_NOTICE_DURATION = 1.8f;     // ゲーム開始通知の表示時間（秒）
    constexpr int DEFEAT_PARTICLE_COUNT = 30;              // 被弾時の発生エフェクト粒子数
    constexpr int LOG_BUTTON_CLICK_PARTICLE_COUNT = 20;    // ログボタンクリック時の粒子数
    constexpr int CAMERA_BUTTON_CLICK_PARTICLE_COUNT = 20; // カメラ切り替え時の粒子数
    constexpr int MOUSE_CLICK_PARTICLE_COUNT = 25;         // マウスクリック時の粒子数
    constexpr int DICE_FACE_COUNT = 6;                     // ダイスの面数
    constexpr size_t DICE_TEXTURE_ARRAY_SIZE = 7;          // 1〜6添字アクセス用テクスチャ配列サイズ
    constexpr uint8_t PLAYER_ROLE_SECOND = 2;              // プレイヤー2（後攻）ロール番号
    constexpr int INVALID_GRID_COORD = -1;                 // 未選択・無効時のグリッド座標値
    constexpr size_t LOG_BUFFER_SIZE = 512;                // ログフォーマット用バッファサイズ
}

// ゲームプレイシーンの共通基底クラス（各システムの統合・進行管理専用）
class GamePlaySceneBase : public Imase::SceneBase<SceneId, GameContext>
{
public:
    GamePlaySceneBase();
    virtual ~GamePlaySceneBase();

    // シーン開始時の初期化処理を行う関数
    void OnEnter(GameContext& gameContext) override;

    // 毎フレームのゲーム進行・入力・通信更新を行う関数
    void Update(Imase::ISceneController<SceneId>& sceneController, GameContext& gameContext) override;

    // 毎フレームの3D/2D描画処理を行う関数
    void Render(GameContext& gameContext) override;

    // 画面中央のターン通知バナーを表示する関数
    void TriggerTurnNotice(const std::wstring& text, float duration = GamePlayBaseConstants::DEFAULT_NOTICE_DURATION);

    // コマ選択・移動状態を初期化する関数
    void ResetMoveState();

    // 今ターンのダイスロールボタン押下ロックを解除する関数
    void UnlockRollButton()
    {
        m_hasClickedRollThisTurn = false;
    }

    // 書式付き文字列をゲーム内バトルログへ追加する関数
    void AddLog(const wchar_t* fmt, ...)
    {
        wchar_t buffer[GamePlayBaseConstants::LOG_BUFFER_SIZE] = {0};
        va_list args = nullptr;
        va_start(args, fmt);
        vswprintf_s(buffer, _countof(buffer), fmt, args);
        va_end(args);
        m_logManager.AddLog(buffer);
    }

    // 撃破演出用のノックバックダイスを生成する関数
    void SpawnKnockbackDice(ID3D11Device* device, ID3D11DeviceContext* context,
                            const DirectX::SimpleMath::Vector3& attackerPos,
                            const DirectX::SimpleMath::Vector3& victimPos,
                            const std::string& modelPath = "Resources/Models/Dice.cmo")
    {
        m_knockbackManager.Spawn(device, context, attackerPos, victimPos, modelPath);
    }

protected:
    // 派生モード固有のライフサイクル・入力フック
    virtual void OnModeEnter(GameContext& gameContext) = 0;
    virtual void OnModeUpdate(float dt, GameContext& gameContext) = 0;
    virtual void OnModeRender2D(ID3D11DeviceContext* context, float screenWidth, float screenHeight,
                                GameContext& gameContext) = 0;
    virtual bool IsModeSelectingTarget() const = 0;
    virtual void OnModeGridClicked(int gridX, int gridY, GameContext& gameContext) = 0;

    // 派生モード向けアクセサおよび共通操作
    GridField& GetField()
    {
        return m_field;
    }
    const GridField& GetField() const
    {
        return m_field;
    }

    DiceBattleGame& GetGameLogic()
    {
        return m_gameLogic;
    }
    const DiceBattleGame& GetGameLogic() const
    {
        return m_gameLogic;
    }

    CameraManager& GetCameraManager()
    {
        return m_cameraManager;
    }
    const CameraManager& GetCameraManager() const
    {
        return m_cameraManager;
    }

    PieceMovementController& GetMovementController()
    {
        return m_movementController;
    }
    const PieceMovementController& GetMovementController() const
    {
        return m_movementController;
    }

    GameLogManager& GetLogManager()
    {
        return m_logManager;
    }
    GamePlayUIController& GetUIController()
    {
        return m_uiController;
    }
    ParticleManager& GetParticleManager()
    {
        return m_particleManager;
    }

    NetworkSyncCoordinator& GetNetworkSyncCoordinator()
    {
        return m_networkSyncCoordinator;
    }
    const NetworkSyncCoordinator& GetNetworkSyncCoordinator() const
    {
        return m_networkSyncCoordinator;
    }

    void SendHostWorldSync(GameContext& gameContext);
    Dice* GetTargetDiceInstance();
    std::vector<MovableTileInfo> GetMovableTiles() const;

private:
    // 初期化サブステップ関数群
    void InitializeCoreSystems(ID3D11Device* device, ID3D11DeviceContext* context);
    void InitializeUIAndVisuals(GameContext& gameContext, ID3D11Device* device, ID3D11DeviceContext* context,
                                float screenWidth, float screenHeight);
    void SetupDropAndNetwork(GameContext& gameContext);
    void LoadDiceFaceTextures(ID3D11Device* device);

    // フレーム更新サブステップ関数群
    bool UpdateIntroPhases(float dt, GameContext& gameContext);
    bool HandleDebugShortcuts(const DirectX::Keyboard::State& kbState, DirectX::Keyboard::KeyboardStateTracker& kb);
    bool UpdateMatchJudge(Imase::ISceneController<SceneId>& sceneController, GameContext& gameContext,
                          const DirectX::Mouse::State& mouseState, DirectX::Mouse::ButtonStateTracker& mouseTracker,
                          DirectX::Keyboard::KeyboardStateTracker& kb, PlayerType myPlayerType);
    void HandleJustLandedDice(GameContext& gameContext);
    void HandleGlobalUIButtons(const DirectX::Mouse::State& mouseState,
                               DirectX::Mouse::ButtonStateTracker& mouseTracker);
    void HandlePlayerTurnInput(GameContext& gameContext, const DirectX::Mouse::State& mouseState,
                               DirectX::Mouse::ButtonStateTracker& mouseTracker,
                               DirectX::Keyboard::KeyboardStateTracker& kb, const DirectX::Keyboard::State& kbState,
                               float screenWidth, float screenHeight, bool isPlayer2, PlayerType myPlayerType);

  // 描画サブステップ関数群
    void Render3DWorld(ID3D11DeviceContext* context, DirectX::CommonStates& states,
                       const DirectX::SimpleMath::Matrix& view, const DirectX::SimpleMath::Matrix& proj,
                       bool isFirstTurnPhase);
    void Render2DOverlays(GameContext& gameContext, ID3D11Device* device, ID3D11DeviceContext* context,
                          float screenWidth, float screenHeight, bool isPlayer2, PlayerType myPlayerType);

private:
    GridField m_field = {};
    DiceBattleGame m_gameLogic = {};
    KnockbackEffectManager m_knockbackManager = {};

    DiceBattleAI m_ai = {};
    PieceDropAnimator m_dropAnimator = {};
    FirstTurnController m_firstTurnController = {};
    NetworkSyncCoordinator m_networkSyncCoordinator = {};
    SceneEnvironmentRenderer m_environmentRenderer = {};
    ParticleManager m_particleManager = {};
    GameLogManager m_logManager = {};
    CameraManager m_cameraManager = {};

    GamePlayUIController m_uiController = {};
    std::unique_ptr<GameJudgeManager> m_judgeManager = nullptr;
    PieceMovementController m_movementController = {};
    TurnManager m_turnManager = {};
    DiceViewerController m_diceViewerController = {};

    std::array<Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>, GamePlayBaseConstants::DICE_TEXTURE_ARRAY_SIZE>
        m_diceCountTextures = {};
    bool m_hasClickedRollThisTurn = false;
};