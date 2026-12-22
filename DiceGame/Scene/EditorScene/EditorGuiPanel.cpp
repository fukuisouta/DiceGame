//--------------------------------------------------------------------------------------
// File: EditorGuiPanel.cpp
// 作成者: 福井爽太
// 概要: エディタ画面のメニューバー、ツールバー、インスペクタ、プロジェクトビューのImGui描画を制御するクラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "EditorGuiPanel.h"
#include <cstring>
#include <filesystem>
#include <imgui.h>

//--------------------------------------------------------------------------------------
// 画面最上部のメインメニューバー描画
//--------------------------------------------------------------------------------------
void EditorGuiPanel::RenderMainMenuBar(ID3D11Device* device, EditorState& state, EditorCameraController& camera,
                                       EditorObjectManager& objectManager) const
{
    if (!ImGui::BeginMainMenuBar())
    {
        return;
    }

    if (ImGui::BeginMenu("File"))
    {
        if (ImGui::MenuItem("Load Title Scene Data"))
        {
            objectManager.LoadFromJson(device, state, camera, "Resources/Data/title_scene.json");
        }
        if (ImGui::MenuItem("Load Select Scene Data"))
        {
            objectManager.LoadFromJson(device, state, camera, "Resources/Data/select_scene.json");
        }
        if (ImGui::MenuItem("Load Gameplay Scene Data"))
        {
            objectManager.LoadFromJson(device, state, camera, "Resources/Data/scene_layout.json");
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Save Current File"))
        {
            objectManager.SaveToJson(state, state.currentFilePath);
        }
        ImGui::EndMenu();
    }

    ImGui::EndMainMenuBar();
}

//--------------------------------------------------------------------------------------
// 上部ツールバー描画（モード切替・プレビュー再生・保存）
//--------------------------------------------------------------------------------------
void EditorGuiPanel::RenderTopToolbar(EditorState& state, EditorObjectManager& objectManager, float leftAreaWidth) const
{
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(ImVec2(leftAreaWidth, EditorStyleConstants::TOP_TOOLBAR_HEIGHT));

    constexpr ImGuiWindowFlags TOOLBAR_FLAGS = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                                               ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar;
    ImGui::Begin("##TopToolbar", nullptr, TOOLBAR_FLAGS);

    const bool isGridMode = (state.editorMode == EditorConstants::MODE_GRID);
    const bool isObjectMode = (state.editorMode == EditorConstants::MODE_SCENE_OBJECTS);

    // 現在アクティブなモードボタンのみ赤系で強調表示する
    if (isGridMode)
    {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.6f, 0.2f, 0.2f, 1.0f));
    }
    if (ImGui::Button("Grid Mode"))
    {
        state.editorMode = EditorConstants::MODE_GRID;
    }
    if (isGridMode)
    {
        ImGui::PopStyleColor();
    }

    ImGui::SameLine();

    if (isObjectMode)
    {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.6f, 0.2f, 0.2f, 1.0f));
    }
    if (ImGui::Button("Scene Objects Mode"))
    {
        state.editorMode = EditorConstants::MODE_SCENE_OBJECTS;
    }
    if (isObjectMode)
    {
        ImGui::PopStyleColor();
    }

    ImGui::SameLine();
    ImGui::Spacing();
    ImGui::SameLine();

    if (state.isPlaying)
    {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.2f, 0.7f, 0.2f, 1.0f));
        if (ImGui::Button(" Stop Preview "))
        {
            state.isPlaying = false;
        }
        ImGui::PopStyleColor();
    }
    else if (ImGui::Button(" Play Preview "))
    {
        state.isPlaying = true;
    }

    ImGui::SameLine();
    ImGui::TextDisabled("| Target: %s", state.currentFilePath.c_str());
    ImGui::SameLine();
    if (ImGui::Button("Save"))
    {
        objectManager.SaveToJson(state, state.currentFilePath);
    }

    ImGui::End();
}

//--------------------------------------------------------------------------------------
// 選択中オブジェクトのインスペクタ描画
//--------------------------------------------------------------------------------------
void EditorGuiPanel::RenderSelectedObjectInspector(EditorState& state) const
{
    if (state.selectedIndex < 0 || state.selectedIndex >= static_cast<int>(state.placedObjects.size()))
    {
        ImGui::TextDisabled("No object selected.");
        return;
    }

    PlacedObject& selectedObject = state.placedObjects[state.selectedIndex];
    if (ImGui::BeginTable("TransformTable", EditorGuiConstants::TRANSFORM_TABLE_COLUMNS,
                          ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_Resizable))
    {
        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        ImGui::Text("Name");
        ImGui::TableSetColumnIndex(1);
        ImGui::Text("%s", selectedObject.name.c_str());

        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        ImGui::Text("Tag");
        ImGui::TableSetColumnIndex(1);
        char tagBuffer[EditorConstants::TAG_BUFFER_SIZE] = {};
        strcpy_s(tagBuffer, selectedObject.tag.c_str());
        if (ImGui::InputText("##Tag", tagBuffer, sizeof(tagBuffer)))
        {
            selectedObject.tag = tagBuffer;
        }

        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        ImGui::Text("Position");
        ImGui::TableSetColumnIndex(1);
        ImGui::DragFloat3("##Pos", &selectedObject.position.x, EditorStyleConstants::DRAG_POS_SPEED);

        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        ImGui::Text("Rotation");
        ImGui::TableSetColumnIndex(1);
        ImGui::DragFloat3("##Rot", &selectedObject.rotation.x, EditorStyleConstants::DRAG_ROT_SPEED);

        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        ImGui::Text("Scale");
        ImGui::TableSetColumnIndex(1);
        ImGui::DragFloat3("##Scale", &selectedObject.scale.x, EditorStyleConstants::DRAG_SCALE_SPEED);

        ImGui::EndTable();
    }

    ImGui::Spacing();
    if (ImGui::Button("Deselect", ImVec2(EditorGuiConstants::FULL_WIDTH, EditorGuiConstants::AUTO_HEIGHT)))
    {
        state.selectedIndex = EditorConstants::INVALID_SELECTION_INDEX;
    }
}

//--------------------------------------------------------------------------------------
// 右上段 Info パネル描画
//--------------------------------------------------------------------------------------
void EditorGuiPanel::RenderInfoPanel(EditorState& state, const DiceBattleGame& gameLogic, float panelPosX,
                                     float panelPosY, float panelHeight) const
{
    ImGui::SetNextWindowPos(ImVec2(panelPosX, panelPosY));
    ImGui::SetNextWindowSize(ImVec2(EditorStyleConstants::RIGHT_PANEL_WIDTH, panelHeight));

    constexpr ImGuiWindowFlags PANEL_FLAGS =
        ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove;
    ImGui::Begin("Info", nullptr, PANEL_FLAGS);

    if (state.editorMode == EditorConstants::MODE_SCENE_OBJECTS)
    {
        RenderSelectedObjectInspector(state);
    }
    else
    {
        ImGui::Text("--- Field & Dice Settings ---");
        static int selectedGridX = 0;
        static int selectedGridY = 0;
        ImGui::SliderInt("Grid X", &selectedGridX, 0, gameLogic.GetBoardWidth() - 1);
        ImGui::SliderInt("Grid Y", &selectedGridY, 0, gameLogic.GetBoardHeight() - 1);
    }

    ImGui::End();
}

//--------------------------------------------------------------------------------------
// Hierarchy タブ描画（配置済みオブジェクト一覧と右クリック操作）
//--------------------------------------------------------------------------------------
void EditorGuiPanel::RenderHierarchyTab(EditorState& state, EditorObjectManager& objectManager) const
{
    ImGui::TextDisabled("Drop .cmo / .png / .jpg into window to add");
    ImGui::Separator();

    if (ImGui::Button("Clear All Objects", ImVec2(EditorGuiConstants::FULL_WIDTH, EditorGuiConstants::AUTO_HEIGHT)))
    {
        state.placedObjects.clear();
        state.selectedIndex = EditorConstants::INVALID_SELECTION_INDEX;
    }

    ImGui::Separator();
    ImGui::BeginChild("ListRegion", ImVec2(EditorGuiConstants::AUTO_HEIGHT, EditorGuiConstants::AUTO_HEIGHT), false,
                      ImGuiWindowFlags_HorizontalScrollbar);

    if (ImGui::BeginPopupContextWindow("HierarchyContextMenu",
                                       ImGuiPopupFlags_MouseButtonRight | ImGuiPopupFlags_NoOpenOverItems))
    {
        if (ImGui::MenuItem("Paste", "Ctrl+V", nullptr, objectManager.HasClipboard()))
        {
            objectManager.Paste(state);
        }
        ImGui::EndPopup();
    }

    // ループ中の配列要素削除を避けるため、削除対象は一旦インデックスだけ記録する
    int deleteIndex = EditorConstants::INVALID_SELECTION_INDEX;
    for (size_t index = 0; index < state.placedObjects.size(); ++index)
    {
        ImGui::PushID(static_cast<int>(index));
        const bool isSelected = (static_cast<int>(index) == state.selectedIndex);
        const std::string label = state.placedObjects[index].name + " [" + state.placedObjects[index].tag + "]";
        if (ImGui::Selectable(label.c_str(), isSelected))
        {
            state.selectedIndex = static_cast<int>(index);
        }

        if (ImGui::BeginPopupContextItem())
        {
            if (ImGui::MenuItem("Duplicate", "Ctrl+D"))
            {
                objectManager.Duplicate(state, static_cast<int>(index));
            }
            if (ImGui::MenuItem("Copy", "Ctrl+C"))
            {
                objectManager.CopySelected(state);
            }
            if (ImGui::MenuItem("Paste", "Ctrl+V", nullptr, objectManager.HasClipboard()))
            {
                objectManager.Paste(state);
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Delete", "Delete"))
            {
                deleteIndex = static_cast<int>(index);
            }
            ImGui::EndPopup();
        }
        ImGui::PopID();
    }

    if (deleteIndex != EditorConstants::INVALID_SELECTION_INDEX)
    {
        state.placedObjects.erase(state.placedObjects.begin() + deleteIndex);
        if (state.selectedIndex == deleteIndex)
        {
            state.selectedIndex = EditorConstants::INVALID_SELECTION_INDEX;
        }
        else if (state.selectedIndex > deleteIndex)
        {
            // 削除対象より後ろを選択していた場合、選択インデックスが1つズレないよう補正する
            state.selectedIndex--;
        }
    }

    ImGui::EndChild();
}

//--------------------------------------------------------------------------------------
// Scenes タブ描画（JSON一覧のダブルクリック読込）
//--------------------------------------------------------------------------------------
void EditorGuiPanel::RenderScenesTab(ID3D11Device* device, EditorState& state, EditorCameraController& camera,
                                     EditorObjectManager& objectManager) const
{
    ImGui::TextDisabled("Double-click .json to load & edit");
    ImGui::Separator();
    ImGui::BeginChild("SceneListRegion", ImVec2(EditorGuiConstants::AUTO_HEIGHT, EditorGuiConstants::AUTO_HEIGHT),
                      false, ImGuiWindowFlags_HorizontalScrollbar);

    if (std::filesystem::exists(EditorGuiConstants::SCENE_DATA_DIR))
    {
        for (const auto& entry : std::filesystem::directory_iterator(EditorGuiConstants::SCENE_DATA_DIR))
        {
            if (entry.path().extension() != ".json")
            {
                continue;
            }

            const std::string filename = entry.path().filename().string();
            const std::string fullPath = entry.path().string();
            const bool isCurrent = (fullPath == state.currentFilePath);

            if (isCurrent)
            {
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.2f, 0.8f, 0.2f, 1.0f));
            }
            ImGui::Selectable(filename.c_str());
            if (isCurrent)
            {
                ImGui::PopStyleColor();
            }

            if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
            {
                objectManager.LoadFromJson(device, state, camera, fullPath);
            }
        }
    }

    ImGui::EndChild();
}

//--------------------------------------------------------------------------------------
// 右下段 Project View パネル描画
//--------------------------------------------------------------------------------------
void EditorGuiPanel::RenderProjectView(ID3D11Device* device, EditorState& state, EditorCameraController& camera,
                                       EditorObjectManager& objectManager, float panelPosX, float panelPosY,
                                       float panelHeight) const
{
    ImGui::SetNextWindowPos(ImVec2(panelPosX, panelPosY));
    ImGui::SetNextWindowSize(ImVec2(EditorStyleConstants::RIGHT_PANEL_WIDTH, panelHeight));

    constexpr ImGuiWindowFlags PANEL_FLAGS =
        ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove;
    ImGui::Begin("Project View", nullptr, PANEL_FLAGS);

    if (ImGui::BeginTabBar("ProjectTabs"))
    {
        if (state.editorMode == EditorConstants::MODE_SCENE_OBJECTS && ImGui::BeginTabItem("Hierarchy"))
        {
            RenderHierarchyTab(state, objectManager);
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Scenes"))
        {
            RenderScenesTab(device, state, camera, objectManager);
            ImGui::EndTabItem();
        }

        ImGui::EndTabBar();
    }

    ImGui::End();
}

//--------------------------------------------------------------------------------------
// エディタ全体のGUI描画エントリポイント
//--------------------------------------------------------------------------------------
void EditorGuiPanel::Render(GameContext& gameContext, EditorState& state, EditorCameraController& camera,
                            EditorObjectManager& objectManager, const DiceBattleGame& gameLogic)
{
    ID3D11Device* device = gameContext.deviceResources.GetD3DDevice();
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    const ImVec2 workPos = viewport->WorkPos;
    const ImVec2 workSize = viewport->WorkSize;
    const float leftAreaWidth = workSize.x - EditorStyleConstants::RIGHT_PANEL_WIDTH;
    const float rightPanelPosX = workPos.x + leftAreaWidth;
    const float rightPanelHeightTop = workSize.y * EditorStyleConstants::RIGHT_PANEL_TOP_RATIO;
    const float rightPanelHeightBottom = workSize.y - rightPanelHeightTop;

    RenderMainMenuBar(device, state, camera, objectManager);
    RenderTopToolbar(state, objectManager, leftAreaWidth);
    RenderInfoPanel(state, gameLogic, rightPanelPosX, workPos.y, rightPanelHeightTop);
    RenderProjectView(device, state, camera, objectManager, rightPanelPosX, workPos.y + rightPanelHeightTop,
                      rightPanelHeightBottom);
}