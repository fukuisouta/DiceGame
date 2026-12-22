//--------------------------------------------------------------------------------------
// File: KnockbackDice.cpp
// 作成者: 福井爽太
// 概要: 戦闘で撃破されたコマが弾き飛ばされる演出（ノックバック）を制御するクラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "KnockbackDice.h"
#include <cstdlib>

//--------------------------------------------------------------------------------------
// 攻撃者から被弾者への水平単位ベクトルを算出する
//--------------------------------------------------------------------------------------
DirectX::SimpleMath::Vector3
KnockbackDice::ComputeKnockbackDirection(const DirectX::SimpleMath::Vector3& attackerPosition,
                                         const DirectX::SimpleMath::Vector3& victimPosition) const
{
    DirectX::SimpleMath::Vector3 knockbackDirection = victimPosition - attackerPosition;
    knockbackDirection.y = 0.0f; // 高さ差で上下に飛ばないよう水平面へ射影する

    if (knockbackDirection.LengthSquared() > KnockbackConstants::DIRECTION_THRESHOLD_SQ)
    {
        knockbackDirection.Normalize();
        return knockbackDirection;
    }

    // 攻撃者と被弾者がほぼ同座標の場合は、ゼロ除算を避けるため固定方向(+Z)へ飛ばす
    return DirectX::SimpleMath::Vector3(0.0f, 0.0f, 1.0f);
}

//--------------------------------------------------------------------------------------
// ノックバック演出の開始：初速・ランダム回転・再生時間をセットして効果音を鳴らす
//--------------------------------------------------------------------------------------
void KnockbackDice::TriggerKnockback(const DirectX::SimpleMath::Vector3& attackerPosition,
                                     const DirectX::SimpleMath::Vector3& victimPosition, float duration)
{
    SetPosition(victimPosition);

    const DirectX::SimpleMath::Vector3 knockbackDirection = ComputeKnockbackDirection(attackerPosition, victimPosition);
    m_knockbackVelocity = knockbackDirection * KnockbackConstants::STRAIGHT_SPEED;

    // 各軸に -40 〜 +40 の強いランダム角速度を与えて勢いよく吹き飛ぶ見た目にする
    const auto randomAngularAxis = []() -> float
    {
        return static_cast<float>((std::rand() % KnockbackConstants::ANGULAR_VEL_RANGE) -
                                  KnockbackConstants::ANGULAR_VEL_OFFSET);
    };

    m_knockbackAngularVel = DirectX::SimpleMath::Vector3(randomAngularAxis(), randomAngularAxis(), randomAngularAxis());

    m_timer = 0.0f;
    m_duration = duration;
    m_isActive = true;

    NotifyPlaySound(KnockbackConstants::SE_VOLUME);
}

//--------------------------------------------------------------------------------------
// 吹っ飛び中の回転更新
//--------------------------------------------------------------------------------------
void KnockbackDice::UpdateKnockbackRotation(float deltaTime)
{
    if (m_knockbackAngularVel.LengthSquared() <= DiceConstants::ANGULAR_VELOCITY_THRESHOLD)
    {
        return;
    }

    const DirectX::SimpleMath::Quaternion deltaRotation = DirectX::SimpleMath::Quaternion::CreateFromYawPitchRoll(
        m_knockbackAngularVel.y * deltaTime, m_knockbackAngularVel.x * deltaTime, m_knockbackAngularVel.z * deltaTime);

    DirectX::SimpleMath::Quaternion nextRotation = GetRotation() * deltaRotation;
    nextRotation.Normalize();
    SetRotation(nextRotation);
}

//--------------------------------------------------------------------------------------
// 毎フレーム更新：直線移動・回転を行い、指定時間を過ぎたら演出を終了する
//--------------------------------------------------------------------------------------
void KnockbackDice::Update(float deltaTime)
{
    if (!m_isActive)
    {
        return;
    }

    m_timer += deltaTime;
    SetPosition(GetPosition() + (m_knockbackVelocity * deltaTime));
    UpdateKnockbackRotation(deltaTime);

    if (m_timer >= m_duration)
    {
        m_isActive = false;
    }
}