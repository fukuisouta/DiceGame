//--------------------------------------------------------------------------------------
// File: PieceMovementController.cpp
// 作成者: 福井爽太
// 概要: プレイヤーのコマ選択・移動可能マス判定・方向入力・移動実行およびログ出力を制御するクラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "PieceMovementController.h"
#include <algorithm>
#include "GameContext.h"
#include "GameLogManager.h"
#include "GamePlaySceneBase.h"
#include "GamePlayUIController.h"

namespace MovementStyleConstants
{
    constexpr float SHIELD_NOTICE_DURATION = 1.2f; // 守護発動時メッセージの表示時間（秒）
}

void PieceMovementController::Reset()
{
    m_hasMovedThisTurn = false;
    m_selectedX = m_selectedY = m_cursorX = m_cursorY = MovementConstants::UNSELECTED_INDEX;
}

std::vector<MovableTileInfo> PieceMovementController::GetMovableTiles(const DiceBattleGame& gameLogic) const
{
    return MovableTileCalculator::Calculate(m_selectedX, m_selectedY, gameLogic.GetRemainingSteps(),
                                            gameLogic.IsWaitingForRoll(), gameLogic);
}

bool PieceMovementController::IsTileMovable(int targetX, int targetY, const DiceBattleGame& gameLogic) const
{
    const auto validTiles = GetMovableTiles(gameLogic);
    return std::any_of(validTiles.begin(), validTiles.end(),
                       [targetX, targetY](const auto& t) { return t.gridX == targetX && t.gridY == targetY; });
}

void PieceMovementController::HandleShieldBlock(DiceBattleGame& gameLogic, GameLogManager& logManager,
                                                std::wstring& outNoticeText, float& outNoticeTimer) const
{
    const int remaining = (std::max)(0, gameLogic.GetRemainingSteps() - 1);
    gameLogic.SetRemainingSteps(remaining);
    if (remaining == 0)
    {
        gameLogic.ForceEndTurn();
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
        gameContext && gameContext->networkManager.IsConnected() &&
        (gameContext->networkManager.GetAssignedPlayerType() == MovementConstants::PLAYER_ROLE_GUEST);
    const PlayerType myPlayerType = isPlayer2 ? PlayerType::Player2 : PlayerType::Player1;
    const bool isMyAction = (currentTurn == myPlayerType);

    const wchar_t* actor = isMyAction ? L"あなた" : L"あいて";
    const wchar_t* targetName = isMyAction ? L"あいて" : L"あなた";

    // 移動後に転がって出目が変わる場合に対応（返り討ち消滅時は移動前の出目を使用）
    const BoardPiece* movedPieceAfter = gameLogic.GetPieceAt(toX, toY);
    const int afterFace = movedPieceAfter ? gameLogic.GetPieceTopFace(movedPieceAfter) : atkFace;

    const std::wstring atkLabel = atkIsKing ? L"王" : (L"コマ[" + std::to_wstring(afterFace) + L"]");
    const std::wstring defLabel = defIsKing ? L"王" : (L"コマ[" + std::to_wstring(defFace) + L"]");

    if (!hadEnemyAtTarget)
    {
        logManager.AddLogFormat(L"%sが%sを (%d,%d) → (%d,%d) へ移動（残り%d歩）", actor, atkLabel.c_str(), fromX, fromY,
                                toX, toY, gameLogic.GetRemainingSteps());
    }
    else if (movedPieceAfter && movedPieceAfter->owner == currentTurn)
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

bool PieceMovementController::ExecuteMove(int fromX, int fromY, int toX, int toY, bool isNetworkReceived,
                                          DiceBattleGame& gameLogic, GameLogManager& logManager,
                                          GameContext* gameContext, std::wstring& outNoticeText, float& outNoticeTimer)
{
    const PlayerType currentTurn = gameLogic.GetCurrentTurn();
    const BoardPiece* attacker = gameLogic.GetPieceAt(fromX, fromY);
    const BoardPiece* target = gameLogic.GetPieceAt(toX, toY);

    const int atkFace = gameLogic.GetPieceTopFace(attacker);
    const int defFace = gameLogic.GetPieceTopFace(target);
    const bool atkIsKing = (attacker && attacker->type == PieceType::King);
    const bool defIsKing = (target && target->type == PieceType::King);
    const bool hadEnemyAtTarget = (target && target->owner != currentTurn);

    if (hadEnemyAtTarget && gameLogic.IsPlayerShielded(target->owner))
    {
        HandleShieldBlock(gameLogic, logManager, outNoticeText, outNoticeTimer);
        return false;
    }

    if (!gameLogic.MovePiece(fromX, fromY, toX, toY))
    {
        return false;
    }

    if (!isNetworkReceived)
    {
        m_hasMovedThisTurn = true;
    }
    m_selectedX = m_cursorX = toX;
    m_selectedY = m_cursorY = toY;

    LogMoveResult(fromX, fromY, toX, toY, currentTurn, hadEnemyAtTarget, atkIsKing, defIsKing, atkFace, defFace,
                  gameLogic, logManager, gameContext);

    if (!isNetworkReceived && gameContext && gameContext->networkManager.IsConnected())
    {
        gameContext->networkManager.SendMovePiece(fromX, fromY, toX, toY);
    }
    return true;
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

    const bool isLeftPressed = (mouseTracker.leftButton == DirectX::Mouse::ButtonStateTracker::PRESSED);
    const bool isOverHudBtn =
        logManager.IsButtonHovered() || uiController.IsDiceCheckBtnHovered() || uiController.IsCameraBtnHovered();

    // HUDボタン以外のクリック時にマウス位置へクリックパーティクルを発生
    if (isLeftPressed && !isOverHudBtn)
    {
        particleManager.SpawnClickParticles(static_cast<float>(mouseState.x), static_cast<float>(mouseState.y),
                                            GamePlayBaseConstants::MOUSE_CLICK_PARTICLE_COUNT);
    }

    // ダイス未投擲状態かつロールボタン押下時にダイスロールを開始
    const bool canRoll = !gameLogic.IsWaitingForRoll() && !gameLogic.IsGameOver() && !hasClickedRollThisTurn &&
                         !HasMovedThisTurn() && (gameLogic.GetRemainingSteps() == 0);
    if (canRoll && uiController.IsRollButtonHovered() && isLeftPressed)
    {
        hasClickedRollThisTurn = true;
        gameLogic.StartTurn();
        Reset();
    }

    // スクリーン座標から盤面グリッド座標をレイキャスト判定
    DirectX::SimpleMath::Vector3 rayOrigin = DirectX::SimpleMath::Vector3::Zero;
    DirectX::SimpleMath::Vector3 rayDir = DirectX::SimpleMath::Vector3::Zero;
    cameraManager.ScreenPointToRay(mouseState.x, mouseState.y, screenWidth, screenHeight, rayOrigin, rayDir);
    int hoveredGridX = MovementConstants::UNSELECTED_INDEX;
    int hoveredGridY = MovementConstants::UNSELECTED_INDEX;
    field.RayToGrid(rayOrigin, rayDir, hoveredGridX, hoveredGridY);

    // モード固有の対象選択中なら専用コールバックへ渡し、通常時ならコマ移動入力を更新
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
        m_cursorX = m_selectedX = hoveredGridX;
        m_cursorY = m_selectedY = hoveredGridY;
    }
    else if (m_selectedX != MovementConstants::UNSELECTED_INDEX && IsTileMovable(hoveredGridX, hoveredGridY, gameLogic))
    {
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
    outMoveDx = outMoveDy = 0;
    const int sign = isClient ? -1 : 1; // 2P(ゲスト)側はカメラが180度回転しているため方向符号を反転

    if (mouseTracker.leftButton == DirectX::Mouse::ButtonStateTracker::PRESSED)
    {
        if (uiController.IsUpHovered())
        {
            outMoveDy = -1 * sign;
        }
        else if (uiController.IsDownHovered())
        {
            outMoveDy = 1 * sign;
        }
        else if (uiController.IsLeftHovered())
        {
            outMoveDx = 1 * sign;
        }
        else if (uiController.IsRightHovered())
        {
            outMoveDx = -1 * sign;
        }
    }

    if (!isCtrlPressed && outMoveDx == 0 && outMoveDy == 0)
    {
        using Keys = DirectX::Keyboard::Keys;
        if (kbTracker.IsKeyPressed(Keys::Up) || kbTracker.IsKeyPressed(Keys::W))
        {
            outMoveDy = -1 * sign;
        }
        else if (kbTracker.IsKeyPressed(Keys::Down) || kbTracker.IsKeyPressed(Keys::S))
        {
            outMoveDy = 1 * sign;
        }
        else if (kbTracker.IsKeyPressed(Keys::Left) || kbTracker.IsKeyPressed(Keys::A))
        {
            outMoveDx = 1 * sign;
        }
        else if (kbTracker.IsKeyPressed(Keys::Right) || kbTracker.IsKeyPressed(Keys::D))
        {
            outMoveDx = -1 * sign;
        }
    }
}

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

    const bool canControl = (gameLogic.GetCurrentTurn() == myPlayerType) && !gameLogic.IsWaitingForRoll() &&
                            (gameLogic.GetRemainingSteps() > 0) && !gameLogic.IsAnyPieceMoving();
    if (!canControl || logManager.IsButtonHovered() || uiController.IsDiceCheckBtnHovered())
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

    if (kbTracker.IsKeyPressed(DirectX::Keyboard::Keys::Escape))
    {
        Reset();
    }
    else if (gameLogic.GetRemainingSteps() <= 0)
    {
        m_selectedX = m_selectedY = m_cursorX = m_cursorY = MovementConstants::UNSELECTED_INDEX;
    }
}