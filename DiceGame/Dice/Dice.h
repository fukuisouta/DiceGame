//--------------------------------------------------------------------------------------
// File: Dice.h
// 作成者: 福井爽太
// 概要: ダイス単体の物理挙動（移動・回転）、トランスフォーム管理、モデル描画を行う基本クラス
//--------------------------------------------------------------------------------------
#pragma once

#include <d3d11.h>
#include <SimpleMath.h>
#include <Model.h>
#include <Effects.h>
#include <CommonStates.h>
#include <functional>
#include <memory>
#include <string>

// ============================================================================
// ダイス定数定義
// ============================================================================
namespace DiceConstants
{
    constexpr const wchar_t* DEFAULT_MODEL_DIR = L"Resources/Models"; // デフォルトモデルディレクトリ
    constexpr float DEFAULT_POS_Y = 1.0f;                             // 初期スポーン時のY座標（高さ）
    constexpr float FLOOR_Y = 1.0f;                                   // 床面のY座標境界
    constexpr float GRAVITY = 9.8f;                                   // 重力加速度 (m/s^2)
    constexpr float BOUNCE_FACTOR = 0.2f;                             // 床面バウンド時の反発係数
    constexpr float FRICTION_DAMPING = 0.85f;                         // 摩擦による速度・角速度の減衰率
    constexpr float ROLL_IMPULSE_SCALE = 2.5f;                        // 投擲インパルスの水平倍率
    constexpr float ROLL_UPWARD_IMPULSE = 5.0f;                       // 投擲時に加える初速の上昇量

    constexpr float DEFAULT_SE_VOLUME = 1.0f;            // デフォルトの効果音音量
    constexpr float MIN_BOUNCE_SE_SPEED = 1.0f;          // バウンド音を再生する最小落下速度
    constexpr float BOUNCE_SE_VOLUME = 0.6f;             // バウンド時の効果音音量
    constexpr float BOUNCE_STOP_THRESHOLD = 0.2f;        // バウンド処理を完全停止させる速度閾値
    constexpr float ANGULAR_VELOCITY_THRESHOLD = 0.001f; // 回転運動を計算する最小角速度閾値
    constexpr float SETTLE_HEIGHT_MARGIN = 0.05f;        // 着地・停止判定を行う床面からの許容高さ
    constexpr float SETTLE_VELOCITY_THRESHOLD_SQ = 0.2f; // 着地・停止判定を行う速度・角速度の2乗閾値

    constexpr float DOT_PRODUCT_INIT_MIN = -100.0f; // 上面判定用の内積初期最小値
    constexpr int FACE_DIRECTION_COUNT = 6;         // ダイスの面数（+Y, -Y, +Z, -Z, +X, -X）

    constexpr int ROLL_ANGULAR_VEL_RANGE = 31;  // ロール時のランダム角速度の生成範囲 (0～30)
    constexpr int ROLL_ANGULAR_VEL_OFFSET = 15; // 角速度のオフセット値 (-15～+15にするため)
}

// ============================================================================
// ダイス単体の物理挙動（移動・回転）、トランスフォーム管理、モデル描画を行う基本クラス
// ============================================================================
class Dice
{
public:
    using SoundCallback = std::function<void(float volume)>;

    Dice() = default;
    virtual ~Dice() = default;

    // ダイスモデルのロードおよび初期パラメータのセットアップ
    void Initialize(ID3D11Device* device, ID3D11DeviceContext* context, const std::string& modelPath);

    // 効果音再生コールバックの設定（外部サウンドシステムと疎結合にするため）
    void SetOnPlaySoundCallback(SoundCallback callback)
    {
        m_onPlaySound = std::move(callback);
    }

    // 登録済みの効果音コールバックを安全に呼び出すヘルパー
    void NotifyPlaySound(float volume = DiceConstants::DEFAULT_SE_VOLUME) const
    {
        if (m_onPlaySound)
        {
            m_onPlaySound(volume);
        }
    }

    // --- トランスフォーム (Position / Rotation / Scale) ---

    void SetPosition(const DirectX::SimpleMath::Vector3& pos)
    {
        m_position = pos;
    }
    DirectX::SimpleMath::Vector3 GetPosition() const
    {
        return m_position;
    }

    void SetRotation(const DirectX::SimpleMath::Quaternion& rot)
    {
        m_rotation = rot;
    }
    DirectX::SimpleMath::Quaternion GetRotation() const
    {
        return m_rotation;
    }

    void SetScale(const DirectX::SimpleMath::Vector3& scale)
    {
        m_scale = scale;
    }
    DirectX::SimpleMath::Vector3 GetScale() const
    {
        return m_scale;
    }

    void SetCollisionScale(const DirectX::SimpleMath::Vector3& scale)
    {
        m_collisionScale = scale;
    }
    DirectX::SimpleMath::Vector3 GetCollisionScale() const
    {
        return m_collisionScale;
    }

    DirectX::SimpleMath::Matrix GetWorldMatrix() const
    {
        return DirectX::SimpleMath::Matrix::CreateScale(m_scale) *
               DirectX::SimpleMath::Matrix::CreateFromQuaternion(m_rotation) *
               DirectX::SimpleMath::Matrix::CreateTranslation(m_position);
    }

    // --- 物理パラメータアクセサ ---

    void SetVelocity(const DirectX::SimpleMath::Vector3& velocity)
    {
        m_velocity = velocity;
    }
    DirectX::SimpleMath::Vector3 GetVelocity() const
    {
        return m_velocity;
    }

    void SetAngularVelocity(const DirectX::SimpleMath::Vector3& angularVelocity)
    {
        m_angularVelocity = angularVelocity;
    }
    DirectX::SimpleMath::Vector3 GetAngularVelocity() const
    {
        return m_angularVelocity;
    }

    void SetSettled(bool isSettled)
    {
        m_isSettled = isSettled;
    }
    bool IsSettled() const
    {
        return m_isSettled;
    }

    // --- ロール・物理運動 ---

    void Roll(const DirectX::SimpleMath::Vector3& initialImpulse);

    // --- マテリアル演出 (Emissive) ---

    void SetEmissiveColor(const DirectX::SimpleMath::Vector3& color)
    {
        m_emissiveColor = color;
    }
    DirectX::SimpleMath::Vector3 GetEmissiveColor() const
    {
        return m_emissiveColor;
    }

    virtual void Update(float dt);

    virtual void Render(ID3D11DeviceContext* context, DirectX::DX11::CommonStates& states,
                        const DirectX::SimpleMath::Matrix& view, const DirectX::SimpleMath::Matrix& proj) const;

    virtual void Render(ID3D11DeviceContext* context, DirectX::DX11::CommonStates& states,
                        const DirectX::SimpleMath::Matrix& world, const DirectX::SimpleMath::Matrix& view,
                        const DirectX::SimpleMath::Matrix& proj) const;

    // 現在の姿勢における上面の出目（1～6）を取得
    int GetUpwardFace() const;

    // 指定された回転姿勢クォータニオンにおける上面の出目（1～6）を計算
    int GetTopFaceFromRotation(const DirectX::SimpleMath::Quaternion& rot) const;

    // 指定姿勢で最も真上(+Y)に近いローカル軸インデックス (0:+Y, 1:-Y, 2:+Z, 3:-Z, 4:+X, 5:-X) を返す共通ヘルパー
    static int GetTopFaceAxisIndex(const DirectX::SimpleMath::Quaternion& rot);

private:
    // 重力移動および床面バウンド・摩擦減衰を計算する
    void UpdateBouncePhysics(float dt);

    // 角速度に応じた姿勢クォータニオンの回転更新を行う
    void UpdateRotation(float dt);

    // 着地・停止条件を満たしたか判定し、静止状態へ確定させる
    void CheckAndSettle();

private:
    DirectX::SimpleMath::Vector3 m_position = DirectX::SimpleMath::Vector3::Zero;
    DirectX::SimpleMath::Quaternion m_rotation = DirectX::SimpleMath::Quaternion::Identity;
    DirectX::SimpleMath::Vector3 m_scale = DirectX::SimpleMath::Vector3(1.0f, 1.0f, 1.0f);
    DirectX::SimpleMath::Vector3 m_collisionScale = DirectX::SimpleMath::Vector3(1.0f, 1.0f, 1.0f);

    DirectX::SimpleMath::Vector3 m_velocity = DirectX::SimpleMath::Vector3::Zero;
    DirectX::SimpleMath::Vector3 m_angularVelocity = DirectX::SimpleMath::Vector3::Zero;

    bool m_isSettled = false;
    DirectX::SimpleMath::Vector3 m_emissiveColor = DirectX::SimpleMath::Vector3::Zero;

    std::unique_ptr<DirectX::Model> m_model = nullptr;
    SoundCallback m_onPlaySound = nullptr;
};