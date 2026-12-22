//--------------------------------------------------------------------------------------
// File: EditorGuiPanel.h
// 作成者: 福井爽太
// 概要: エディタ画面のメニューバー、ツールバー、インスペクタ、プロジェクトビューのImGui描画を制御するクラス
//--------------------------------------------------------------------------------------
#pragma once

#include <d3d11.h>
#include "DiceBattleGame.h"
#include "EditorCameraController.h"
#include "EditorContext.h"
#include "EditorObjectManager.h"
#include "GameContext.h"

// ============================================================================
// エディタGUIパネル固有定数
// ============================================================================
namespace EditorGuiConstants
{
    constexpr float FULL_WIDTH = -1.0f;                      // ImGui仕様：-1.0で親領域の幅いっぱい
    constexpr float AUTO_HEIGHT = 0.0f;                      // ImGui仕様：0.0で自動高さ
    constexpr int TRANSFORM_TABLE_COLUMNS = 2;               // インスペクタの項目名・入力欄2列構成
    constexpr const char* SCENE_DATA_DIR = "Resources/Data"; // シーンJSONファイルの格納ディレクトリ
}

// ============================================================================
// エディタの全ImGuiパネル描画を統括するクラス
// ============================================================================
class EditorGuiPanel
{
public:
    EditorGuiPanel() = default;
    ~EditorGuiPanel() = default;

    /// @brief エディタ全体のGUIレイアウトおよび各パネルをまとめて描画する
    void Render(GameContext& gameContext, EditorState& state, EditorCameraController& camera,
                EditorObjectManager& objectManager, const DiceBattleGame& gameLogic);

private:
    /// @brief 画面最上部のメインメニューバー（Fileメニュー）を描画する
    void RenderMainMenuBar(ID3D11Device* device, EditorState& state, EditorCameraController& camera,
                           EditorObjectManager& objectManager) const;

    /// @brief モード切替・プレビュー再生・保存ボタンを含む上部ツールバーを描画する
    void RenderTopToolbar(EditorState& state, EditorObjectManager& objectManager, float leftAreaWidth) const;

    /// @brief 右上段の選択オブジェクト情報・グリッド設定パネルを描画する
    void RenderInfoPanel(EditorState& state, const DiceBattleGame& gameLogic, float panelPosX, float panelPosY,
                         float panelHeight) const;

    /// @brief 選択中オブジェクトのトランスフォーム編集テーブルを描画する
    void RenderSelectedObjectInspector(EditorState& state) const;

    /// @brief 右下段のプロジェクトビュー（Hierarchy / Scenesタブ）を描画する
    void RenderProjectView(ID3D11Device* device, EditorState& state, EditorCameraController& camera,
                           EditorObjectManager& objectManager, float panelPosX, float panelPosY,
                           float panelHeight) const;

    /// @brief 配置済みオブジェクト一覧（Hierarchyタブ）を描画する
    void RenderHierarchyTab(EditorState& state, EditorObjectManager& objectManager) const;

    /// @brief シーンJSONファイル一覧（Scenesタブ）を描画する
    void RenderScenesTab(ID3D11Device* device, EditorState& state, EditorCameraController& camera,
                         EditorObjectManager& objectManager) const;
};