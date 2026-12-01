#include "pch.h"
#include "Dice.h"
#include <array>
#include <cmath>
#include <cstdlib>

using namespace DirectX;
using namespace DirectX::SimpleMath;

void Dice::Initialize(ID3D11Device* device, ID3D11DeviceContext* context, const std::string& modelPath)
{
    (void)context;

    EffectFactory fx(device);
    fx.SetDirectory(DiceConstants::DEFAULT_MODEL_DIR);

    std::wstring wPath(modelPath.begin(), modelPath.end());
    try
    {
        m_model = Model::CreateFromCMO(device, wPath.c_str(), fx);
    }
    catch (...)
    {
        // CMOモデルの読み込み失敗時のハンドリング
    }

    m_position = Vector3(0.0f, DiceConstants::DEFAULT_POS_Y, 0.0f);
    m_rotation = Quaternion::Identity;
    m_scale = Vector3::One;
    m_collisionScale = Vector3::One;
    m_velocity = Vector3::Zero;
    m_angularVelocity = Vector3::Zero;
    m_isSettled = false;
    m_emissiveColor = Vector3::Zero;
}

void Dice::Roll(const Vector3& initialImpulse)
{
    m_velocity = initialImpulse * DiceConstants::ROLL_IMPULSE_SCALE;
    m_velocity.y += DiceConstants::ROLL_UPWARD_IMPULSE;

    m_angularVelocity = Vector3(
        static_cast<float>(rand() % DiceConstants::ROLL_ANGULAR_VEL_RANGE - DiceConstants::ROLL_ANGULAR_VEL_OFFSET),
        static_cast<float>(rand() % DiceConstants::ROLL_ANGULAR_VEL_RANGE - DiceConstants::ROLL_ANGULAR_VEL_OFFSET),
        static_cast<float>(rand() % DiceConstants::ROLL_ANGULAR_VEL_RANGE - DiceConstants::ROLL_ANGULAR_VEL_OFFSET));

    m_isSettled = false;

    NotifyPlaySound(1.0f);
}

void Dice::Update(float dt)
{
    if (m_isSettled)
    {
        return;
    }

    m_velocity.y -= DiceConstants::GRAVITY * dt;
    Vector3 nextPos = m_position + m_velocity * dt;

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

    if (m_angularVelocity.LengthSquared() > DiceConstants::ANGULAR_VELOCITY_THRESHOLD)
    {
        Quaternion deltaRot = Quaternion::CreateFromYawPitchRoll(m_angularVelocity.y * dt, m_angularVelocity.x * dt,
                                                                 m_angularVelocity.z * dt);
        m_rotation = m_rotation * deltaRot;
        m_rotation.Normalize();
    }

    if (m_position.y <= DiceConstants::FLOOR_Y + DiceConstants::SETTLE_HEIGHT_MARGIN &&
        m_velocity.LengthSquared() < DiceConstants::SETTLE_VELOCITY_THRESHOLD_SQ &&
        m_angularVelocity.LengthSquared() < DiceConstants::SETTLE_VELOCITY_THRESHOLD_SQ)
    {
        m_velocity = Vector3::Zero;
        m_angularVelocity = Vector3::Zero;
        m_position.y = DiceConstants::FLOOR_Y;
        m_isSettled = true;
    }
}

void Dice::Render(ID3D11DeviceContext* context, DX11::CommonStates& states, const Matrix& view,
                  const Matrix& proj) const
{
    Render(context, states, GetWorldMatrix(), view, proj);
}

void Dice::Render(ID3D11DeviceContext* context, DX11::CommonStates& states, const Matrix& world, const Matrix& view,
                  const Matrix& proj) const
{
    if (!m_model)
        return;

    m_model->UpdateEffects(
        [this](IEffect* effect)
        {
            if (auto basicEffect = dynamic_cast<BasicEffect*>(effect))
            {
                basicEffect->SetEmissiveColor(m_emissiveColor);
            }
        });

    m_model->Draw(context, states, world, view, proj);
}

int Dice::GetTopFaceAxisIndex(const Quaternion& rot)
{
    static const std::array<Vector3, DiceConstants::FACE_DIRECTION_COUNT> kLocalDirs = {
        Vector3(0.0f, 1.0f, 0.0f),  // 0: +Y
        Vector3(0.0f, -1.0f, 0.0f), // 1: -Y
        Vector3(0.0f, 0.0f, 1.0f),  // 2: +Z
        Vector3(0.0f, 0.0f, -1.0f), // 3: -Z
        Vector3(1.0f, 0.0f, 0.0f),  // 4: +X
        Vector3(-1.0f, 0.0f, 0.0f)  // 5: -X
    };

    const Vector3 worldUp(0.0f, 1.0f, 0.0f);

    Quaternion invRot;
    rot.Inverse(invRot);
    Vector3 localUp = Vector3::Transform(worldUp, invRot);

    float maxDot = DiceConstants::DOT_PRODUCT_INIT_MIN;
    int bestIndex = 0;

    for (int i = 0; i < DiceConstants::FACE_DIRECTION_COUNT; ++i)
    {
        float dot = kLocalDirs[i].Dot(localUp);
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

int Dice::GetTopFaceFromRotation(const Quaternion& rot) const
{
    // 軸インデックス (0:+Y, 1:-Y, 2:+Z, 3:-Z, 4:+X, 5:-X) に対応する標準ダイス出目
    static const std::array<int, DiceConstants::FACE_DIRECTION_COUNT> kFaceValues = {3, 4, 2, 5, 1, 6};
    return kFaceValues[GetTopFaceAxisIndex(rot)];
}