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

// ゲームプレイ共通定数定義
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
    constexpr size_t LOG_BUFFER_SIZE = 512;                // ログフォーマット用バッファサイズ

    constexpr float FOV_ANGLE_Y = CameraManagerConstants::DEFAULT_FOV_DEG;
    constexpr float NEAR_PLANE = CameraManagerConstants::DEFAULT_NEAR_PLANE;
    constexpr float FAR_PLANE = CameraManagerConstants::DEFAULT_FAR_PLANE;
}

// ゲームプレイシーンの共通基底クラス（各システムの統合・進行管理専用）
class GamePlaySceneBase : public Imase::SceneBase<SceneId, GameContext>
{
public:
    GamePlaySceneBase();
    virtual ~GamePlaySceneBase();

    void OnEnter(GameContext& gameContext) override;
    void Update(Imase::ISceneController<SceneId>& sceneController, GameContext& gameContext) override;
    void Render(GameContext& gameContext) override;

    void TriggerTurnNotice(const std::wstring& text, float duration = GamePlayBaseConstants::DEFAULT_NOTICE_DURATION);
    void ResetMoveState();

    void UnlockRollButton()
    {
        m_hasClickedRollThisTurn = false;
    }

    void AddLog(const wchar_t* fmt, ...)
    {
        wchar_t buffer[GamePlayBaseConstants::LOG_BUFFER_SIZE];
        va_list args;
        va_start(args, fmt);
        vswprintf_s(buffer, _countof(buffer), fmt, args);
        va_end(args);
        m_logManager.AddLog(buffer);
    }

    void SpawnKnockbackDice(ID3D11Device* device, ID3D11DeviceContext* context,
                            const DirectX::SimpleMath::Vector3& attackerPos,
                            const DirectX::SimpleMath::Vector3& victimPos,
                            const std::string& modelPath = "Resources/Models/Dice.cmo")
    {
        m_knockbackManager.Spawn(device, context, attackerPos, victimPos, modelPath);
    }

protected:
    // 各ゲームモード（Original / Advance）固有の拡張ポイント
    virtual void OnModeEnter(GameContext& gameContext) = 0;
    virtual void OnModeUpdate(float dt, GameContext& gameContext) = 0;
    virtual void OnModeRender2D(ID3D11DeviceContext* context, float screenWidth, float screenHeight,
                                GameContext& gameContext) = 0;
    virtual bool IsModeSelectingTarget() const = 0;
    virtual void OnModeGridClicked(int gridX, int gridY, GameContext& gameContext) = 0;

    void SendHostWorldSync(GameContext& gameContext);
    Dice* GetTargetDiceInstance();
    std::vector<MovableTileInfo> GetMovableTiles() const;

private:
    void LoadDiceFaceTextures(ID3D11Device* device);

    bool UpdateIntroPhases(float dt, GameContext& gameContext);
    bool HandleDebugShortcuts(const DirectX::Keyboard::State& kbState, DirectX::Keyboard::KeyboardStateTracker& kb);
    bool UpdateMatchJudge(Imase::ISceneController<SceneId>& sceneController, GameContext& gameContext,
                          const DirectX::Mouse::State& mouseState, DirectX::Mouse::ButtonStateTracker& mouseTracker,
                          DirectX::Keyboard::KeyboardStateTracker& kb, PlayerType myPlayerType);
    void HandleJustLandedDice(GameContext& gameContext, PlayerType myPlayerType);
    void HandleGlobalUIButtons(const DirectX::Mouse::State& mouseState,
                               DirectX::Mouse::ButtonStateTracker& mouseTracker);
    void HandlePlayerTurnInput(GameContext& gameContext, const DirectX::Mouse::State& mouseState,
                               DirectX::Mouse::ButtonStateTracker& mouseTracker,
                               DirectX::Keyboard::KeyboardStateTracker& kb, const DirectX::Keyboard::State& kbState,
                               float screenWidth, float screenHeight, bool isPlayer2, PlayerType myPlayerType,
                               bool isCtrlPressed);
    void LogTurnCompletionIfNeeded(int prevTurnCount);

protected:
    GridField m_field;
    DiceBattleGame m_gameLogic;
    KnockbackEffectManager m_knockbackManager;

    DiceBattleAI m_ai;
    PieceDropAnimator m_dropAnimator;
    FirstTurnController m_firstTurnController;
    NetworkSyncCoordinator m_networkSyncCoordinator;
    SceneEnvironmentRenderer m_environmentRenderer;
    ParticleManager m_particleManager;
    GameLogManager m_logManager;
    CameraManager m_cameraManager;

    GamePlayUIController m_uiController;
    std::unique_ptr<GameJudgeManager> m_judgeManager;
    PieceMovementController m_movementController;
    TurnManager m_turnManager;
    DiceViewerController m_diceViewerController;

    std::array<Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>, 7> m_diceCountTextures;
    bool m_hasClickedRollThisTurn = false;
};