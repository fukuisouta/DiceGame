//--------------------------------------------------------------------------------------
// File: FirstTurnController.h
// 作成者: 福井爽太
// 概要: 先攻・後攻決定ダイスロール演出（3D投擲・スポットライト・2D案内）および勝敗判定管理クラス
//--------------------------------------------------------------------------------------
#pragma once

#include <cstdint>
#include <string>
#include <d3d11.h>
#include <CommonStates.h>
#include <Effects.h>
#include <PrimitiveBatch.h>
#include <SimpleMath.h>
#include <VertexTypes.h>
#include "Dice/Dice.h"
#include "DiceBattleGame.h"

struct GameContext;
class PieceDropAnimator;
class TurnManager;
class GameLogManager;
class NetworkSyncCoordinator;

// ============================================================================
// 先攻・後攻決定ダイスロール演出および判定管理クラス
// ============================================================================
class FirstTurnController
{
public:
    FirstTurnController() = default;
    ~FirstTurnController() = default;

    /// @brief 演出用ダイスを初期化する（シーン進入時に1回呼び出す）
    void Initialize(ID3D11Device* device, ID3D11DeviceContext* context);

    /// @brief 先攻決定ロール演出を開始する
    void Start(GameContext& gameContext);

    /// @brief 毎フレームの演出・通信待ち・結果表示を更新する
    void Update(float dt, GameContext& gameContext);

    /// @brief 落下演出＋先攻決定シーケンスを一括更新する
    /// @return 導入フェーズ中なら true
    bool UpdateIntroSequence(float dt, GameContext& gameContext, PieceDropAnimator& dropAnimator,
                             DiceBattleGame& gameLogic, TurnManager& turnManager, GameLogManager& logManager,
                             NetworkSyncCoordinator& syncCoordinator, bool& hasClickedRollThisTurn);

    /// @brief 3D空間上の暗転・スポットライト・演出ダイスを描画する
    void Render3D(ID3D11DeviceContext* context, DirectX::CommonStates& states,
                  DirectX::PrimitiveBatch<DirectX::VertexPositionColor>* colorBatch, DirectX::BasicEffect* colorEffect,
                  const DirectX::SimpleMath::Matrix& view, const DirectX::SimpleMath::Matrix& proj);

    /// @brief 2D案内テキストを描画する
    void Render2D(GameContext& gameContext, float screenWidth);

    /// @brief サーバー/相手からの先攻決定結果受信時の反映を行う
    void OnReceiveResult(int p1Roll, int p2Roll, uint8_t firstPlayer);

    /// @brief 先攻決定が完了して通常対戦へ移行可能かを返す
    bool IsDone() const
    {
        return m_phase == Phase::Done;
    }

    /// @brief 決定した先攻プレイヤーを返す
    PlayerType GetDecidedFirstPlayer() const;

    /// @brief 結果ログ文字列を消費して取得する
    /// @return 新規ログがある場合 true
    bool ConsumePendingLog(std::wstring& outLog);

    /// @brief 決定完了直後の1フレームのみ true を返す（ターン開始通知・同期トリガー用）
    bool ConsumeJustFinished();

private:
    /// @brief 出目（1〜6）に対応するダイス目標回転クォータニオンを返す
    static DirectX::SimpleMath::Quaternion GetDiceFaceRotation(int face);

    /// @brief 進行度に応じた放物線投擲およびバウンド座標を算出する
    static DirectX::SimpleMath::Vector3 CalcThrowPos(const DirectX::SimpleMath::Vector3& start,
                                                     const DirectX::SimpleMath::Vector3& target, float progress);

    /// @brief フェーズに応じた暗転・スポットライトのアルファ値を更新する
    void UpdateSpotlightAlpha(float dt);

    /// @brief ダイス投擲・バウンド回転フェーズ（Rolling）を更新する
    void UpdateRollingPhase(float dt, bool isPlayer2);

    /// @brief 相手結果・サーバー判定待ちフェーズ（WaitingServer）を更新する
    void UpdateWaitingServerPhase(float dt, GameContext& gameContext, bool isPlayer2);

    /// @brief 出目結果・先攻発表フェーズ（ShowingResult）を更新する
    void UpdateShowingResultPhase(float dt, GameContext& gameContext);

    /// @brief 画面全体を2D正射影ポリゴンで暗転描画する
    void RenderScreenDim(ID3D11DeviceContext* context,
                         DirectX::PrimitiveBatch<DirectX::VertexPositionColor>* colorBatch,
                         DirectX::BasicEffect* colorEffect) const;

    /// @brief 先攻を獲得したプレイヤー側ダイスへ3Dピンスポットライトを描画する
    void RenderWinnerSpotlight(ID3D11DeviceContext* context, DirectX::CommonStates& states,
                               DirectX::PrimitiveBatch<DirectX::VertexPositionColor>* colorBatch,
                               DirectX::BasicEffect* colorEffect, const DirectX::SimpleMath::Matrix& view,
                               const DirectX::SimpleMath::Matrix& proj) const;

private:
    enum class Phase
    {
        Rolling,       // 両プレイヤーのダイス回転演出中
        WaitingServer, // 相手のダイス結果とサーバー判定待ち
        ShowingResult, // 出目結果と先攻発表表示中
        Done           // 決定完了（通常対戦中）
    };

    Phase m_phase = Phase::Rolling;
    Dice m_p1Dice = {}; // 1P（青）の先攻決め演出用ダイス
    Dice m_p2Dice = {}; // 2P（赤）の先攻決め演出用ダイス

    DirectX::SimpleMath::Vector3 m_p1StartPos = DirectX::SimpleMath::Vector3::Zero;
    DirectX::SimpleMath::Vector3 m_p1TargetPos = DirectX::SimpleMath::Vector3::Zero;
    DirectX::SimpleMath::Vector3 m_p2StartPos = DirectX::SimpleMath::Vector3::Zero;
    DirectX::SimpleMath::Vector3 m_p2TargetPos = DirectX::SimpleMath::Vector3::Zero;

    float m_totalDuration = 2.0f;
    float m_timer = 0.0f;
    float m_spotlightAlpha = 0.0f;

    int m_myRollValue = 0;
    int m_p1ResultRoll = 0;
    int m_p2ResultRoll = 0;
    uint8_t m_decidedFirstPlayer = 0;
    bool m_hasReceivedResult = false;

    std::wstring m_pendingLog = {};
    bool m_justFinished = false;
};