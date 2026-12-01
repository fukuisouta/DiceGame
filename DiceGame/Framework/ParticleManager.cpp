//--------------------------------------------------------------------------------------
// File: ParticleManager.cpp
// 作成者: 福井爽太
// 概要: 画面タップ・UIクリック時の2Dパーティクルエフェクトを生成・更新・描画するマネージャークラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "ParticleManager.h"
#include <array>
#include <cmath>

// パーティクルスタイル定数定義
namespace ParticleStyleConstants
{
    constexpr float VELOCITY_FRICTION = 0.92f; // 物理減速摩擦力
    constexpr float SPEED_MIN = 100.0f;        // 粒子射出最小スピード
    constexpr float SPEED_MAX = 350.0f;        // 粒子射出最大スピード
    constexpr float PARTICLE_SIZE_MIN = 6.0f;  // 粒子最小サイズ
    constexpr float PARTICLE_SIZE_MAX = 14.0f; // 粒子最大サイズ
    constexpr float LIFE_MIN = 0.3f;           // 粒子最小寿命 (秒)
    constexpr float LIFE_MAX = 0.6f;           // 粒子最大寿命 (秒)
    constexpr float HALF_SCALE = 0.5f;         // サイズ半減計算用定数
    constexpr size_t COLOR_PALETTE_COUNT = 4;  // 粒子カラーパレット数
}

// パイプラインリソースの初期化
void ParticleManager::Initialize(ID3D11Device* device, ID3D11DeviceContext* context)
{
    m_primitiveBatch = std::make_unique<DirectX::PrimitiveBatch<DirectX::VertexPositionColor>>(context);
    m_effect = std::make_unique<DirectX::BasicEffect>(device);
    m_effect->SetTextureEnabled(false);
    m_effect->SetVertexColorEnabled(true);

    const void* colorByteCode = nullptr;
    size_t colorByteCodeLength = 0;
    m_effect->GetVertexShaderBytecode(&colorByteCode, &colorByteCodeLength);

    device->CreateInputLayout(DirectX::VertexPositionColor::InputElements,
                              DirectX::VertexPositionColor::InputElementCount, colorByteCode, colorByteCodeLength,
                              m_inputLayout.ReleaseAndGetAddressOf());
}

// 物理・寿命更新
void ParticleManager::Update(float dt)
{
    for (auto it = m_particles.begin(); it != m_particles.end();)
    {
        it->life -= dt;
        if (it->life <= 0.0f)
        {
            it = m_particles.erase(it);
        }
        else
        {
            it->position += it->velocity * dt;
            it->velocity *= ParticleStyleConstants::VELOCITY_FRICTION;
            it->color.w = it->life / it->maxLife;
            ++it;
        }
    }
}

// 汎用単体描画
void ParticleManager::Render(ID3D11DeviceContext* context, float screenWidth, float screenHeight,
                             const DirectX::CommonStates& states)
{
    if (m_particles.empty() || !m_primitiveBatch || !m_effect || !m_inputLayout)
    {
        return;
    }

    DirectX::SimpleMath::Matrix orthoProj =
        DirectX::SimpleMath::Matrix::CreateOrthographicOffCenter(0.0f, screenWidth, screenHeight, 0.0f, 0.0f, 1.0f);
    m_effect->SetWorld(DirectX::SimpleMath::Matrix::Identity);
    m_effect->SetView(DirectX::SimpleMath::Matrix::Identity);
    m_effect->SetProjection(orthoProj);

    context->OMSetBlendState(states.AlphaBlend(), nullptr, 0xFFFFFFFF);
    context->OMSetDepthStencilState(states.DepthNone(), 0);
    context->RSSetState(states.CullNone());
    context->IASetInputLayout(m_inputLayout.Get());

    Render(context, m_primitiveBatch.get(), m_effect.get());
}

// 描画実行
void ParticleManager::Render(ID3D11DeviceContext* context,
                             DirectX::PrimitiveBatch<DirectX::VertexPositionColor>* primitiveBatch,
                             DirectX::BasicEffect* effect)
{
    if (m_particles.empty() || !primitiveBatch || !effect)
    {
        return;
    }

    effect->Apply(context);
    primitiveBatch->Begin();

    for (const auto& particle : m_particles)
    {
        DrawParticleDiamond(particle, primitiveBatch);
    }

    primitiveBatch->End();
}

// 単一パーティクルをひし形ポリゴンとしてバッチへ描画
void ParticleManager::DrawParticleDiamond(const Particle2D& particle,
                                          DirectX::PrimitiveBatch<DirectX::VertexPositionColor>* primitiveBatch) const
{
    float halfSize = particle.size * ParticleStyleConstants::HALF_SCALE;

    DirectX::VertexPositionColor vTop(
        DirectX::SimpleMath::Vector3(particle.position.x, particle.position.y - halfSize, 0.0f), particle.color);
    DirectX::VertexPositionColor vRight(
        DirectX::SimpleMath::Vector3(particle.position.x + halfSize, particle.position.y, 0.0f), particle.color);
    DirectX::VertexPositionColor vBottom(
        DirectX::SimpleMath::Vector3(particle.position.x, particle.position.y + halfSize, 0.0f), particle.color);
    DirectX::VertexPositionColor vLeft(
        DirectX::SimpleMath::Vector3(particle.position.x - halfSize, particle.position.y, 0.0f), particle.color);

    primitiveBatch->DrawTriangle(vTop, vRight, vLeft);
    primitiveBatch->DrawTriangle(vLeft, vRight, vBottom);
}

// 単一クリック粒子のパラメータ生成
Particle2D ParticleManager::CreateClickParticle(float posX, float posY, std::mt19937& rng) const
{
    static const std::array<DirectX::SimpleMath::Vector4, ParticleStyleConstants::COLOR_PALETTE_COUNT> COLOR_PALETTE = {
        DirectX::SimpleMath::Vector4(1.0f, 0.9f, 0.3f, 1.0f), DirectX::SimpleMath::Vector4(1.0f, 1.0f, 1.0f, 1.0f),
        DirectX::SimpleMath::Vector4(1.0f, 0.5f, 0.1f, 1.0f), DirectX::SimpleMath::Vector4(0.4f, 0.9f, 1.0f, 1.0f)};

    std::uniform_real_distribution<float> distAngle(0.0f, DirectX::XM_2PI);
    std::uniform_real_distribution<float> distSpeed(ParticleStyleConstants::SPEED_MIN,
                                                    ParticleStyleConstants::SPEED_MAX);
    std::uniform_real_distribution<float> distSize(ParticleStyleConstants::PARTICLE_SIZE_MIN,
                                                   ParticleStyleConstants::PARTICLE_SIZE_MAX);
    std::uniform_real_distribution<float> distLife(ParticleStyleConstants::LIFE_MIN, ParticleStyleConstants::LIFE_MAX);
    std::uniform_int_distribution<size_t> distColor(0, COLOR_PALETTE.size() - 1);

    float angle = distAngle(rng);
    float speed = distSpeed(rng);

    Particle2D particle = {};
    particle.position = DirectX::SimpleMath::Vector2(posX, posY);
    particle.velocity = DirectX::SimpleMath::Vector2(std::cos(angle) * speed, std::sin(angle) * speed);
    particle.color = COLOR_PALETTE[distColor(rng)];
    particle.size = distSize(rng);
    particle.life = distLife(rng);
    particle.maxLife = particle.life;
    return particle;
}

// クリック粒子発生
void ParticleManager::SpawnClickParticles(float posX, float posY, int count)
{
    static std::mt19937 rng(std::random_device{}());

    for (int i = 0; i < count; ++i)
    {
        m_particles.push_back(CreateClickParticle(posX, posY, rng));
    }
}

// 全パーティクル消去
void ParticleManager::Clear()
{
    m_particles.clear();
}