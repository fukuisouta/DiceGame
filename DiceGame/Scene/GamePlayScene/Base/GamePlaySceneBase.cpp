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

    NetworkSyncCoordinator::Dependencies syncDeps = {};
    syncDeps.gameLogic = &m_gameLogic;
    syncDeps.firstTurnController = &m_firstTurnController;
    syncDeps.logManager = &m_logManager;
    syncDeps.movementController = &m_movementController;
    syncDeps.turnManager = &m_turnManager;
    syncDeps.hasClickedRollThisTurn = &m_hasClickedRollThisTurn;
    m_networkSyncCoordinator.BindCallbacks(gameContext, syncDeps);
}

void GamePlaySceneBase::OnEnter(GameContext& gameContext)
{
    SoundManager::GetInstance().PlayBGM(BGMType::Play);

    m_knockbackManager.Clear();
    m_hasClickedRollThisTurn = false;

    ID3D11Device* device = gameContext.deviceResources.GetD3DDevice();
    ID3D11DeviceContext* context = gameContext.deviceResources.GetD3DDeviceContext();
    const auto outputSize = gameContext.deviceResources.GetOutputSize();
    const float screenWidth = static_cast<float>(outputSize.right - outputSize.left);
    const float screenHeight = static_cast<float>(outputSize.bottom - outputSize.top);

    InitializeCoreSystems(device, context);
    InitializeUIAndVisuals(gameContext, device, context, screenWidth, screenHeight);
    SetupDropAndNetwork(gameContext);

    OnModeEnter(gameContext);
    m_firstTurnController.Start(gameContext);
}

void GamePlaySceneBase::LoadDiceFaceTextures(ID3D11Device* device)
{
    for (int i = 1; i <= GamePlayBaseConstants::DICE_FACE_COUNT; ++i)
    {
        const std::wstring texPath = L"Resources/Textures/Count" + std::to_wstring(i) + L".png";
        DirectX::CreateWICTextureFromFile(device, texPath.c_str(), nullptr,
                                          m_diceCountTextures[i].ReleaseAndGetAddressOf());
    }
}

// ============================================================================
// フレーム更新
// ============================================================================
void GamePlaySceneBase::Update(Imase::ISceneController<SceneId>& sceneController, GameContext& gameContext)
{
    const float dt = static_cast<float>(gameContext.timer.GetElapsedSeconds());
    auto& kb = gameContext.keyboardTracker;
    const auto kbState = DirectX::Keyboard::Get().GetState();
    const auto mouseState = DirectX::Mouse::Get().GetState();
    static DirectX::Mouse::ButtonStateTracker mouseTracker;
    mouseTracker.Update(mouseState);

    const auto outputSize = gameContext.deviceResources.GetOutputSize();
    const float screenWidth = static_cast<float>(outputSize.right - outputSize.left);
    const float screenHeight = static_cast<float>(outputSize.bottom - outputSize.top);

    gameContext.networkManager.DispatchPackets();
    m_uiController.UpdateDebugAdjustment(kb, kbState);

    const bool isPlayer2 =
        (gameContext.networkManager.IsConnected() &&
         gameContext.networkManager.GetAssignedPlayerType() == GamePlayBaseConstants::PLAYER_ROLE_SECOND);
    const PlayerType myPlayerType = isPlayer2 ? PlayerType::Player2 : PlayerType::Player1;

    m_cameraManager.Update(dt, kbState, kb, isPlayer2);
    m_particleManager.Update(dt);

    if (UpdateIntroPhases(dt, gameContext))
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

    if (m_diceViewerController.Update(dt, mouseState, mouseTracker, kb, m_uiController, GetTargetDiceInstance(),
                                      screenWidth, screenHeight))
    {
        return;
    }

    if (HandleDebugShortcuts(kbState, kb))
    {
        return;
    }

    m_turnManager.Update(dt, m_gameLogic, m_ai, m_logManager, gameContext.networkManager.IsConnected(), myPlayerType);

    if (UpdateMatchJudge(sceneController, gameContext, mouseState, mouseTracker, kb, myPlayerType))
    {
        return;
    }

    OnModeUpdate(dt, gameContext);
    m_gameLogic.Update(dt);
    m_field.Update(dt);
    m_knockbackManager.Update(dt);

    HandleJustLandedDice(gameContext);

    if (mouseTracker.leftButton == DirectX::Mouse::ButtonStateTracker::PRESSED && !isDiceViewerOpen)
    {
        HandleGlobalUIButtons(mouseState, mouseTracker);
    }

    if (m_gameLogic.GetCurrentTurn() != myPlayerType)
    {
        m_hasClickedRollThisTurn = false;
    }
    else
    {
        HandlePlayerTurnInput(gameContext, mouseState, mouseTracker, kb, kbState, screenWidth, screenHeight, isPlayer2,
                              myPlayerType);
    }

    m_gameLogic.SetCursorPosition(m_movementController.GetCursorX(), m_movementController.GetCursorY());
}

bool GamePlaySceneBase::UpdateIntroPhases(float dt, GameContext& gameContext)
{
    return m_firstTurnController.UpdateIntroSequence(dt, gameContext, m_dropAnimator, m_gameLogic, m_turnManager,
                                                     m_logManager, m_networkSyncCoordinator, m_hasClickedRollThisTurn);
}

bool GamePlaySceneBase::HandleDebugShortcuts(const DirectX::Keyboard::State& kbState,
                                             DirectX::Keyboard::KeyboardStateTracker& kb)
{
    return m_judgeManager && m_judgeManager->HandleDebugShortcuts(kbState, kb);
}

bool GamePlaySceneBase::UpdateMatchJudge(Imase::ISceneController<SceneId>& sceneController, GameContext& gameContext,
                                         const DirectX::Mouse::State& mouseState,
                                         DirectX::Mouse::ButtonStateTracker& mouseTracker,
                                         DirectX::Keyboard::KeyboardStateTracker& kb, PlayerType myPlayerType)
{
    GameJudgeManager::Action action = GameJudgeManager::Action::None;
    const bool isAnimating = m_gameLogic.IsAnyPieceMoving() || m_knockbackManager.IsAnyActive();
    if (!m_judgeManager || !m_judgeManager->EvaluateOrUpdate(m_gameLogic, myPlayerType, isAnimating, mouseState,
                                                             mouseTracker, kb, &m_logManager, action))
    {
        return false;
    }

    if (action == GameJudgeManager::Action::Retry)
    {
        OnEnter(gameContext);
    }
    else if (action == GameJudgeManager::Action::GoToTitle)
    {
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
                                              DirectX::Keyboard::KeyboardStateTracker& kb,
                                              const DirectX::Keyboard::State& kbState, float screenWidth,
                                              float screenHeight, bool isPlayer2, PlayerType myPlayerType)
{
    m_movementController.UpdateTurnInput(gameContext, mouseState, mouseTracker, kb, kbState, screenWidth, screenHeight,
                                         isPlayer2, myPlayerType, m_gameLogic, m_logManager, m_uiController,
                                         m_cameraManager, m_field, m_particleManager, m_hasClickedRollThisTurn,
                                         IsModeSelectingTarget(), [this, &gameContext](int gx, int gy)
                                         { OnModeGridClicked(gx, gy, gameContext); });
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
                        m_gameLogic.GetPaintedTileCount(PlayerType::Player2));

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
    const auto outputSize = gameContext.deviceResources.GetOutputSize();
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