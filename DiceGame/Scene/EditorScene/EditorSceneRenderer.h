//--------------------------------------------------------------------------------------
// File: EditorSceneRenderer.h
// 作成者: 福井爽太
// 概要: エディタビューポート上の3Dモデル・2Dスプライト描画およびプレビュー時のUIボタン判定を行うクラス
//--------------------------------------------------------------------------------------
#pragma once

#include <Effects.h>
#include <PrimitiveBatch.h>
#include <VertexTypes.h>
#include <wrl/client.h>
#include <unordered_map>
#include <memory>
#include <string>
#include "GameContext.h"
#include "GridField.h"
#include "DiceBattleGame.h"
#include "EditorContext.h"
#include "EditorCameraController.h"

// エディタ描画固有定数定義
namespace EditorRendererConstants
{
    constexpr int AABB_CORNER_COUNT = 8;                               // AABB頂点数
    constexpr int INVALID_GRID_COORD = -1;                             // グリッドハイライト無効時の座標値
    constexpr float ORTHO_CAM_POS_Z = -10.0f;                          // 2D正射影カメラのZ位置
    constexpr float QUAD_HALF_SIZE = 0.5f;                             // 板ポリゴン頂点の半サイズ
    constexpr float HOVER_DIFFUSE_BOOST = 1.4f;                        // ホバー時ハイライト輝度倍率
    constexpr const wchar_t* TEX_DIR_PRIMARY = L"Resources/Textures/"; // テクスチャ検索優先ディレクトリ
    constexpr const wchar_t* TEX_DIR_SECONDARY = L"Resources/Models/"; // テクスチャ検索予備ディレクトリ
}

// エディタビューポート描画・プレビュー操作クラス
class EditorSceneRenderer
{
public:
    EditorSceneRenderer() = default;
    ~EditorSceneRenderer() = default;

    // プリミティブバッチ・基本エフェクト・入力レイアウトを初期化する関数
    void Initialize(ID3D11Device* device, ID3D11DeviceContext* context);

    // プレビュー再生中の2Dボタン矩形更新およびマウスホバー・クリック判定を行う関数
    void UpdatePreviewInteraction(EditorState& state, float viewWidth, float viewHeight);

    // ビューポート領域に対してグリッド・3Dモデル・2Dスプライトを描画する関数
    void RenderViewport(GameContext& gameContext, EditorState& state, const EditorCameraController& camera,
                        GridField& field, DiceBattleGame& gameLogic, float viewWidth, float viewHeight, float workPosY);

private:
    // 配置済みボタンオブジェクトの3D境界を2Dスクリーン矩形へ投影更新する関数
    void UpdateButtonScreenRects(const EditorState& state, float viewWidth, float viewHeight);

    // マウスカーソル位置からボタンのホバー状態およびクリック遷移を判定する関数
    void ProcessButtonMouseEvents(EditorState& state) const;

    // 配置済みの3Dモデル（.cmo）オブジェクトを描画する関数
    void Render3DModels(ID3D11DeviceContext* context, const DirectX::CommonStates& states, const EditorState& state,
                        const EditorCameraController& camera, const DirectX::SimpleMath::Matrix& rootWorld,
                        const DirectX::SimpleMath::Matrix& view, const DirectX::SimpleMath::Matrix& proj) const;

    // 配置済みの2Dテクスチャオブジェクトを正射影で描画する関数
    void Render2DSprites(ID3D11Device* device, ID3D11DeviceContext* context, const DirectX::CommonStates& states,
                         const EditorState& state, const DirectX::SimpleMath::Matrix& rootWorld,
                         const DirectX::SimpleMath::Matrix& orthoView, const DirectX::SimpleMath::Matrix& orthoProj);

    // テクスチャキャッシュから取得、未登録の場合はファイルから読み込む関数
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> GetOrLoadTexture(ID3D11Device* device, const std::string& texName);

    // 単位サイズの板ポリゴン（Quad）をプリミティブバッチで描画する関数
    void DrawQuad();

private:
    std::unique_ptr<DirectX::BasicEffect> m_effect = nullptr;
    Microsoft::WRL::ComPtr<ID3D11InputLayout> m_inputLayout = nullptr;
    std::unique_ptr<DirectX::PrimitiveBatch<DirectX::VertexPositionNormalTexture>> m_primitiveBatch = nullptr;
    std::unordered_map<std::string, Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>> m_textureCache = {};

    RECT m_startBtnRect = {0, 0, 0, 0};
    RECT m_exitBtnRect = {0, 0, 0, 0};
};