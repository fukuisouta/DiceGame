//--------------------------------------------------------------------------------------
// File: KnockbackDice.h
// 作成者: 福井爽太
// 概要: 撃破時にダイスが弾き飛ばされる吹っ飛び演出を制御するクラス
//--------------------------------------------------------------------------------------
#pragma once

#include "Dice.h"

namespace KnockbackConstants
{
    constexpr float DEFAULT_DURATION = 0.5f;          // 吹っ飛びアニメーションの標準再生時間（秒）
    constexpr float STRAIGHT_SPEED = 25.0f;           // 被弾時に弾き飛ばされる水平移動スピード
    constexpr float DIRECTION_THRESHOLD_SQ = 0.0001f; // 吹っ飛び方向ベクトル計算時のゼロ除算防止用閾値
    constexpr int ANGULAR_VEL_RANGE = 81;             // 吹っ飛び回転角速度のランダム生成範囲 (0～80)
    constexpr int ANGULAR_VEL_OFFSET = 40;            // 吹っ飛び回転角速度のオフセット値 (-40～+40)
    constexpr float SE_VOLUME = 1.0f;                 // 打撃・弾き飛ばし発生時の効果音音量
}

// ============================================================================
// 吹っ飛び演出ダイスクラス
// Base: Dice
// ============================================================================
class KnockbackDice : public Dice
{
public:
    KnockbackDice() = default;
    ~KnockbackDice() override = default;

    // 撃破時の吹っ飛び移動・回転パラメータを設定し演出を開始
    void TriggerKnockback(const DirectX::SimpleMath::Vector3& attackerPos,
                          const DirectX::SimpleMath::Vector3& victimPos,
                          float duration = KnockbackConstants::DEFAULT_DURATION);

    // 吹っ飛び動作の直線移動、回転、および演出寿命タイマーの更新
    void Update(float dt) override;

    // 吹っ飛び演出が現在アクティブ（実行中）かどうかを取得
    bool IsActive() const
    {
        return m_isActive;
    }

private:
    // 攻撃者から被弾者への水平方向単位ベクトルを算出する
    DirectX::SimpleMath::Vector3 ComputeKnockbackDirection(const DirectX::SimpleMath::Vector3& attackerPos,
                                                           const DirectX::SimpleMath::Vector3& victimPos) const;

    // 吹っ飛び中の回転姿勢を更新する
    void UpdateKnockbackRotation(float dt);

private:
    DirectX::SimpleMath::Vector3 m_knockbackVelocity = DirectX::SimpleMath::Vector3::Zero;
    DirectX::SimpleMath::Vector3 m_knockbackAngularVel = DirectX::SimpleMath::Vector3::Zero;

    float m_timer = 0.0f;
    float m_duration = KnockbackConstants::DEFAULT_DURATION;
    bool m_isActive = false;
};