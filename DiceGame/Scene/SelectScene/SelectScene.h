//--------------------------------------------------------------------------------------
// File: SelectScene.h
// 作成者: 福井爽太
// 概要: ゲームモード選択画面（オリジナルモード／アドバンスモードおよびルール説明パネル）のシーンクラス
//--------------------------------------------------------------------------------------
#pragma once

#include <memory>
#include <string>
#include <unordered_map>
#include <vector>
#include <Windows.h>
#include <wrl/client.h>
#include <DirectXMath.h>
#include <Effects.h>
#include <Keyboard.h>
#include <Mouse.h>
#include <PrimitiveBatch.h>
#include <SimpleMath.h>
#include <VertexTypes.h>
#include <WICTextureLoader.h>
#include "../SceneId.h"
#include "Framework/GifTexture.h"
#include "Framework/ObjectData.h"
#include "Framework/ParticleManager.h"
#include "Framework/SoundManager.h"
#include "GameContext.h"
#include "ImaseLib/SceneManager.h"

// ============================================================================
// モード選択シーン定数定義
// ============================================================================
namespace SelectConstants
{
    constexpr float DEFAULT_FOV_DEGREE = 45.0f; // カメラ視野角（度）
    constexpr float CAMERA_NEAR_Z = 0.1f;       // ニアクリップ平面
    constexpr float CAMERA_FAR_Z = 1000.0f;     // ファークリップ平面
    constexpr float ORTHO_HEIGHT = 10.0f;       // 正射影空間の基準高さ
    constexpr int TOTAL_GUIDE_PAGES = 3;        // ガイドページの総数
}

// ============================================================================
// ゲームモード選択画面（オリジナル／アドバンス・ルール説明パネル）シーンクラス
// ============================================================================
class SelectScene : public Imase::SceneBase<SceneId, GameContext>
{
public:
    SelectScene() = default;
    ~SelectScene() override = default;

    /// @brief シーン進入時の初期化処理（リソース読み込み、JSON配置データ復元）を行う
    /// @param gameContext 共有ゲームコンテキスト参照
    void OnEnter(GameContext& gameContext) override;

    /// @brief 毎フレームの更新処理（ボタン判定、GIF更新、オンライン選択パケット同期）を行う
    /// @param sceneController シーンコントローラー参照
    /// @param gameContext 共有ゲームコンテキスト参照
    void Update(Imase::ISceneController<SceneId>& sceneController, GameContext& gameContext) override;

    /// @brief 3D背景・2D UI・ルール説明パネルのレンダリングを行う
    /// @param gameContext 共有ゲームコンテキスト参照
    void Render(GameContext& gameContext) override;

private:
    /// @brief JSONファイルから配置オブジェクト情報を読み込む
    /// @param device Direct3D11デバイスポインタ
    void LoadSceneObjects(ID3D11Device* device);

    /// @brief テクスチャのキャッシュ読み込みを行う
    /// @param device Direct3D11デバイス
    /// @param texName テクスチャファイル名
    /// @return シェーダーリソースビューのComPtr
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> GetOrLoadTexture(ID3D11Device* device, const std::string& texName);

    /// @brief PrimitiveBatchを使用した2D板ポリゴン（クワッド）描画を行う
    /// @param context デバイスコンテキスト
    void DrawQuadWithPrimitiveBatch(ID3D11DeviceContext* context);

    /// @brief オンライン対戦時のモード同期パケットを処理する
    /// @param sceneController シーンコントローラー参照
    /// @param gameContext 共有ゲームコンテキスト参照
    /// @return パケット受信によるシーン遷移が発生した場合は true
    bool ProcessNetworkPackets(Imase::ISceneController<SceneId>& sceneController, GameContext& gameContext);

    /// @brief 各UIボタンの画面矩形とマウスホバー状態を更新する
    /// @param mouseState 現在のマウス状態
    /// @param orthoWidth 正射影幅
    /// @param orthoHeight 正射影高さ
    /// @param screenWidth 画面幅（px）
    /// @param screenHeight 画面高さ（px）
    void UpdateButtonStates(const DirectX::Mouse::State& mouseState, float orthoWidth, float orthoHeight,
                            float screenWidth, float screenHeight);

    /// @brief マウス左クリック時のルール開閉・ページ送り・モード確定遷移を処理する
    /// @param sceneController シーンコントローラー参照
    /// @param gameContext 共有ゲームコンテキスト参照
    /// @param mouseState 現在のマウス状態
    void HandleMouseClick(Imase::ISceneController<SceneId>& sceneController, GameContext& gameContext,
                          const DirectX::Mouse::State& mouseState);

    /// @brief 3D背景・スカイボックスモデルを描画する
    /// @param context デバイスコンテキスト
    /// @param states コモンステート参照
    /// @param cameraPos カメラ位置座標
    /// @param view 透視投影ビュー行列
    /// @param proj 透視投影プロジェクション行列
    void Render3DObjects(ID3D11DeviceContext* context, DirectX::CommonStates& states,
                         const DirectX::SimpleMath::Vector3& cameraPos, const DirectX::SimpleMath::Matrix& view,
                         const DirectX::SimpleMath::Matrix& proj) const;

    /// @brief 2Dモード選択ボタンおよびルール・戻るボタンの板ポリゴンを描画する
    /// @param device Direct3D11デバイス
    /// @param context デバイスコンテキスト
    /// @param orthoView 正射影ビュー行列
    /// @param orthoProj 正射影プロジェクション行列
    void Render2DUIButtons(ID3D11Device* device, ID3D11DeviceContext* context,
                           const DirectX::SimpleMath::Matrix& orthoView, const DirectX::SimpleMath::Matrix& orthoProj);

    /// @brief ルール説明パネルのGIFアニメーションおよび左右ページ送り矢印を描画する
    /// @param device Direct3D11デバイス
    /// @param context デバイスコンテキスト
    /// @param orthoView 正射影ビュー行列
    /// @param orthoProj 正射影プロジェクション行列
    void RenderRulePanel(ID3D11Device* device, ID3D11DeviceContext* context,
                         const DirectX::SimpleMath::Matrix& orthoView, const DirectX::SimpleMath::Matrix& orthoProj);

    /// @brief ルール説明パネル上部のステップタイトル文字を描画する
    /// @param debugRenderer デバッグテキスト描画器参照
    /// @param screenWidth 画面幅（px）
    /// @param screenHeight 画面高さ（px）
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
    RECT m_backBtnRect = {0, 0, 0, 0};     // バックボタン領域

    RECT m_prevArrowRect = {0, 0, 0, 0}; // 前ページ矢印ボタン領域
    RECT m_nextArrowRect = {0, 0, 0, 0}; // 次ページ矢印ボタン領域
    bool m_isPrevHovered = false;        // 前ページ矢印ホバーフラグ
    bool m_isNextHovered = false;        // 次ページ矢印ホバーフラグ

    bool m_isOriginalHovered = false; // オリジナルボタンホバーフラグ
    bool m_isAdvanceHovered = false;  // アドバンスボタンホバーフラグ
    bool m_isRuleBtnHovered = false;  // ルールボタンホバーフラグ
    bool m_isBackHovered = false;     // バックボタンホバーフラグ

    bool m_showRulePanel = false; // ルールパネル表示フラグ
    int m_currentGuidePage = 0;   // ガイドページインデックス

    GifTexture m_gifRoll = {};  // サイコロ振りGIFテクスチャ
    GifTexture m_gifMove = {};  // コマ移動GIFテクスチャ
    GifTexture m_gifClash = {}; // 撃破GIFテクスチャ

    ParticleManager m_particleManager = {}; // パーティクルマネージャー
};