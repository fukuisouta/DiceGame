//--------------------------------------------------------------------------------------
// File: EditorScene.cpp
// 作成者: 福井爽太
// 概要: エディタシーン全体の初期化・更新・描画および各エディタコンポーネントの統括を行うクラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "EditorScene.h"
#include <algorithm>
#include <imgui.h>

//--------------------------------------------------------------------------------------
// シーン開始時の初期化
//--------------------------------------------------------------------------------------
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

//--------------------------------------------------------------------------------------
// プレビュー再生からの本編遷移処理
//--------------------------------------------------------------------------------------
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

//--------------------------------------------------------------------------------------
// 右側パネルを除いたメインビューポートサイズの算出
//--------------------------------------------------------------------------------------
DirectX::SimpleMath::Vector2 EditorScene::CalculateViewportSize() const
{
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    const float viewWidth = (std::max)(EditorSceneConstants::MIN_VIEWPORT_WIDTH,
                                       viewport->WorkSize.x - EditorStyleConstants::RIGHT_PANEL_WIDTH);
    const float viewHeight = viewport->WorkSize.y;
    return DirectX::SimpleMath::Vector2(viewWidth, viewHeight);
}

//--------------------------------------------------------------------------------------
// 毎フレーム更新
//--------------------------------------------------------------------------------------
void EditorScene::Update(Imase::ISceneController<SceneId>& sceneController, GameContext& gameContext)
{
    const float deltaTime = static_cast<float>(gameContext.timer.GetElapsedSeconds());
    m_field.Update(deltaTime);
    m_gameLogic.Update(deltaTime);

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

    // プレビュー中はカメラ操作・選択を止め、2Dボタンのホバー・クリック判定のみを実行する
    if (m_state.isPlaying && m_state.editorMode == EditorConstants::MODE_SCENE_OBJECTS)
    {
        m_renderer.UpdatePreviewInteraction(m_state, viewSize.x, viewSize.y);
        return;
    }

    m_camera.Update(deltaTime, m_state.editorMode);
    m_objectManager.UpdateSelectionAndShortcuts(m_state, viewSize.x, viewSize.y);
}

//--------------------------------------------------------------------------------------
// 描画処理
//--------------------------------------------------------------------------------------
void EditorScene::Render(GameContext& gameContext)
{
    ID3D11DeviceContext* context = gameContext.deviceResources.GetD3DDeviceContext();
    const RECT outputSize = gameContext.deviceResources.GetOutputSize();
    const float fullWidth = static_cast<float>(outputSize.right - outputSize.left);
    const float fullHeight = static_cast<float>(outputSize.bottom - outputSize.top);

    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    const DirectX::SimpleMath::Vector2 viewSize = CalculateViewportSize();

    m_renderer.RenderViewport(gameContext, m_state, m_camera, m_field, m_gameLogic, viewSize.x, viewSize.y,
                              viewport->WorkPos.y);

    // ImGuiパネルを画面全体へ正しく描画するため、ビューポートと基本ステートを全画面用へ戻す
    const D3D11_VIEWPORT fullViewport = {0.0f, 0.0f, fullWidth, fullHeight, 0.0f, 1.0f};
    context->RSSetViewports(1, &fullViewport);
    context->OMSetBlendState(gameContext.commonStates.Opaque(), nullptr, 0xFFFFFFFF);
    context->OMSetDepthStencilState(gameContext.commonStates.DepthDefault(), 0);
    context->RSSetState(gameContext.commonStates.CullCounterClockwise());

    m_guiPanel.Render(gameContext, m_state, m_camera, m_objectManager, m_gameLogic);
}

void EditorScene::OnFileDropped(GameContext& gameContext, const std::wstring& fullPath)
{
    m_objectManager.HandleFileDropped(gameContext.deviceResources.GetD3DDevice(), m_state, m_camera, fullPath);
}