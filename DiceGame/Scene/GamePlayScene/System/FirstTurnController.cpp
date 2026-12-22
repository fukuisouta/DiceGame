//--------------------------------------------------------------------------------------
// File: FirstTurnController.cpp
// 作成者: 福井爽太
// 概要: 先攻・後攻決定ダイスロール演出（3D投擲・スポットライト・2D案内）および勝敗判定管理クラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "FirstTurnController.h"
#include <algorithm>
#include <cmath>
#include <random>
#include <wrl/client.h>
#include "Framework/SoundManager.h"
#include "GameContext.h"
#include "GameLogManager.h"
#include "NetworkSyncCoordinator.h"
#include "PieceDropAnimator.h"
#include "TurnManager.h"

// ============================================================================
// 先攻・後攻決定演出定数定義
// ============================================================================
namespace FirstTurnConstants
{
    // サーバー／判定結果のプレイヤー識別子
    constexpr uint8_t PLAYER_ROLE_DRAW = 0; // 引き分け（再ロール）
    constexpr uint8_t PLAYER_ROLE_P1 = 1;   // 1P（青）
    constexpr uint8_t PLAYER_ROLE_P2 = 2;   // 2P（赤）

    // ダイスの出目範囲
    constexpr int MIN_DICE_FACE = 1; // 最小出目
    constexpr int MAX_DICE_FACE = 6; // 最大出目

    // 演出・遷移タイマー（秒）
    constexpr float ROLL_DURATION = 2.0f;              // ダイス投擲〜着地までの総時間
    constexpr float WAIT_TENSION_TIME = 0.6f;          // 自分の出目確定後のタメ時間
    constexpr float RESULT_DISPLAY_TIME = 2.8f;        // 結果・先攻発表の表示時間
    constexpr float SPOTLIGHT_FADE_OUT_TIME = 0.6f;    // 結果終了前のライト消灯フェード時間
    constexpr float SPOTLIGHT_FADE_IN_SPEED = 2.0f;    // 暗転・ライトのフェードイン速度（/秒）
    constexpr float GAME_START_NOTICE_DURATION = 1.8f; // 「GAME START」通知の表示時間

    // 演出用ダイスの配置・投擲座標（ワールド座標）
    constexpr float DICE_OFFSET_X = 2.2f; // 画面中央からの左右オフセット
    constexpr float DICE_INIT_Y = 2.5f;   // 初期化時の待機高さ
    constexpr float DICE_TARGET_Y = 2.2f; // 着地時の目標高さ
    constexpr float THROW_START_X = 5.5f; // 投擲開始位置 X（左右対称）
    constexpr float THROW_START_Y = 3.5f; // 投擲開始位置 Y
    constexpr float THROW_START_Z = 9.5f; // 投擲開始位置 Z（手前／奥）

    // 放物線投擲・バウンド軌道パラメータ
    constexpr float THROW_AIR_RATIO = 0.60f;    // 全体時間のうち滞空が占める割合
    constexpr float THROW_BOUNCE_RATIO = 0.40f; // 全体時間のうちバウンドが占める割合
    constexpr float THROW_ARC_HEIGHT = 4.5f;    // 投擲時の放物線の最高高さ
    constexpr float THROW_BOUNCE_HEIGHT = 1.2f; // バウンド時の跳ね高さ
    constexpr float THROW_SNAP_RATE = 0.35f;    // バウンド中に目標出目へ補間する強さ

    // 投擲中のダイス回転速度（rad/秒）
    constexpr float SPIN1_YAW = 11.0f;  // 1Pダイスのヨー回転速度
    constexpr float SPIN1_PITCH = 9.0f; // 1Pダイスのピッチ回転速度
    constexpr float SPIN1_ROLL = 7.5f;  // 1Pダイスのロール回転速度
    constexpr float SPIN2_YAW = -10.5f; // 2Pダイスのヨー回転速度
    constexpr float SPIN2_PITCH = 9.5f; // 2Pダイスのピッチ回転速度
    constexpr float SPIN2_ROLL = -8.0f; // 2Pダイスのロール回転速度

    // 暗転・スポットライト描画パラメータ
    constexpr float ALPHA_EPSILON = 0.001f;        // 描画をスキップする最小アルファしきい値
    constexpr float SCREEN_DIM_ALPHA = 0.68f;      // 背景暗転オーバーレイの最大不透明度
    constexpr int SPOTLIGHT_SEGMENTS = 32;         // スポットライト円錐の分割数
    constexpr float SPOTLIGHT_TOP_Y = 14.0f;       // 光源（上端）のY座標
    constexpr float SPOTLIGHT_BOT_Y = 1.2f;        // 盤面照射位置（下端）のY座標
    constexpr float SPOTLIGHT_TOP_RADIUS = 0.45f;  // 上端の半径
    constexpr float SPOTLIGHT_BOT_RADIUS = 2.6f;   // 下端（盤面）の半径
    constexpr float SPOTLIGHT_TOP_ALPHA = 0.45f;   // 光源付近の不透明度
    constexpr float SPOTLIGHT_FLOOR_ALPHA = 0.65f; // 盤面中央の照射光の不透明度

    // 2D案内テキスト・ログ描画パラメータ
    constexpr size_t LOG_BUFFER_SIZE = 128;        // メッセージ整形バッファサイズ（文字数）
    constexpr float HALF_SCALE = 0.5f;             // 画面中央座標算出用の係数
    constexpr float BANNER_TEXT_OFFSET_X = 160.0f; // 画面中央からのテキスト左寄せ補正（px）
    constexpr float BANNER_TEXT_Y = 30.0f;         // 案内テキストのY座標（px）
}
DirectX::SimpleMath::Quaternion FirstTurnController::GetDiceFaceRotation(int face)
{
    switch (face)
    {
        case 1:
            return DirectX::SimpleMath::Quaternion::CreateFromAxisAngle(DirectX::SimpleMath::Vector3::UnitZ,
                                                                        DirectX::XM_PIDIV2);
        case 2:
            return DirectX::SimpleMath::Quaternion::CreateFromAxisAngle(DirectX::SimpleMath::Vector3::UnitX,
                                                                        -DirectX::XM_PIDIV2);
        case 3:
            return DirectX::SimpleMath::Quaternion::Identity;
        case 4:
            return DirectX::SimpleMath::Quaternion::CreateFromAxisAngle(DirectX::SimpleMath::Vector3::UnitX,
                                                                        DirectX::XM_PI);
        case 5:
            return DirectX::SimpleMath::Quaternion::CreateFromAxisAngle(DirectX::SimpleMath::Vector3::UnitX,
                                                                        DirectX::XM_PIDIV2);
        case 6:
            return DirectX::SimpleMath::Quaternion::CreateFromAxisAngle(DirectX::SimpleMath::Vector3::UnitZ,
                                                                        -DirectX::XM_PIDIV2);
        default:
            return DirectX::SimpleMath::Quaternion::Identity;
    }
}

DirectX::SimpleMath::Vector3 FirstTurnController::CalcThrowPos(const DirectX::SimpleMath::Vector3& start,
                                                               const DirectX::SimpleMath::Vector3& target,
                                                               float progress)
{
    if (progress < FirstTurnConstants::THROW_AIR_RATIO)
    {
        const float airT = progress / FirstTurnConstants::THROW_AIR_RATIO;
        DirectX::SimpleMath::Vector3 pos = DirectX::SimpleMath::Vector3::Lerp(start, target, airT);
        pos.y += std::sin(airT * DirectX::XM_PI) * FirstTurnConstants::THROW_ARC_HEIGHT;
        return pos;
    }

    const float bounceT = (progress - FirstTurnConstants::THROW_AIR_RATIO) / FirstTurnConstants::THROW_BOUNCE_RATIO;
    DirectX::SimpleMath::Vector3 pos = target;
    pos.y += std::abs(std::sin(bounceT * DirectX::XM_PI * 2.0f)) * (1.0f - bounceT) *
             FirstTurnConstants::THROW_BOUNCE_HEIGHT;
    return pos;
}

PlayerType FirstTurnController::GetDecidedFirstPlayer() const
{
    return (m_decidedFirstPlayer == FirstTurnConstants::PLAYER_ROLE_P2) ? PlayerType::Player2 : PlayerType::Player1;
}

void FirstTurnController::Initialize(ID3D11Device* device, ID3D11DeviceContext* context)
{
    m_p1Dice.Initialize(device, context, "Resources/Models/BlueDice.cmo");
    m_p1Dice.SetPosition(
        DirectX::SimpleMath::Vector3(-FirstTurnConstants::DICE_OFFSET_X, FirstTurnConstants::DICE_INIT_Y, 0.0f));
    m_p1Dice.SetRotation(DirectX::SimpleMath::Quaternion::Identity);

    m_p2Dice.Initialize(device, context, "Resources/Models/RedDice.cmo");
    m_p2Dice.SetPosition(
        DirectX::SimpleMath::Vector3(FirstTurnConstants::DICE_OFFSET_X, FirstTurnConstants::DICE_INIT_Y, 0.0f));
    m_p2Dice.SetRotation(DirectX::SimpleMath::Quaternion::Identity);

    m_phase = Phase::Rolling;
    m_spotlightAlpha = 0.0f;
    m_pendingLog.clear();
    m_justFinished = false;
}

void FirstTurnController::OnReceiveResult(int p1Roll, int p2Roll, uint8_t firstPlayer)
{
    m_p1ResultRoll = p1Roll;
    m_p2ResultRoll = p2Roll;
    m_decidedFirstPlayer = firstPlayer;
    m_hasReceivedResult = true;
}

bool FirstTurnController::ConsumePendingLog(std::wstring& outLog)
{
    if (m_pendingLog.empty())
    {
        return false;
    }

    outLog = std::move(m_pendingLog);
    m_pendingLog.clear();
    return true;
}

bool FirstTurnController::ConsumeJustFinished()
{
    if (!m_justFinished)
    {
        return false;
    }

    m_justFinished = false;
    return true;
}

//--------------------------------------------------------------------------------------
// 導入シーケンス・先攻決定フロー更新
//--------------------------------------------------------------------------------------
bool FirstTurnController::UpdateIntroSequence(float dt, GameContext& gameContext, PieceDropAnimator& dropAnimator,
                                              DiceBattleGame& gameLogic, TurnManager& turnManager,
                                              GameLogManager& logManager, NetworkSyncCoordinator& syncCoordinator,
                                              bool& hasClickedRollThisTurn)
{
    if (!dropAnimator.IsFinished())
    {
        dropAnimator.Update(dt);
        if (dropAnimator.IsFinished())
        {
            syncCoordinator.SendHostWorldSync(gameContext, gameLogic);
        }
        return true;
    }

    if (!IsDone())
    {
        Update(dt, gameContext);

        std::wstring pendingLog = {};
        if (ConsumePendingLog(pendingLog))
        {
            logManager.AddLog(pendingLog);
        }

        if (ConsumeJustFinished())
        {
            const PlayerType firstPlayer = GetDecidedFirstPlayer();
            gameLogic.SetFirstTurnPlayer(firstPlayer);
            turnManager.Initialize(firstPlayer, gameLogic.GetCurrentTurnCount());
            hasClickedRollThisTurn = false;

            syncCoordinator.SendHostWorldSync(gameContext, gameLogic);
            turnManager.TriggerNotice(L"GAME START", FirstTurnConstants::GAME_START_NOTICE_DURATION, &logManager);
        }
        return true;
    }

    return false;
}

void FirstTurnController::Start(GameContext& gameContext)
{
    m_phase = Phase::Rolling;
    m_totalDuration = FirstTurnConstants::ROLL_DURATION;
    m_timer = m_totalDuration;
    m_hasReceivedResult = false;
    m_decidedFirstPlayer = FirstTurnConstants::PLAYER_ROLE_DRAW;
    m_justFinished = false;

    m_p1Dice.SetEmissiveColor(DirectX::SimpleMath::Vector3::Zero);
    m_p2Dice.SetEmissiveColor(DirectX::SimpleMath::Vector3::Zero);

    m_p1TargetPos =
        DirectX::SimpleMath::Vector3(-FirstTurnConstants::DICE_OFFSET_X, FirstTurnConstants::DICE_TARGET_Y, 0.0f);
    m_p2TargetPos =
        DirectX::SimpleMath::Vector3(FirstTurnConstants::DICE_OFFSET_X, FirstTurnConstants::DICE_TARGET_Y, 0.0f);

    m_p1StartPos = DirectX::SimpleMath::Vector3(-FirstTurnConstants::THROW_START_X, FirstTurnConstants::THROW_START_Y,
                                                -FirstTurnConstants::THROW_START_Z);
    m_p2StartPos = DirectX::SimpleMath::Vector3(FirstTurnConstants::THROW_START_X, FirstTurnConstants::THROW_START_Y,
                                                FirstTurnConstants::THROW_START_Z);

    m_p1Dice.SetPosition(m_p1StartPos);
    m_p2Dice.SetPosition(m_p2StartPos);

    static std::mt19937 rng(std::random_device{}());
    std::uniform_int_distribution<int> dist(FirstTurnConstants::MIN_DICE_FACE, FirstTurnConstants::MAX_DICE_FACE);
    m_myRollValue = dist(rng);

    SoundManager::GetInstance().PlaySE(SEType::DiceRoll);

    if (gameContext.networkManager.IsConnected())
    {
        gameContext.networkManager.SendFirstTurnRoll(m_myRollValue);
    }
    else
    {
        m_p1ResultRoll = m_myRollValue;
        m_p2ResultRoll = dist(rng);
        while (m_p1ResultRoll == m_p2ResultRoll)
        {
            m_p2ResultRoll = dist(rng);
        }
        m_decidedFirstPlayer =
            (m_p1ResultRoll > m_p2ResultRoll) ? FirstTurnConstants::PLAYER_ROLE_P1 : FirstTurnConstants::PLAYER_ROLE_P2;
        m_hasReceivedResult = true;
    }
}

void FirstTurnController::UpdateSpotlightAlpha(float dt)
{
    if (m_phase == Phase::Rolling || m_phase == Phase::WaitingServer)
    {
        m_spotlightAlpha = (std::min)(1.0f, m_spotlightAlpha + dt * FirstTurnConstants::SPOTLIGHT_FADE_IN_SPEED);
    }
    else if (m_phase == Phase::ShowingResult && m_timer < FirstTurnConstants::SPOTLIGHT_FADE_OUT_TIME &&
             m_decidedFirstPlayer != FirstTurnConstants::PLAYER_ROLE_DRAW)
    {
        m_spotlightAlpha = (std::max)(0.0f, m_timer / FirstTurnConstants::SPOTLIGHT_FADE_OUT_TIME);
    }
}

void FirstTurnController::UpdateRollingPhase(float dt, bool isPlayer2)
{
    m_timer -= dt;

    if (m_timer > 0.0f)
    {
        const float t = 1.0f - (m_timer / m_totalDuration);

        m_p1Dice.SetPosition(CalcThrowPos(m_p1StartPos, m_p1TargetPos, t));
        m_p2Dice.SetPosition(CalcThrowPos(m_p2StartPos, m_p2TargetPos, t));

        const DirectX::SimpleMath::Quaternion spin1 = DirectX::SimpleMath::Quaternion::CreateFromYawPitchRoll(
            dt * FirstTurnConstants::SPIN1_YAW, dt * FirstTurnConstants::SPIN1_PITCH,
            dt * FirstTurnConstants::SPIN1_ROLL);
        const DirectX::SimpleMath::Quaternion spin2 = DirectX::SimpleMath::Quaternion::CreateFromYawPitchRoll(
            dt * FirstTurnConstants::SPIN2_YAW, dt * FirstTurnConstants::SPIN2_PITCH,
            dt * FirstTurnConstants::SPIN2_ROLL);

        if (t < FirstTurnConstants::THROW_AIR_RATIO)
        {
            m_p1Dice.SetRotation(m_p1Dice.GetRotation() * spin1);
            m_p2Dice.SetRotation(m_p2Dice.GetRotation() * spin2);
        }
        else
        {
            const float snapT = ((t - FirstTurnConstants::THROW_AIR_RATIO) / FirstTurnConstants::THROW_BOUNCE_RATIO) *
                                FirstTurnConstants::THROW_SNAP_RATE;
            const DirectX::SimpleMath::Quaternion myTargetRot = GetDiceFaceRotation(m_myRollValue);

            if (isPlayer2)
            {
                m_p1Dice.SetRotation(m_p1Dice.GetRotation() * spin1);
                m_p2Dice.SetRotation(
                    DirectX::SimpleMath::Quaternion::Slerp(m_p2Dice.GetRotation(), myTargetRot, snapT));
            }
            else
            {
                m_p1Dice.SetRotation(
                    DirectX::SimpleMath::Quaternion::Slerp(m_p1Dice.GetRotation(), myTargetRot, snapT));
                m_p2Dice.SetRotation(m_p2Dice.GetRotation() * spin2);
            }
        }
    }
    else
    {
        m_p1Dice.SetPosition(m_p1TargetPos);
        m_p2Dice.SetPosition(m_p2TargetPos);

        if (isPlayer2)
        {
            m_p2Dice.SetRotation(GetDiceFaceRotation(m_myRollValue));
        }
        else
        {
            m_p1Dice.SetRotation(GetDiceFaceRotation(m_myRollValue));
        }

        SoundManager::GetInstance().PlaySE(SEType::DiceRoll, DiceBattleConstants::DICE_SE_VOLUME_LAND);

        m_timer = FirstTurnConstants::WAIT_TENSION_TIME;
        m_phase = Phase::WaitingServer;
    }
}

void FirstTurnController::UpdateWaitingServerPhase(float dt, GameContext& gameContext, bool isPlayer2)
{
    if (m_timer > 0.0f)
    {
        m_timer -= dt;
    }

    if (!m_hasReceivedResult || m_timer > 0.0f)
    {
        if (!m_hasReceivedResult)
        {
            const DirectX::SimpleMath::Quaternion waitSpin = DirectX::SimpleMath::Quaternion::CreateFromYawPitchRoll(
                dt * FirstTurnConstants::SPIN1_YAW, dt * FirstTurnConstants::SPIN1_PITCH,
                dt * FirstTurnConstants::SPIN1_ROLL);
            if (isPlayer2)
            {
                m_p1Dice.SetRotation(m_p1Dice.GetRotation() * waitSpin);
            }
            else
            {
                m_p2Dice.SetRotation(m_p2Dice.GetRotation() * waitSpin);
            }
        }
        else
        {
            m_p1Dice.SetRotation(GetDiceFaceRotation(m_p1ResultRoll));
            m_p2Dice.SetRotation(GetDiceFaceRotation(m_p2ResultRoll));
        }
        return;
    }

    m_p1Dice.SetRotation(GetDiceFaceRotation(m_p1ResultRoll));
    m_p2Dice.SetRotation(GetDiceFaceRotation(m_p2ResultRoll));
    m_timer = FirstTurnConstants::RESULT_DISPLAY_TIME;
    m_phase = Phase::ShowingResult;

    const DirectX::SimpleMath::Vector3 winnerEmissive(0.45f, 0.4f, 0.1f);
    if (m_decidedFirstPlayer == FirstTurnConstants::PLAYER_ROLE_P1)
    {
        m_p1Dice.SetEmissiveColor(winnerEmissive);
    }
    else if (m_decidedFirstPlayer == FirstTurnConstants::PLAYER_ROLE_P2)
    {
        m_p2Dice.SetEmissiveColor(winnerEmissive);
    }

    wchar_t logBuf[FirstTurnConstants::LOG_BUFFER_SIZE] = {};
    if (m_decidedFirstPlayer == FirstTurnConstants::PLAYER_ROLE_DRAW)
    {
        swprintf_s(logBuf, L"先攻決めダイス：【%d vs %d】引き分け！再ロールします", m_p1ResultRoll, m_p2ResultRoll);
    }
    else
    {
        const uint8_t myRole = gameContext.networkManager.IsConnected()
                                   ? gameContext.networkManager.GetAssignedPlayerType()
                                   : FirstTurnConstants::PLAYER_ROLE_P1;
        const bool amIFirst = (m_decidedFirstPlayer == myRole);
        swprintf_s(logBuf, L"先攻決め：青(%d) vs 赤(%d) -> %s", m_p1ResultRoll, m_p2ResultRoll,
                   amIFirst ? L"あなたが先攻！" : L"あいてが先攻！");
    }
    m_pendingLog = logBuf;
}

void FirstTurnController::UpdateShowingResultPhase(float dt, GameContext& gameContext)
{
    m_timer -= dt;
    if (m_timer <= 0.0f)
    {
        if (m_decidedFirstPlayer == FirstTurnConstants::PLAYER_ROLE_DRAW)
        {
            Start(gameContext);
        }
        else
        {
            m_spotlightAlpha = 0.0f;
            m_phase = Phase::Done;
            m_justFinished = true;
        }
    }
}

void FirstTurnController::Update(float dt, GameContext& gameContext)
{
    if (m_phase == Phase::Done)
    {
        return;
    }

    const bool isPlayer2 = (gameContext.networkManager.IsConnected() &&
                            gameContext.networkManager.GetAssignedPlayerType() == FirstTurnConstants::PLAYER_ROLE_P2);

    UpdateSpotlightAlpha(dt);

    if (m_phase == Phase::Rolling)
    {
        UpdateRollingPhase(dt, isPlayer2);
    }
    else if (m_phase == Phase::WaitingServer)
    {
        UpdateWaitingServerPhase(dt, gameContext, isPlayer2);
    }
    else if (m_phase == Phase::ShowingResult)
    {
        UpdateShowingResultPhase(dt, gameContext);
    }
}

//--------------------------------------------------------------------------------------
// 暗転・スポットライト・3Dダイス・2Dテキスト描画
//--------------------------------------------------------------------------------------
void FirstTurnController::RenderScreenDim(ID3D11DeviceContext* context,
                                          DirectX::PrimitiveBatch<DirectX::VertexPositionColor>* colorBatch,
                                          DirectX::BasicEffect* colorEffect) const
{
    colorEffect->SetWorld(DirectX::SimpleMath::Matrix::Identity);
    colorEffect->SetView(DirectX::SimpleMath::Matrix::Identity);
    colorEffect->SetProjection(
        DirectX::SimpleMath::Matrix::CreateOrthographicOffCenter(-1.0f, 1.0f, -1.0f, 1.0f, 0.0f, 1.0f));
    colorEffect->Apply(context);

    colorBatch->Begin();
    const DirectX::SimpleMath::Vector4 dimCol(0.0f, 0.0f, 0.0f,
                                              FirstTurnConstants::SCREEN_DIM_ALPHA * m_spotlightAlpha);
    const DirectX::VertexPositionColor v0(DirectX::SimpleMath::Vector3(-1.0f, -1.0f, 0.0f), dimCol);
    const DirectX::VertexPositionColor v1(DirectX::SimpleMath::Vector3(-1.0f, 1.0f, 0.0f), dimCol);
    const DirectX::VertexPositionColor v2(DirectX::SimpleMath::Vector3(1.0f, 1.0f, 0.0f), dimCol);
    const DirectX::VertexPositionColor v3(DirectX::SimpleMath::Vector3(1.0f, -1.0f, 0.0f), dimCol);
    colorBatch->DrawQuad(v0, v1, v2, v3);
    colorBatch->End();
}

void FirstTurnController::RenderWinnerSpotlight(ID3D11DeviceContext* context, DirectX::CommonStates& states,
                                                DirectX::PrimitiveBatch<DirectX::VertexPositionColor>* colorBatch,
                                                DirectX::BasicEffect* colorEffect,
                                                const DirectX::SimpleMath::Matrix& view,
                                                const DirectX::SimpleMath::Matrix& proj) const
{
    if (m_phase != Phase::ShowingResult || m_decidedFirstPlayer == FirstTurnConstants::PLAYER_ROLE_DRAW)
    {
        return;
    }

    colorEffect->SetWorld(DirectX::SimpleMath::Matrix::Identity);
    colorEffect->SetView(view);
    colorEffect->SetProjection(proj);
    context->OMSetBlendState(states.Additive(), nullptr, 0xFFFFFFFF);
    colorEffect->Apply(context);

    const DirectX::SimpleMath::Vector3 centerPos =
        (m_decidedFirstPlayer == FirstTurnConstants::PLAYER_ROLE_P1) ? m_p1TargetPos : m_p2TargetPos;
    const DirectX::SimpleMath::Vector4 tintColor = (m_decidedFirstPlayer == FirstTurnConstants::PLAYER_ROLE_P1)
                                                       ? DirectX::SimpleMath::Vector4(0.85f, 0.93f, 1.0f, 1.0f)
                                                       : DirectX::SimpleMath::Vector4(1.0f, 0.88f, 0.80f, 1.0f);

    const int segments = FirstTurnConstants::SPOTLIGHT_SEGMENTS;
    const float topY = FirstTurnConstants::SPOTLIGHT_TOP_Y;
    const float botY = FirstTurnConstants::SPOTLIGHT_BOT_Y;
    const float topRadius = FirstTurnConstants::SPOTLIGHT_TOP_RADIUS;
    const float botRadius = FirstTurnConstants::SPOTLIGHT_BOT_RADIUS;

    const DirectX::SimpleMath::Vector3 topCenter(centerPos.x, topY, centerPos.z);
    const DirectX::SimpleMath::Vector3 botCenter(centerPos.x, botY, centerPos.z);

    const DirectX::SimpleMath::Vector4 topCol(tintColor.x, tintColor.y, tintColor.z,
                                              FirstTurnConstants::SPOTLIGHT_TOP_ALPHA * m_spotlightAlpha);
    const DirectX::SimpleMath::Vector4 edgeCol(tintColor.x, tintColor.y, tintColor.z, 0.0f);
    const DirectX::SimpleMath::Vector4 floorCenterCol(tintColor.x, tintColor.y, tintColor.z,
                                                      FirstTurnConstants::SPOTLIGHT_FLOOR_ALPHA * m_spotlightAlpha);

    colorBatch->Begin();
    for (int i = 0; i < segments; ++i)
    {
        const float a0 = (DirectX::XM_2PI * i) / segments;
        const float a1 = (DirectX::XM_2PI * (i + 1)) / segments;

        const DirectX::SimpleMath::Vector3 t0(topCenter.x + std::cos(a0) * topRadius, topY,
                                              topCenter.z + std::sin(a0) * topRadius);
        const DirectX::SimpleMath::Vector3 t1(topCenter.x + std::cos(a1) * topRadius, topY,
                                              topCenter.z + std::sin(a1) * topRadius);
        const DirectX::SimpleMath::Vector3 b0(botCenter.x + std::cos(a0) * botRadius, botY,
                                              botCenter.z + std::sin(a0) * botRadius);
        const DirectX::SimpleMath::Vector3 b1(botCenter.x + std::cos(a1) * botRadius, botY,
                                              botCenter.z + std::sin(a1) * botRadius);

        colorBatch->DrawQuad(DirectX::VertexPositionColor(t0, topCol), DirectX::VertexPositionColor(t1, topCol),
                             DirectX::VertexPositionColor(b1, edgeCol), DirectX::VertexPositionColor(b0, edgeCol));
        colorBatch->DrawTriangle(DirectX::VertexPositionColor(botCenter, floorCenterCol),
                                 DirectX::VertexPositionColor(b0, edgeCol), DirectX::VertexPositionColor(b1, edgeCol));
    }
    colorBatch->End();
}

void FirstTurnController::Render3D(ID3D11DeviceContext* context, DirectX::CommonStates& states,
                                   DirectX::PrimitiveBatch<DirectX::VertexPositionColor>* colorBatch,
                                   DirectX::BasicEffect* colorEffect, const DirectX::SimpleMath::Matrix& view,
                                   const DirectX::SimpleMath::Matrix& proj)
{
    if (m_phase == Phase::Done)
    {
        return;
    }

    if (m_spotlightAlpha > FirstTurnConstants::ALPHA_EPSILON && colorBatch && colorEffect)
    {
        Microsoft::WRL::ComPtr<ID3D11Device> device = nullptr;
        context->GetDevice(device.GetAddressOf());
        if (device)
        {
            const void* colorByteCode = nullptr;
            size_t colorByteCodeLength = 0;
            colorEffect->GetVertexShaderBytecode(&colorByteCode, &colorByteCodeLength);
            Microsoft::WRL::ComPtr<ID3D11InputLayout> colorInputLayout = nullptr;
            device->CreateInputLayout(DirectX::VertexPositionColor::InputElements,
                                      DirectX::VertexPositionColor::InputElementCount, colorByteCode,
                                      colorByteCodeLength, colorInputLayout.GetAddressOf());

            context->IASetInputLayout(colorInputLayout.Get());
            context->RSSetState(states.CullNone());
            context->OMSetDepthStencilState(states.DepthNone(), 0);
            context->OMSetBlendState(states.AlphaBlend(), nullptr, 0xFFFFFFFF);

            RenderScreenDim(context, colorBatch, colorEffect);
            RenderWinnerSpotlight(context, states, colorBatch, colorEffect, view, proj);

            context->OMSetBlendState(states.Opaque(), nullptr, 0xFFFFFFFF);
            context->OMSetDepthStencilState(states.DepthDefault(), 0);
            context->RSSetState(states.CullCounterClockwise());
        }
    }

    m_p1Dice.Render(context, states, view, proj);
    m_p2Dice.Render(context, states, view, proj);
}

void FirstTurnController::Render2D(GameContext& gameContext, float screenWidth)
{
    if (m_phase == Phase::Done)
    {
        return;
    }

    wchar_t msgBuf[FirstTurnConstants::LOG_BUFFER_SIZE] = {};
    if (m_phase == Phase::Rolling || m_phase == Phase::WaitingServer)
    {
        swprintf_s(msgBuf, L"【先攻・後攻決定ダイスロール中...】");
    }
    else if (m_phase == Phase::ShowingResult)
    {
        if (m_decidedFirstPlayer == FirstTurnConstants::PLAYER_ROLE_DRAW)
        {
            swprintf_s(msgBuf, L"青:%d vs 赤:%d 【引き分け！再ロール】", m_p1ResultRoll, m_p2ResultRoll);
        }
        else
        {
            const uint8_t myRole = gameContext.networkManager.IsConnected()
                                       ? gameContext.networkManager.GetAssignedPlayerType()
                                       : FirstTurnConstants::PLAYER_ROLE_P1;
            const bool amIFirst = (m_decidedFirstPlayer == myRole);
            swprintf_s(msgBuf, L"青:%d vs 赤:%d  ->  %s", m_p1ResultRoll, m_p2ResultRoll,
                       amIFirst ? L"【あなたが先攻！】" : L"【あいてが先攻！】");
        }
    }
    gameContext.debugRenderer.DrawText(
        {screenWidth * FirstTurnConstants::HALF_SCALE - FirstTurnConstants::BANNER_TEXT_OFFSET_X,
         FirstTurnConstants::BANNER_TEXT_Y},
        DirectX::SimpleMath::Vector4(1.0f, 0.9f, 0.2f, 1.0f), msgBuf);
}