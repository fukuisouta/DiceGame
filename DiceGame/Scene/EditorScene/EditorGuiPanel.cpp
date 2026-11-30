#include "pch.h"
#include "EditorGuiPanel.h"
#include <imgui.h>
#include <filesystem>

void EditorGuiPanel::Render(GameContext& gameContext, EditorState& state, EditorCameraController& camera,
                            EditorObjectManager& objManager, const DiceBattleGame& gameLogic)
{
    ID3D11Device* device = gameContext.deviceResources.GetD3DDevice();
    ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImVec2 workPos = viewport->WorkPos;
    ImVec2 workSize = viewport->WorkSize;
    float leftAreaWidth = workSize.x - EditorStyleConstants::RIGHT_PANEL_WIDTH;

    if (ImGui::BeginMainMenuBar())
    {
        if (ImGui::BeginMenu("File"))
        {
            if (ImGui::MenuItem("Load Title Scene Data"))
                objManager.LoadFromJson(device, state, camera, "Resources/Data/title_scene.json");
            if (ImGui::MenuItem("Load Select Scene Data"))
                objManager.LoadFromJson(device, state, camera, "Resources/Data/select_scene.json");
            if (ImGui::MenuItem("Load Gameplay Scene Data"))
                objManager.LoadFromJson(device, state, camera, "Resources/Data/scene_layout.json");
            ImGui::Separator();
            if (ImGui::MenuItem("Save Current File"))
                objManager.SaveToJson(state, state.currentFilePath);
            ImGui::EndMenu();
        }
        ImGui::EndMainMenuBar();
    }

    ImGui::SetNextWindowPos(workPos);
    ImGui::SetNextWindowSize(ImVec2(leftAreaWidth, EditorStyleConstants::TOP_TOOLBAR_HEIGHT));
    ImGui::Begin("##TopToolbar", nullptr,
                 ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoScrollbar);
    {
        bool isGridMode = (state.editorMode == EditorConstants::MODE_GRID);
        bool isObjMode = (state.editorMode == EditorConstants::MODE_SCENE_OBJECTS);

        if (isGridMode)
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.6f, 0.2f, 0.2f, 1.0f));
        if (ImGui::Button("Grid Mode"))
            state.editorMode = EditorConstants::MODE_GRID;
        if (isGridMode)
            ImGui::PopStyleColor();

        ImGui::SameLine();

        if (isObjMode)
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.6f, 0.2f, 0.2f, 1.0f));
        if (ImGui::Button("Scene Objects Mode"))
            state.editorMode = EditorConstants::MODE_SCENE_OBJECTS;
        if (isObjMode)
            ImGui::PopStyleColor();

        ImGui::SameLine();
        ImGui::Spacing();
        ImGui::SameLine();

        if (state.isPlaying)
        {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.2f, 0.7f, 0.2f, 1.0f));
            if (ImGui::Button(" Stop Preview "))
                state.isPlaying = false;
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
            objManager.SaveToJson(state, state.currentFilePath);
    }
    ImGui::End();

    float rightPanelHeightTop = workSize.y * EditorStyleConstants::RIGHT_PANEL_TOP_RATIO;
    ImGui::SetNextWindowPos(ImVec2(workPos.x + leftAreaWidth, workPos.y));
    ImGui::SetNextWindowSize(ImVec2(EditorStyleConstants::RIGHT_PANEL_WIDTH, rightPanelHeightTop));

    ImGui::Begin("Info", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove);
    {
        if (state.editorMode == EditorConstants::MODE_SCENE_OBJECTS)
        {
            if (state.selectedIndex >= 0 && state.selectedIndex < static_cast<int>(state.placedObjects.size()))
            {
                auto& selObj = state.placedObjects[state.selectedIndex];
                if (ImGui::BeginTable("TransformTable", 2, ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_Resizable))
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
                    char tagBuf[EditorConstants::TAG_BUFFER_SIZE];
                    strcpy_s(tagBuf, selObj.tag.c_str());
                    if (ImGui::InputText("##Tag", tagBuf, sizeof(tagBuf)))
                        selObj.tag = tagBuf;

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
                if (ImGui::Button("Deselect", ImVec2(-1.0f, 0.0f)))
                    state.selectedIndex = -1;
            }
            else
            {
                ImGui::TextDisabled("No object selected.");
            }
        }
        else
        {
            ImGui::Text("--- Field & Dice Settings ---");
            static int selectedX = 0, selectedY = 0;
            ImGui::SliderInt("Grid X", &selectedX, 0, gameLogic.GetBoardWidth() - 1);
            ImGui::SliderInt("Grid Y", &selectedY, 0, gameLogic.GetBoardHeight() - 1);
        }
    }
    ImGui::End();

    float rightPanelHeightBottom = workSize.y - rightPanelHeightTop;
    ImGui::SetNextWindowPos(ImVec2(workPos.x + leftAreaWidth, workPos.y + rightPanelHeightTop));
    ImGui::SetNextWindowSize(ImVec2(EditorStyleConstants::RIGHT_PANEL_WIDTH, rightPanelHeightBottom));

    ImGui::Begin("Project View", nullptr,
                 ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove);
    {
        if (ImGui::BeginTabBar("ProjectTabs"))
        {
            if (state.editorMode == EditorConstants::MODE_SCENE_OBJECTS && ImGui::BeginTabItem("Hierarchy"))
            {
                ImGui::TextDisabled("Drop .cmo / .png / .jpg into window to add");
                ImGui::Separator();

                if (ImGui::Button("Clear All Objects", ImVec2(-1.0f, 0.0f)))
                {
                    state.placedObjects.clear();
                    state.selectedIndex = -1;
                }

                ImGui::Separator();
                ImGui::BeginChild("ListRegion", ImVec2(0.0f, 0.0f), false, ImGuiWindowFlags_HorizontalScrollbar);

                if (ImGui::BeginPopupContextWindow("HierarchyContextMenu",
                                                   ImGuiPopupFlags_MouseButtonRight | ImGuiPopupFlags_NoOpenOverItems))
                {
                    if (ImGui::MenuItem("Paste", "Ctrl+V", nullptr, objManager.HasClipboard()))
                        objManager.Paste(state);
                    ImGui::EndPopup();
                }

                int deleteIndex = -1;
                for (size_t i = 0; i < state.placedObjects.size(); ++i)
                {
                    ImGui::PushID(static_cast<int>(i));
                    bool isSelected = (static_cast<int>(i) == state.selectedIndex);
                    std::string label = state.placedObjects[i].name + " [" + state.placedObjects[i].tag + "]";
                    if (ImGui::Selectable(label.c_str(), isSelected))
                        state.selectedIndex = static_cast<int>(i);

                    if (ImGui::BeginPopupContextItem())
                    {
                        if (ImGui::MenuItem("Duplicate", "Ctrl+D"))
                            objManager.Duplicate(state, static_cast<int>(i));
                        if (ImGui::MenuItem("Copy", "Ctrl+C"))
                            objManager.CopySelected(state);
                        if (ImGui::MenuItem("Paste", "Ctrl+V", nullptr, objManager.HasClipboard()))
                            objManager.Paste(state);
                        ImGui::Separator();
                        if (ImGui::MenuItem("Delete", "Delete"))
                            deleteIndex = static_cast<int>(i);
                        ImGui::EndPopup();
                    }
                    ImGui::PopID();
                }

                if (deleteIndex != -1)
                {
                    state.placedObjects.erase(state.placedObjects.begin() + deleteIndex);
                    if (state.selectedIndex == deleteIndex)
                        state.selectedIndex = -1;
                    else if (state.selectedIndex > deleteIndex)
                        state.selectedIndex--;
                }

                ImGui::EndChild();
                ImGui::EndTabItem();
            }

            if (ImGui::BeginTabItem("Scenes"))
            {
                ImGui::TextDisabled("Double-click .json to load & edit");
                ImGui::Separator();
                ImGui::BeginChild("SceneListRegion", ImVec2(0.0f, 0.0f), false, ImGuiWindowFlags_HorizontalScrollbar);

                std::string sceneDir = "Resources/Data";
                if (std::filesystem::exists(sceneDir))
                {
                    for (const auto& entry : std::filesystem::directory_iterator(sceneDir))
                    {
                        if (entry.path().extension() == ".json")
                        {
                            std::string filename = entry.path().filename().string();
                            std::string fullPath = entry.path().string();
                            bool isCurrent = (fullPath == state.currentFilePath);
                            if (isCurrent)
                                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.2f, 0.8f, 0.2f, 1.0f));
                            ImGui::Selectable(filename.c_str());
                            if (isCurrent)
                                ImGui::PopStyleColor();

                            if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
                                objManager.LoadFromJson(device, state, camera, fullPath);
                        }
                    }
                }
                ImGui::EndChild();
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }
    }
    ImGui::End();
}