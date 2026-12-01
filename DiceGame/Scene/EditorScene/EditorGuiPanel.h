//--------------------------------------------------------------------------------------
// File: EditorGuiPanel.h
// 作成者: 福井爽太
// 概要: エディタ画面のメニューバー、ツールバー、インスペクタ、プロジェクトビューのImGui描画を制御するクラス
//--------------------------------------------------------------------------------------
#pragma once

#include <d3d11.h>
#include "GameContext.h"
#include "DiceBattleGame.h"
#include "EditorContext.h"
#include "EditorCameraController.h"
#include "EditorObjectManager.h"

// エディタGUI固有定数定義
namespace EditorGuiConstants
{
    constexpr float FULL_WIDTH = -1.0f;                      // ImGui横幅いっぱい指定値
    constexpr float AUTO_HEIGHT = 0.0f;                      // ImGui自動高さ指定値
    constexpr int TRANSFORM_TABLE_COLUMNS = 2;               // トランスフォームテーブル列数
    constexpr const char* SCENE_DATA_DIR = "Resources/Data"; // シーンJSON格納ディレクトリ
}

// エディタGUIパネル統括クラス
class EditorGuiPanel
{
public:
    EditorGuiPanel() = default;
    ~EditorGuiPanel() = default;

    // エディタ全体のGUIレイアウトおよび各種パネルを描画する関数
    void Render(GameContext& gameContext, EditorState& state, EditorCameraController& camera,
                EditorObjectManager& objManager, const DiceBattleGame& gameLogic);

private:
    // 画面上部のメインメニューバー（Fileメニュー）を描画する関数
    void RenderMainMenuBar(ID3D11Device* device, EditorState& state, EditorCameraController& camera,
                           EditorObjectManager& objManager) const;

    // モード切替・プレビュー再生・保存ボタンを含む上部ツールバーを描画する関数
    void RenderTopToolbar(EditorState& state, EditorObjectManager& objManager, float leftAreaWidth) const;

    // 右上部の選択オブジェクト情報・グリッド設定パネルを描画する関数
    void RenderInfoPanel(EditorState& state, const DiceBattleGame& gameLogic, float panelPosX, float panelPosY,
                         float panelHeight) const;

    // 選択中オブジェクトのトランスフォーム編集テーブルを描画する関数
    void RenderSelectedObjectInspector(EditorState& state) const;

    // 右下部のプロジェクトビュー（Hierarchy / Scenesタブ）を描画する関数
    void RenderProjectView(ID3D11Device* device, EditorState& state, EditorCameraController& camera,
                           EditorObjectManager& objManager, float panelPosX, float panelPosY, float panelHeight) const;

    // 配置済みオブジェクト一覧（Hierarchyタブ）を描画する関数
    void RenderHierarchyTab(EditorState& state, EditorObjectManager& objManager) const;

    // シーンJSONファイル一覧（Scenesタブ）を描画する関数
    void RenderScenesTab(ID3D11Device* device, EditorState& state, EditorCameraController& camera,
                         EditorObjectManager& objManager) const;
};