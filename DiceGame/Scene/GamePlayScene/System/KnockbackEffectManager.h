//--------------------------------------------------------------------------------------
// File: KnockbackEffectManager.h
// 作成者: 福井爽太
// 概要: 撃破時の吹っ飛びダイス演出の生成・更新・描画・自動破棄を一元管理するマネージャークラス
//--------------------------------------------------------------------------------------
#pragma once

#include <memory>
#include <vector>
#include <string>
#include <d3d11.h>
#include <CommonStates.h>
#include <SimpleMath.h>
#include "Dice/KnockbackDice.h"

namespace KnockbackEffectConstants
{
    constexpr float DEFAULT_DURATION = 0.8f; // 撃破ダイス吹っ飛びアニメーション時間（秒）
    constexpr const char* DEFAULT_MODEL_PATH = "Resources/Models/Dice.cmo"; // デフォルトの吹っ飛びダイスモデルパス
}

// 撃破時の吹っ飛びダイス演出を一元管理するマネージャー
class KnockbackEffectManager
{
public:
    KnockbackEffectManager() = default;
    ~KnockbackEffectManager() = default;

    // 吹っ飛びダイスを生成して演出リストに追加する関数
    void Spawn(ID3D11Device* device, ID3D11DeviceContext* context, const DirectX::SimpleMath::Vector3& attackerPos,
               const DirectX::SimpleMath::Vector3& victimPos,
               const std::string& modelPath = KnockbackEffectConstants::DEFAULT_MODEL_PATH,
               float duration = KnockbackEffectConstants::DEFAULT_DURATION);

    // 全吹っ飛び演出の更新と終了済みインスタンスの自動破棄を行う関数
    void Update(float dt);

    // 全吹っ飛びダイスの3D描画を行う関数
    void Render(ID3D11DeviceContext* context, DirectX::CommonStates& states, const DirectX::SimpleMath::Matrix& view,
                const DirectX::SimpleMath::Matrix& proj) const;

    // 全演出をクリアする関数
    void Clear();

    // 再生中の吹っ飛び演出が存在するかを返す関数
    bool IsAnyActive() const
    {
        return !m_knockbackDiceList.empty();
    }

private:
    // 再生が終了した吹っ飛び演出インスタンスをリストから破棄する関数
    void RemoveFinishedEffects();

private:
    std::vector<std::unique_ptr<KnockbackDice>> m_knockbackDiceList = {}; // 吹っ飛び演出インスタンスリスト
};