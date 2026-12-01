//--------------------------------------------------------------------------------------
// File: KnockbackDice.cpp
// 作成者: 福井爽太
// 概要: 撃破時にダイスが弾き飛ばされる吹っ飛び演出を制御するクラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "KnockbackDice.h"
#include <cstdlib>

DirectX::SimpleMath::Vector3
KnockbackDice::ComputeKnockbackDirection(const DirectX::SimpleMath::Vector3& attackerPos,
                                         const DirectX::SimpleMath::Vector3& victimPos) const
{
    DirectX::SimpleMath::Vector3 dir = victimPos - attackerPos;
    dir.y = 0.0f;

    if (dir.LengthSquared() > KnockbackConstants::DIRECTION_THRESHOLD_SQ)
    {
        dir.Normalize();
        return dir;
    }

    return DirectX::SimpleMath::Vector3(0.0f, 0.0f, 1.0f);
}

void KnockbackDice::TriggerKnockback(const DirectX::SimpleMath::Vector3& attackerPos,
                                     const DirectX::SimpleMath::Vector3& victimPos, float duration)
{
    SetPosition(victimPos);

    DirectX::SimpleMath::Vector3 dir = ComputeKnockbackDirection(attackerPos, victimPos);
    m_knockbackVelocity = dir * KnockbackConstants::STRAIGHT_SPEED;

    m_knockbackAngularVel =
        DirectX::SimpleMath::Vector3(static_cast<float>(std::rand() % KnockbackConstants::ANGULAR_VEL_RANGE -
                                                        KnockbackConstants::ANGULAR_VEL_OFFSET),
                                     static_cast<float>(std::rand() % KnockbackConstants::ANGULAR_VEL_RANGE -
                                                        KnockbackConstants::ANGULAR_VEL_OFFSET),
                                     static_cast<float>(std::rand() % KnockbackConstants::ANGULAR_VEL_RANGE -
                                                        KnockbackConstants::ANGULAR_VEL_OFFSET));

    m_timer = 0.0f;
    m_duration = duration;
    m_isActive = true;

    NotifyPlaySound(KnockbackConstants::SE_VOLUME);
}

void KnockbackDice::UpdateKnockbackRotation(float dt)
{
    if (m_knockbackAngularVel.LengthSquared() <= DiceConstants::ANGULAR_VELOCITY_THRESHOLD)
    {
        return;
    }

    DirectX::SimpleMath::Quaternion deltaRot = DirectX::SimpleMath::Quaternion::CreateFromYawPitchRoll(
        m_knockbackAngularVel.y * dt, m_knockbackAngularVel.x * dt, m_knockbackAngularVel.z * dt);
    DirectX::SimpleMath::Quaternion nextRot = GetRotation() * deltaRot;
    nextRot.Normalize();
    SetRotation(nextRot);
}

void KnockbackDice::Update(float dt)
{
    if (!m_isActive)
    {
        return;
    }

    m_timer += dt;
    SetPosition(GetPosition() + m_knockbackVelocity * dt);
    UpdateKnockbackRotation(dt);

    if (m_timer >= m_duration)
    {
        m_isActive = false;
    }
}