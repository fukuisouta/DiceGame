//--------------------------------------------------------------------------------------
// File: ParticleManager.h
// 作成者: 福井爽太
// 概要: 画面タップ・UIクリック時の2Dパーティクルエフェクトを生成・更新・描画するマネージャークラス
//--------------------------------------------------------------------------------------
#pragma once

#include <memory>
#include <random>
#include <vector>
#include <wrl/client.h>
#include <CommonStates.h>
#include <d3d11.h>
#include <Effects.h>
#include <PrimitiveBatch.h>
#include <SimpleMath.h>
#include <VertexTypes.h>

// ============================================================================
// パーティクルマネージャーのデフォルト設定定数
// ============================================================================
namespace ParticleConstants
{
    constexpr int DEFAULT_CLICK_SPAWN_COUNT = 25; // クリック1回あたりの標準粒子生成数
}

// ============================================================================
// 2Dパーティクル1粒分の状態データ構造体
// ============================================================================
struct Particle2D
{
    DirectX::SimpleMath::Vector2 position = DirectX::SimpleMath::Vector2::Zero; // 画面上の2D座標 (px)
    DirectX::SimpleMath::Vector2 velocity = DirectX::SimpleMath::Vector2::Zero; // 移動速度ベクトル (px/s)
    DirectX::SimpleMath::Vector4 color = DirectX::SimpleMath::Vector4::One;     // 描画色・不透明度 (RGBA)
    float size = 0.0f;                                                          // ひし形の対角サイズ (px)
    float life = 0.0f;                                                          // 残り生存時間 (秒)
    float maxLife = 0.0f; // 発生時の最大生存時間 (秒・フェード比率計算用)
};

// ============================================================================
// 画面タップ・UIクリック時の2Dパーティクル生成・更新・描画マネージャー
// ============================================================================
class ParticleManager
{
public:
    ParticleManager() = default;
    ~ParticleManager() = default;

    /// @brief 描画用の PrimitiveBatch・BasicEffect・入力レイアウトを初期化する
    /// @param device Direct3D 11 デバイス
    /// @param context Direct3D 11 デバイスコンテキスト
    void Initialize(ID3D11Device* device, ID3D11DeviceContext* context);

    /// @brief 全パーティクルの位置・減速・寿命・アルファフェードを1フレーム分更新する
    /// @param deltaTime 前フレームからの経過時間 (秒)
    void Update(float deltaTime);

    /// @brief 画面解像度から正射影行列を構築し、内部リソースを用いて単体描画する
    /// @param context Direct3D 11 デバイスコンテキスト
    /// @param screenWidth 描画対象の画面幅 (px)
    /// @param screenHeight 描画対象の画面高さ (px)
    /// @param states DirectXTK の共通ステート
    void Render(ID3D11DeviceContext* context, float screenWidth, float screenHeight,
                const DirectX::CommonStates& states);

    /// @brief 呼び出し元が用意した描画バッチ・エフェクトを共有してパーティクルを描画する
    /// @param context Direct3D 11 デバイスコンテキスト
    /// @param primitiveBatch 共有する描画バッチ
    /// @param effect 正射影行列が設定済みのカラーエフェクト
    void Render(ID3D11DeviceContext* context, DirectX::PrimitiveBatch<DirectX::VertexPositionColor>* primitiveBatch,
                DirectX::BasicEffect* effect);

    /// @brief 指定した画面座標から放射状に拡散するクリック粒子を生成する
    /// @param posX 発生位置のX座標 (px)
    /// @param posY 発生位置のY座標 (px)
    /// @param count 生成する粒子数
    void SpawnClickParticles(float posX, float posY, int count = ParticleConstants::DEFAULT_CLICK_SPAWN_COUNT);

    /// @brief 現在生存している全パーティクルを即時消去する
    void Clear();

private:
    /// @brief 単一パーティクルを上下左右4頂点のひし形ポリゴンとしてバッチへ追加する
    void DrawParticleDiamond(const Particle2D& particle,
                             DirectX::PrimitiveBatch<DirectX::VertexPositionColor>* primitiveBatch) const;

    /// @brief 指定座標からランダムな角度・速度・色・寿命を持つ1粒子データを生成する
    Particle2D CreateClickParticle(float posX, float posY, std::mt19937& rng) const;

private:
    std::vector<Particle2D> m_particles = {}; // 現在アクティブな全パーティクル

    std::unique_ptr<DirectX::PrimitiveBatch<DirectX::VertexPositionColor>> m_primitiveBatch =
        nullptr;                                                       // 単体描画用バッチ
    std::unique_ptr<DirectX::BasicEffect> m_effect = nullptr;          // 頂点カラー用エフェクト
    Microsoft::WRL::ComPtr<ID3D11InputLayout> m_inputLayout = nullptr; // 頂点入力レイアウト
};