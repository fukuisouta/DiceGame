//--------------------------------------------------------------------------------------
// File: Dice.h
// 作成者: 福井爽太
// 概要: 3Dサイコロ単体の物理挙動（重力・バウンド・回転）、姿勢管理、
//       および上面の出目判定・モデル描画を担う基底クラス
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
// ダイスの物理挙動・描画・出目判定に関する定数定義
// ============================================================================
namespace DiceConstants
{
    // --- モデル・空間配置 ---
    constexpr const wchar_t* DEFAULT_MODEL_DIR = L"Resources/Models"; // CMOモデルの基準ディレクトリ
    constexpr float DEFAULT_POS_Y = 1.0f;                             // 初期スポーン時のY座標（盤面上に載る高さ）
    constexpr float FLOOR_Y = 1.0f;                                   // バウンド判定を行う床面のY座標

    // --- 物理挙動パラメータ ---
    constexpr float GRAVITY = 9.8f;                      // 重力加速度 (m/s^2)
    constexpr float BOUNCE_FACTOR = 0.2f;                // 床面バウンド時の反発係数（跳ねすぎを抑えて低めに設定）
    constexpr float FRICTION_DAMPING = 0.85f;            // 接地フレームごとの速度・角速度減衰率
    constexpr float ROLL_IMPULSE_SCALE = 2.5f;           // 投擲インパルスの水平方向倍率
    constexpr float ROLL_UPWARD_IMPULSE = 5.0f;          // 投擲時に必ず与える上向きの初速
    constexpr float BOUNCE_STOP_THRESHOLD = 0.2f;        // 微小な上下震えを止めるためY速度を0にする閾値
    constexpr float ANGULAR_VELOCITY_THRESHOLD = 0.001f; // これ以下の角速度は回転計算を省略する
    constexpr float SETTLE_HEIGHT_MARGIN = 0.05f;        // 静止判定を許可する床面からの許容誤差
    constexpr float SETTLE_VELOCITY_THRESHOLD_SQ = 0.2f; // 静止判定に用いる速度・角速度の2乗上限

    // --- 効果音 ---
    constexpr float DEFAULT_SE_VOLUME = 1.0f;   // 投擲時の標準効果音音量
    constexpr float MIN_BOUNCE_SE_SPEED = 1.0f; // 連続再生を防ぐため、バウンド音を鳴らす最小落下速度
    constexpr float BOUNCE_SE_VOLUME = 0.6f;    // バウンド時の効果音音量

    // --- 出目判定・ランダム角速度生成 ---
    constexpr float DOT_PRODUCT_INIT_MIN = -100.0f; // 最大内積探索の初期値（取り得る最小値-1より十分小さい値）
    constexpr int FACE_DIRECTION_COUNT = 6;         // 立方体の面数（+Y, -Y, +Z, -Z, +X, -X）
    constexpr int ROLL_ANGULAR_VEL_RANGE = 31;      // ランダム角速度の生成幅（0〜30）
    constexpr int ROLL_ANGULAR_VEL_OFFSET = 15;     // 0〜30 を -15〜+15 の範囲へずらすオフセット
}

// ============================================================================
// 3Dダイス基底クラス
// 物理運動（Roll / Update）、モデル描画（Render）、姿勢からの上面出目判定を提供する
// ============================================================================
class Dice
{
public:
    /// @brief 効果音再生を外部サウンドシステムへ委譲するコールバック型
    /// @param volume 再生音量（通常 0.0〜1.0 以上）
    using SoundCallback = std::function<void(float volume)>;

    Dice() = default;
    virtual ~Dice() = default;

    /// @brief 指定パスのCMOモデルを読み込み、トランスフォームと物理状態を初期化する
    /// @param device Direct3Dデバイス
    /// @param context Direct3Dデバイスコンテキスト（基底互換のため受け取り、現在は未使用）
    /// @param modelPath 読み込むCMOモデルファイルのパス
    void Initialize(ID3D11Device* device, ID3D11DeviceContext* context, const std::string& modelPath);

    /// @brief 効果音再生コールバックを登録する（サウンド管理クラスとの疎結合を保つため）
    void SetOnPlaySoundCallback(SoundCallback callback)
    {
        m_onPlaySound = std::move(callback);
    }

    /// @brief 登録済みの効果音コールバックが存在する場合のみ安全に再生通知を送る
    /// @param volume 再生音量
    void NotifyPlaySound(float volume = DiceConstants::DEFAULT_SE_VOLUME) const
    {
        if (m_onPlaySound)
        {
            m_onPlaySound(volume);
        }
    }

    // ------------------------------------------------------------------------
    // トランスフォームアクセサ（位置・回転姿勢・スケール）
    // ------------------------------------------------------------------------

    void SetPosition(const DirectX::SimpleMath::Vector3& position)
    {
        m_position = position;
    }
    DirectX::SimpleMath::Vector3 GetPosition() const
    {
        return m_position;
    }

    void SetRotation(const DirectX::SimpleMath::Quaternion& rotation)
    {
        m_rotation = rotation;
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

    void SetCollisionScale(const DirectX::SimpleMath::Vector3& collisionScale)
    {
        m_collisionScale = collisionScale;
    }
    DirectX::SimpleMath::Vector3 GetCollisionScale() const
    {
        return m_collisionScale;
    }

    /// @brief 現在のスケール・回転・平行移動を合成したワールド変換行列を返す
    DirectX::SimpleMath::Matrix GetWorldMatrix() const
    {
        return DirectX::SimpleMath::Matrix::CreateScale(m_scale) *
               DirectX::SimpleMath::Matrix::CreateFromQuaternion(m_rotation) *
               DirectX::SimpleMath::Matrix::CreateTranslation(m_position);
    }

    // ------------------------------------------------------------------------
    // 物理パラメータアクセサ（速度・角速度・静止フラグ）
    // ------------------------------------------------------------------------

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

    // ------------------------------------------------------------------------
    // アクション・マテリアル演出
    // ------------------------------------------------------------------------

    /// @brief 投擲インパルスとランダムな角速度を与えてサイコロを物理的に転がし始める
    /// @param initialImpulse 水平方向の基準インパルスベクトル
    void Roll(const DirectX::SimpleMath::Vector3& initialImpulse);

    /// @brief 選択中ハイライトなどに使用する自己発光色を設定する
    void SetEmissiveColor(const DirectX::SimpleMath::Vector3& emissiveColor)
    {
        m_emissiveColor = emissiveColor;
    }
    DirectX::SimpleMath::Vector3 GetEmissiveColor() const
    {
        return m_emissiveColor;
    }

    // ------------------------------------------------------------------------
    // フレーム更新・描画
    // ------------------------------------------------------------------------

    /// @brief 物理運動（重力・バウンド・回転・静止判定）を1フレーム分進める
    /// @param deltaTime 前フレームからの経過時間（秒）
    virtual void Update(float deltaTime);

    /// @brief 自身のワールド行列を使用してダイスモデルを描画する
    virtual void Render(ID3D11DeviceContext* context, DirectX::DX11::CommonStates& states,
                        const DirectX::SimpleMath::Matrix& view, const DirectX::SimpleMath::Matrix& proj) const;

    /// @brief 外部から指定されたワールド行列を使用してダイスモデルを描画する
    virtual void Render(ID3D11DeviceContext* context, DirectX::DX11::CommonStates& states,
                        const DirectX::SimpleMath::Matrix& world, const DirectX::SimpleMath::Matrix& view,
                        const DirectX::SimpleMath::Matrix& proj) const;

    // ------------------------------------------------------------------------
    // 上面出目判定
    // ------------------------------------------------------------------------

    /// @brief 現在の姿勢における上面（+Y方向）の出目（1〜6）を取得する
    int GetUpwardFace() const;

    /// @brief 任意の回転クォータニオンにおける上面（+Y方向）の出目（1〜6）を取得する
    int GetTopFaceFromRotation(const DirectX::SimpleMath::Quaternion& rotation) const;

    /// @brief 指定姿勢で最もワールド上方向(+Y)に近いローカル軸のインデックスを返す
    /// @return 0:+Y, 1:-Y, 2:+Z, 3:-Z, 4:+X, 5:-X
    static int GetTopFaceAxisIndex(const DirectX::SimpleMath::Quaternion& rotation);

private:
    /// @brief 重力落下と床面衝突時の反発・摩擦減衰を計算して位置を更新する
    void UpdateBouncePhysics(float deltaTime);

    /// @brief 角速度をクォータニオン差分に変換して姿勢を更新する
    void UpdateRotation(float deltaTime);

    /// @brief 速度・角速度・高さの条件を満たした場合に物理運動を停止して床へ確定させる
    void CheckAndSettle();

private:
    // --- トランスフォーム状態 ---
    DirectX::SimpleMath::Vector3 m_position = DirectX::SimpleMath::Vector3::Zero;
    DirectX::SimpleMath::Quaternion m_rotation = DirectX::SimpleMath::Quaternion::Identity;
    DirectX::SimpleMath::Vector3 m_scale = DirectX::SimpleMath::Vector3(1.0f, 1.0f, 1.0f);
    DirectX::SimpleMath::Vector3 m_collisionScale = DirectX::SimpleMath::Vector3(1.0f, 1.0f, 1.0f);

    // --- 物理運動状態 ---
    DirectX::SimpleMath::Vector3 m_velocity = DirectX::SimpleMath::Vector3::Zero;
    DirectX::SimpleMath::Vector3 m_angularVelocity = DirectX::SimpleMath::Vector3::Zero;
    bool m_isSettled = false; // trueの間は物理更新をスキップする

    // --- 描画・外部連携 ---
    DirectX::SimpleMath::Vector3 m_emissiveColor = DirectX::SimpleMath::Vector3::Zero;
    std::unique_ptr<DirectX::Model> m_model = nullptr;
    SoundCallback m_onPlaySound = nullptr;
};