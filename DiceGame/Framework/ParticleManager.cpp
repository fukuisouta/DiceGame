//--------------------------------------------------------------------------------------
// File: ParticleManager.cpp
// 作成者: 福井爽太
// 概要: 画面タップ・UIクリック時の2Dパーティクルエフェクトを生成・更新・描画するマネージャークラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "ParticleManager.h"
#include <array>
#include <cmath>

// ============================================================================
// パーティクル演出のスタイル・物理パラメータ定数
// ============================================================================
namespace ParticleStyleConstants
{
    constexpr float VELOCITY_FRICTION = 0.92f; // 毎フレームの速度減衰率（初速を保ちつつ滑らかに止める）
    constexpr float SPEED_MIN = 100.0f;        // 粒子射出の最小スピード (px/s)
    constexpr float SPEED_MAX = 350.0f;        // 粒子射出の最大スピード (px/s)
    constexpr float PARTICLE_SIZE_MIN = 6.0f;  // 粒子の最小サイズ (px)
    constexpr float PARTICLE_SIZE_MAX = 14.0f; // 粒子の最大サイズ (px)
    constexpr float LIFE_MIN = 0.3f;           // 粒子の最小寿命 (秒)
    constexpr float LIFE_MAX = 0.6f;           // 粒子の最大寿命 (秒)
    constexpr float HALF_SCALE = 0.5f;         // サイズから中心→頂点距離（半径）を求める係数
    constexpr size_t COLOR_PALETTE_COUNT = 4;  // 粒子カラーパレットの色数
}

//--------------------------------------------------------------------------------------
// 描画パイプラインリソースの初期化
//--------------------------------------------------------------------------------------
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

//--------------------------------------------------------------------------------------
// 物理・寿命・アルファフェードの毎フレーム更新
//--------------------------------------------------------------------------------------
void ParticleManager::Update(float deltaTime)
{
    for (auto particleIt = m_particles.begin(); particleIt != m_particles.end();)
    {
        particleIt->life -= deltaTime;

        if (particleIt->life <= 0.0f)
        {
            // erase() の戻り値を受け取ることで、削除後も安全に次の要素へ進める
            particleIt = m_particles.erase(particleIt);
            continue;
        }

        particleIt->position += particleIt->velocity * deltaTime;
        particleIt->velocity *= ParticleStyleConstants::VELOCITY_FRICTION;

        // 残り寿命の割合をそのまま不透明度(A)にして、消滅に向けて自然にフェードアウトさせる
        particleIt->color.w = particleIt->life / particleIt->maxLife;
        ++particleIt;
    }
}

//--------------------------------------------------------------------------------------
// 汎用単体描画（内部で正射影行列とレンダーステートを設定して描画）
//--------------------------------------------------------------------------------------
void ParticleManager::Render(ID3D11DeviceContext* context, float screenWidth, float screenHeight,
                             const DirectX::CommonStates& states)
{
    if (m_particles.empty() || !m_primitiveBatch || !m_effect || !m_inputLayout)
    {
        return;
    }

    // 左上原点 (0,0) → 右下 (screenWidth, screenHeight) の2Dスクリーン座標系を構築
    const DirectX::SimpleMath::Matrix orthoProjection =
        DirectX::SimpleMath::Matrix::CreateOrthographicOffCenter(0.0f, screenWidth, screenHeight, 0.0f, 0.0f, 1.0f);

    m_effect->SetWorld(DirectX::SimpleMath::Matrix::Identity);
    m_effect->SetView(DirectX::SimpleMath::Matrix::Identity);
    m_effect->SetProjection(orthoProjection);

    // UIエフェクトなので深度テストを無効化し、半透明合成＋両面描画で確実に手前へ表示する
    context->OMSetBlendState(states.AlphaBlend(), nullptr, 0xFFFFFFFF);
    context->OMSetDepthStencilState(states.DepthNone(), 0);
    context->RSSetState(states.CullNone());
    context->IASetInputLayout(m_inputLayout.Get());

    Render(context, m_primitiveBatch.get(), m_effect.get());
}

//--------------------------------------------------------------------------------------
// 共有バッチ・エフェクトを使用した描画実行
//--------------------------------------------------------------------------------------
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

//--------------------------------------------------------------------------------------
// 単一パーティクルをひし形ポリゴン（三角形2枚）としてバッチへ追加
//--------------------------------------------------------------------------------------
void ParticleManager::DrawParticleDiamond(const Particle2D& particle,
                                          DirectX::PrimitiveBatch<DirectX::VertexPositionColor>* primitiveBatch) const
{
    const float halfSize = particle.size * ParticleStyleConstants::HALF_SCALE;

    const DirectX::VertexPositionColor topVertex(
        DirectX::SimpleMath::Vector3(particle.position.x, particle.position.y - halfSize, 0.0f), particle.color);
    const DirectX::VertexPositionColor rightVertex(
        DirectX::SimpleMath::Vector3(particle.position.x + halfSize, particle.position.y, 0.0f), particle.color);
    const DirectX::VertexPositionColor bottomVertex(
        DirectX::SimpleMath::Vector3(particle.position.x, particle.position.y + halfSize, 0.0f), particle.color);
    const DirectX::VertexPositionColor leftVertex(
        DirectX::SimpleMath::Vector3(particle.position.x - halfSize, particle.position.y, 0.0f), particle.color);

    primitiveBatch->DrawTriangle(topVertex, rightVertex, leftVertex);
    primitiveBatch->DrawTriangle(leftVertex, rightVertex, bottomVertex);
}

//--------------------------------------------------------------------------------------
// クリック時の1粒子パラメータをランダム生成
//--------------------------------------------------------------------------------------
Particle2D ParticleManager::CreateClickParticle(float posX, float posY, std::mt19937& rng) const
{
    static const std::array<DirectX::SimpleMath::Vector4, ParticleStyleConstants::COLOR_PALETTE_COUNT> COLOR_PALETTE = {
        DirectX::SimpleMath::Vector4(1.0f, 0.9f, 0.3f, 1.0f), // ゴールドイエロー
        DirectX::SimpleMath::Vector4(1.0f, 1.0f, 1.0f, 1.0f), // ホワイト
        DirectX::SimpleMath::Vector4(1.0f, 0.5f, 0.1f, 1.0f), // オレンジ
        DirectX::SimpleMath::Vector4(0.4f, 0.9f, 1.0f, 1.0f)  // シアン
    };

    std::uniform_real_distribution<float> angleDist(0.0f, DirectX::XM_2PI);
    std::uniform_real_distribution<float> speedDist(ParticleStyleConstants::SPEED_MIN,
                                                    ParticleStyleConstants::SPEED_MAX);
    std::uniform_real_distribution<float> sizeDist(ParticleStyleConstants::PARTICLE_SIZE_MIN,
                                                   ParticleStyleConstants::PARTICLE_SIZE_MAX);
    std::uniform_real_distribution<float> lifeDist(ParticleStyleConstants::LIFE_MIN, ParticleStyleConstants::LIFE_MAX);
    std::uniform_int_distribution<size_t> colorDist(0, COLOR_PALETTE.size() - 1);

    const float angle = angleDist(rng);
    const float speed = speedDist(rng);

    Particle2D particle = {};
    particle.position = DirectX::SimpleMath::Vector2(posX, posY);
    particle.velocity = DirectX::SimpleMath::Vector2(std::cos(angle) * speed, std::sin(angle) * speed);
    particle.color = COLOR_PALETTE[colorDist(rng)];
    particle.size = sizeDist(rng);
    particle.life = lifeDist(rng);
    particle.maxLife = particle.life;
    return particle;
}

//--------------------------------------------------------------------------------------
// 指定座標にクリック演出パーティクルを複数生成
//--------------------------------------------------------------------------------------
void ParticleManager::SpawnClickParticles(float posX, float posY, int count)
{
    static std::mt19937 rng(std::random_device{}());

    for (int particleIndex = 0; particleIndex < count; ++particleIndex)
    {
        m_particles.push_back(CreateClickParticle(posX, posY, rng));
    }
}

//--------------------------------------------------------------------------------------
// 全パーティクル消去
//--------------------------------------------------------------------------------------
void ParticleManager::Clear()
{
    m_particles.clear();
}