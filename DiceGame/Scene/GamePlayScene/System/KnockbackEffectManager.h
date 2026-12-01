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
}

// 撃破時の吹っ飛びダイス演出を一元管理するマネージャー
class KnockbackEffectManager
{
public:
    KnockbackEffectManager() = default;
    ~KnockbackEffectManager() = default;

    // 吹っ飛びダイスを生成して演出リストに追加する
    void Spawn(ID3D11Device* device, ID3D11DeviceContext* context, const DirectX::SimpleMath::Vector3& attackerPos,
               const DirectX::SimpleMath::Vector3& victimPos,
               const std::string& modelPath = "Resources/Models/Dice.cmo",
               float duration = KnockbackEffectConstants::DEFAULT_DURATION);

    // 全吹っ飛び演出の更新と終了済みインスタンスの自動破棄
    void Update(float dt);

    // 全吹っ飛びダイスの3D描画
    void Render(ID3D11DeviceContext* context, DirectX::CommonStates& states, const DirectX::SimpleMath::Matrix& view,
                const DirectX::SimpleMath::Matrix& proj) const;

    // 全演出のクリア
    void Clear();

    // 再生中の吹っ飛び演出が存在するか
    bool IsAnyActive() const
    {
        return !m_knockbackDiceList.empty();
    }

private:
    std::vector<std::unique_ptr<KnockbackDice>> m_knockbackDiceList;
};