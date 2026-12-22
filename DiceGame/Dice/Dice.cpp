//--------------------------------------------------------------------------------------
// File: Dice.cpp
// 作成者: 福井爽太
// 概要: 3Dサイコロ単体の物理挙動（重力・バウンド・回転）、姿勢管理、
//       および上面の出目判定・モデル描画の実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "Dice.h"
#include <array>
#include <cmath>
#include <cstdlib>

//--------------------------------------------------------------------------------------
// 初期化：CMOモデルのロードと全物理・描画パラメータのリセット
//--------------------------------------------------------------------------------------
void Dice::Initialize(ID3D11Device* device, ID3D11DeviceContext* context, const std::string& modelPath)
{
    (void)context;

    DirectX::EffectFactory effectFactory(device);
    effectFactory.SetDirectory(DiceConstants::DEFAULT_MODEL_DIR);

    const std::wstring wideModelPath(modelPath.begin(), modelPath.end());
    try
    {
        m_model = DirectX::Model::CreateFromCMO(device, wideModelPath.c_str(), effectFactory);
    }
    catch (...)
    {
        // モデル読込失敗時は m_model を nullptr のままにし、Render() 側で安全にスキップする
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

//--------------------------------------------------------------------------------------
// 投擲開始：基準インパルスに上昇速度とランダムな回転角速度を加えて物理運動を開始する
//--------------------------------------------------------------------------------------
void Dice::Roll(const DirectX::SimpleMath::Vector3& initialImpulse)
{
    m_velocity = initialImpulse * DiceConstants::ROLL_IMPULSE_SCALE;
    m_velocity.y += DiceConstants::ROLL_UPWARD_IMPULSE;

    // 各軸に -15 〜 +15 のランダムな角速度を与えて自然な転がり演出を作る
    const auto randomAngularAxis = []() -> float
    {
        return static_cast<float>((std::rand() % DiceConstants::ROLL_ANGULAR_VEL_RANGE) -
                                  DiceConstants::ROLL_ANGULAR_VEL_OFFSET);
    };

    m_angularVelocity = DirectX::SimpleMath::Vector3(randomAngularAxis(), randomAngularAxis(), randomAngularAxis());

    m_isSettled = false;

    NotifyPlaySound(DiceConstants::DEFAULT_SE_VOLUME);
}

//--------------------------------------------------------------------------------------
// 毎フレーム更新：静止済みならスキップし、重力・回転・静止判定を順に実行する
//--------------------------------------------------------------------------------------
void Dice::Update(float deltaTime)
{
    if (m_isSettled)
    {
        return;
    }

    UpdateBouncePhysics(deltaTime);
    UpdateRotation(deltaTime);
    CheckAndSettle();
}

//--------------------------------------------------------------------------------------
// 重力移動・床面バウンド・接地摩擦減衰の計算
//--------------------------------------------------------------------------------------
void Dice::UpdateBouncePhysics(float deltaTime)
{
    m_velocity.y -= DiceConstants::GRAVITY * deltaTime;
    DirectX::SimpleMath::Vector3 nextPosition = m_position + (m_velocity * deltaTime);

    // 床面以下へめり込んだ場合のみ、位置を床面へ戻して反発と摩擦を適用する
    if (nextPosition.y <= DiceConstants::FLOOR_Y)
    {
        nextPosition.y = DiceConstants::FLOOR_Y;

        if (m_velocity.y < 0.0f)
        {
            // 落下速度が十分なときだけ着地音を鳴らし、微小バウンド時の連続SEを防ぐ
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

        // 接地中の滑り・回転を徐々に減衰させる
        m_velocity.x *= DiceConstants::FRICTION_DAMPING;
        m_velocity.z *= DiceConstants::FRICTION_DAMPING;
        m_angularVelocity *= DiceConstants::FRICTION_DAMPING;
    }

    m_position = nextPosition;
}

//--------------------------------------------------------------------------------------
// 角速度に応じた姿勢クォータニオンの更新
//--------------------------------------------------------------------------------------
void Dice::UpdateRotation(float deltaTime)
{
    if (m_angularVelocity.LengthSquared() <= DiceConstants::ANGULAR_VELOCITY_THRESHOLD)
    {
        return;
    }

    const DirectX::SimpleMath::Quaternion deltaRotation = DirectX::SimpleMath::Quaternion::CreateFromYawPitchRoll(
        m_angularVelocity.y * deltaTime, m_angularVelocity.x * deltaTime, m_angularVelocity.z * deltaTime);

    m_rotation = m_rotation * deltaRotation;

    // 浮動小数点誤差の蓄積によるスケール崩れを防ぐため毎回正規化する
    m_rotation.Normalize();
}

//--------------------------------------------------------------------------------------
// 静止判定：床面付近で速度・角速度が十分小さくなったら停止状態へ確定させる
//--------------------------------------------------------------------------------------
void Dice::CheckAndSettle()
{
    const bool isNearFloor = (m_position.y <= DiceConstants::FLOOR_Y + DiceConstants::SETTLE_HEIGHT_MARGIN);
    const bool isSlowEnough = (m_velocity.LengthSquared() < DiceConstants::SETTLE_VELOCITY_THRESHOLD_SQ);
    const bool isRotationSlowEnough = (m_angularVelocity.LengthSquared() < DiceConstants::SETTLE_VELOCITY_THRESHOLD_SQ);

    if (isNearFloor && isSlowEnough && isRotationSlowEnough)
    {
        m_velocity = DirectX::SimpleMath::Vector3::Zero;
        m_angularVelocity = DirectX::SimpleMath::Vector3::Zero;
        m_position.y = DiceConstants::FLOOR_Y;
        m_isSettled = true;
    }
}

//--------------------------------------------------------------------------------------
// 描画処理
//--------------------------------------------------------------------------------------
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

    // 選択中コマのハイライトなど、外部から指定された自己発光色を全メッシュエフェクトへ反映する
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

//--------------------------------------------------------------------------------------
// 上面判定ヘルパー：最も真上(+Y)に近いローカル軸のインデックスを返す
// 戻り値: 0:+Y, 1:-Y, 2:+Z, 3:-Z, 4:+X, 5:-X
//--------------------------------------------------------------------------------------
int Dice::GetTopFaceAxisIndex(const DirectX::SimpleMath::Quaternion& rotation)
{
    static const std::array<DirectX::SimpleMath::Vector3, DiceConstants::FACE_DIRECTION_COUNT> LOCAL_FACE_NORMALS = {
        DirectX::SimpleMath::Vector3(0.0f, 1.0f, 0.0f),  // 0: +Y
        DirectX::SimpleMath::Vector3(0.0f, -1.0f, 0.0f), // 1: -Y
        DirectX::SimpleMath::Vector3(0.0f, 0.0f, 1.0f),  // 2: +Z
        DirectX::SimpleMath::Vector3(0.0f, 0.0f, -1.0f), // 3: -Z
        DirectX::SimpleMath::Vector3(1.0f, 0.0f, 0.0f),  // 4: +X
        DirectX::SimpleMath::Vector3(-1.0f, 0.0f, 0.0f)  // 5: -X
    };

    // ワールドの真上ベクトルをダイスのローカル座標系へ逆変換し、各面の法線との内積を比較する
    const DirectX::SimpleMath::Vector3 worldUp(0.0f, 1.0f, 0.0f);
    DirectX::SimpleMath::Quaternion inverseRotation = DirectX::SimpleMath::Quaternion::Identity;
    rotation.Inverse(inverseRotation);
    const DirectX::SimpleMath::Vector3 localUp = DirectX::SimpleMath::Vector3::Transform(worldUp, inverseRotation);

    float maxDotProduct = DiceConstants::DOT_PRODUCT_INIT_MIN;
    int bestAxisIndex = 0;

    for (int axisIndex = 0; axisIndex < DiceConstants::FACE_DIRECTION_COUNT; ++axisIndex)
    {
        const float dotProduct = LOCAL_FACE_NORMALS[axisIndex].Dot(localUp);
        if (dotProduct > maxDotProduct)
        {
            maxDotProduct = dotProduct;
            bestAxisIndex = axisIndex;
        }
    }

    return bestAxisIndex;
}

int Dice::GetUpwardFace() const
{
    return GetTopFaceFromRotation(m_rotation);
}

int Dice::GetTopFaceFromRotation(const DirectX::SimpleMath::Quaternion& rotation) const
{
    // 軸インデックス（0:+Y, 1:-Y, 2:+Z, 3:-Z, 4:+X, 5:-X）と標準6面ダイスの出目対応表
    static const std::array<int, DiceConstants::FACE_DIRECTION_COUNT> FACE_VALUES_BY_AXIS = {
        3, // +Y
        4, // -Y
        2, // +Z
        5, // -Z
        1, // +X
        6  // -X
    };

    return FACE_VALUES_BY_AXIS[GetTopFaceAxisIndex(rotation)];
}