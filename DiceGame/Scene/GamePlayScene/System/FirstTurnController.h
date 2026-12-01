//--------------------------------------------------------------------------------------
// File: FirstTurnController.h
// 作成者: 福井爽太
// 概要: 先攻・後攻決定ダイスロール演出（3D投擲・スポットライト・2D案内）および勝敗判定管理クラス
//--------------------------------------------------------------------------------------
#pragma once

#include <d3d11.h>
#include <SimpleMath.h>
#include <PrimitiveBatch.h>
#include <VertexTypes.h>
#include <Effects.h>
#include <CommonStates.h>
#include <cstdint>
#include <string>
#include "Dice/Dice.h"
#include "DiceBattleGame.h"

struct GameContext;
class PieceDropAnimator;
class TurnManager;
class GameLogManager;
class NetworkSyncCoordinator;

// 先攻・後攻決定ダイスロール演出および判定管理クラス
class FirstTurnController
{
public:
    FirstTurnController() = default;
    ~FirstTurnController() = default;

    // 演出用ダイスの初期化（シーン進入時に1回呼び出す）
    void Initialize(ID3D11Device* device, ID3D11DeviceContext* context);

    // 先攻決定ロール演出の開始
    void Start(GameContext& gameContext);

    // 毎フレームの演出・通信待ち・結果表示の更新
    void Update(float dt, GameContext& gameContext);

    // 落下演出＋先攻決定シーケンスの一括更新（導入フェーズ中なら true を返す）
    bool UpdateIntroSequence(float dt, GameContext& gameContext, PieceDropAnimator& dropAnimator,
                             DiceBattleGame& gameLogic, TurnManager& turnManager, GameLogManager& logManager,
                             NetworkSyncCoordinator& syncCoordinator, bool& hasClickedRollThisTurn);

    // 3D空間上の暗転・スポットライト・演出ダイスの描画
    void Render3D(ID3D11DeviceContext* context, DirectX::CommonStates& states,
                  DirectX::PrimitiveBatch<DirectX::VertexPositionColor>* colorBatch, DirectX::BasicEffect* colorEffect,
                  const DirectX::SimpleMath::Matrix& view, const DirectX::SimpleMath::Matrix& proj);

    // 2D案内テキストの描画
    void Render2D(GameContext& gameContext, float screenWidth);

    // サーバー/相手からの先攻決定結果受信時の反映
    void OnReceiveResult(int p1Roll, int p2Roll, uint8_t firstPlayer);

    // 先攻決定が完了して通常対戦へ移行可能かどうか
    bool IsDone() const
    {
        return m_phase == Phase::Done;
    }

    // 決定した先攻プレイヤーを取得
    PlayerType GetDecidedFirstPlayer() const;

    // 結果ログ文字列を消費して取得（新規ログがある場合 true）
    bool ConsumePendingLog(std::wstring& outLog);

    // 決定完了直後の1フレームのみ true を返す（ターン開始通知・同期トリガー用）
    bool ConsumeJustFinished();

private:
    // 出目（1〜6）に対応するダイス目標回転クォータニオンを返す関数
    static DirectX::SimpleMath::Quaternion GetDiceFaceRotation(int face);

    // 進行度に応じた放物線投擲およびバウンド座標を算出する関数
    static DirectX::SimpleMath::Vector3 CalcThrowPos(const DirectX::SimpleMath::Vector3& start,
                                                     const DirectX::SimpleMath::Vector3& target, float progress);

    // フェーズに応じた暗転・スポットライトのアルファ値を更新する関数
    void UpdateSpotlightAlpha(float dt);

    // ダイス投擲・バウンド回転フェーズ（Rolling）を更新する関数
    void UpdateRollingPhase(float dt, bool isPlayer2);

    // 相手結果・サーバー判定待ちフェーズ（WaitingServer）を更新する関数
    void UpdateWaitingServerPhase(float dt, GameContext& gameContext, bool isPlayer2);

    // 出目結果・先攻発表フェーズ（ShowingResult）を更新する関数
    void UpdateShowingResultPhase(float dt, GameContext& gameContext);

    // 画面全体を2D正射影ポリゴンで暗転描画する関数
    void RenderScreenDim(ID3D11DeviceContext* context,
                         DirectX::PrimitiveBatch<DirectX::VertexPositionColor>* colorBatch,
                         DirectX::BasicEffect* colorEffect) const;

    // 先攻を獲得したプレイヤー側ダイスへ3Dピンスポットライトを描画する関数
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