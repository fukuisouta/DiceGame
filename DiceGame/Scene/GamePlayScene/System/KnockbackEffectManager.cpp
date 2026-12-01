#include "pch.h"
#include "KnockbackEffectManager.h"
#include "Framework/SoundManager.h"
#include <algorithm>

using namespace DirectX;
using namespace DirectX::SimpleMath;

void KnockbackEffectManager::Spawn(ID3D11Device* device, ID3D11DeviceContext* context, const Vector3& attackerPos,
                                   const Vector3& victimPos, const std::string& modelPath, float duration)
{
    auto kbDice = std::make_unique<KnockbackDice>();
    kbDice->Initialize(device, context, modelPath);
    kbDice->SetOnPlaySoundCallback([](float volume) { SoundManager::GetInstance().PlaySE(SEType::DiceRoll, volume); });
    kbDice->TriggerKnockback(attackerPos, victimPos, duration);
    m_knockbackDiceList.push_back(std::move(kbDice));
}

void KnockbackEffectManager::Update(float dt)
{
    for (auto& kbDice : m_knockbackDiceList)
    {
        kbDice->Update(dt);
    }

    m_knockbackDiceList.erase(std::remove_if(m_knockbackDiceList.begin(), m_knockbackDiceList.end(),
                                             [](const std::unique_ptr<KnockbackDice>& d) { return !d->IsActive(); }),
                              m_knockbackDiceList.end());
}

void KnockbackEffectManager::Render(ID3D11DeviceContext* context, CommonStates& states, const Matrix& view,
                                    const Matrix& proj) const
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