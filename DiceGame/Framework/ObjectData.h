//--------------------------------------------------------------------------------------
// File: ObjectData.h
// 作成者: 福井爽太
// 概要: 物理演算コンポーネントおよびシーン・配置オブジェクトのデータ構造体を定義するヘッダ
//--------------------------------------------------------------------------------------
#pragma once

#include <memory>
#include <string>
#include <vector>
#include <GeometricPrimitive.h>
#include <Model.h>
#include <SimpleMath.h>

// ============================================================================
// 物理演算に関する共通定数定義
// ============================================================================
namespace PhysicsConstants
{
    constexpr float DEFAULT_MASS = 1.0f;     // オブジェクトのデフォルト質量 (kg)
    constexpr float DEFAULT_DAMPING = 0.98f; // 移動速度のデフォルト空気抵抗・減衰率 (0.0f〜1.0f)
}

// ============================================================================
// 物理演算パラメータを保持するコンポーネント構造体
// 単純なデータ集合のためメンバーは public で直接アクセス可能とする
// ============================================================================
struct RigidBodyComponent
{
    bool enabled = false;   // 物理演算の有効・無効フラグ
    bool useGravity = true; // 重力加速度を適用するかどうか
    bool isStatic = false;  // 位置を固定する静的オブジェクトかどうか

    float mass = PhysicsConstants::DEFAULT_MASS;       // 質量 (kg)
    float damping = PhysicsConstants::DEFAULT_DAMPING; // 毎フレームの速度減衰率 (0.0f〜1.0f)

    DirectX::SimpleMath::Vector3 velocity = {0.0f, 0.0f, 0.0f}; // 現在の平行移動速度ベクトル
    DirectX::SimpleMath::Vector3 force = {0.0f, 0.0f, 0.0f};    // 現フレームで蓄積された外力ベクトル

    /// @brief 累積外力ベクトルへ新たな力を加算する（物理ステップ実行後にリセットされる想定）
    /// @param forceVector 加算する力ベクトル
    void AddForce(const DirectX::SimpleMath::Vector3& forceVector)
    {
        force += forceVector;
    }
};

// ============================================================================
// JSONシリアライズ・デシリアライズ専用のトランスフォーム構造体
// 描画リソース（DirectX::Model 等）を持たない純粋な保存データとして分離している
// ============================================================================
struct ObjectTransform
{
    std::string modelName = "";                                       // 読み込み対象の3Dモデル名・リソース識別名
    std::string tag = "Default";                                      // オブジェクト種別を識別するタグ名
    DirectX::SimpleMath::Vector3 position = {0.0f, 0.0f, 0.0f};       // ワールド座標 (X, Y, Z)
    DirectX::SimpleMath::Vector3 rotation = {0.0f, 0.0f, 0.0f};       // オイラー角 (Pitch, Yaw, Roll)
    DirectX::SimpleMath::Vector3 scale = {1.0f, 1.0f, 1.0f};          // 描画モデルの表示スケール
    DirectX::SimpleMath::Vector3 collisionScale = {1.0f, 1.0f, 1.0f}; // 当たり判定・衝突計算用スケール

    RigidBodyComponent rigidBody = {}; // 物理演算パラメータ
};

// ============================================================================
// シーン全体の保存データを保持するルートコンテナ構造体
// ============================================================================
struct SceneData
{
    std::vector<ObjectTransform> objects = {}; // シーン内に存在する全オブジェクトの配置データ
};

// ============================================================================
// ゲーム空間およびエディタ上で実体化された配置済みオブジェクト構造体
// ============================================================================
struct PlacedObject
{
    std::string name = "";        // エディタのヒエラルキー等に表示するオブジェクト名
    std::string cmoFileName = ""; // ロード元のCMOモデルファイルパス
    std::string tag = "Default";  // オブジェクトの識別タグ名

    DirectX::SimpleMath::Vector3 position = {0.0f, 0.0f, 0.0f};       // ワールド座標 (X, Y, Z)
    DirectX::SimpleMath::Vector3 rotation = {0.0f, 0.0f, 0.0f};       // オイラー角 (Pitch, Yaw, Roll)
    DirectX::SimpleMath::Vector3 scale = {1.0f, 1.0f, 1.0f};          // 描画モデルの表示スケール
    DirectX::SimpleMath::Vector3 collisionScale = {1.0f, 1.0f, 1.0f}; // 当たり判定計算用スケール

    std::shared_ptr<DirectX::Model> model = nullptr;                  // DirectXTKの3Dメッシュモデルリソース
    std::shared_ptr<DirectX::GeometricPrimitive> primitive = nullptr; // 簡易描画用形状プリミティブ

    RigidBodyComponent rigidBody = {}; // 実行時に使用する物理演算コンポーネント
};
