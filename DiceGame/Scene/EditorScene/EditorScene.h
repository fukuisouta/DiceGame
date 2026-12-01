//--------------------------------------------------------------------------------------
// File: EditorScene.h
// 作成者: 福井爽太
// 概要: エディタシーン全体の初期化・更新・描画および各エディタコンポーネントの統括を行うクラス
//--------------------------------------------------------------------------------------
#pragma once

#include <SimpleMath.h>
#include "ImaseLib/SceneManager.h"
#include "GameContext.h"
#include "../SceneId.h"
#include "GridField.h"
#include "DiceBattleGame.h"
#include "EditorContext.h"
#include "EditorCameraController.h"
#include "EditorObjectManager.h"
#include "EditorSceneRenderer.h"
#include "EditorGuiPanel.h"

// エディタシーン固有定数定義
namespace EditorSceneConstants
{
    constexpr float MIN_VIEWPORT_WIDTH = 1.0f; // ビューポート最小保証幅（ゼロ除算防止用）
}

// エディタシーン統括クラス
class EditorScene : public Imase::SceneBase<SceneId, GameContext>
{
public:
    EditorScene() = default;
    ~EditorScene() override = default;

    // シーン開始時の各システム・エディタコンポーネント初期化を行う関数
    void OnEnter(GameContext& gameContext) override;

    // 毎フレームのシミュレーション・入力・カメラ・選択更新を行う関数
    void Update(Imase::ISceneController<SceneId>& sceneController, GameContext& gameContext) override;

    // ビューポート3D/2D描画およびImGuiパネル描画を行う関数
    void Render(GameContext& gameContext) override;

    // ウィンドウへドラッグ＆ドロップされたファイルの読み込み処理を行う関数
    void OnFileDropped(GameContext& gameContext, const std::wstring& fullPath) override;

private:
    // プレビュー中のプレイシーン遷移リクエストを処理する関数
    bool HandleSceneTransition(Imase::ISceneController<SceneId>& sceneController, const GameContext& gameContext) const;

    // 右側UIパネルを除いたメインビューポートの幅・高さを算出するヘルパー
    DirectX::SimpleMath::Vector2 CalculateViewportSize() const;

private:
    GridField m_field = {};
    DiceBattleGame m_gameLogic = {};
    EditorState m_state = {};

    EditorCameraController m_camera = {};
    EditorObjectManager m_objectManager = {};
    EditorSceneRenderer m_renderer = {};
    EditorGuiPanel m_guiPanel = {};
};