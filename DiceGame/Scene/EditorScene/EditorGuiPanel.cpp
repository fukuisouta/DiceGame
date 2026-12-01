//--------------------------------------------------------------------------------------
// File: EditorGuiPanel.cpp
// 作成者: 福井爽太
// 概要: エディタ画面のメニューバー、ツールバー、インスペクタ、プロジェクトビューのImGui描画を制御するクラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "EditorGuiPanel.h"
#include <imgui.h>
#include <filesystem>
#include <cstring>

void EditorGuiPanel::RenderMainMenuBar(ID3D11Device* device, EditorState& state, EditorCameraController& camera,
                                       EditorObjectManager& objManager) const
{
    if (!ImGui::BeginMainMenuBar())
    {
        return;
    }

    if (ImGui::BeginMenu("File"))
    {
        if (ImGui::MenuItem("Load Title Scene Data"))
        {
            objManager.LoadFromJson(device, state, camera, "Resources/Data/title_scene.json");
        }
        if (ImGui::MenuItem("Load Select Scene Data"))
        {
            objManager.LoadFromJson(device, state, camera, "Resources/Data/select_scene.json");
        }
        if (ImGui::MenuItem("Load Gameplay Scene Data"))
        {
            objManager.LoadFromJson(device, state, camera, "Resources/Data/scene_layout.json");
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Save Current File"))
        {
            objManager.SaveToJson(state, state.currentFilePath);
        }
        ImGui::EndMenu();
    }

    ImGui::EndMainMenuBar();
}

void EditorGuiPanel::RenderTopToolbar(EditorState& state, EditorObjectManager& objManager, float leftAreaWidth) const
{
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(ImVec2(leftAreaWidth, EditorStyleConstants::TOP_TOOLBAR_HEIGHT));

    constexpr ImGuiWindowFlags TOOLBAR_FLAGS = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                                               ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar;
    ImGui::Begin("##TopToolbar", nullptr, TOOLBAR_FLAGS);

    const bool isGridMode = (state.editorMode == EditorConstants::MODE_GRID);
    const bool isObjMode = (state.editorMode == EditorConstants::MODE_SCENE_OBJECTS);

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

    if (isObjMode)
    {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.6f, 0.2f, 0.2f, 1.0f));
    }
    if (ImGui::Button("Scene Objects Mode"))
    {
        state.editorMode = EditorConstants::MODE_SCENE_OBJECTS;
    }
    if (isObjMode)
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
        objManager.SaveToJson(state, state.currentFilePath);
    }

    ImGui::End();
}

void EditorGuiPanel::RenderSelectedObjectInspector(EditorState& state) const
{
    if (state.selectedIndex < 0 || state.selectedIndex >= static_cast<int>(state.placedObjects.size()))
    {
        ImGui::TextDisabled("No object selected.");
        return;
    }

    PlacedObject& selObj = state.placedObjects[state.selectedIndex];
    if (ImGui::BeginTable("TransformTable", EditorGuiConstants::TRANSFORM_TABLE_COLUMNS,
                          ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_Resizable))
    {
        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        ImGui::Text("Name");
        ImGui::TableSetColumnIndex(1);
        ImGui::Text("%s", selObj.name.c_str());

        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        ImGui::Text("Tag");
        ImGui::TableSetColumnIndex(1);
        char tagBuf[EditorConstants::TAG_BUFFER_SIZE] = {0};
        strcpy_s(tagBuf, selObj.tag.c_str());
        if (ImGui::InputText("##Tag", tagBuf, sizeof(tagBuf)))
        {
            selObj.tag = tagBuf;
        }

        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        ImGui::Text("Position");
        ImGui::TableSetColumnIndex(1);
        ImGui::DragFloat3("##Pos", &selObj.position.x, EditorStyleConstants::DRAG_POS_SPEED);

        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        ImGui::Text("Rotation");
        ImGui::TableSetColumnIndex(1);
        ImGui::DragFloat3("##Rot", &selObj.rotation.x, EditorStyleConstants::DRAG_ROT_SPEED);

        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        ImGui::Text("Scale");
        ImGui::TableSetColumnIndex(1);
        ImGui::DragFloat3("##Scale", &selObj.scale.x, EditorStyleConstants::DRAG_SCALE_SPEED);

        ImGui::EndTable();
    }

    ImGui::Spacing();
    if (ImGui::Button("Deselect", ImVec2(EditorGuiConstants::FULL_WIDTH, EditorGuiConstants::AUTO_HEIGHT)))
    {
        state.selectedIndex = EditorConstants::INVALID_SELECTION_INDEX;
    }
}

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
        static int selectedX = 0;
        static int selectedY = 0;
        ImGui::SliderInt("Grid X", &selectedX, 0, gameLogic.GetBoardWidth() - 1);
        ImGui::SliderInt("Grid Y", &selectedY, 0, gameLogic.GetBoardHeight() - 1);
    }

    ImGui::End();
}

void EditorGuiPanel::RenderHierarchyTab(EditorState& state, EditorObjectManager& objManager) const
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
        if (ImGui::MenuItem("Paste", "Ctrl+V", nullptr, objManager.HasClipboard()))
        {
            objManager.Paste(state);
        }
        ImGui::EndPopup();
    }

    int deleteIndex = EditorConstants::INVALID_SELECTION_INDEX;
    for (size_t i = 0; i < state.placedObjects.size(); ++i)
    {
        ImGui::PushID(static_cast<int>(i));
        const bool isSelected = (static_cast<int>(i) == state.selectedIndex);
        const std::string label = state.placedObjects[i].name + " [" + state.placedObjects[i].tag + "]";
        if (ImGui::Selectable(label.c_str(), isSelected))
        {
            state.selectedIndex = static_cast<int>(i);
        }

        if (ImGui::BeginPopupContextItem())
        {
            if (ImGui::MenuItem("Duplicate", "Ctrl+D"))
            {
                objManager.Duplicate(state, static_cast<int>(i));
            }
            if (ImGui::MenuItem("Copy", "Ctrl+C"))
            {
                objManager.CopySelected(state);
            }
            if (ImGui::MenuItem("Paste", "Ctrl+V", nullptr, objManager.HasClipboard()))
            {
                objManager.Paste(state);
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Delete", "Delete"))
            {
                deleteIndex = static_cast<int>(i);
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
            state.selectedIndex--;
        }
    }

    ImGui::EndChild();
}

void EditorGuiPanel::RenderScenesTab(ID3D11Device* device, EditorState& state, EditorCameraController& camera,
                                     EditorObjectManager& objManager) const
{
    ImGui::TextDisabled("Double-click .json to load & edit");
    ImGui::Separator();
    ImGui::BeginChild("SceneListRegion", ImVec2(EditorGuiConstants::AUTO_HEIGHT, EditorGuiConstants::AUTO_HEIGHT),
                      false, ImGuiWindowFlags_HorizontalScrollbar);

    if (std::filesystem::exists(EditorGuiConstants::SCENE_DATA_DIR))
    {
        for (const auto& entry : std::filesystem::directory_iterator(EditorGuiConstants::SCENE_DATA_DIR))
        {
            if (entry.path().extension() == ".json")
            {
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
                    objManager.LoadFromJson(device, state, camera, fullPath);
                }
            }
        }
    }

    ImGui::EndChild();
}

void EditorGuiPanel::RenderProjectView(ID3D11Device* device, EditorState& state, EditorCameraController& camera,
                                       EditorObjectManager& objManager, float panelPosX, float panelPosY,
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
            RenderHierarchyTab(state, objManager);
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Scenes"))
        {
            RenderScenesTab(device, state, camera, objManager);
            ImGui::EndTabItem();
        }

        ImGui::EndTabBar();
    }

    ImGui::End();
}

void EditorGuiPanel::Render(GameContext& gameContext, EditorState& state, EditorCameraController& camera,
                            EditorObjectManager& objManager, const DiceBattleGame& gameLogic)
{
    ID3D11Device* device = gameContext.deviceResources.GetD3DDevice();
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    const ImVec2 workPos = viewport->WorkPos;
    const ImVec2 workSize = viewport->WorkSize;
    const float leftAreaWidth = workSize.x - EditorStyleConstants::RIGHT_PANEL_WIDTH;
    const float rightPanelPosX = workPos.x + leftAreaWidth;
    const float rightPanelHeightTop = workSize.y * EditorStyleConstants::RIGHT_PANEL_TOP_RATIO;
    const float rightPanelHeightBottom = workSize.y - rightPanelHeightTop;

    RenderMainMenuBar(device, state, camera, objManager);
    RenderTopToolbar(state, objManager, leftAreaWidth);
    RenderInfoPanel(state, gameLogic, rightPanelPosX, workPos.y, rightPanelHeightTop);
    RenderProjectView(device, state, camera, objManager, rightPanelPosX, workPos.y + rightPanelHeightTop,
                      rightPanelHeightBottom);
}