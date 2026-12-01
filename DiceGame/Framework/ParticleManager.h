//--------------------------------------------------------------------------------------
// File: ParticleManager.h
// 作成者: 福井爽太
// 概要: 画面タップ・UIクリック時の2Dパーティクルエフェクトを生成・更新・描画するマネージャークラス
//--------------------------------------------------------------------------------------
#pragma once

#include <vector>
#include <random>
#include <memory>
#include <wrl/client.h>
#include <d3d11.h>
#include <SimpleMath.h>
#include <Effects.h>
#include <PrimitiveBatch.h>
#include <VertexTypes.h>
#include <CommonStates.h>

// パーティクルマネージャーデフォルト設定定数
namespace ParticleConstants
{
    constexpr int DEFAULT_CLICK_SPAWN_COUNT = 25; // デフォルトのクリック時粒子生成数
}

// 2Dパーティクル単体のパラメータ構造体
struct Particle2D
{
    DirectX::SimpleMath::Vector2 position = DirectX::SimpleMath::Vector2::Zero; // 画面上の2D位置座標
    DirectX::SimpleMath::Vector2 velocity = DirectX::SimpleMath::Vector2::Zero; // 移動速度ベクトル
    DirectX::SimpleMath::Vector4 color = DirectX::SimpleMath::Vector4::One;     // 色および不透明度 (RGBA)
    float size = 0.0f;                                                          // パーティクルのサイズ (ピクセル単位)
    float life = 0.0f;                                                          // 残り生存時間 (秒)
    float maxLife = 0.0f;                                                       // 出生時の最大生存時間 (秒)
};

// 画面タップ・UIクリック時のエフェクト粒子（2Dパーティクル）生成・描画マネージャー
class ParticleManager
{
public:
    ParticleManager() = default;
    ~ParticleManager() = default;

    // パイプラインリソースを初期化する関数
    void Initialize(ID3D11Device* device, ID3D11DeviceContext* context);

    // パーティクルの物理・減速・寿命・不透明度フェードを更新する関数
    void Update(float dt);

    // 画面解像度から正射影行列を構築して単体描画を行う関数
    void Render(ID3D11DeviceContext* context, float screenWidth, float screenHeight,
                const DirectX::CommonStates& states);

    // 外部の描画バッチとエフェクトを共有して描画を行う関数
    void Render(ID3D11DeviceContext* context, DirectX::PrimitiveBatch<DirectX::VertexPositionColor>* primitiveBatch,
                DirectX::BasicEffect* effect);

    // 指定の2D画面座標に拡散粒子を発生させる関数
    void SpawnClickParticles(float posX, float posY, int count = ParticleConstants::DEFAULT_CLICK_SPAWN_COUNT);

    // 全パーティクルを消去リセットする関数
    void Clear();

private:
    // 単一パーティクルをひし形ポリゴンとしてバッチへ描画する関数
    void DrawParticleDiamond(const Particle2D& particle,
                             DirectX::PrimitiveBatch<DirectX::VertexPositionColor>* primitiveBatch) const;

    // 指定座標からランダムな速度・色・寿命を持つ1粒子のデータを生成する関数
    Particle2D CreateClickParticle(float posX, float posY, std::mt19937& rng) const;

private:
    std::vector<Particle2D> m_particles = {}; // アクティブな全パーティクルのリスト

    std::unique_ptr<DirectX::PrimitiveBatch<DirectX::VertexPositionColor>> m_primitiveBatch = nullptr; // 描画バッチ
    std::unique_ptr<DirectX::BasicEffect> m_effect = nullptr;          // カラーエフェクト
    Microsoft::WRL::ComPtr<ID3D11InputLayout> m_inputLayout = nullptr; // 入力レイアウト
};