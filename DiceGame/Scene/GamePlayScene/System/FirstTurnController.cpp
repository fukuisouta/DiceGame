#include "pch.h"
#include "FirstTurnController.h"
#include "GameContext.h"
#include "Framework/SoundManager.h"
#include <wrl/client.h>
#include <algorithm>
#include <cmath>
#include <random>

using namespace DirectX;
using namespace DirectX::SimpleMath;

namespace FirstTurnConstants
{
    constexpr float ROLL_DURATION = 2.0f;
    constexpr float WAIT_TENSION_TIME = 0.6f;
    constexpr float RESULT_DISPLAY_TIME = 2.8f;
    constexpr float SPOTLIGHT_FADE_OUT_TIME = 0.6f;
    constexpr float SPOTLIGHT_FADE_IN_SPEED = 2.0f;
}

Quaternion FirstTurnController::GetDiceFaceRotation(int face)
{
    switch (face)
    {
        case 1:
            return Quaternion::CreateFromAxisAngle(Vector3::UnitZ, XM_PIDIV2);
        case 2:
            return Quaternion::CreateFromAxisAngle(Vector3::UnitX, -XM_PIDIV2);
        case 3:
            return Quaternion::Identity;
        case 4:
            return Quaternion::CreateFromAxisAngle(Vector3::UnitX, XM_PI);
        case 5:
            return Quaternion::CreateFromAxisAngle(Vector3::UnitX, XM_PIDIV2);
        case 6:
            return Quaternion::CreateFromAxisAngle(Vector3::UnitZ, -XM_PIDIV2);
        default:
            return Quaternion::Identity;
    }
}

void FirstTurnController::Initialize(ID3D11Device* device, ID3D11DeviceContext* context)
{
    m_p1Dice.Initialize(device, context, "Resources/Models/BlueDice.cmo");
    m_p1Dice.SetPosition(Vector3(-2.2f, 2.5f, 0.0f));
    m_p1Dice.SetRotation(Quaternion::Identity);

    m_p2Dice.Initialize(device, context, "Resources/Models/RedDice.cmo");
    m_p2Dice.SetPosition(Vector3(2.2f, 2.5f, 0.0f));
    m_p2Dice.SetRotation(Quaternion::Identity);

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
        return false;

    outLog = std::move(m_pendingLog);
    m_pendingLog.clear();
    return true;
}

bool FirstTurnController::ConsumeJustFinished()
{
    if (!m_justFinished)
        return false;

    m_justFinished = false;
    return true;
}

void FirstTurnController::Start(GameContext& gameContext)
{
    m_phase = Phase::Rolling;
    m_totalDuration = FirstTurnConstants::ROLL_DURATION;
    m_timer = m_totalDuration;
    m_hasReceivedResult = false;
    m_decidedFirstPlayer = 0;
    m_justFinished = false;

    m_p1Dice.SetEmissiveColor(Vector3::Zero);
    m_p2Dice.SetEmissiveColor(Vector3::Zero);

    m_p1TargetPos = Vector3(-2.2f, 2.2f, 0.0f);
    m_p2TargetPos = Vector3(2.2f, 2.2f, 0.0f);

    m_p1StartPos = Vector3(-5.5f, 3.5f, -9.5f);
    m_p2StartPos = Vector3(5.5f, 3.5f, 9.5f);

    m_p1Dice.SetPosition(m_p1StartPos);
    m_p2Dice.SetPosition(m_p2StartPos);

    static std::mt19937 rng(std::random_device{}());
    std::uniform_int_distribution<int> dist(1, 6);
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
        m_decidedFirstPlayer = (m_p1ResultRoll > m_p2ResultRoll) ? 1 : 2;
        m_hasReceivedResult = true;
    }
}

void FirstTurnController::Update(float dt, GameContext& gameContext)
{
    if (m_phase == Phase::Done)
        return;

    bool isPlayer2 =
        (gameContext.networkManager.IsConnected() && gameContext.networkManager.GetAssignedPlayerType() == 2);

    // 暗転＆スポットライトのフェード制御
    if (m_phase == Phase::Rolling || m_phase == Phase::WaitingServer)
    {
        m_spotlightAlpha = (std::min)(1.0f, m_spotlightAlpha + dt * FirstTurnConstants::SPOTLIGHT_FADE_IN_SPEED);
    }
    else if (m_phase == Phase::ShowingResult && m_timer < FirstTurnConstants::SPOTLIGHT_FADE_OUT_TIME &&
             m_decidedFirstPlayer != 0)
    {
        m_spotlightAlpha = (std::max)(0.0f, m_timer / FirstTurnConstants::SPOTLIGHT_FADE_OUT_TIME);
    }

    if (m_phase == Phase::Rolling)
    {
        m_timer -= dt;

        if (m_timer > 0.0f)
        {
            float t = 1.0f - (m_timer / m_totalDuration);

            auto CalcThrowPos = [](const Vector3& start, const Vector3& target, float progress) -> Vector3
            {
                if (progress < 0.60f)
                {
                    float airT = progress / 0.60f;
                    Vector3 pos = Vector3::Lerp(start, target, airT);
                    pos.y += std::sin(airT * XM_PI) * 4.5f;
                    return pos;
                }
                else
                {
                    float bounceT = (progress - 0.60f) / 0.40f;
                    Vector3 pos = target;
                    pos.y += std::abs(std::sin(bounceT * XM_PI * 2.0f)) * (1.0f - bounceT) * 1.2f;
                    return pos;
                }
            };

            m_p1Dice.SetPosition(CalcThrowPos(m_p1StartPos, m_p1TargetPos, t));
            m_p2Dice.SetPosition(CalcThrowPos(m_p2StartPos, m_p2TargetPos, t));

            Quaternion spin1 = Quaternion::CreateFromYawPitchRoll(dt * 11.0f, dt * 9.0f, dt * 7.5f);
            Quaternion spin2 = Quaternion::CreateFromYawPitchRoll(-dt * 10.5f, dt * 9.5f, -dt * 8.0f);

            if (t < 0.60f)
            {
                m_p1Dice.SetRotation(m_p1Dice.GetRotation() * spin1);
                m_p2Dice.SetRotation(m_p2Dice.GetRotation() * spin2);
            }
            else
            {
                float snapT = ((t - 0.60f) / 0.40f) * 0.35f;
                Quaternion myTargetRot = GetDiceFaceRotation(m_myRollValue);

                if (isPlayer2)
                {
                    m_p1Dice.SetRotation(m_p1Dice.GetRotation() * spin1);
                    m_p2Dice.SetRotation(Quaternion::Slerp(m_p2Dice.GetRotation(), myTargetRot, snapT));
                }
                else
                {
                    m_p1Dice.SetRotation(Quaternion::Slerp(m_p1Dice.GetRotation(), myTargetRot, snapT));
                    m_p2Dice.SetRotation(m_p2Dice.GetRotation() * spin2);
                }
            }
        }
        else
        {
            m_p1Dice.SetPosition(m_p1TargetPos);
            m_p2Dice.SetPosition(m_p2TargetPos);

            if (isPlayer2)
                m_p2Dice.SetRotation(GetDiceFaceRotation(m_myRollValue));
            else
                m_p1Dice.SetRotation(GetDiceFaceRotation(m_myRollValue));

            SoundManager::GetInstance().PlaySE(SEType::DiceRoll, DiceBattleConstants::DICE_SE_VOLUME_LAND);

            m_timer = FirstTurnConstants::WAIT_TENSION_TIME;
            m_phase = Phase::WaitingServer;
        }
    }
    else if (m_phase == Phase::WaitingServer)
    {
        if (m_timer > 0.0f)
        {
            m_timer -= dt;
        }

        if (!m_hasReceivedResult || m_timer > 0.0f)
        {
            if (!m_hasReceivedResult)
            {
                Quaternion waitSpin = Quaternion::CreateFromYawPitchRoll(dt * 11.0f, dt * 9.0f, dt * 7.5f);
                if (isPlayer2)
                    m_p1Dice.SetRotation(m_p1Dice.GetRotation() * waitSpin);
                else
                    m_p2Dice.SetRotation(m_p2Dice.GetRotation() * waitSpin);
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

        if (m_decidedFirstPlayer == 1)
            m_p1Dice.SetEmissiveColor(Vector3(0.45f, 0.4f, 0.1f));
        else if (m_decidedFirstPlayer == 2)
            m_p2Dice.SetEmissiveColor(Vector3(0.45f, 0.4f, 0.1f));

        wchar_t logBuf[128] = {};
        if (m_decidedFirstPlayer == 0)
        {
            swprintf_s(logBuf, L"先攻決めダイス：【%d vs %d】引き分け！再ロールします", m_p1ResultRoll, m_p2ResultRoll);
        }
        else
        {
            uint8_t myRole =
                gameContext.networkManager.IsConnected() ? gameContext.networkManager.GetAssignedPlayerType() : 1;
            bool amIFirst = (m_decidedFirstPlayer == myRole);
            swprintf_s(logBuf, L"先攻決め：青(%d) vs 赤(%d) -> %s", m_p1ResultRoll, m_p2ResultRoll,
                       amIFirst ? L"あなたが先攻！" : L"あいてが先攻！");
        }
        m_pendingLog = logBuf;
    }
    else if (m_phase == Phase::ShowingResult)
    {
        m_timer -= dt;
        if (m_timer <= 0.0f)
        {
            if (m_decidedFirstPlayer == 0)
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
}

void FirstTurnController::Render3D(ID3D11DeviceContext* context, DirectX::CommonStates& states,
                                   DirectX::PrimitiveBatch<DirectX::VertexPositionColor>* colorBatch, DirectX::BasicEffect* colorEffect,
                                   const DirectX::SimpleMath::Matrix& view, const DirectX::SimpleMath::Matrix& proj)
{
    if (m_phase == Phase::Done)
        return;

    if (m_spotlightAlpha > 0.001f && colorBatch && colorEffect)
    {
        Microsoft::WRL::ComPtr<ID3D11Device> device;
        context->GetDevice(device.GetAddressOf());
        if (device)
        {
            void const* colorByteCode = nullptr;
            size_t colorByteCodeLength = 0;
            colorEffect->GetVertexShaderBytecode(&colorByteCode, &colorByteCodeLength);
            Microsoft::WRL::ComPtr<ID3D11InputLayout> colorInputLayout;
            device->CreateInputLayout(VertexPositionColor::InputElements, VertexPositionColor::InputElementCount,
                                      colorByteCode, colorByteCodeLength, colorInputLayout.GetAddressOf());

            context->IASetInputLayout(colorInputLayout.Get());
            context->RSSetState(states.CullNone());
            context->OMSetDepthStencilState(states.DepthNone(), 0);
            context->OMSetBlendState(states.AlphaBlend(), nullptr, 0xFFFFFFFF);

            // 1. 画面全体を2Dで一括暗転
            colorEffect->SetWorld(Matrix::Identity);
            colorEffect->SetView(Matrix::Identity);
            colorEffect->SetProjection(Matrix::CreateOrthographicOffCenter(-1.0f, 1.0f, -1.0f, 1.0f, 0.0f, 1.0f));
            colorEffect->Apply(context);

            colorBatch->Begin();
            {
                Vector4 dimCol(0.0f, 0.0f, 0.0f, 0.68f * m_spotlightAlpha);
                VertexPositionColor v0(Vector3(-1.0f, -1.0f, 0.0f), dimCol);
                VertexPositionColor v1(Vector3(-1.0f, 1.0f, 0.0f), dimCol);
                VertexPositionColor v2(Vector3(1.0f, 1.0f, 0.0f), dimCol);
                VertexPositionColor v3(Vector3(1.0f, -1.0f, 0.0f), dimCol);
                colorBatch->DrawQuad(v0, v1, v2, v3);
            }
            colorBatch->End();

            // 2. 勝敗確定後、勝った（先攻になった）方だけに3Dピンスポットライトを照射
            if (m_phase == Phase::ShowingResult && m_decidedFirstPlayer != 0)
            {
                colorEffect->SetWorld(Matrix::Identity);
                colorEffect->SetView(view);
                colorEffect->SetProjection(proj);
                context->OMSetBlendState(states.Additive(), nullptr, 0xFFFFFFFF);
                colorEffect->Apply(context);

                auto DrawSingleSpot = [&](const Vector3& centerPos, const Vector4& tintColor)
                {
                    const int segments = 32;
                    float topY = 14.0f;
                    float botY = 1.2f;
                    float topRadius = 0.45f;
                    float botRadius = 2.6f;

                    Vector3 topCenter(centerPos.x, topY, centerPos.z);
                    Vector3 botCenter(centerPos.x, botY, centerPos.z);

                    Vector4 topCol(tintColor.x, tintColor.y, tintColor.z, 0.45f * m_spotlightAlpha);
                    Vector4 edgeCol(tintColor.x, tintColor.y, tintColor.z, 0.0f);
                    Vector4 floorCenterCol(tintColor.x, tintColor.y, tintColor.z, 0.65f * m_spotlightAlpha);

                    for (int i = 0; i < segments; ++i)
                    {
                        float a0 = (XM_2PI * i) / segments;
                        float a1 = (XM_2PI * (i + 1)) / segments;

                        Vector3 t0(topCenter.x + std::cos(a0) * topRadius, topY,
                                   topCenter.z + std::sin(a0) * topRadius);
                        Vector3 t1(topCenter.x + std::cos(a1) * topRadius, topY,
                                   topCenter.z + std::sin(a1) * topRadius);
                        Vector3 b0(botCenter.x + std::cos(a0) * botRadius, botY,
                                   botCenter.z + std::sin(a0) * botRadius);
                        Vector3 b1(botCenter.x + std::cos(a1) * botRadius, botY,
                                   botCenter.z + std::sin(a1) * botRadius);

                        colorBatch->DrawQuad(VertexPositionColor(t0, topCol), VertexPositionColor(t1, topCol),
                                             VertexPositionColor(b1, edgeCol), VertexPositionColor(b0, edgeCol));
                        colorBatch->DrawTriangle(VertexPositionColor(botCenter, floorCenterCol),
                                                 VertexPositionColor(b0, edgeCol), VertexPositionColor(b1, edgeCol));
                    }
                };

                colorBatch->Begin();
                if (m_decidedFirstPlayer == 1)
                {
                    DrawSingleSpot(m_p1TargetPos, Vector4(0.85f, 0.93f, 1.0f, 1.0f));
                }
                else if (m_decidedFirstPlayer == 2)
                {
                    DrawSingleSpot(m_p2TargetPos, Vector4(1.0f, 0.88f, 0.80f, 1.0f));
                }
                colorBatch->End();
            }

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
        return;

    wchar_t msgBuf[128] = {};
    if (m_phase == Phase::Rolling || m_phase == Phase::WaitingServer)
    {
        swprintf_s(msgBuf, L"【先攻・後攻決定ダイスロール中...】");
    }
    else if (m_phase == Phase::ShowingResult)
    {
        if (m_decidedFirstPlayer == 0)
        {
            swprintf_s(msgBuf, L"青:%d vs 赤:%d 【引き分け！再ロール】", m_p1ResultRoll, m_p2ResultRoll);
        }
        else
        {
            uint8_t myRole =
                gameContext.networkManager.IsConnected() ? gameContext.networkManager.GetAssignedPlayerType() : 1;
            bool amIFirst = (m_decidedFirstPlayer == myRole);
            swprintf_s(msgBuf, L"青:%d vs 赤:%d  ->  %s", m_p1ResultRoll, m_p2ResultRoll,
                       amIFirst ? L"【あなたが先攻！】" : L"【あいてが先攻！】");
        }
    }
    gameContext.debugRenderer.DrawText({screenWidth * 0.5f - 160.0f, 30.0f}, Vector4(1.0f, 0.9f, 0.2f, 1.0f), msgBuf);
}