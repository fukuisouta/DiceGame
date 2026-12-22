//--------------------------------------------------------------------------------------
// File: EditorSceneRenderer.h
// 作成者: 福井爽太
// 概要: エディタビューポート上の3Dモデル・2Dスプライト描画およびプレビュー時のUIボタン判定を行うクラス
//--------------------------------------------------------------------------------------
#pragma once

#include <memory>
#include <string>
#include <unordered_map>
#include <wrl/client.h>
#include <Effects.h>
#include <PrimitiveBatch.h>
#include <VertexTypes.h>
#include "DiceBattleGame.h"
#include "EditorCameraController.h"
#include "EditorContext.h"
#include "GameContext.h"
#include "GridField.h"

// ============================================================================
// エディタビューポート描画固有定数
// ============================================================================
namespace EditorRendererConstants
{
    constexpr int AABB_CORNER_COUNT = 8;                               // 直方体境界ボックスの頂点数
    constexpr int INVALID_GRID_COORD = -1;                             // グリッドハイライト無効時の座標値
    constexpr float ORTHO_CAM_POS_Z = -10.0f;                          // 2D正射影カメラのZ位置
    constexpr float QUAD_HALF_SIZE = 0.5f;                             // 単位板ポリゴン頂点の半幅
    constexpr float HOVER_DIFFUSE_BOOST = 1.4f;                        // ボタンホバー時の強調輝度倍率
    constexpr const wchar_t* TEX_DIR_PRIMARY = L"Resources/Textures/"; // テクスチャ検索の第1優先フォルダ
    constexpr const wchar_t* TEX_DIR_SECONDARY = L"Resources/Models/"; // テクスチャ検索の予備フォルダ
}

// ============================================================================
// エディタビューポート描画・プレビューUI判定クラス
// ============================================================================
class EditorSceneRenderer
{
public:
    EditorSceneRenderer() = default;
    ~EditorSceneRenderer() = default;

    /// @brief 2D板ポリゴン描画用のバッチ・エフェクト・入力レイアウトを初期化する
    void Initialize(ID3D11Device* device, ID3D11DeviceContext* context);

    /// @brief プレビュー再生中の2Dボタン矩形更新およびマウスホバー・クリック判定を行う
    void UpdatePreviewInteraction(EditorState& state, float viewWidth, float viewHeight);

    /// @brief ビューポート領域へグリッド・3Dモデル・2Dスプライトを描画する
    void RenderViewport(GameContext& gameContext, EditorState& state, const EditorCameraController& camera,
                        GridField& field, DiceBattleGame& gameLogic, float viewWidth, float viewHeight, float workPosY);

private:
    /// @brief 配置済みボタンオブジェクトの3D境界を2Dスクリーン矩形へ投影更新する
    void UpdateButtonScreenRects(const EditorState& state, float viewWidth, float viewHeight);

    /// @brief マウス座標からStart/Exitボタンのホバー状態およびクリックイベントを判定する
    void ProcessButtonMouseEvents(EditorState& state) const;

    /// @brief 配置済みの3Dモデル（.cmo）オブジェクトを透視投影で描画する
    void Render3DModels(ID3D11DeviceContext* context, const DirectX::CommonStates& states, const EditorState& state,
                        const EditorCameraController& camera, const DirectX::SimpleMath::Matrix& rootWorld,
                        const DirectX::SimpleMath::Matrix& view, const DirectX::SimpleMath::Matrix& proj) const;

    /// @brief 配置済みの2Dテクスチャオブジェクトを正射影で描画する
    void Render2DSprites(ID3D11Device* device, ID3D11DeviceContext* context, const DirectX::CommonStates& states,
                         const EditorState& state, const DirectX::SimpleMath::Matrix& rootWorld,
                         const DirectX::SimpleMath::Matrix& orthoView, const DirectX::SimpleMath::Matrix& orthoProj);

    /// @brief テクスチャをキャッシュから取得し、未登録の場合はディレクトリから読み込む
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> GetOrLoadTexture(ID3D11Device* device,
                                                                      const std::string& textureName);

    /// @brief 単位サイズ（1x1）の板ポリゴン（Quad）をプリミティブバッチで描画する
    void DrawQuad();

private:
    std::unique_ptr<DirectX::BasicEffect> m_effect = nullptr;
    Microsoft::WRL::ComPtr<ID3D11InputLayout> m_inputLayout = nullptr;
    std::unique_ptr<DirectX::PrimitiveBatch<DirectX::VertexPositionNormalTexture>> m_primitiveBatch = nullptr;
    std::unordered_map<std::string, Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>> m_textureCache = {};

    RECT m_startBtnRect = {0, 0, 0, 0}; // プレビュー時のStartボタン画面矩形
    RECT m_exitBtnRect = {0, 0, 0, 0};  // プレビュー時のExitボタン画面矩形
};