//--------------------------------------------------------------------------------------
// File: PieceMovementController.cpp
// 作成者: 福井爽太
// 概要: プレイヤーのコマ選択・移動可能マス判定・方向入力・移動実行およびログ出力を制御するクラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "PieceMovementController.h"
#include "GameLogManager.h"
#include "GamePlayUIController.h"
#include "GameContext.h"
#include "GamePlaySceneBase.h"

// 移動制御スタイル定数定義
namespace MovementStyleConstants
{
    constexpr float SHIELD_NOTICE_DURATION = 1.2f; // 守護発動時メッセージの表示時間（秒）
    constexpr int DIRECTION_FORWARD = 1;           // 通常進行方向
    constexpr int DIRECTION_BACKWARD = -1;         // 反転進行方向
}

// 選択状態のリセット
void PieceMovementController::Reset()
{
    m_hasMovedThisTurn = false;
    m_selectedX = MovementConstants::UNSELECTED_INDEX;
    m_selectedY = MovementConstants::UNSELECTED_INDEX;
    m_cursorX = MovementConstants::UNSELECTED_INDEX;
    m_cursorY = MovementConstants::UNSELECTED_INDEX;
}

// 移動可能タイルの取得
std::vector<MovableTileInfo> PieceMovementController::GetMovableTiles(const DiceBattleGame& gameLogic) const
{
    return MovableTileCalculator::Calculate(m_selectedX, m_selectedY, gameLogic.GetRemainingSteps(),
                                            gameLogic.IsWaitingForRoll(), gameLogic);
}

bool PieceMovementController::IsTileMovable(int targetX, int targetY, const DiceBattleGame& gameLogic) const
{
    const std::vector<MovableTileInfo> validTiles = GetMovableTiles(gameLogic);
    for (const auto& tile : validTiles)
    {
        if (tile.gridX == targetX && tile.gridY == targetY)
        {
            return true;
        }
    }
    return false;
}

void PieceMovementController::HandleShieldBlock(DiceBattleGame& gameLogic, GameLogManager& logManager,
                                                std::wstring& outNoticeText, float& outNoticeTimer) const
{
    const int remaining = gameLogic.GetRemainingSteps() - 1;
    if (remaining <= 0)
    {
        gameLogic.SetRemainingSteps(0);
        gameLogic.ForceEndTurn();
    }
    else
    {
        gameLogic.SetRemainingSteps(remaining);
    }

    outNoticeText = L"相手の「守護」により防がれた";
    outNoticeTimer = MovementStyleConstants::SHIELD_NOTICE_DURATION;
    logManager.AddLog(outNoticeText);
}

void PieceMovementController::LogMoveResult(int fromX, int fromY, int toX, int toY, PlayerType currentTurn,
                                            bool hadEnemyAtTarget, bool atkIsKing, bool defIsKing, int atkFace,
                                            int defFace, const DiceBattleGame& gameLogic, GameLogManager& logManager,
                                            const GameContext* gameContext) const
{
    const bool isPlayer2 =
        (gameContext && gameContext->networkManager.IsConnected() &&
         gameContext->networkManager.GetAssignedPlayerType() == MovementConstants::PLAYER_ROLE_GUEST);
    const PlayerType myPlayerType = isPlayer2 ? PlayerType::Player2 : PlayerType::Player1;

    const wchar_t* actor = (currentTurn == myPlayerType) ? L"あなた" : L"あいて";
    const wchar_t* targetName = (currentTurn == myPlayerType) ? L"あいて" : L"あなた";

    // 移動後のコマを取得（転がって出目が変わる場合に対応。返り討ち時はnullptrになる）
    const BoardPiece* movedPieceAfter = gameLogic.GetPieceAt(toX, toY);
    const int afterFace = movedPieceAfter ? gameLogic.GetPieceTopFace(movedPieceAfter) : atkFace;

    const std::wstring atkLabel = atkIsKing ? L"王" : (L"コマ[" + std::to_wstring(afterFace) + L"]");
    const std::wstring defLabel = defIsKing ? L"王" : (L"コマ[" + std::to_wstring(defFace) + L"]");
    const int remainingSteps = gameLogic.GetRemainingSteps();

    if (hadEnemyAtTarget)
    {
        if (movedPieceAfter != nullptr && movedPieceAfter->owner == currentTurn)
        {
            logManager.AddLogFormat(L"%sの%sが (%d,%d)→(%d,%d) で%sの%sを撃破！", actor, atkLabel.c_str(), fromX, fromY,
                                    toX, toY, targetName, defLabel.c_str());
        }
        else
        {
            logManager.AddLogFormat(L"%sの%sが (%d,%d)→(%d,%d) で%sの%sに返り討ちに遭った！", actor, atkLabel.c_str(),
                                    fromX, fromY, toX, toY, targetName, defLabel.c_str());
        }
    }
    else
    {
        logManager.AddLogFormat(L"%sが%sを (%d,%d) → (%d,%d) へ移動（残り%d歩）", actor, atkLabel.c_str(), fromX, fromY,
                                toX, toY, remainingSteps);
    }
}

// 移動処理の実行
bool PieceMovementController::ExecuteMove(int fromX, int fromY, int toX, int toY, bool isNetworkReceived,
                                          DiceBattleGame& gameLogic, GameLogManager& logManager,
                                          GameContext* gameContext, std::wstring& outNoticeText, float& outNoticeTimer)
{
    const PlayerType currentTurn = gameLogic.GetCurrentTurn();

    const BoardPiece* attackerPiece = gameLogic.GetPieceAt(fromX, fromY);
    const BoardPiece* targetPiece = gameLogic.GetPieceAt(toX, toY);

    const int atkFace = gameLogic.GetPieceTopFace(attackerPiece);
    const int defFace = gameLogic.GetPieceTopFace(targetPiece);
    const bool atkIsKing = (attackerPiece && attackerPiece->type == PieceType::King);
    const bool defIsKing = (targetPiece && targetPiece->type == PieceType::King);

    const bool hadEnemyAtTarget = (targetPiece != nullptr && targetPiece->owner != currentTurn);

    if (hadEnemyAtTarget && gameLogic.IsPlayerShielded(targetPiece->owner))
    {
        HandleShieldBlock(gameLogic, logManager, outNoticeText, outNoticeTimer);
        return false;
    }

    if (gameLogic.MovePiece(fromX, fromY, toX, toY))
    {
        if (!isNetworkReceived)
        {
            m_hasMovedThisTurn = true;
        }
        m_selectedX = toX;
        m_selectedY = toY;
        m_cursorX = toX;
        m_cursorY = toY;

        LogMoveResult(fromX, fromY, toX, toY, currentTurn, hadEnemyAtTarget, atkIsKing, defIsKing, atkFace, defFace,
                      gameLogic, logManager, gameContext);

        if (!isNetworkReceived && gameContext && gameContext->networkManager.IsConnected())
        {
            gameContext->networkManager.SendMovePiece(fromX, fromY, toX, toY);
        }

        return true;
    }

    return false;
}

void PieceMovementController::UpdateTurnInput(
    GameContext& gameContext, const DirectX::Mouse::State& mouseState,
    const DirectX::Mouse::ButtonStateTracker& mouseTracker, const DirectX::Keyboard::KeyboardStateTracker& kbTracker,
    const DirectX::Keyboard::State& kbState, float screenWidth, float screenHeight, bool isPlayer2,
    PlayerType myPlayerType, DiceBattleGame& gameLogic, GameLogManager& logManager,
    const GamePlayUIController& uiController, const CameraManager& cameraManager, const GridField& field,
    ParticleManager& particleManager, bool& hasClickedRollThisTurn, bool isModeSelectingTarget,
    const std::function<void(int, int)>& onModeGridClicked)
{
    if (gameLogic.GetCurrentTurn() != myPlayerType)
    {
        hasClickedRollThisTurn = false;
        return;
    }

    gameLogic.SetPlayerShield(myPlayerType, false);

    const bool isLeftPressed = (mouseTracker.leftButton == DirectX::Mouse::ButtonStateTracker::PRESSED);
    const bool isOverHudBtn =
        logManager.IsButtonHovered() || uiController.IsDiceCheckBtnHovered() || uiController.IsCameraBtnHovered();

    if (isLeftPressed && !isOverHudBtn)
    {
        particleManager.SpawnClickParticles(static_cast<float>(mouseState.x), static_cast<float>(mouseState.y),
                                            GamePlayBaseConstants::MOUSE_CLICK_PARTICLE_COUNT);
    }

    const bool canRoll =
        (!gameLogic.IsWaitingForRoll() && !gameLogic.IsGameOver() && !hasClickedRollThisTurn && !HasMovedThisTurn());

    if (canRoll && (gameLogic.GetRemainingSteps() == 0) && uiController.IsRollButtonHovered() && isLeftPressed)
    {
        hasClickedRollThisTurn = true;
        gameLogic.StartTurn();
        Reset();
    }

    DirectX::SimpleMath::Vector3 rayOrigin = DirectX::SimpleMath::Vector3::Zero;
    DirectX::SimpleMath::Vector3 rayDir = DirectX::SimpleMath::Vector3::Zero;
    cameraManager.ScreenPointToRay(mouseState.x, mouseState.y, screenWidth, screenHeight, rayOrigin, rayDir);

    int hoveredGridX = MovementConstants::UNSELECTED_INDEX;
    int hoveredGridY = MovementConstants::UNSELECTED_INDEX;
    field.RayToGrid(rayOrigin, rayDir, hoveredGridX, hoveredGridY);

    if (isModeSelectingTarget)
    {
        if (isLeftPressed && !isOverHudBtn && onModeGridClicked)
        {
            onModeGridClicked(hoveredGridX, hoveredGridY);
        }
    }
    else if (!gameLogic.IsAnyPieceMoving() && !gameLogic.IsWaitingForRoll())
    {
        const bool isCtrlPressed = kbState.IsKeyDown(DirectX::Keyboard::Keys::LeftControl) ||
                                   kbState.IsKeyDown(DirectX::Keyboard::Keys::RightControl);
        Update(mouseState, mouseTracker, kbTracker, kbState, gameLogic, logManager, uiController, hoveredGridX,
               hoveredGridY, isPlayer2, myPlayerType, isCtrlPressed, &gameContext);
    }
}

void PieceMovementController::HandleBoardClick(int hoveredGridX, int hoveredGridY, PlayerType myPlayerType,
                                               DiceBattleGame& gameLogic, GameLogManager& logManager,
                                               GameContext* gameContext)
{
    if (hoveredGridX < 0 || hoveredGridX >= DiceBattleGame::BOARD_WIDTH || hoveredGridY < 0 ||
        hoveredGridY >= DiceBattleGame::BOARD_HEIGHT)
    {
        return;
    }

    const BoardPiece* piece = gameLogic.GetPieceAt(hoveredGridX, hoveredGridY);
    if (piece && piece->owner == myPlayerType)
    {
        // 自分のコマをクリックした場合は選択対象を切り替え
        m_cursorX = hoveredGridX;
        m_cursorY = hoveredGridY;
        m_selectedX = hoveredGridX;
        m_selectedY = hoveredGridY;
    }
    else if (m_selectedX != MovementConstants::UNSELECTED_INDEX && IsTileMovable(hoveredGridX, hoveredGridY, gameLogic))
    {
        // 空きマスまたは敵コマをクリックした場合、移動可能マスに含まれていれば移動実行（王のワープ等）
        std::wstring noticeText = {};
        float noticeTimer = 0.0f;
        ExecuteMove(m_selectedX, m_selectedY, hoveredGridX, hoveredGridY, false, gameLogic, logManager, gameContext,
                    noticeText, noticeTimer);
    }
}

void PieceMovementController::GetDirectionalInput(const DirectX::Mouse::ButtonStateTracker& mouseTracker,
                                                  const DirectX::Keyboard::KeyboardStateTracker& kbTracker,
                                                  const GamePlayUIController& uiController, bool isClient,
                                                  bool isCtrlPressed, int& outMoveDx, int& outMoveDy) const
{
    outMoveDx = 0;
    outMoveDy = 0;

    if (mouseTracker.leftButton == DirectX::Mouse::ButtonStateTracker::PRESSED)
    {
        if (uiController.IsUpHovered())
        {
            outMoveDy =
                isClient ? MovementStyleConstants::DIRECTION_FORWARD : MovementStyleConstants::DIRECTION_BACKWARD;
        }
        if (uiController.IsDownHovered())
        {
            outMoveDy =
                isClient ? MovementStyleConstants::DIRECTION_BACKWARD : MovementStyleConstants::DIRECTION_FORWARD;
        }
        if (uiController.IsLeftHovered())
        {
            outMoveDx =
                isClient ? MovementStyleConstants::DIRECTION_BACKWARD : MovementStyleConstants::DIRECTION_FORWARD;
        }
        if (uiController.IsRightHovered())
        {
            outMoveDx =
                isClient ? MovementStyleConstants::DIRECTION_FORWARD : MovementStyleConstants::DIRECTION_BACKWARD;
        }
    }

    if (!isCtrlPressed && outMoveDx == 0 && outMoveDy == 0)
    {
        if (kbTracker.IsKeyPressed(DirectX::Keyboard::Keys::Up) || kbTracker.IsKeyPressed(DirectX::Keyboard::Keys::W))
        {
            outMoveDy =
                isClient ? MovementStyleConstants::DIRECTION_FORWARD : MovementStyleConstants::DIRECTION_BACKWARD;
        }
        else if (kbTracker.IsKeyPressed(DirectX::Keyboard::Keys::Down) ||
                 kbTracker.IsKeyPressed(DirectX::Keyboard::Keys::S))
        {
            outMoveDy =
                isClient ? MovementStyleConstants::DIRECTION_BACKWARD : MovementStyleConstants::DIRECTION_FORWARD;
        }
        else if (kbTracker.IsKeyPressed(DirectX::Keyboard::Keys::Left) ||
                 kbTracker.IsKeyPressed(DirectX::Keyboard::Keys::A))
        {
            outMoveDx =
                isClient ? MovementStyleConstants::DIRECTION_BACKWARD : MovementStyleConstants::DIRECTION_FORWARD;
        }
        else if (kbTracker.IsKeyPressed(DirectX::Keyboard::Keys::Right) ||
                 kbTracker.IsKeyPressed(DirectX::Keyboard::Keys::D))
        {
            outMoveDx =
                isClient ? MovementStyleConstants::DIRECTION_FORWARD : MovementStyleConstants::DIRECTION_BACKWARD;
        }
    }
}

// フレーム入力更新
void PieceMovementController::Update(const DirectX::Mouse::State& mouseState,
                                     const DirectX::Mouse::ButtonStateTracker& mouseTracker,
                                     const DirectX::Keyboard::KeyboardStateTracker& kbTracker,
                                     const DirectX::Keyboard::State& kbState, DiceBattleGame& gameLogic,
                                     GameLogManager& logManager, const GamePlayUIController& uiController,
                                     int hoveredGridX, int hoveredGridY, bool isClient, PlayerType myPlayerType,
                                     bool isCtrlPressed, GameContext* gameContext)
{
    (void)mouseState;
    (void)kbState;

    // 自分の手番でない、またはコマ移動アニメ中・ダイス回転中は連打入力を完全に無視
    if (gameLogic.GetCurrentTurn() != myPlayerType)
    {
        return;
    }

    const bool canControlPiece =
        !gameLogic.IsWaitingForRoll() && (gameLogic.GetRemainingSteps() > 0) && !gameLogic.IsAnyPieceMoving();

    if (!canControlPiece || logManager.IsButtonHovered() || uiController.IsDiceCheckBtnHovered())
    {
        return;
    }

    const bool isBoardClick = (mouseTracker.leftButton == DirectX::Mouse::ButtonStateTracker::PRESSED) &&
                              !uiController.IsRollButtonHovered() && !uiController.IsUpHovered() &&
                              !uiController.IsDownHovered() && !uiController.IsLeftHovered() &&
                              !uiController.IsRightHovered();
    if (isBoardClick)
    {
        HandleBoardClick(hoveredGridX, hoveredGridY, myPlayerType, gameLogic, logManager, gameContext);
    }

    int moveDx = 0;
    int moveDy = 0;
    GetDirectionalInput(mouseTracker, kbTracker, uiController, isClient, isCtrlPressed, moveDx, moveDy);

    if (m_selectedX != MovementConstants::UNSELECTED_INDEX && (moveDx != 0 || moveDy != 0))
    {
        const int targetX = m_selectedX + moveDx;
        const int targetY = m_selectedY + moveDy;

        if (IsTileMovable(targetX, targetY, gameLogic))
        {
            std::wstring noticeText = {};
            float noticeTimer = 0.0f;
            ExecuteMove(m_selectedX, m_selectedY, targetX, targetY, false, gameLogic, logManager, gameContext,
                        noticeText, noticeTimer);
        }
    }

    if (kbTracker.IsKeyPressed(DirectX::Keyboard::Keys::Escape) || gameLogic.GetRemainingSteps() <= 0)
    {
        Reset();
    }
}