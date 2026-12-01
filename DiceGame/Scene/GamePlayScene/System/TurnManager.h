//--------------------------------------------------------------------------------------
// File: TurnManager.h
// 作成者: 福井爽太
// 概要: ターン切り替え判定・通知テロップタイマー・オフラインCPU手番実行・戦況ログ出力を行う管理クラス
//--------------------------------------------------------------------------------------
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

// ターン管理クラス（手番切り替え判定・テロップ通知タイマー・オフラインCPU手番・戦況ログの統合）
class TurnManager
{
public:
    TurnManager() = default;
    ~TurnManager() = default;

    // 開始ターンの設定を行い初期化する関数
    void Initialize(PlayerType initialTurn = PlayerType::Player1, int initialTurnCount = 0);

    // 毎フレームのターン状態監視・テロップタイマー処理・CPU思考処理・戦況ログ出力を統合更新する関数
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
    // 通知テロップの残り表示時間タイマーを更新する関数
    void UpdateNoticeTimer(float dt);

    // 前フレームから手番プレイヤーが変化したかを判定し、内部状態を更新する関数
    bool HasTurnChanged(PlayerType currentTurn);

    // オフライン対戦時のCPU（2P）思考実行と行動ログ出力を行う関数
    void UpdateOfflineAITurn(float dt, DiceBattleGame& gameLogic, DiceBattleAI& ai, GameLogManager& logManager);

    // ターン手数が進行した瞬間の陣地集計ログを出力する関数
    void LogTurnCompletionIfNeeded(const DiceBattleGame& gameLogic, GameLogManager& logManager);

private:
    PlayerType m_previousTurn = PlayerType::Player1;                       // 前フレームの手番状態
    int m_lastKnownSteps = 0;                                              // 前フレームの残り歩数
    int m_lastKnownTurnCount = 0;                                          // 前フレームの累計手数
    std::wstring m_noticeText = L"";                                       // 通知メッセージ文字列
    float m_noticeTimer = 0.0f;                                            // 通知テロップの残り表示時間（秒）
    float m_noticeMaxTime = TurnManagerConstants::DEFAULT_NOTICE_DURATION; // 通知テロップの最大表示時間（秒）
};