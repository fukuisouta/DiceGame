//--------------------------------------------------------------------------------------
// File: KnockbackDice.h
// 作成者: 福井爽太
// 概要: 戦闘で撃破されたコマが弾き飛ばされる演出（ノックバック）を制御するダイスクラス
//--------------------------------------------------------------------------------------
#pragma once

#include "Dice.h"

// ============================================================================
// 撃破時ノックバック演出用定数定義
// ============================================================================
namespace KnockbackConstants
{
    constexpr float DEFAULT_DURATION = 0.5f;          // 吹っ飛び演出の標準再生時間（秒）
    constexpr float STRAIGHT_SPEED = 25.0f;           // 弾き飛ばされる水平方向の初速
    constexpr float DIRECTION_THRESHOLD_SQ = 0.0001f; // 同座標時のゼロ除算を避ける方向ベクトル長2乗閾値
    constexpr int ANGULAR_VEL_RANGE = 81;             // ランダム回転角速度の生成幅（0〜80）
    constexpr int ANGULAR_VEL_OFFSET = 40;            // 0〜80 を -40〜+40 の範囲へずらすオフセット
    constexpr float SE_VOLUME = 1.0f;                 // 打撃・吹っ飛び開始時の効果音音量
}

// ============================================================================
// 撃破時吹っ飛び演出ダイスクラス
// Base: Dice（物理バウンドは使わず、直線移動＋高速回転で爽快な撃破演出を行う）
// ============================================================================
class KnockbackDice : public Dice
{
public:
    KnockbackDice() = default;
    ~KnockbackDice() override = default;

    /// @brief 攻撃者から被弾者へ向かう水平方向へ弾き飛ばす演出を開始する
    /// @param attackerPosition 攻撃側コマのワールド位置
    /// @param victimPosition 撃破された側コマのワールド位置（演出開始位置）
    /// @param duration 演出の継続時間（秒）
    void TriggerKnockback(const DirectX::SimpleMath::Vector3& attackerPosition,
                          const DirectX::SimpleMath::Vector3& victimPosition,
                          float duration = KnockbackConstants::DEFAULT_DURATION);

    /// @brief 演出中の直線移動・高速回転・寿命タイマーを更新する
    /// @param deltaTime 前フレームからの経過時間（秒）
    void Update(float deltaTime) override;

    /// @brief 現在ノックバック演出を再生中かどうかを返す
    bool IsActive() const
    {
        return m_isActive;
    }

private:
    /// @brief 攻撃者から被弾者への水平方向単位ベクトルを算出する（同座標時は +Z を返す）
    DirectX::SimpleMath::Vector3 ComputeKnockbackDirection(const DirectX::SimpleMath::Vector3& attackerPosition,
                                                           const DirectX::SimpleMath::Vector3& victimPosition) const;

    /// @brief 吹っ飛び中の回転角速度をクォータニオン姿勢へ反映する
    void UpdateKnockbackRotation(float deltaTime);

private:
    DirectX::SimpleMath::Vector3 m_knockbackVelocity = DirectX::SimpleMath::Vector3::Zero;   // 吹っ飛び移動速度
    DirectX::SimpleMath::Vector3 m_knockbackAngularVel = DirectX::SimpleMath::Vector3::Zero; // 吹っ飛び回転角速度

    float m_timer = 0.0f;                                    // 演出開始からの経過時間（秒）
    float m_duration = KnockbackConstants::DEFAULT_DURATION; // 演出の合計再生時間（秒）
    bool m_isActive = false;                                 // trueの間だけ更新・描画対象になる
};