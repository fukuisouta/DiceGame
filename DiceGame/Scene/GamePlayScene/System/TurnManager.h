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

    // 開始ターンプレイヤーおよび初期手数を設定して内部状態を初期化する
    // [in] initialTurn: 最初の行動プレイヤー, initialTurnCount: 開始時の累計手数
    void Initialize(PlayerType initialTurn = PlayerType::Player1, int initialTurnCount = 0);

    // 毎フレームのターン状態監視・テロップタイマー減算・オフラインCPU思考・戦況ログ出力を一括更新する
    // [in] dt: 経過時間(秒), gameLogic: 盤面ロジック, ai: CPU思考エンジン, logManager: ログ出力先,
    //      isNetworkConnected: 通信対戦中か, myPlayerType: ローカルプレイヤーの陣営
    void Update(float dt, DiceBattleGame& gameLogic, DiceBattleAI& ai, GameLogManager& logManager,
                bool isNetworkConnected, PlayerType myPlayerType = PlayerType::Player1);

    // 指定したメッセージと表示時間でターン通知テロップを発生させ、必要に応じてログへも出力する
    // [in] text: 表示文字列, duration: 表示秒数, logManager: 同時出力するログマネージャー（nullptr可）
    void TriggerNotice(const std::wstring& text, float duration = TurnManagerConstants::DEFAULT_NOTICE_DURATION,
                       GameLogManager* logManager = nullptr);

    // 通知テロップが現在画面に表示中であるかを返す
    bool IsNoticeActive() const
    {
        return m_noticeTimer > 0.0f;
    }

    // 現在表示中の通知テロップ文字列を取得する
    const std::wstring& GetNoticeText() const
    {
        return m_noticeText;
    }

    // 通知テロップの残り表示時間（秒）を取得する
    float GetNoticeTimer() const
    {
        return m_noticeTimer;
    }

private:
    // 通知テロップの残り表示時間タイマーをフレーム経過時間分だけ減算する
    void UpdateNoticeTimer(float dt);

    // 前フレームから手番プレイヤーが変化したかを判定し、内部の前回手番状態を更新する
    bool HasTurnChanged(PlayerType currentTurn);

    // オフライン対戦時のCPU（2P）思考実行と、移動前後の盤面差分からの行動ログ出力を行う
    void UpdateOfflineAITurn(float dt, DiceBattleGame& gameLogic, DiceBattleAI& ai, GameLogManager& logManager);

    // 累計手数が進行した瞬間に双方の現在陣地マス数ログを出力する
    void LogTurnCompletionIfNeeded(const DiceBattleGame& gameLogic, GameLogManager& logManager);

    PlayerType m_previousTurn = PlayerType::Player1;                       // 前フレームの手番プレイヤー
    int m_lastKnownSteps = 0;                                              // 前フレームの残り歩数
    int m_lastKnownTurnCount = 0;                                          // 前フレームの累計手数
    std::wstring m_noticeText;                                             // 通知メッセージ文字列
    float m_noticeTimer = 0.0f;                                            // 通知テロップの残り表示時間（秒）
    float m_noticeMaxTime = TurnManagerConstants::DEFAULT_NOTICE_DURATION; // 通知テロップの最大表示時間（秒）
};