#include "pch.h"
#include "KnockbackDice.h"
#include <cstdlib>

using namespace DirectX;
using namespace DirectX::SimpleMath;

void KnockbackDice::TriggerKnockback(const Vector3& attackerPos, const Vector3& victimPos, float duration)
{
    m_position = victimPos;

    Vector3 dir = victimPos - attackerPos;
    dir.y = 0.0f;
    if (dir.LengthSquared() > KnockbackConstants::DIRECTION_THRESHOLD_SQ)
    {
        dir.Normalize();
    }
    else
    {
        dir = Vector3(0.0f, 0.0f, 1.0f);
    }

    m_knockbackVelocity = dir * KnockbackConstants::STRAIGHT_SPEED;

    m_knockbackAngularVel = Vector3(
        static_cast<float>(rand() % KnockbackConstants::ANGULAR_VEL_RANGE - KnockbackConstants::ANGULAR_VEL_OFFSET),
        static_cast<float>(rand() % KnockbackConstants::ANGULAR_VEL_RANGE - KnockbackConstants::ANGULAR_VEL_OFFSET),
        static_cast<float>(rand() % KnockbackConstants::ANGULAR_VEL_RANGE - KnockbackConstants::ANGULAR_VEL_OFFSET));

    m_timer = 0.0f;
    m_duration = duration;
    m_isActive = true;

    NotifyPlaySound(KnockbackConstants::SE_VOLUME);
}

void KnockbackDice::Update(float dt)
{
    if (!m_isActive)
        return;

    m_timer += dt;
    m_position += m_knockbackVelocity * dt;

    if (m_knockbackAngularVel.LengthSquared() > DiceConstants::ANGULAR_VELOCITY_THRESHOLD)
    {
        Quaternion deltaRot = Quaternion::CreateFromYawPitchRoll(
            m_knockbackAngularVel.y * dt, m_knockbackAngularVel.x * dt, m_knockbackAngularVel.z * dt);
        m_rotation = m_rotation * deltaRot;
        m_rotation.Normalize();
    }

    if (m_timer >= m_duration)
    {
        m_isActive = false;
    }
}