//--------------------------------------------------------------------------------------
// File: EditorScene.h
// 作成者: 福井爽太
// 概要: エディタシーン全体の初期化・更新・描画および各エディタコンポーネントの統括を行うクラス
//--------------------------------------------------------------------------------------
#pragma once

#include <SimpleMath.h>
#include "../SceneId.h"
#include "DiceBattleGame.h"
#include "EditorCameraController.h"
#include "EditorContext.h"
#include "EditorGuiPanel.h"
#include "EditorObjectManager.h"
#include "EditorSceneRenderer.h"
#include "GameContext.h"
#include "GridField.h"
#include "ImaseLib/SceneManager.h"

// ============================================================================
// エディタシーン固有定数
// ============================================================================
namespace EditorSceneConstants
{
    constexpr float MIN_VIEWPORT_WIDTH = 1.0f; // ビューポート最小保証幅（アスペクト比計算のゼロ除算防止）
}

// ============================================================================
// エディタシーン統括クラス
// カメラ・オブジェクト管理・レンダラー・ImGuiパネルを接続して1つの編集画面を構成する
// ============================================================================
class EditorScene : public Imase::SceneBase<SceneId, GameContext>
{
public:
    EditorScene() = default;
    ~EditorScene() override = default;

    /// @brief シーン開始時の盤面・レンダラー・初期JSONデータの読み込みを行う
    void OnEnter(GameContext& gameContext) override;

    /// @brief 毎フレームのシミュレーション・D&D取り込み・カメラ・選択更新を行う
    void Update(Imase::ISceneController<SceneId>& sceneController, GameContext& gameContext) override;

    /// @brief メインビューポートの3D/2D描画およびImGuiパネル描画を行う
    void Render(GameContext& gameContext) override;

    /// @brief ウィンドウへドラッグ＆ドロップされたファイルの読み込み処理を委譲する
    void OnFileDropped(GameContext& gameContext, const std::wstring& fullPath) override;

private:
    /// @brief プレビュー中のStart押下によるプレイシーン遷移リクエストを処理する
    /// @return 遷移リクエストを発行した場合 true
    bool HandleSceneTransition(Imase::ISceneController<SceneId>& sceneController, const GameContext& gameContext) const;

    /// @brief 右側サイドパネルを除いたメインビューポートの幅・高さを算出する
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