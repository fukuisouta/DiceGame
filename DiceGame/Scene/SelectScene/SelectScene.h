//--------------------------------------------------------------------------------------
// File: SelectScene.h
// 作成者: 福井爽太
// 概要: ゲームモード選択画面（オリジナルモード／アドバンスモードおよびルール説明パネル）のシーンクラス
//--------------------------------------------------------------------------------------
#pragma once

#include "../SceneId.h"
#include "ImaseLib/SceneManager.h"
#include "GameContext.h"
#include "Framework/ObjectData.h"
#include "Framework/GifTexture.h"
#include "Framework/SoundManager.h"
#include "Framework/ParticleManager.h"

#include <DirectXMath.h>
#include <SimpleMath.h>
#include <PrimitiveBatch.h>
#include <VertexTypes.h>
#include <Effects.h>
#include <WICTextureLoader.h>
#include <Mouse.h>
#include <Keyboard.h>
#include <wrl/client.h>
#include <memory>
#include <vector>
#include <string>
#include <unordered_map>
#include <Windows.h>

// モード選択シーン定数定義
namespace SelectConstants
{
    constexpr float DEFAULT_FOV_DEGREE = 45.0f; // カメラ視野角 (度)
    constexpr float CAMERA_NEAR_Z = 0.1f;       // ニアクリップ平面
    constexpr float CAMERA_FAR_Z = 1000.0f;     // ファークリップ平面
    constexpr float ORTHO_HEIGHT = 10.0f;       // 正射影空間の基準高さ
    constexpr int TOTAL_GUIDE_PAGES = 3;        // ガイドページの総数
}

// ゲームモード選択画面（オリジナルモード／アドバンスモードおよびルール説明パネル）のシーンクラス
class SelectScene : public Imase::SceneBase<SceneId, GameContext>
{
public:
    SelectScene() = default;
    ~SelectScene() override = default;

    // シーン進入時の初期化処理（リソース読み込み、JSON配置データ復元）を行う関数
    // 引数 gameContext: 共有ゲームコンテキスト参照
    void OnEnter(GameContext& gameContext) override;

    // 毎フレームの更新処理（ボタン判定、GIF更新、オンライン選択パケット同期）を行う関数
    // 引数 sceneController: シーンコントローラー参照, gameContext: 共有ゲームコンテキスト参照
    void Update(Imase::ISceneController<SceneId>& sceneController, GameContext& gameContext) override;

    // 3D背景・2D UI・ルール説明パネルのレンダリングを行う関数
    // 引数 gameContext: 共有ゲームコンテキスト参照
    void Render(GameContext& gameContext) override;

private:
    // JSONファイルから配置オブジェクト情報を読み込むヘルパー関数
    // 引数 device: Direct3D11デバイスポインタ
    void LoadSceneObjects(ID3D11Device* device);

    // テクスチャのキャッシュ読み込みを行うヘルパー関数
    // 引数 device: Direct3D11デバイス, texName: テクスチャファイル名
    // 戻り値: シェーダーリソースビューのComPtr
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> GetOrLoadTexture(ID3D11Device* device, const std::string& texName);

    // PrimitiveBatchを使用した2D板ポリゴン（クワッド）描画関数
    // 引数 context: デバイスコンテキスト
    void DrawQuadWithPrimitiveBatch(ID3D11DeviceContext* context);

    // オンライン対戦時のモード同期パケットを処理するヘルパー関数
    // 引数 sceneController: シーンコントローラー参照, gameContext: 共有ゲームコンテキスト参照
    // 戻り値: パケット受信によるシーン遷移が発生した場合は true
    bool ProcessNetworkPackets(Imase::ISceneController<SceneId>& sceneController, GameContext& gameContext);

    // 各UIボタンの画面矩形とマウスホバー状態を更新するヘルパー関数
    // 引数 mouseState: 現在のマウス状態, orthoWidth: 正射影幅, orthoHeight: 正射影高さ,
    //      screenWidth: 画面幅(px), screenHeight: 画面高さ(px)
    void UpdateButtonStates(const DirectX::Mouse::State& mouseState, float orthoWidth, float orthoHeight,
                            float screenWidth, float screenHeight);

    // マウス左クリック時のルール開閉・ページ送り・モード確定遷移を処理するヘルパー関数
    // 引数 sceneController: シーンコントローラー参照, gameContext: 共有ゲームコンテキスト参照,
    //      mouseState: 現在のマウス状態
    void HandleMouseClick(Imase::ISceneController<SceneId>& sceneController, GameContext& gameContext,
                          const DirectX::Mouse::State& mouseState);

    // 3D背景・スカイボックスモデルを描画するヘルパー関数
    // 引数 context: デバイスコンテキスト, states: コモンステート参照, cameraPos: カメラ位置座標,
    //      view: 透視投影ビュー行列, proj: 透視投影プロジェクション行列
    void Render3DObjects(ID3D11DeviceContext* context, DirectX::CommonStates& states,
                         const DirectX::SimpleMath::Vector3& cameraPos, const DirectX::SimpleMath::Matrix& view,
                         const DirectX::SimpleMath::Matrix& proj) const;

    // 2Dモード選択ボタンおよびルールボタンの板ポリゴンを描画するヘルパー関数
    // 引数 device: Direct3D11デバイス, context: デバイスコンテキスト,
    //      orthoView: 正射影ビュー行列, orthoProj: 正射影プロジェクション行列
    void Render2DUIButtons(ID3D11Device* device, ID3D11DeviceContext* context,
                           const DirectX::SimpleMath::Matrix& orthoView, const DirectX::SimpleMath::Matrix& orthoProj);

    // ルール説明パネルのGIFアニメーションおよび左右ページ送り矢印を描画するヘルパー関数
    // 引数 device: Direct3D11デバイス, context: デバイスコンテキスト,
    //      orthoView: 正射影ビュー行列, orthoProj: 正射影プロジェクション行列
    void RenderRulePanel(ID3D11Device* device, ID3D11DeviceContext* context,
                         const DirectX::SimpleMath::Matrix& orthoView, const DirectX::SimpleMath::Matrix& orthoProj);

    // ルール説明パネル上部のステップタイトル文字を描画するヘルパー関数
    // 引数 debugRenderer: デバッグテキスト描画器参照, screenWidth: 画面幅(px), screenHeight: 画面高さ(px)
    void RenderGuideTexts(Imase::DebugRenderer& debugRenderer, float screenWidth, float screenHeight) const;

private:
    std::unique_ptr<DirectX::EffectFactory> m_fxFactory = nullptr;     // エフェクトファクトリ
    std::unique_ptr<DirectX::BasicEffect> m_effect = nullptr;          // ベーシックエフェクト
    Microsoft::WRL::ComPtr<ID3D11InputLayout> m_inputLayout = nullptr; // 入力レイアウト

    std::unique_ptr<DirectX::PrimitiveBatch<DirectX::VertexPositionNormalTexture>> m_primitiveBatch =
        nullptr; // ポリゴン描画バッチ

    std::vector<PlacedObject> m_placedObjects = {}; // 配置オブジェクト配列
    std::unordered_map<std::string, Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>> m_textureCache =
        {}; // テクスチャキャッシュマップ

    DirectX::Mouse::ButtonStateTracker m_mouseTracker = {}; // マウストラッカー

    RECT m_originalBtnRect = {0, 0, 0, 0}; // オリジナルモードボタン領域
    RECT m_advanceBtnRect = {0, 0, 0, 0};  // アドバンスモードボタン領域
    RECT m_ruleBtnRect = {0, 0, 0, 0};     // ルールボタン領域

    RECT m_prevArrowRect = {0, 0, 0, 0}; // 前ページ矢印ボタン領域
    RECT m_nextArrowRect = {0, 0, 0, 0}; // 次ページ矢印ボタン領域
    bool m_isPrevHovered = false;        // 前ページ矢印ホバーフラグ
    bool m_isNextHovered = false;        // 次ページ矢印ホバーフラグ

    bool m_isOriginalHovered = false; // オリジナルボタンホバーフラグ
    bool m_isAdvanceHovered = false;  // アドバンスボタンホバーフラグ
    bool m_isRuleBtnHovered = false;  // ルールボタンホバーフラグ

    bool m_showRulePanel = false; // ルールパネル表示フラグ
    int m_currentGuidePage = 0;   // ガイドページインデックス

    GifTexture m_gifRoll = {};  // サイコロ振りGIFテクスチャ
    GifTexture m_gifMove = {};  // コマ移動GIFテクスチャ
    GifTexture m_gifClash = {}; // 撃破GIFテクスチャ

    ParticleManager m_particleManager = {}; // パーティクルマネージャー
};