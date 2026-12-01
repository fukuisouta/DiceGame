//--------------------------------------------------------------------------------------
// File: KnockbackEffectManager.cpp
// 作成者: 福井爽太
// 概要: 撃破時の吹っ飛びダイス演出の生成・更新・描画・自動破棄を一元管理するマネージャークラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "KnockbackEffectManager.h"
#include "Framework/SoundManager.h"
#include <algorithm>

void KnockbackEffectManager::Spawn(ID3D11Device* device, ID3D11DeviceContext* context,
                                   const DirectX::SimpleMath::Vector3& attackerPos,
                                   const DirectX::SimpleMath::Vector3& victimPos, const std::string& modelPath,
                                   float duration)
{
    std::unique_ptr<KnockbackDice> kbDice = std::make_unique<KnockbackDice>();
    kbDice->Initialize(device, context, modelPath);
    kbDice->SetOnPlaySoundCallback([](float volume) { SoundManager::GetInstance().PlaySE(SEType::DiceRoll, volume); });
    kbDice->TriggerKnockback(attackerPos, victimPos, duration);
    m_knockbackDiceList.push_back(std::move(kbDice));
}

void KnockbackEffectManager::RemoveFinishedEffects()
{
    m_knockbackDiceList.erase(std::remove_if(m_knockbackDiceList.begin(), m_knockbackDiceList.end(),
                                             [](const std::unique_ptr<KnockbackDice>& d) { return !d->IsActive(); }),
                              m_knockbackDiceList.end());
}

void KnockbackEffectManager::Update(float dt)
{
    for (auto& kbDice : m_knockbackDiceList)
    {
        kbDice->Update(dt);
    }

    RemoveFinishedEffects();
}

void KnockbackEffectManager::Render(ID3D11DeviceContext* context, DirectX::CommonStates& states,
                                    const DirectX::SimpleMath::Matrix& view,
                                    const DirectX::SimpleMath::Matrix& proj) const
{
    for (const auto& kbDice : m_knockbackDiceList)
    {
        kbDice->Render(context, states, view, proj);
    }
}

void KnockbackEffectManager::Clear()
{
    m_knockbackDiceList.clear();
}