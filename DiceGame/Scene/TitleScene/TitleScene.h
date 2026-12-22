//--------------------------------------------------------------------------------------
// File: TitleScene.h
// 作成者: 福井爽太
// 概要: タイトル画面シーン（シングル・マルチ・終了ボタンおよび背景演出の制御）クラス
//--------------------------------------------------------------------------------------
#pragma once

#include <wrl/client.h>
#include <Effects.h>
#include <PrimitiveBatch.h>
#include <VertexTypes.h>
#include <Keyboard.h>
#include <Mouse.h>
#include <WICTextureLoader.h>
#include <memory>
#include <vector>
#include <string>
#include <unordered_map>

#include "ImaseLib/SceneManager.h"
#include "GameContext.h"
#include "../SceneId.h"
#include "Framework/ObjectData.h"

#include "Network/NetworkLobbyUI.h"
#include "Framework/SoundManager.h"
#include "Framework/ParticleManager.h"

// タイトルシーン定数定義
namespace TitleConstants
{
    constexpr float DEFAULT_FOV_DEGREE = 45.0f; // カメラ視野角 (度)
    constexpr float CAMERA_NEAR_Z = 0.1f;       // ニアクリップ平面
    constexpr float CAMERA_FAR_Z = 1000.0f;     // ファークリップ平面
    constexpr float ORTHO_HEIGHT = 10.0f;       // 正射影空間の基準高さ
}

// タイトル画面シーンクラス
// シングル（1P vs CPU）、マルチ（オンライン対戦）、EXIT ボタンおよび背景演出の制御を行うクラス
class TitleScene : public Imase::SceneBase<SceneId, GameContext>
{
public:
    TitleScene() = default;
    ~TitleScene() override = default;

    // シーン進入時の初期化処理（リソース生成、JSONレイアウトデータのロード）を行う関数
    // 引数 gameContext: 共有ゲームコンテキスト参照
    void OnEnter(GameContext& gameContext) override;

    // 毎フレームのロジック・入力検知・ボタンホバー判定・画面遷移処理を行う関数
    // 引数 sceneController: シーンコントローラー参照, gameContext: 共有ゲームコンテキスト参照
    void Update(Imase::ISceneController<SceneId>& sceneController, GameContext& gameContext) override;

    // 3D背景モデルおよび2D UI要素の描画処理を行う関数
    // 引数 gameContext: 共有ゲームコンテキスト参照
    void Render(GameContext& gameContext) override;

private:
    // JSONファイルからタイトル画面の配置オブジェクト情報を読み込むヘルパー関数
    // 引数 device: Direct3D11デバイスポインタ
    void LoadSceneObjects(ID3D11Device* device);

    // テクスチャのロードおよびキャッシュ管理を行うヘルパー関数
    // 引数 device: Direct3D11デバイス, texName: テクスチャファイル名
    // 戻り値: シェーダーリソースビューのComPtr
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> GetOrLoadTexture(ID3D11Device* device, const std::string& texName);

    // PrimitiveBatchを使用した2Dスプライト（板ポリゴン）描画処理を行う関数
    // 引数 context: デバイスコンテキスト, world: ワールド行列
    void DrawQuadWithPrimitiveBatch(ID3D11DeviceContext* context, const DirectX::SimpleMath::Matrix& world);

    // 各UIボタンの投影矩形およびマウスホバー状態を更新するヘルパー関数
    // 引数 mouseState: 現在のマウス状態, view: ビュー行列, projection: プロジェクション行列,
    //      screenWidth: スクリーン幅(px), screenHeight: スクリーン高さ(px)
    void UpdateButtonStates(const DirectX::Mouse::State& mouseState, const DirectX::SimpleMath::Matrix& view,
                            const DirectX::SimpleMath::Matrix& projection, float screenWidth, float screenHeight);

    // マウス左クリック時のパーティクル発生および各ボタン遷移を処理するヘルパー関数
    // 引数 sceneController: シーンコントローラー参照, gameContext: 共有ゲームコンテキスト参照,
    //      mouseState: 現在のマウス状態
    void HandleMouseClick(Imase::ISceneController<SceneId>& sceneController, GameContext& gameContext,
                          const DirectX::Mouse::State& mouseState);

    // 3D背景モデルおよびスカイボックスを描画するヘルパー関数
    // 引数 context: デバイスコンテキスト, states: コモンステート参照, cameraPos: カメラ位置座標,
    //      view: 透視投影ビュー行列, proj: 透視投影プロジェクション行列
    void Render3DObjects(ID3D11DeviceContext* context, DirectX::CommonStates& states,
                         const DirectX::SimpleMath::Vector3& cameraPos, const DirectX::SimpleMath::Matrix& view,
                         const DirectX::SimpleMath::Matrix& proj) const;

    // 2D UIボタンの板ポリゴンを描画するヘルパー関数
    // 引数 device: Direct3D11デバイス, context: デバイスコンテキスト,
    //      orthoView: 正射影ビュー行列, orthoProj: 正射影プロジェクション行列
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