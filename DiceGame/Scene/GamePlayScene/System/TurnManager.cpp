//--------------------------------------------------------------------------------------
// File: TurnManager.cpp
// 作成者: 福井爽太
// 概要: ターン切り替え判定・通知テロップタイマー・オフラインCPU手番実行・戦況ログ出力を行う管理クラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "TurnManager.h"
#include <algorithm>
#include <vector>
#include "GameLogManager.h"

// ============================================================================
// AI行動ログ差分検出ヘルパー
// ============================================================================
namespace
{
    // AI行動ログの差分検出用コマ状態スナップショット
    struct PieceSnapshot
    {
        int x = -1;                             // 格子X座標
        int y = -1;                             // 格子Y座標
        PlayerType owner = PlayerType::Player1; // 所有プレイヤー
        PieceType type = PieceType::Pawn;       // コマ種別
        int topFace = 0;                        // 上面出目
    };

    // 現在の盤面上に生存している全コマの座標・所有者・種別・上面出目をスナップショットとして取得する
    std::vector<PieceSnapshot> CaptureBoardSnapshot(const DiceBattleGame& gameLogic)
    {
        std::vector<PieceSnapshot> list = {};
        for (const auto& p : gameLogic.GetPieces())
        {
            if (p.isActive)
            {
                list.push_back({p.gridX, p.gridY, p.owner, p.type, gameLogic.GetPieceTopFace(&p)});
            }
        }
        return list;
    }

    // コマ種別と出目からログ表示用のラベル文字列（「王」または「コマ[出目]」）を生成する
    std::wstring FormatPieceLabel(PieceType type, int topFace)
    {
        return (type == PieceType::King) ? L"王" : (L"コマ[" + std::to_wstring(topFace) + L"]");
    }

    // スナップショット内から指定陣営・指定座標に一致するコマを検索し、見つかれば outFound へ格納する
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

    // 移動前後のスナップショットを比較し、相手(2P)の移動・撃破・返り討ち消滅を判別してログ出力する
    void LogAIMoveDiff(const std::vector<PieceSnapshot>& boardBefore, const std::vector<PieceSnapshot>& boardAfter,
                       int stepsAfter, GameLogManager& logManager)
    {
        PieceSnapshot movedFrom = {};
        PieceSnapshot movedTo = {};
        PieceSnapshot defeatedPlayer = {};
        PieceSnapshot dummy = {};

        // 移動前に存在し移動後に同座標から消えた自コマを「移動元」、移動後に新たに出現した自コマを「移動先」と特定
        for (const auto& b : boardBefore)
        {
            if (b.owner == PlayerType::Player2 && !FindPieceAt(boardAfter, PlayerType::Player2, b.x, b.y, dummy))
            {
                movedFrom = b;
                break;
            }
        }
        for (const auto& a : boardAfter)
        {
            if (a.owner == PlayerType::Player2 && !FindPieceAt(boardBefore, PlayerType::Player2, a.x, a.y, dummy))
            {
                movedTo = a;
                break;
            }
        }

        const bool foundFrom = (movedFrom.x >= 0);
        const bool foundTo = (movedTo.x >= 0);
        const bool defeated1P =
            foundTo && FindPieceAt(boardBefore, PlayerType::Player1, movedTo.x, movedTo.y, defeatedPlayer);

        if (foundFrom && foundTo)
        {
            const std::wstring pieceLabel = FormatPieceLabel(movedTo.type, movedTo.topFace);
            if (defeated1P)
            {
                const std::wstring targetLabel =
                    L"あなたの" + FormatPieceLabel(defeatedPlayer.type, defeatedPlayer.topFace);
                logManager.AddLogFormat(L"あいての%sが (%d,%d) -> (%d,%d) で%sを撃破！", pieceLabel.c_str(),
                                        movedFrom.x, movedFrom.y, movedTo.x, movedTo.y, targetLabel.c_str());
            }
            else
            {
                logManager.AddLogFormat(L"あいてが%sを (%d,%d) -> (%d,%d) へ移動（残り%d歩）", pieceLabel.c_str(),
                                        movedFrom.x, movedFrom.y, movedTo.x, movedTo.y, stepsAfter);
            }
        }
        else if (foundFrom)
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
    m_noticeText.clear();
    m_noticeTimer = 0.0f;
}

void TurnManager::TriggerNotice(const std::wstring& text, float duration, GameLogManager* logManager)
{
    m_noticeText = text;
    m_noticeMaxTime = m_noticeTimer = duration;
    if (logManager)
    {
        logManager->AddLog(text.c_str());
    }
}

void TurnManager::UpdateNoticeTimer(float dt)
{
    if (m_noticeTimer > 0.0f)
    {
        m_noticeTimer = (std::max)(0.0f, m_noticeTimer - dt);
    }
}

bool TurnManager::HasTurnChanged(PlayerType currentTurn)
{
    if (currentTurn == m_previousTurn)
    {
        return false;
    }
    m_previousTurn = currentTurn;
    return true;
}

void TurnManager::UpdateOfflineAITurn(float dt, DiceBattleGame& gameLogic, DiceBattleAI& ai, GameLogManager& logManager)
{
    const int stepsBefore = gameLogic.GetRemainingSteps();
    const auto boardBefore = CaptureBoardSnapshot(gameLogic);

    ai.Update(gameLogic, dt);

    const int stepsAfter = gameLogic.GetRemainingSteps();
    m_lastKnownSteps = stepsAfter;

    // 歩数消費が発生した瞬間に盤面差分からAIの行動ログを出力する
    if (stepsAfter < stepsBefore && stepsBefore > 0)
    {
        LogAIMoveDiff(boardBefore, CaptureBoardSnapshot(gameLogic), stepsAfter, logManager);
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

    // オフライン対戦でCPU(2P)のダイス出目が確定した瞬間にログ出力
    const int currentSteps = gameLogic.GetRemainingSteps();
    if (!isNetworkConnected && m_lastKnownSteps == 0 && currentSteps > 0 && currentTurn == PlayerType::Player2)
    {
        logManager.AddLogFormat(L"あいてがダイスを振り【%d】が出ました", currentSteps);
    }
    m_lastKnownSteps = currentSteps;

    if (!isNetworkConnected && currentTurn == PlayerType::Player2)
    {
        UpdateOfflineAITurn(dt, gameLogic, ai, logManager);
    }

    LogTurnCompletionIfNeeded(gameLogic, logManager);
}