//--------------------------------------------------------------------------------------
// File: TurnManager.cpp
// 作成者: 福井爽太
// 概要: ターン切り替え判定・通知テロップタイマー・オフラインCPU手番実行・戦況ログ出力を行う管理クラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "TurnManager.h"
#include "GameLogManager.h"
#include <vector>

namespace
{
    struct PieceSnapshot
    {
        int x = -1;
        int y = -1;
        PlayerType owner = PlayerType::Player1;
        PieceType type = PieceType::Pawn;
        int topFace = 0;
    };

    std::vector<PieceSnapshot> CaptureBoardSnapshot(const DiceBattleGame& gameLogic)
    {
        std::vector<PieceSnapshot> list = {};
        for (const auto& p : gameLogic.GetPieces())
        {
            if (!p.isActive)
            {
                continue;
            }

            PieceSnapshot snap = {};
            snap.x = p.gridX;
            snap.y = p.gridY;
            snap.owner = p.owner;
            snap.type = p.type;
            snap.topFace = gameLogic.GetPieceTopFace(&p);
            list.push_back(snap);
        }
        return list;
    }

    std::wstring FormatPieceLabel(PieceType type, int topFace)
    {
        if (type == PieceType::King)
        {
            return L"王";
        }
        return L"コマ[" + std::to_wstring(topFace) + L"]";
    }

    bool FindMovedFromPiece(const std::vector<PieceSnapshot>& boardBefore, const std::vector<PieceSnapshot>& boardAfter,
                            PlayerType owner, PieceSnapshot& outMovedFrom)
    {
        for (const auto& before : boardBefore)
        {
            if (before.owner != owner)
            {
                continue;
            }

            bool stillThere = false;
            for (const auto& after : boardAfter)
            {
                if (after.owner == owner && after.x == before.x && after.y == before.y)
                {
                    stillThere = true;
                    break;
                }
            }
            if (!stillThere)
            {
                outMovedFrom = before;
                return true;
            }
        }
        return false;
    }

    bool FindMovedToPiece(const std::vector<PieceSnapshot>& boardBefore, const std::vector<PieceSnapshot>& boardAfter,
                          PlayerType owner, PieceSnapshot& outMovedTo)
    {
        for (const auto& after : boardAfter)
        {
            if (after.owner != owner)
            {
                continue;
            }

            bool wasThere = false;
            for (const auto& before : boardBefore)
            {
                if (before.owner == owner && before.x == after.x && before.y == after.y)
                {
                    wasThere = true;
                    break;
                }
            }
            if (!wasThere)
            {
                outMovedTo = after;
                return true;
            }
        }
        return false;
    }

    bool FindPieceAt(const std::vector<PieceSnapshot>& snapshot, PlayerType owner, int x, int y,
                     PieceSnapshot& outFound)
    {
        for (const auto& item : snapshot)
        {
            if (item.owner == owner && item.x == x && item.y == y)
            {
                outFound = item;
                return true;
            }
        }
        return false;
    }

    void LogAIMoveDiff(const std::vector<PieceSnapshot>& boardBefore, const std::vector<PieceSnapshot>& boardAfter,
                       int stepsAfter, GameLogManager& logManager)
    {
        PieceSnapshot movedFrom = {};
        PieceSnapshot movedTo = {};
        PieceSnapshot defeatedPlayerPiece = {};

        const bool foundFrom = FindMovedFromPiece(boardBefore, boardAfter, PlayerType::Player2, movedFrom);
        const bool foundTo = FindMovedToPiece(boardBefore, boardAfter, PlayerType::Player2, movedTo);
        const bool foundDefeatedPlayer =
            foundTo && FindPieceAt(boardBefore, PlayerType::Player1, movedTo.x, movedTo.y, defeatedPlayerPiece);

        if (foundFrom && foundTo)
        {
            const std::wstring pieceLabel = FormatPieceLabel(movedTo.type, movedTo.topFace);

            if (foundDefeatedPlayer)
            {
                const std::wstring targetLabel =
                    L"あなたの" + FormatPieceLabel(defeatedPlayerPiece.type, defeatedPlayerPiece.topFace);

                logManager.AddLogFormat(L"あいての%sが (%d,%d) -> (%d,%d) で%sを撃破！", pieceLabel.c_str(),
                                        movedFrom.x, movedFrom.y, movedTo.x, movedTo.y, targetLabel.c_str());
            }
            else
            {
                logManager.AddLogFormat(L"あいてが%sを (%d,%d) -> (%d,%d) へ移動（残り%d歩）", pieceLabel.c_str(),
                                        movedFrom.x, movedFrom.y, movedTo.x, movedTo.y, stepsAfter);
            }
        }
        else if (foundFrom && !foundTo)
        {
            const std::wstring pieceLabel = FormatPieceLabel(movedFrom.type, movedFrom.topFace);
            logManager.AddLogFormat(L"あいての%sが攻撃を仕掛けたが返り討ちに遭い消滅！", pieceLabel.c_str());
        }
        else
        {
            logManager.AddLogFormat(L"あいてがコマを移動しました（残り%d歩）", stepsAfter);
        }
    }
}

void TurnManager::Initialize(PlayerType initialTurn, int initialTurnCount)
{
    m_previousTurn = initialTurn;
    m_lastKnownSteps = 0;
    m_lastKnownTurnCount = initialTurnCount;
    m_noticeText = L"";
    m_noticeTimer = 0.0f;
}

void TurnManager::TriggerNotice(const std::wstring& text, float duration, GameLogManager* logManager)
{
    m_noticeText = text;
    m_noticeMaxTime = duration;
    m_noticeTimer = duration;

    if (logManager)
    {
        logManager->AddLog(text.c_str());
    }
}

void TurnManager::UpdateNoticeTimer(float dt)
{
    if (m_noticeTimer > 0.0f)
    {
        m_noticeTimer -= dt;
        if (m_noticeTimer < 0.0f)
        {
            m_noticeTimer = 0.0f;
        }
    }
}

bool TurnManager::HasTurnChanged(PlayerType currentTurn)
{
    if (currentTurn != m_previousTurn)
    {
        m_previousTurn = currentTurn;
        return true;
    }
    return false;
}

void TurnManager::UpdateOfflineAITurn(float dt, DiceBattleGame& gameLogic, DiceBattleAI& ai, GameLogManager& logManager)
{
    gameLogic.SetPlayerShield(PlayerType::Player2, false);

    const int stepsBefore = gameLogic.GetRemainingSteps();
    const std::vector<PieceSnapshot> boardBefore = CaptureBoardSnapshot(gameLogic);

    ai.Update(gameLogic, dt);

    const int stepsAfter = gameLogic.GetRemainingSteps();
    m_lastKnownSteps = stepsAfter;

    if (stepsAfter < stepsBefore && stepsBefore > 0)
    {
        const std::vector<PieceSnapshot> boardAfter = CaptureBoardSnapshot(gameLogic);
        LogAIMoveDiff(boardBefore, boardAfter, stepsAfter, logManager);
    }
}

void TurnManager::LogTurnCompletionIfNeeded(const DiceBattleGame& gameLogic, GameLogManager& logManager)
{
    const int nowTurnCount = gameLogic.GetCurrentTurnCount();
    if (nowTurnCount > m_lastKnownTurnCount && !gameLogic.IsGameOver())
    {
        logManager.AddLogFormat(L"【%d / %d手完了】陣地 青:%dマス vs 赤:%dマス", nowTurnCount,
                                DiceBattleConstants::MAX_TURNS, gameLogic.GetPaintedTileCount(PlayerType::Player1),
                                gameLogic.GetPaintedTileCount(PlayerType::Player2));
    }
    m_lastKnownTurnCount = nowTurnCount;
}

void TurnManager::Update(float dt, DiceBattleGame& gameLogic, DiceBattleAI& ai, GameLogManager& logManager,
                         bool isNetworkConnected, PlayerType myPlayerType)
{
    UpdateNoticeTimer(dt);

    const PlayerType currentTurn = gameLogic.GetCurrentTurn();
    if (HasTurnChanged(currentTurn))
    {
        m_lastKnownSteps = 0;
        const std::wstring notice = (currentTurn == myPlayerType) ? L"あなたのターン" : L"あいてのターン";
        TriggerNotice(notice, TurnManagerConstants::DEFAULT_NOTICE_DURATION, &logManager);
    }

    const int currentSteps = gameLogic.GetRemainingSteps();
    if (!isNetworkConnected && m_lastKnownSteps == 0 && currentSteps > 0)
    {
        if (currentTurn == PlayerType::Player2)
        {
            logManager.AddLogFormat(L"あいてがダイスを振り【%d】が出ました", currentSteps);
        }
    }
    m_lastKnownSteps = currentSteps;

    if (!isNetworkConnected && currentTurn == PlayerType::Player2)
    {
        UpdateOfflineAITurn(dt, gameLogic, ai, logManager);
    }

    // ターン手数が進行した瞬間の戦況ログ出力
    LogTurnCompletionIfNeeded(gameLogic, logManager);
}