#include "pch.h"
#include "GamePlaySceneBase.h"
#include <WICTextureLoader.h>

using namespace DirectX;
using namespace DirectX::SimpleMath;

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
    if (const auto* piece =
            m_gameLogic.GetPieceAt(m_movementController.GetSelectedX(), m_movementController.GetSelectedY());
        piece && piece->isActive && piece->diceInstance)
    {
        return piece->diceInstance.get();
    }

    if (const auto* piece =
            m_gameLogic.GetPieceAt(m_movementController.GetCursorX(), m_movementController.GetCursorY());
        piece && piece->isActive && piece->diceInstance)
    {
        return piece->diceInstance.get();
    }

    for (const auto& piece : m_gameLogic.GetPieces())
    {
        if (piece.isActive && piece.diceInstance)
            return piece.diceInstance.get();
    }
    return nullptr;
}

std::vector<MovableTileInfo> GamePlaySceneBase::GetMovableTiles() const
{
    return m_movementController.GetMovableTiles(m_gameLogic);
}

// ============================================================================
// シーン開始・初期化
// ============================================================================
void GamePlaySceneBase::OnEnter(GameContext& gameContext)
{
    SoundManager::GetInstance().PlayBGM(BGMType::Play);

    m_knockbackManager.Clear();
    m_hasClickedRollThisTurn = false;

    ID3D11Device* device = gameContext.deviceResources.GetD3DDevice();
    ID3D11DeviceContext* context = gameContext.deviceResources.GetD3DDeviceContext();
    auto outputSize = gameContext.deviceResources.GetOutputSize();
    float screenWidth = static_cast<float>(outputSize.right - outputSize.left);
    float screenHeight = static_cast<float>(outputSize.bottom - outputSize.top);

    m_field.Initialize(device, context, DiceBattleGame::BOARD_WIDTH, DiceBattleGame::BOARD_HEIGHT,
                       GamePlayBaseConstants::DEFAULT_GRID_CELL_SIZE);
    m_gameLogic.Initialize(device, context);
    m_gameLogic.SetRemainingSteps(0);
    m_gameLogic.SetOnPieceDefeatedCallback(
        [this, device, context](const Vector3& attackerPos, const Vector3& victimPos, const std::string& modelPath)
        {
            SpawnKnockbackDice(device, context, attackerPos, victimPos, modelPath);
            m_particleManager.SpawnClickParticles(victimPos.x, victimPos.z,
                                                  GamePlayBaseConstants::DEFEAT_PARTICLE_COUNT);
        });

    m_firstTurnController.Initialize(device, context);
    m_cameraManager.Initialize();
    m_cameraManager.LoadFromJson("Resources/Data/camera_config.json");
    m_uiController.Initialize(device, context);
    m_logManager.Initialize(device, context);
    m_particleManager.Initialize(device, context);
    m_particleManager.Clear();

    m_environmentRenderer.LoadFromJson(gameContext, "Resources/Data/scene_layout.json", m_uiController);
    LoadDiceFaceTextures(device);

    m_judgeManager = std::make_unique<GameJudgeManager>();
    m_judgeManager->Initialize(device, context);
    m_turnManager.Initialize(m_gameLogic.GetCurrentTurn());
    m_movementController.Reset();
    m_diceViewerController.Initialize(device, context, screenWidth / screenHeight);
    m_ai.SetThinkDelay(GamePlayBaseConstants::DEFAULT_AI_THINK_DELAY);

    m_dropAnimator.Clear();
    for (const auto& piece : m_gameLogic.GetPieces())
    {
        if (piece.isActive)
            m_dropAnimator.AddPiece(piece.diceInstance, piece.targetPos);
    }

    NetworkSyncCoordinator::Dependencies syncDeps{};
    syncDeps.gameLogic = &m_gameLogic;
    syncDeps.firstTurnController = &m_firstTurnController;
    syncDeps.logManager = &m_logManager;
    syncDeps.movementController = &m_movementController;
    syncDeps.turnManager = &m_turnManager;
    syncDeps.hasClickedRollThisTurn = &m_hasClickedRollThisTurn;
    m_networkSyncCoordinator.BindCallbacks(gameContext, syncDeps);

    OnModeEnter(gameContext);
    m_firstTurnController.Start(gameContext);
}

void GamePlaySceneBase::LoadDiceFaceTextures(ID3D11Device* device)
{
    for (int i = 1; i <= GamePlayBaseConstants::DICE_FACE_COUNT; ++i)
    {
        std::wstring texPath = L"Resources/Textures/Count" + std::to_wstring(i) + L".png";
        DirectX::CreateWICTextureFromFile(device, texPath.c_str(), nullptr,
                                          m_diceCountTextures[i].ReleaseAndGetAddressOf());
    }
}

// ============================================================================
// フレーム更新
// ============================================================================
void GamePlaySceneBase::Update(Imase::ISceneController<SceneId>& sceneController, GameContext& gameContext)
{
    float dt = static_cast<float>(gameContext.timer.GetElapsedSeconds());
    auto& kb = gameContext.keyboardTracker;
    auto kbState = DirectX::Keyboard::Get().GetState();
    auto mouseState = DirectX::Mouse::Get().GetState();
    static DirectX::Mouse::ButtonStateTracker mouseTracker;
    mouseTracker.Update(mouseState);

    auto outputSize = gameContext.deviceResources.GetOutputSize();
    float screenWidth = static_cast<float>(outputSize.right - outputSize.left);
    float screenHeight = static_cast<float>(outputSize.bottom - outputSize.top);

    gameContext.networkManager.DispatchPackets();
    m_uiController.UpdateDebugAdjustment(kb, kbState);

    bool isPlayer2 =
        (gameContext.networkManager.IsConnected() && gameContext.networkManager.GetAssignedPlayerType() == 2);
    PlayerType myPlayerType = isPlayer2 ? PlayerType::Player2 : PlayerType::Player1;

    m_cameraManager.Update(dt, kbState, kb, isPlayer2);
    m_particleManager.Update(dt);

    if (UpdateIntroPhases(dt, gameContext))
        return;

    bool isGameOver = m_judgeManager ? m_judgeManager->IsGameOver() : false;
    bool isDiceViewerOpen = m_diceViewerController.IsOpen();

    RECT logRect{};
    m_uiController.Update(mouseState, screenWidth, screenHeight, isPlayer2, m_gameLogic.GetCurrentTurn(), myPlayerType,
                          m_gameLogic.IsWaitingForRoll(), m_gameLogic.GetRemainingSteps(),
                          m_gameLogic.IsAnyPieceMoving(), isDiceViewerOpen, isGameOver, m_logManager.IsButtonHovered(),
                          (m_movementController.GetSelectedX() != -1), logRect);

    m_logManager.SetButtonRect(logRect);
    m_logManager.Update(mouseState, screenWidth, screenHeight);

    if (m_diceViewerController.Update(dt, mouseState, mouseTracker, kb, m_uiController, GetTargetDiceInstance(),
                                      screenWidth, screenHeight))
    {
        return;
    }

    if (HandleDebugShortcuts(kbState, kb))
        return;

    int prevTurnCount = m_gameLogic.GetCurrentTurnCount();
    m_turnManager.Update(dt, m_gameLogic, m_ai, m_logManager, gameContext.networkManager.IsConnected(), myPlayerType);
    LogTurnCompletionIfNeeded(prevTurnCount);

    if (UpdateMatchJudge(sceneController, gameContext, mouseState, mouseTracker, kb, myPlayerType))
        return;

    OnModeUpdate(dt, gameContext);
    m_gameLogic.Update(dt);
    m_field.Update(dt);
    m_knockbackManager.Update(dt);

    HandleJustLandedDice(gameContext, myPlayerType);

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
        bool isCtrlPressed = kbState.IsKeyDown(DirectX::Keyboard::Keys::LeftControl) ||
                             kbState.IsKeyDown(DirectX::Keyboard::Keys::RightControl);
        HandlePlayerTurnInput(gameContext, mouseState, mouseTracker, kb, kbState, screenWidth, screenHeight, isPlayer2,
                              myPlayerType, isCtrlPressed);
    }

    m_gameLogic.SetCursorPosition(m_movementController.GetCursorX(), m_movementController.GetCursorY());
}

bool GamePlaySceneBase::UpdateIntroPhases(float dt, GameContext& gameContext)
{
    if (!m_dropAnimator.IsFinished())
    {
        m_dropAnimator.Update(dt);
        if (m_dropAnimator.IsFinished())
        {
            SendHostWorldSync(gameContext);
        }
        return true;
    }

    if (!m_firstTurnController.IsDone())
    {
        m_firstTurnController.Update(dt, gameContext);

        std::wstring pendingLog;
        if (m_firstTurnController.ConsumePendingLog(pendingLog))
        {
            m_logManager.AddLog(pendingLog);
        }

        if (m_firstTurnController.ConsumeJustFinished())
        {
            PlayerType firstPlayer = m_firstTurnController.GetDecidedFirstPlayer();
            m_gameLogic.SetFirstTurnPlayer(firstPlayer);
            m_turnManager.Initialize(firstPlayer);
            m_hasClickedRollThisTurn = false;

            SendHostWorldSync(gameContext);
            TriggerTurnNotice(L"GAME START", GamePlayBaseConstants::GAME_START_NOTICE_DURATION);
        }
        return true;
    }

    return false;
}

bool GamePlaySceneBase::HandleDebugShortcuts(const DirectX::Keyboard::State& kbState,
                                             DirectX::Keyboard::KeyboardStateTracker& kb)
{
    bool isCtrlPressed = kbState.IsKeyDown(DirectX::Keyboard::Keys::LeftControl) ||
                         kbState.IsKeyDown(DirectX::Keyboard::Keys::RightControl);
    if (!isCtrlPressed || !m_judgeManager)
        return false;

    if (kb.IsKeyPressed(DirectX::Keyboard::Keys::W))
    {
        m_judgeManager->SetResult(GameJudgeManager::ResultState::Win);
        return true;
    }
    if (kb.IsKeyPressed(DirectX::Keyboard::Keys::M))
    {
        m_judgeManager->SetResult(GameJudgeManager::ResultState::Lose);
        return true;
    }
    return false;
}

bool GamePlaySceneBase::UpdateMatchJudge(Imase::ISceneController<SceneId>& sceneController, GameContext& gameContext,
                                         const DirectX::Mouse::State& mouseState,
                                         DirectX::Mouse::ButtonStateTracker& mouseTracker,
                                         DirectX::Keyboard::KeyboardStateTracker& kb, PlayerType myPlayerType)
{
    if (!m_judgeManager)
        return false;

    if (m_judgeManager->IsGameOver())
    {
        GameJudgeManager::Action action = m_judgeManager->Update(mouseState, mouseTracker, kb);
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

    if (!m_gameLogic.IsAnyPieceMoving() && !m_knockbackManager.IsAnyActive())
    {
        m_judgeManager->JudgeGame(m_gameLogic, myPlayerType, &m_logManager);
        return m_judgeManager->IsGameOver();
    }
    return false;
}

void GamePlaySceneBase::HandleJustLandedDice(GameContext& gameContext, PlayerType myPlayerType)
{
    int steps = m_gameLogic.GetJustLandedSteps();
    if (steps <= 0)
        return;

    if (m_gameLogic.GetCurrentTurn() == myPlayerType)
    {
        m_logManager.AddLogFormat(L"あなたがダイスを振り【%d】が出ました！", steps);

        if (gameContext.networkManager.IsConnected())
        {
            gameContext.networkManager.SendDiceResult(steps);
            SendHostWorldSync(gameContext);
        }
    }
    m_gameLogic.ClearJustLandedSteps();
}

void GamePlaySceneBase::HandleGlobalUIButtons(const DirectX::Mouse::State& mouseState,
                                              DirectX::Mouse::ButtonStateTracker& mouseTracker)
{
    if (m_logManager.IsButtonClicked(mouseTracker))
    {
        m_logManager.ToggleWindow();
        m_particleManager.SpawnClickParticles(static_cast<float>(mouseState.x), static_cast<float>(mouseState.y),
                                              GamePlayBaseConstants::LOG_BUTTON_CLICK_PARTICLE_COUNT);
    }
    else if (m_uiController.IsCameraBtnHovered())
    {
        m_cameraManager.ToggleView();
        m_particleManager.SpawnClickParticles(static_cast<float>(mouseState.x), static_cast<float>(mouseState.y),
                                              GamePlayBaseConstants::CAMERA_BUTTON_CLICK_PARTICLE_COUNT);
    }
}

void GamePlaySceneBase::HandlePlayerTurnInput(GameContext& gameContext, const DirectX::Mouse::State& mouseState,
                                              DirectX::Mouse::ButtonStateTracker& mouseTracker,
                                              DirectX::Keyboard::KeyboardStateTracker& kb,
                                              const DirectX::Keyboard::State& kbState, float screenWidth,
                                              float screenHeight, bool isPlayer2, PlayerType myPlayerType,
                                              bool isCtrlPressed)
{
    m_gameLogic.SetPlayerShield(myPlayerType, false);

    bool isLeftPressed = (mouseTracker.leftButton == DirectX::Mouse::ButtonStateTracker::PRESSED);
    bool isOverHudBtn =
        m_logManager.IsButtonHovered() || m_uiController.IsDiceCheckBtnHovered() || m_uiController.IsCameraBtnHovered();

    if (isLeftPressed && !isOverHudBtn)
    {
        m_particleManager.SpawnClickParticles(static_cast<float>(mouseState.x), static_cast<float>(mouseState.y),
                                              GamePlayBaseConstants::MOUSE_CLICK_PARTICLE_COUNT);
    }

    bool canRoll = (!m_gameLogic.IsWaitingForRoll() && !m_gameLogic.IsGameOver() && !m_hasClickedRollThisTurn &&
                    !m_movementController.HasMovedThisTurn());

    if (canRoll && (m_gameLogic.GetRemainingSteps() == 0) && m_uiController.IsRollButtonHovered() && isLeftPressed)
    {
        m_hasClickedRollThisTurn = true;
        m_gameLogic.StartTurn();
        ResetMoveState();
    }

    Vector3 rayOrigin, rayDir;
    m_cameraManager.ScreenPointToRay(mouseState.x, mouseState.y, screenWidth, screenHeight, rayOrigin, rayDir);

    int hoveredGridX = -1;
    int hoveredGridY = -1;
    m_field.RayToGrid(rayOrigin, rayDir, hoveredGridX, hoveredGridY);

    if (IsModeSelectingTarget())
    {
        if (isLeftPressed && !isOverHudBtn)
        {
            OnModeGridClicked(hoveredGridX, hoveredGridY, gameContext);
        }
    }
    else if (!m_gameLogic.IsAnyPieceMoving() && !m_gameLogic.IsWaitingForRoll())
    {
        int prevTurnCount = m_gameLogic.GetCurrentTurnCount();
        m_movementController.Update(mouseState, mouseTracker, kb, kbState, m_gameLogic, m_logManager, m_uiController,
                                    hoveredGridX, hoveredGridY, isPlayer2, myPlayerType, isCtrlPressed, &gameContext);
        LogTurnCompletionIfNeeded(prevTurnCount);
    }
}

void GamePlaySceneBase::LogTurnCompletionIfNeeded(int prevTurnCount)
{
    int nowTurnCount = m_gameLogic.GetCurrentTurnCount();
    if (nowTurnCount > prevTurnCount && !m_gameLogic.IsGameOver())
    {
        AddLog(L"【%d / %d手完了】陣地 青:%dマス vs 赤:%dマス", nowTurnCount, DiceBattleConstants::MAX_TURNS,
               m_gameLogic.GetPaintedTileCount(PlayerType::Player1),
               m_gameLogic.GetPaintedTileCount(PlayerType::Player2));
    }
}

// ============================================================================
// 描画処理
// ============================================================================
void GamePlaySceneBase::Render(GameContext& gameContext)
{
    ID3D11DeviceContext* context = gameContext.deviceResources.GetD3DDeviceContext();
    ID3D11Device* device = gameContext.deviceResources.GetD3DDevice();
    auto outputSize = gameContext.deviceResources.GetOutputSize();
    float screenWidth = static_cast<float>(outputSize.right - outputSize.left);
    float screenHeight = static_cast<float>(outputSize.bottom - outputSize.top);

    Matrix view = m_cameraManager.GetViewMatrix();
    Matrix proj = m_cameraManager.GetProjectionMatrix(screenWidth, screenHeight);

    // 1. 3D盤面・コマ・背景モデル描画
    ID3D11ShaderResourceView* rawFaceTextures[7] = {nullptr};
    for (int i = 1; i <= GamePlayBaseConstants::DICE_FACE_COUNT; ++i)
    {
        rawFaceTextures[i] = m_diceCountTextures[i].Get();
    }

    m_field.Render(context, gameContext.commonStates, view, proj, m_movementController.GetCursorX(),
                   m_movementController.GetCursorY(), m_movementController.GetSelectedX(),
                   m_movementController.GetSelectedY(), false, GetMovableTiles(), rawFaceTextures, -1, -1,
                   m_gameLogic.GetTileColors());
    m_gameLogic.Render(context, gameContext.commonStates, view, proj);

    bool isFirstTurnPhase = (!m_firstTurnController.IsDone() && m_dropAnimator.IsFinished());
    if (isFirstTurnPhase)
    {
        m_firstTurnController.Render3D(context, gameContext.commonStates, m_uiController.GetColorBatch(),
                                       m_uiController.GetColorEffect(), view, proj);
    }

    m_knockbackManager.Render(context, gameContext.commonStates, view, proj);
    m_environmentRenderer.Render(context, gameContext.commonStates, view, proj);

    if (isFirstTurnPhase)
    {
        m_firstTurnController.Render2D(gameContext, screenWidth);
        return;
    }

    // 2. モード固有UI・HUDボタン描画
    OnModeRender2D(context, screenWidth, screenHeight, gameContext);

    bool isGameOver = m_judgeManager ? m_judgeManager->IsGameOver() : false;
    bool isDiceViewerOpen = m_diceViewerController.IsOpen();
    bool isPlayer2 =
        (gameContext.networkManager.IsConnected() && gameContext.networkManager.GetAssignedPlayerType() == 2);
    PlayerType myPlayerType = isPlayer2 ? PlayerType::Player2 : PlayerType::Player1;
    bool isDraw = (m_judgeManager && m_judgeManager->GetResultState() == GameJudgeManager::ResultState::Draw);
    PlayerType winnerPlayer = m_gameLogic.GetWinner();

    m_uiController.Render(context, gameContext.commonStates, device, screenWidth, screenHeight,
                          m_gameLogic.GetCurrentTurn(), myPlayerType, m_gameLogic.IsWaitingForRoll(),
                          m_gameLogic.GetRemainingSteps(), isDiceViewerOpen, isGameOver, isDraw, winnerPlayer,
                          m_turnManager.GetNoticeText(), m_turnManager.GetNoticeTimer(), m_logManager.IsButtonHovered(),
                          m_logManager.GetButtonRect());

    // 3. 2Dパーティクル・ログウィンドウ・ターン通知・オーバーレイUI描画
    Matrix orthoProj = Matrix::CreateOrthographicOffCenter(0.0f, screenWidth, screenHeight, 0.0f, 0.0f, 1.0f);
    context->OMSetBlendState(gameContext.commonStates.AlphaBlend(), nullptr, 0xFFFFFFFF);
    context->OMSetDepthStencilState(gameContext.commonStates.DepthNone(), 0);
    context->RSSetState(gameContext.commonStates.CullNone());

    auto* colorEffect = m_uiController.GetColorEffect();
    colorEffect->SetWorld(Matrix::Identity);
    colorEffect->SetView(Matrix::Identity);
    colorEffect->SetProjection(orthoProj);
    context->IASetInputLayout(m_uiController.GetColorInputLayout());
    m_particleManager.Render(context, m_uiController.GetColorBatch(), colorEffect);

    m_logManager.Render(context, gameContext.commonStates, gameContext.debugRenderer, m_uiController.GetColorBatch(),
                        colorEffect, screenWidth, screenHeight, m_gameLogic.GetCurrentTurnCount(),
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