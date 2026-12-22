//--------------------------------------------------------------------------------------
// File: GamePlaySceneBase.cpp
// 作成者: 福井爽太
// 概要: ゲームプレイシーン（Original / Advance）の共通進行・初期化・更新・描画を統括する基底クラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "GamePlaySceneBase.h"
#include <WICTextureLoader.h>

GamePlaySceneBase::GamePlaySceneBase() = default;

GamePlaySceneBase::~GamePlaySceneBase()
{
    m_judgeManager.reset();
}

void GamePlaySceneBase::TriggerTurnNotice(const std::wstring& text, float duration)
{
    m_turnManager.TriggerNotice(text, duration, &m_logManager);
}

void GamePlaySceneBase::ResetMoveState()
{
    m_movementController.Reset();
}

void GamePlaySceneBase::SendHostWorldSync(GameContext& gameContext)
{
    m_networkSyncCoordinator.SendHostWorldSync(gameContext, m_gameLogic);
}

Dice* GamePlaySceneBase::GetTargetDiceInstance()
{
    return m_gameLogic.FindTargetDiceInstance(m_movementController.GetSelectedX(), m_movementController.GetSelectedY(),
                                              m_movementController.GetCursorX(), m_movementController.GetCursorY());
}

std::vector<MovableTileInfo> GamePlaySceneBase::GetMovableTiles() const
{
    return m_movementController.GetMovableTiles(m_gameLogic);
}

// ============================================================================
// シーン開始・初期化
// ============================================================================
void GamePlaySceneBase::InitializeCoreSystems(ID3D11Device* device, ID3D11DeviceContext* context)
{
    m_field.Initialize(device, context, DiceBattleGame::BOARD_WIDTH, DiceBattleGame::BOARD_HEIGHT,
                       GamePlayBaseConstants::DEFAULT_GRID_CELL_SIZE);
    m_gameLogic.Initialize(device, context);
    m_gameLogic.SetRemainingSteps(0);
    m_gameLogic.SetOnPieceDefeatedCallback(
        [this, device, context](const DirectX::SimpleMath::Vector3& attackerPos,
                                const DirectX::SimpleMath::Vector3& victimPos, const std::string& modelPath)
        {
            SpawnKnockbackDice(device, context, attackerPos, victimPos, modelPath);
            m_particleManager.SpawnClickParticles(victimPos.x, victimPos.z,
                                                  GamePlayBaseConstants::DEFEAT_PARTICLE_COUNT);
        });

    m_firstTurnController.Initialize(device, context);
    m_cameraManager.Initialize();
    m_cameraManager.LoadFromJson("Resources/Data/camera_config.json");
}

void GamePlaySceneBase::InitializeUIAndVisuals(GameContext& gameContext, ID3D11Device* device,
                                               ID3D11DeviceContext* context, float screenWidth, float screenHeight)
{
    m_uiController.Initialize(device, context);
    m_logManager.Initialize(device, context);
    m_particleManager.Initialize(device, context);
    m_particleManager.Clear();

    m_environmentRenderer.LoadFromJson(gameContext, "Resources/Data/scene_layout.json", m_uiController);
    LoadDiceFaceTextures(device);

    m_judgeManager = std::make_unique<GameJudgeManager>();
    m_judgeManager->Initialize(device, context);
    m_turnManager.Initialize(m_gameLogic.GetCurrentTurn(), m_gameLogic.GetCurrentTurnCount());
    m_movementController.Reset();
    m_diceViewerController.Initialize(device, context, screenWidth / screenHeight);
    m_ai.SetThinkDelay(GamePlayBaseConstants::DEFAULT_AI_THINK_DELAY);
}

void GamePlaySceneBase::SetupDropAndNetwork(GameContext& gameContext)
{
    m_dropAnimator.Clear();
    for (const auto& piece : m_gameLogic.GetPieces())
    {
        if (piece.isActive)
        {
            m_dropAnimator.AddPiece(piece.diceInstance, piece.targetPos);
        }
    }

    NetworkSyncCoordinator::Dependencies syncDependencies = {};
    syncDependencies.gameLogic = &m_gameLogic;
    syncDependencies.firstTurnController = &m_firstTurnController;
    syncDependencies.logManager = &m_logManager;
    syncDependencies.movementController = &m_movementController;
    syncDependencies.turnManager = &m_turnManager;
    syncDependencies.hasClickedRollThisTurn = &m_hasClickedRollThisTurn;
    m_networkSyncCoordinator.BindCallbacks(gameContext, syncDependencies);
}

void GamePlaySceneBase::OnEnter(GameContext& gameContext)
{
    if (!m_ai.IsAutoFastBattle())
    {
        SoundManager::GetInstance().PlayBGM(BGMType::Play);
    }

    m_knockbackManager.Clear();
    m_hasClickedRollThisTurn = false;

    ID3D11Device* device = gameContext.deviceResources.GetD3DDevice();
    ID3D11DeviceContext* context = gameContext.deviceResources.GetD3DDeviceContext();
    const RECT outputSize = gameContext.deviceResources.GetOutputSize();
    const float screenWidth = static_cast<float>(outputSize.right - outputSize.left);
    const float screenHeight = static_cast<float>(outputSize.bottom - outputSize.top);

    InitializeCoreSystems(device, context);
    InitializeUIAndVisuals(gameContext, device, context, screenWidth, screenHeight);
    SetupDropAndNetwork(gameContext);

    // 既定はオリジナルモードとして初期化し、派生側 OnModeEnter で必要な場合のみアドバンスへ切り替える
    m_gameLogic.SetAdvanceMode(false);
    OnModeEnter(gameContext);
    m_ai.SetRuleMode(m_gameLogic.IsAdvanceMode() ? GameRuleMode::Advance : GameRuleMode::Original);
    m_firstTurnController.Start(gameContext);
}

void GamePlaySceneBase::LoadDiceFaceTextures(ID3D11Device* device)
{
    for (int faceIndex = 1; faceIndex <= GamePlayBaseConstants::DICE_FACE_COUNT; ++faceIndex)
    {
        const std::wstring texturePath = L"Resources/Textures/Count" + std::to_wstring(faceIndex) + L".png";
        DirectX::CreateWICTextureFromFile(device, texturePath.c_str(), nullptr,
                                          m_diceCountTextures[faceIndex].ReleaseAndGetAddressOf());
    }
}

// ============================================================================
// フレーム更新
// ============================================================================
void GamePlaySceneBase::Update(Imase::ISceneController<SceneId>& sceneController, GameContext& gameContext)
{
    const float deltaTime = static_cast<float>(gameContext.timer.GetElapsedSeconds());
    auto& keyboardTracker = gameContext.keyboardTracker;
    const DirectX::Keyboard::State keyboardState = DirectX::Keyboard::Get().GetState();
    const DirectX::Mouse::State mouseState = DirectX::Mouse::Get().GetState();
    static DirectX::Mouse::ButtonStateTracker mouseTracker;
    mouseTracker.Update(mouseState);

    const RECT outputSize = gameContext.deviceResources.GetOutputSize();
    const float screenWidth = static_cast<float>(outputSize.right - outputSize.left);
    const float screenHeight = static_cast<float>(outputSize.bottom - outputSize.top);

    gameContext.networkManager.DispatchPackets();
    m_uiController.UpdateDebugAdjustment(keyboardTracker, keyboardState);

    // Ctrl + T で「再度Ctrl+Tが押されるまでAI同士で強化学習しながら超高速連戦する」モードを切り替え
    const bool isCtrlHeld = keyboardState.LeftControl || keyboardState.RightControl;
    if (isCtrlHeld && keyboardTracker.IsKeyPressed(DirectX::Keyboard::T))
    {
        m_ai.ToggleAutoFastBattle();
    }

    const bool isPlayer2 =
        (gameContext.networkManager.IsConnected() &&
         gameContext.networkManager.GetAssignedPlayerType() == GamePlayBaseConstants::PLAYER_ROLE_SECOND);
    const PlayerType myPlayerType = isPlayer2 ? PlayerType::Player2 : PlayerType::Player1;

    m_cameraManager.Update(deltaTime, keyboardState, keyboardTracker, isPlayer2);
    m_particleManager.Update(deltaTime);

    // 高速バトル連戦中のリスタート直後は、イントロ演出を瞬時消化して即バトルに入る
    const float introDeltaTime = m_ai.IsAutoFastBattle() ? (deltaTime * 60.0f) : deltaTime;
    if (UpdateIntroPhases(introDeltaTime, gameContext))
    {
        return;
    }

    const bool isGameOver = m_judgeManager ? m_judgeManager->IsGameOver() : false;
    const bool isDiceViewerOpen = m_diceViewerController.IsOpen();

    RECT logRect = {0, 0, 0, 0};
    m_uiController.Update(mouseState, screenWidth, screenHeight, isPlayer2, m_gameLogic.GetCurrentTurn(), myPlayerType,
                          m_gameLogic.IsWaitingForRoll(), m_gameLogic.GetRemainingSteps(),
                          m_gameLogic.IsAnyPieceMoving(), isDiceViewerOpen, isGameOver, m_logManager.IsButtonHovered(),
                          (m_movementController.GetSelectedX() != GamePlayBaseConstants::INVALID_GRID_COORD), logRect);

    m_logManager.SetButtonRect(logRect);
    m_logManager.Update(mouseState, screenWidth, screenHeight);

    if (m_diceViewerController.Update(deltaTime, mouseState, mouseTracker, keyboardTracker, m_uiController,
                                      GetTargetDiceInstance(), screenWidth, screenHeight))
    {
        return;
    }

    // 超高速バトル中は1フレームあたりの時間倍率＆反復回数を引き上げて約20倍速化
    const bool isFastBattle = m_ai.IsAutoFastBattle();
    const int fastSubSteps = isFastBattle ? 8 : 1;
    const float simulationDeltaTime = isFastBattle ? (deltaTime * 2.5f) : deltaTime;

    for (int step = 0; step < fastSubSteps; ++step)
    {
        if (HandleDebugShortcuts(keyboardState, keyboardTracker))
        {
            return;
        }

        m_turnManager.Update(simulationDeltaTime, m_gameLogic, m_ai, m_logManager,
                             gameContext.networkManager.IsConnected(), myPlayerType);

        if (isFastBattle)
        {
            m_ai.Update(m_gameLogic, simulationDeltaTime);
        }

        if (UpdateMatchJudge(sceneController, gameContext, mouseState, mouseTracker, keyboardTracker, myPlayerType))
        {
            return;
        }

        OnModeUpdate(simulationDeltaTime, gameContext);
        m_gameLogic.Update(simulationDeltaTime);
        m_field.Update(simulationDeltaTime);
        m_knockbackManager.Update(simulationDeltaTime);

        if (!isFastBattle)
        {
            break;
        }
    }

    HandleJustLandedDice(gameContext);

    if (mouseTracker.leftButton == DirectX::Mouse::ButtonStateTracker::PRESSED && !isDiceViewerOpen)
    {
        HandleGlobalUIButtons(mouseState, mouseTracker);
    }

    // 通常モードのみ人間プレイヤーの入力を受け付ける（Ctrl+T超高速学習中はAI同士で対戦）
    if (!m_ai.IsAutoFastBattle())
    {
        if (m_gameLogic.GetCurrentTurn() != myPlayerType)
        {
            m_hasClickedRollThisTurn = false;
        }
        else
        {
            HandlePlayerTurnInput(gameContext, mouseState, mouseTracker, keyboardTracker, keyboardState, screenWidth,
                                  screenHeight, isPlayer2, myPlayerType);
        }
    }

    m_gameLogic.SetCursorPosition(m_movementController.GetCursorX(), m_movementController.GetCursorY());
}

bool GamePlaySceneBase::UpdateIntroPhases(float deltaTime, GameContext& gameContext)
{
    return m_firstTurnController.UpdateIntroSequence(deltaTime, gameContext, m_dropAnimator, m_gameLogic, m_turnManager,
                                                     m_logManager, m_networkSyncCoordinator, m_hasClickedRollThisTurn);
}

bool GamePlaySceneBase::HandleDebugShortcuts(const DirectX::Keyboard::State& keyboardState,
                                             DirectX::Keyboard::KeyboardStateTracker& keyboardTracker)
{
    return m_judgeManager && m_judgeManager->HandleDebugShortcuts(keyboardState, keyboardTracker);
}

bool GamePlaySceneBase::UpdateMatchJudge(Imase::ISceneController<SceneId>& sceneController, GameContext& gameContext,
                                         const DirectX::Mouse::State& mouseState,
                                         DirectX::Mouse::ButtonStateTracker& mouseTracker,
                                         DirectX::Keyboard::KeyboardStateTracker& keyboardTracker,
                                         PlayerType myPlayerType)
{
    GameJudgeManager::Action action = GameJudgeManager::Action::None;
    const bool isAnimating = m_gameLogic.IsAnyPieceMoving() || m_knockbackManager.IsAnyActive();
    const bool isMatchEnded =
        m_judgeManager && m_judgeManager->EvaluateOrUpdate(m_gameLogic, myPlayerType, isAnimating, mouseState,
                                                           mouseTracker, keyboardTracker, &m_logManager, action);

    if (!isMatchEnded)
    {
        return false;
    }

    // 通常対戦・高速連戦を問わず、試合決着時に必ずAIの勝敗学習とCSV/重み保存を実行する
    m_ai.Update(m_gameLogic, static_cast<float>(gameContext.timer.GetElapsedSeconds()));

    if (m_ai.ShouldAutoRestartMatch() || action == GameJudgeManager::Action::Retry)
    {
        OnEnter(gameContext);
    }
    else if (action == GameJudgeManager::Action::GoToTitle)
    {
        m_ai.SetAutoFastBattle(false);
        sceneController.RequestSwitch(SceneId::TitleScene);
    }
    return true;
}

void GamePlaySceneBase::HandleJustLandedDice(GameContext& gameContext)
{
    m_networkSyncCoordinator.ProcessJustLandedDice(gameContext, m_gameLogic, m_logManager);
}

void GamePlaySceneBase::HandleGlobalUIButtons(const DirectX::Mouse::State& mouseState,
                                              DirectX::Mouse::ButtonStateTracker& mouseTracker)
{
    m_uiController.HandleGlobalButtons(mouseState, mouseTracker, m_logManager, m_cameraManager, m_particleManager);
}

void GamePlaySceneBase::HandlePlayerTurnInput(GameContext& gameContext, const DirectX::Mouse::State& mouseState,
                                              DirectX::Mouse::ButtonStateTracker& mouseTracker,
                                              DirectX::Keyboard::KeyboardStateTracker& keyboardTracker,
                                              const DirectX::Keyboard::State& keyboardState, float screenWidth,
                                              float screenHeight, bool isPlayer2, PlayerType myPlayerType)
{
    m_movementController.UpdateTurnInput(
        gameContext, mouseState, mouseTracker, keyboardTracker, keyboardState, screenWidth, screenHeight, isPlayer2,
        myPlayerType, m_gameLogic, m_logManager, m_uiController, m_cameraManager, m_field, m_particleManager,
        m_hasClickedRollThisTurn, IsModeSelectingTarget(),
        [this, &gameContext](int gridX, int gridY) { OnModeGridClicked(gridX, gridY, gameContext); });
}

// ============================================================================
// 描画処理
// ============================================================================
void GamePlaySceneBase::Render3DWorld(ID3D11DeviceContext* context, DirectX::CommonStates& states,
                                      const DirectX::SimpleMath::Matrix& view, const DirectX::SimpleMath::Matrix& proj,
                                      bool isFirstTurnPhase)
{
    constexpr int INVALID = GamePlayBaseConstants::INVALID_GRID_COORD;
    m_field.Render(context, states, view, proj, m_movementController.GetCursorX(), m_movementController.GetCursorY(),
                   m_movementController.GetSelectedX(), m_movementController.GetSelectedY(), false, GetMovableTiles(),
                   INVALID, INVALID, m_gameLogic.GetTileColors());
    m_gameLogic.Render(context, states, view, proj);

    if (isFirstTurnPhase)
    {
        m_firstTurnController.Render3D(context, states, m_uiController.GetColorBatch(), m_uiController.GetColorEffect(),
                                       view, proj);
    }

    m_knockbackManager.Render(context, states, view, proj);
    m_environmentRenderer.Render(context, states, view, proj);
}

void GamePlaySceneBase::Render2DOverlays(GameContext& gameContext, ID3D11Device* device, ID3D11DeviceContext* context,
                                         float screenWidth, float screenHeight, bool isPlayer2, PlayerType myPlayerType)
{
    (void)isPlayer2;
    OnModeRender2D(context, screenWidth, screenHeight, gameContext);

    const bool isGameOver = m_judgeManager ? m_judgeManager->IsGameOver() : false;
    const bool isDiceViewerOpen = m_diceViewerController.IsOpen();
    const bool isDraw = (m_judgeManager && m_judgeManager->GetResultState() == GameJudgeManager::ResultState::Draw);
    const PlayerType winnerPlayer = m_gameLogic.GetWinner();

    m_uiController.Render(context, gameContext.commonStates, device, screenWidth, screenHeight,
                          m_gameLogic.GetCurrentTurn(), myPlayerType, m_gameLogic.IsWaitingForRoll(),
                          m_gameLogic.GetRemainingSteps(), isDiceViewerOpen, isGameOver, isDraw, winnerPlayer,
                          m_turnManager.GetNoticeText(), m_turnManager.GetNoticeTimer(), m_logManager.IsButtonHovered(),
                          m_logManager.GetButtonRect());

    m_particleManager.Render(context, screenWidth, screenHeight, gameContext.commonStates);

    m_logManager.Render(context, gameContext.commonStates, gameContext.debugRenderer, m_uiController.GetColorBatch(),
                        m_uiController.GetColorEffect(), screenWidth, screenHeight, m_gameLogic.GetCurrentTurnCount(),
                        DiceBattleConstants::MAX_TURNS, m_gameLogic.GetPaintedTileCount(PlayerType::Player1),
                        m_gameLogic.GetPaintedTileCount(PlayerType::Player2), m_gameLogic.IsAdvanceMode());

    if (m_turnManager.IsNoticeActive() && !isDiceViewerOpen)
    {
        m_uiController.RenderTurnNotice(context, gameContext.commonStates, gameContext.debugRenderer, screenWidth,
                                        screenHeight, m_turnManager.GetNoticeText());
    }

    m_diceViewerController.Render(context, gameContext.commonStates, gameContext.debugRenderer, m_uiController,
                                  GetTargetDiceInstance(), screenWidth, screenHeight);

    if (m_judgeManager)
    {
        m_judgeManager->Render(context, gameContext.commonStates, gameContext.debugRenderer, screenWidth, screenHeight);
    }
}

void GamePlaySceneBase::Render(GameContext& gameContext)
{
    ID3D11DeviceContext* context = gameContext.deviceResources.GetD3DDeviceContext();
    ID3D11Device* device = gameContext.deviceResources.GetD3DDevice();
    const RECT outputSize = gameContext.deviceResources.GetOutputSize();
    const float screenWidth = static_cast<float>(outputSize.right - outputSize.left);
    const float screenHeight = static_cast<float>(outputSize.bottom - outputSize.top);

    const DirectX::SimpleMath::Matrix view = m_cameraManager.GetViewMatrix();
    const DirectX::SimpleMath::Matrix proj = m_cameraManager.GetProjectionMatrix(screenWidth, screenHeight);
    const bool isFirstTurnPhase = (!m_firstTurnController.IsDone() && m_dropAnimator.IsFinished());

    Render3DWorld(context, gameContext.commonStates, view, proj, isFirstTurnPhase);

    if (isFirstTurnPhase)
    {
        m_firstTurnController.Render2D(gameContext, screenWidth);
        return;
    }

    const bool isPlayer2 =
        (gameContext.networkManager.IsConnected() &&
         gameContext.networkManager.GetAssignedPlayerType() == GamePlayBaseConstants::PLAYER_ROLE_SECOND);
    const PlayerType myPlayerType = isPlayer2 ? PlayerType::Player2 : PlayerType::Player1;

    Render2DOverlays(gameContext, device, context, screenWidth, screenHeight, isPlayer2, myPlayerType);
}