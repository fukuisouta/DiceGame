#pragma once

#include <string>
#include "DiceBattleGame.h"
#include "DiceBattleAI.h"

class GameLogManager;

// ターンマネージャー定数定義
namespace TurnManagerConstants
{
    constexpr float DEFAULT_NOTICE_DURATION = 1.5f; // 標準の通知テロップ表示時間（秒）
}

// ターン管理クラス（手番切り替え判定・テロップ通知タイマー・オフラインCPU手番の統合）
class TurnManager
{
public:
    TurnManager() = default;
    ~TurnManager() = default;

    // 開始ターンの設定を行い初期化する関数
    void Initialize(PlayerType initialTurn = PlayerType::Player1);

    // 毎フレームのターン状態監視・テロップタイマー処理・CPU思考処理を統合更新する関数
    void Update(float dt, DiceBattleGame& gameLogic, DiceBattleAI& ai, GameLogManager& logManager,
                bool isNetworkConnected, PlayerType myPlayerType = PlayerType::Player1);

    // 手動でターン切り替え通知（テロップ）を発生させる関数
    void TriggerNotice(const std::wstring& text, float duration = TurnManagerConstants::DEFAULT_NOTICE_DURATION,
                       GameLogManager* logManager = nullptr);

    bool IsNoticeActive() const
    {
        return m_noticeTimer > 0.0f;
    }

    const std::wstring& GetNoticeText() const
    {
        return m_noticeText;
    }

    float GetNoticeTimer() const
    {
        return m_noticeTimer;
    }

private:
    bool HasTurnChanged(PlayerType currentTurn);

private:
    PlayerType m_previousTurn = PlayerType::Player1;                       // 前フレームの手番状態
    int m_lastKnownSteps = 0;                                              // 前フレームの残り歩数
    std::wstring m_noticeText = L"";                                       // 通知メッセージ文字列
    float m_noticeTimer = 0.0f;                                            // 通知テロップの残り表示時間（秒）
    float m_noticeMaxTime = TurnManagerConstants::DEFAULT_NOTICE_DURATION; // 通知テロップの最大表示時間（秒）
};