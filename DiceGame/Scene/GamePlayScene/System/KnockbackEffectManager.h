//--------------------------------------------------------------------------------------
// File: KnockbackEffectManager.h
// 作成者: 福井爽太
// 概要: 撃破時の吹っ飛びダイス演出の生成・更新・描画・自動破棄を一元管理するマネージャークラス
//--------------------------------------------------------------------------------------
#pragma once

#include <memory>
#include <string>
#include <vector>
#include <d3d11.h>
#include <CommonStates.h>
#include <SimpleMath.h>
#include "Dice/KnockbackDice.h"

// ============================================================================
// 撃破吹っ飛び演出定数定義
// ============================================================================
namespace KnockbackEffectConstants
{
    constexpr float DEFAULT_DURATION = 0.8f;                                // 吹っ飛びアニメーション時間（秒）
    constexpr const char* DEFAULT_MODEL_PATH = "Resources/Models/Dice.cmo"; // デフォルトのダイスモデルパス
}

// ============================================================================
// 撃破時の吹っ飛びダイス演出を一元管理するマネージャー
// ============================================================================
class KnockbackEffectManager
{
public:
    KnockbackEffectManager() = default;
    ~KnockbackEffectManager() = default;

    /// @brief 吹っ飛びダイスを生成して演出リストに追加する
    void Spawn(ID3D11Device* device, ID3D11DeviceContext* context, const DirectX::SimpleMath::Vector3& attackerPos,
               const DirectX::SimpleMath::Vector3& victimPos,
               const std::string& modelPath = KnockbackEffectConstants::DEFAULT_MODEL_PATH,
               float duration = KnockbackEffectConstants::DEFAULT_DURATION);

    /// @brief 全吹っ飛び演出の更新と終了済みインスタンスの自動破棄を行う
    void Update(float dt);

    /// @brief 全吹っ飛びダイスの3D描画を行う
    void Render(ID3D11DeviceContext* context, DirectX::CommonStates& states, const DirectX::SimpleMath::Matrix& view,
                const DirectX::SimpleMath::Matrix& proj) const;

    /// @brief 全演出をクリアする
    void Clear();

    /// @brief 再生中の吹っ飛び演出が存在するかを返す
    bool IsAnyActive() const
    {
        return !m_knockbackDiceList.empty();
    }

private:
    /// @brief 再生が終了した吹っ飛び演出インスタンスをリストから破棄する
    void RemoveFinishedEffects();

private:
    std::vector<std::unique_ptr<KnockbackDice>> m_knockbackDiceList = {}; // 吹っ飛び演出インスタンスリスト
};