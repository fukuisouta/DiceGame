#pragma once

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

class EditorScene : public Imase::SceneBase<SceneId, GameContext>
{
public:
    EditorScene() = default;
    ~EditorScene() override = default;

    void OnEnter(GameContext& gameContext) override;
    void Update(Imase::ISceneController<SceneId>& sceneController, GameContext& gameContext) override;
    void Render(GameContext& gameContext) override;
    void OnFileDropped(GameContext& gameContext, const std::wstring& fullPath) override;

private:
    GridField m_field;
    DiceBattleGame m_gameLogic;
    EditorState m_state;

    EditorCameraController m_camera;
    EditorObjectManager m_objectManager;
    EditorSceneRenderer m_renderer;
    EditorGuiPanel m_guiPanel;
};