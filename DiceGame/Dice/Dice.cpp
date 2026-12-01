//--------------------------------------------------------------------------------------
// File: Dice.cpp
// 作成者: 福井爽太
// 概要: ダイス単体の物理挙動（移動・回転）、トランスフォーム管理、モデル描画を行う基本クラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "Dice.h"
#include <array>
#include <cmath>
#include <cstdlib>

void Dice::Initialize(ID3D11Device* device, ID3D11DeviceContext* context, const std::string& modelPath)
{
    (void)context;

    DirectX::EffectFactory fx(device);
    fx.SetDirectory(DiceConstants::DEFAULT_MODEL_DIR);

    std::wstring wPath(modelPath.begin(), modelPath.end());
    try
    {
        m_model = DirectX::Model::CreateFromCMO(device, wPath.c_str(), fx);
    }
    catch (...)
    {
        // CMOモデルの読み込み失敗時のハンドリング
    }

    m_position = DirectX::SimpleMath::Vector3(0.0f, DiceConstants::DEFAULT_POS_Y, 0.0f);
    m_rotation = DirectX::SimpleMath::Quaternion::Identity;
    m_scale = DirectX::SimpleMath::Vector3::One;
    m_collisionScale = DirectX::SimpleMath::Vector3::One;
    m_velocity = DirectX::SimpleMath::Vector3::Zero;
    m_angularVelocity = DirectX::SimpleMath::Vector3::Zero;
    m_isSettled = false;
    m_emissiveColor = DirectX::SimpleMath::Vector3::Zero;
}

void Dice::Roll(const DirectX::SimpleMath::Vector3& initialImpulse)
{
    m_velocity = initialImpulse * DiceConstants::ROLL_IMPULSE_SCALE;
    m_velocity.y += DiceConstants::ROLL_UPWARD_IMPULSE;

    m_angularVelocity =
        DirectX::SimpleMath::Vector3(static_cast<float>(std::rand() % DiceConstants::ROLL_ANGULAR_VEL_RANGE -
                                                        DiceConstants::ROLL_ANGULAR_VEL_OFFSET),
                                     static_cast<float>(std::rand() % DiceConstants::ROLL_ANGULAR_VEL_RANGE -
                                                        DiceConstants::ROLL_ANGULAR_VEL_OFFSET),
                                     static_cast<float>(std::rand() % DiceConstants::ROLL_ANGULAR_VEL_RANGE -
                                                        DiceConstants::ROLL_ANGULAR_VEL_OFFSET));

    m_isSettled = false;

    NotifyPlaySound(DiceConstants::DEFAULT_SE_VOLUME);
}

void Dice::Update(float dt)
{
    if (m_isSettled)
    {
        return;
    }

    UpdateBouncePhysics(dt);
    UpdateRotation(dt);
    CheckAndSettle();
}

void Dice::UpdateBouncePhysics(float dt)
{
    m_velocity.y -= DiceConstants::GRAVITY * dt;
    DirectX::SimpleMath::Vector3 nextPos = m_position + m_velocity * dt;

    // 床面との衝突および反発・摩擦減衰処理
    if (nextPos.y <= DiceConstants::FLOOR_Y)
    {
        nextPos.y = DiceConstants::FLOOR_Y;

        if (m_velocity.y < 0.0f)
        {
            if (std::abs(m_velocity.y) > DiceConstants::MIN_BOUNCE_SE_SPEED)
            {
                NotifyPlaySound(DiceConstants::BOUNCE_SE_VOLUME);
            }

            m_velocity.y = -m_velocity.y * DiceConstants::BOUNCE_FACTOR;
            if (std::abs(m_velocity.y) < DiceConstants::BOUNCE_STOP_THRESHOLD)
            {
                m_velocity.y = 0.0f;
            }
        }

        m_velocity.x *= DiceConstants::FRICTION_DAMPING;
        m_velocity.z *= DiceConstants::FRICTION_DAMPING;
        m_angularVelocity *= DiceConstants::FRICTION_DAMPING;
    }

    m_position = nextPos;
}

void Dice::UpdateRotation(float dt)
{
    if (m_angularVelocity.LengthSquared() <= DiceConstants::ANGULAR_VELOCITY_THRESHOLD)
    {
        return;
    }

    DirectX::SimpleMath::Quaternion deltaRot = DirectX::SimpleMath::Quaternion::CreateFromYawPitchRoll(
        m_angularVelocity.y * dt, m_angularVelocity.x * dt, m_angularVelocity.z * dt);
    m_rotation = m_rotation * deltaRot;
    m_rotation.Normalize();
}

void Dice::CheckAndSettle()
{
    if (m_position.y <= DiceConstants::FLOOR_Y + DiceConstants::SETTLE_HEIGHT_MARGIN &&
        m_velocity.LengthSquared() < DiceConstants::SETTLE_VELOCITY_THRESHOLD_SQ &&
        m_angularVelocity.LengthSquared() < DiceConstants::SETTLE_VELOCITY_THRESHOLD_SQ)
    {
        m_velocity = DirectX::SimpleMath::Vector3::Zero;
        m_angularVelocity = DirectX::SimpleMath::Vector3::Zero;
        m_position.y = DiceConstants::FLOOR_Y;
        m_isSettled = true;
    }
}

void Dice::Render(ID3D11DeviceContext* context, DirectX::DX11::CommonStates& states,
                  const DirectX::SimpleMath::Matrix& view, const DirectX::SimpleMath::Matrix& proj) const
{
    Render(context, states, GetWorldMatrix(), view, proj);
}

void Dice::Render(ID3D11DeviceContext* context, DirectX::DX11::CommonStates& states,
                  const DirectX::SimpleMath::Matrix& world, const DirectX::SimpleMath::Matrix& view,
                  const DirectX::SimpleMath::Matrix& proj) const
{
    if (!m_model)
    {
        return;
    }

    m_model->UpdateEffects(
        [this](DirectX::IEffect* effect)
        {
            if (auto* basicEffect = dynamic_cast<DirectX::BasicEffect*>(effect))
            {
                basicEffect->SetEmissiveColor(m_emissiveColor);
            }
        });

    m_model->Draw(context, states, world, view, proj);
}

int Dice::GetTopFaceAxisIndex(const DirectX::SimpleMath::Quaternion& rot)
{
    static const std::array<DirectX::SimpleMath::Vector3, DiceConstants::FACE_DIRECTION_COUNT> LOCAL_DIRS = {
        DirectX::SimpleMath::Vector3(0.0f, 1.0f, 0.0f),  // 0: +Y
        DirectX::SimpleMath::Vector3(0.0f, -1.0f, 0.0f), // 1: -Y
        DirectX::SimpleMath::Vector3(0.0f, 0.0f, 1.0f),  // 2: +Z
        DirectX::SimpleMath::Vector3(0.0f, 0.0f, -1.0f), // 3: -Z
        DirectX::SimpleMath::Vector3(1.0f, 0.0f, 0.0f),  // 4: +X
        DirectX::SimpleMath::Vector3(-1.0f, 0.0f, 0.0f)  // 5: -X
    };

    const DirectX::SimpleMath::Vector3 worldUp(0.0f, 1.0f, 0.0f);

    DirectX::SimpleMath::Quaternion invRot = DirectX::SimpleMath::Quaternion::Identity;
    rot.Inverse(invRot);
    DirectX::SimpleMath::Vector3 localUp = DirectX::SimpleMath::Vector3::Transform(worldUp, invRot);

    float maxDot = DiceConstants::DOT_PRODUCT_INIT_MIN;
    int bestIndex = 0;

    for (int i = 0; i < DiceConstants::FACE_DIRECTION_COUNT; ++i)
    {
        float dot = LOCAL_DIRS[i].Dot(localUp);
        if (dot > maxDot)
        {
            maxDot = dot;
            bestIndex = i;
        }
    }

    return bestIndex;
}

int Dice::GetUpwardFace() const
{
    return GetTopFaceFromRotation(m_rotation);
}

int Dice::GetTopFaceFromRotation(const DirectX::SimpleMath::Quaternion& rot) const
{
    // 軸インデックス (0:+Y, 1:-Y, 2:+Z, 3:-Z, 4:+X, 5:-X) に対応する標準ダイス出目
    static const std::array<int, DiceConstants::FACE_DIRECTION_COUNT> FACE_VALUES = {3, 4, 2, 5, 1, 6};
    return FACE_VALUES[GetTopFaceAxisIndex(rot)];
}