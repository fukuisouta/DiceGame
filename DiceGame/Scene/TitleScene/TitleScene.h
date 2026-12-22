//--------------------------------------------------------------------------------------
// File: TitleScene.h
// 作成者: 福井爽太
// 概要: タイトル画面シーン（シングル・マルチ・終了ボタンおよび背景演出の制御）クラス
//--------------------------------------------------------------------------------------
#pragma once

#include <memory>
#include <string>
#include <unordered_map>
#include <vector>
#include <wrl/client.h>
#include <Effects.h>
#include <Keyboard.h>
#include <Mouse.h>
#include <PrimitiveBatch.h>
#include <VertexTypes.h>
#include <WICTextureLoader.h>
#include "../SceneId.h"
#include "Framework/ObjectData.h"
#include "Framework/ParticleManager.h"
#include "Framework/SoundManager.h"
#include "GameContext.h"
#include "ImaseLib/SceneManager.h"
#include "Network/NetworkLobbyUI.h"

// ============================================================================
// タイトルシーン定数定義
// ============================================================================
namespace TitleConstants
{
    constexpr float DEFAULT_FOV_DEGREE = 45.0f; // カメラ視野角（度）
    constexpr float CAMERA_NEAR_Z = 0.1f;       // ニアクリップ平面
    constexpr float CAMERA_FAR_Z = 1000.0f;     // ファークリップ平面
    constexpr float ORTHO_HEIGHT = 10.0f;       // 正射影空間の基準高さ
}

// ============================================================================
// タイトル画面シーンクラス（シングル・マルチ・EXITボタンおよび背景演出制御）
// ============================================================================
class TitleScene : public Imase::SceneBase<SceneId, GameContext>
{
public:
    TitleScene() = default;
    ~TitleScene() override = default;

    /// @brief シーン進入時の初期化処理（リソース生成、JSONレイアウトデータのロード）を行う
    /// @param gameContext 共有ゲームコンテキスト参照
    void OnEnter(GameContext& gameContext) override;

    /// @brief 毎フレームのロジック・入力検知・ボタンホバー判定・画面遷移処理を行う
    /// @param sceneController シーンコントローラー参照
    /// @param gameContext 共有ゲームコンテキスト参照
    void Update(Imase::ISceneController<SceneId>& sceneController, GameContext& gameContext) override;

    /// @brief 3D背景モデルおよび2D UI要素の描画処理を行う
    /// @param gameContext 共有ゲームコンテキスト参照
    void Render(GameContext& gameContext) override;

private:
    /// @brief JSONファイルからタイトル画面の配置オブジェクト情報を読み込む
    /// @param device Direct3D11デバイスポインタ
    void LoadSceneObjects(ID3D11Device* device);

    /// @brief テクスチャのロードおよびキャッシュ管理を行う
    /// @param device Direct3D11デバイス
    /// @param texName テクスチャファイル名
    /// @return シェーダーリソースビューのComPtr
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> GetOrLoadTexture(ID3D11Device* device, const std::string& texName);

    /// @brief PrimitiveBatchを使用した2Dスプライト（板ポリゴン）描画処理を行う
    /// @param context デバイスコンテキスト
    /// @param world ワールド行列
    void DrawQuadWithPrimitiveBatch(ID3D11DeviceContext* context, const DirectX::SimpleMath::Matrix& world);

    /// @brief 各UIボタンの投影矩形およびマウスホバー状態を更新する
    /// @param mouseState 現在のマウス状態
    /// @param view ビュー行列
    /// @param projection プロジェクション行列
    /// @param screenWidth スクリーン幅（px）
    /// @param screenHeight スクリーン高さ（px）
    void UpdateButtonStates(const DirectX::Mouse::State& mouseState, const DirectX::SimpleMath::Matrix& view,
                            const DirectX::SimpleMath::Matrix& projection, float screenWidth, float screenHeight);

    /// @brief マウス左クリック時のパーティクル発生および各ボタン遷移を処理する
    /// @param sceneController シーンコントローラー参照
    /// @param gameContext 共有ゲームコンテキスト参照
    /// @param mouseState 現在のマウス状態
    void HandleMouseClick(Imase::ISceneController<SceneId>& sceneController, GameContext& gameContext,
                          const DirectX::Mouse::State& mouseState);

    /// @brief 3D背景モデルおよびスカイボックスを描画する
    /// @param context デバイスコンテキスト
    /// @param states コモンステート参照
    /// @param cameraPos カメラ位置座標
    /// @param view 透視投影ビュー行列
    /// @param proj 透視投影プロジェクション行列
    void Render3DObjects(ID3D11DeviceContext* context, DirectX::CommonStates& states,
                         const DirectX::SimpleMath::Vector3& cameraPos, const DirectX::SimpleMath::Matrix& view,
                         const DirectX::SimpleMath::Matrix& proj) const;

    /// @brief 2D UIボタンの板ポリゴンを描画する
    /// @param device Direct3D11デバイス
    /// @param context デバイスコンテキスト
    /// @param orthoView 正射影ビュー行列
    /// @param orthoProj 正射影プロジェクション行列
    void Render2DUIButtons(ID3D11Device* device, ID3D11DeviceContext* context,
                           const DirectX::SimpleMath::Matrix& orthoView, const DirectX::SimpleMath::Matrix& orthoProj);

private:
    std::unique_ptr<DirectX::EffectFactory> m_fxFactory = nullptr;     // エフェクトファクトリ
    std::unique_ptr<DirectX::BasicEffect> m_effect = nullptr;          // ベーシックエフェクト
    Microsoft::WRL::ComPtr<ID3D11InputLayout> m_inputLayout = nullptr; // 入力レイアウト

    std::unique_ptr<DirectX::PrimitiveBatch<DirectX::VertexPositionNormalTexture>> m_primitiveBatch =
        nullptr; // 2Dポリゴン描画バッチ

    std::vector<PlacedObject> m_placedObjects = {}; // 配置オブジェクトリスト
    std::unordered_map<std::string, Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>> m_textureCache =
        {}; // テクスチャキャッシュマップ

    DirectX::Keyboard::KeyboardStateTracker m_keyboardTracker = {}; // キーボードトラッカー
    DirectX::Mouse::ButtonStateTracker m_mouseTracker = {};         // マウストラッカー

    RECT m_soloBtnRect = {0, 0, 0, 0};  // ソロボタン領域
    RECT m_multiBtnRect = {0, 0, 0, 0}; // マルチボタン領域
    RECT m_exitBtnRect = {0, 0, 0, 0};  // 終了ボタン領域

    bool m_isSoloHovered = false;  // ソロボタンホバーフラグ
    bool m_isMultiHovered = false; // マルチボタンホバーフラグ
    bool m_isExitHovered = false;  // 終了ボタンホバーフラグ

    bool m_showMultiLobby = false; // マルチロビー表示フラグ

    NetworkLobbyUI m_networkUI = {};        // ネットワーク接続ロビーUI
    ParticleManager m_particleManager = {}; // パーティクルマネージャー
};