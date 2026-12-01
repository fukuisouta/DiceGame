//--------------------------------------------------------------------------------------
// File: EditorScene.cpp
// 作成者: 福井爽太
// 概要: エディタシーン全体の初期化・更新・描画および各エディタコンポーネントの統括を行うクラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "EditorScene.h"
#include <imgui.h>
#include <algorithm>

void EditorScene::OnEnter(GameContext& gameContext)
{
    ID3D11Device* device = gameContext.deviceResources.GetD3DDevice();
    ID3D11DeviceContext* context = gameContext.deviceResources.GetD3DDeviceContext();

    m_field.Initialize(device, context, m_gameLogic.GetBoardWidth(), m_gameLogic.GetBoardHeight(),
                       EditorConstants::DEFAULT_GRID_CELL_SIZE);
    m_gameLogic.Initialize(device, context);
    m_field.SetFloorColor(gameContext.floorColor);

    m_state.transitionToPlayScene = false;
    m_state.isPlaying = false;

    m_objectManager.Initialize(device);
    m_renderer.Initialize(device, context);
    m_objectManager.LoadFromJson(device, m_state, m_camera, m_state.currentFilePath);
}

bool EditorScene::HandleSceneTransition(Imase::ISceneController<SceneId>& sceneController,
                                        const GameContext& gameContext) const
{
    if (!m_state.transitionToPlayScene)
    {
        return false;
    }

    const SceneId targetScene = (gameContext.selectedMode == GameMode::Advance) ? SceneId::AdvanceGamePlayScene
                                                                                : SceneId::OriginalGamePlayScene;
    sceneController.RequestSwitch(targetScene);
    return true;
}

DirectX::SimpleMath::Vector2 EditorScene::CalculateViewportSize() const
{
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    const float viewWidth = (std::max)(EditorSceneConstants::MIN_VIEWPORT_WIDTH,
                                       viewport->WorkSize.x - EditorStyleConstants::RIGHT_PANEL_WIDTH);
    const float viewHeight = viewport->WorkSize.y;
    return DirectX::SimpleMath::Vector2(viewWidth, viewHeight);
}

void EditorScene::Update(Imase::ISceneController<SceneId>& sceneController, GameContext& gameContext)
{
    const float dt = static_cast<float>(gameContext.timer.GetElapsedSeconds());
    m_field.Update(dt);
    m_gameLogic.Update(dt);

    if (HandleSceneTransition(sceneController, gameContext))
    {
        return;
    }

    if (!gameContext.droppedFilePath.empty())
    {
        OnFileDropped(gameContext, gameContext.droppedFilePath);
        gameContext.droppedFilePath.clear();
    }

    const DirectX::SimpleMath::Vector2 viewSize = CalculateViewportSize();

    if (m_state.isPlaying && m_state.editorMode == EditorConstants::MODE_SCENE_OBJECTS)
    {
        m_renderer.UpdatePreviewInteraction(m_state, viewSize.x, viewSize.y);
        return;
    }

    m_camera.Update(dt, m_state.editorMode);
    m_objectManager.UpdateSelectionAndShortcuts(m_state, viewSize.x, viewSize.y);
}

void EditorScene::Render(GameContext& gameContext)
{
    ID3D11DeviceContext* context = gameContext.deviceResources.GetD3DDeviceContext();
    const auto outputSize = gameContext.deviceResources.GetOutputSize();
    const float fullWidth = static_cast<float>(outputSize.right - outputSize.left);
    const float fullHeight = static_cast<float>(outputSize.bottom - outputSize.top);

    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    const DirectX::SimpleMath::Vector2 viewSize = CalculateViewportSize();

    m_renderer.RenderViewport(gameContext, m_state, m_camera, m_field, m_gameLogic, viewSize.x, viewSize.y,
                              viewport->WorkPos.y);

    const D3D11_VIEWPORT fullVp = {0.0f, 0.0f, fullWidth, fullHeight, 0.0f, 1.0f};
    context->RSSetViewports(1, &fullVp);
    context->OMSetBlendState(gameContext.commonStates.Opaque(), nullptr, 0xFFFFFFFF);
    context->OMSetDepthStencilState(gameContext.commonStates.DepthDefault(), 0);
    context->RSSetState(gameContext.commonStates.CullCounterClockwise());

    m_guiPanel.Render(gameContext, m_state, m_camera, m_objectManager, m_gameLogic);
}

void EditorScene::OnFileDropped(GameContext& gameContext, const std::wstring& fullPath)
{
    m_objectManager.HandleFileDropped(gameContext.deviceResources.GetD3DDevice(), m_state, m_camera, fullPath);
}