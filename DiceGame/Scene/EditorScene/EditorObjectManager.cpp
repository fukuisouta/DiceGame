#include "pch.h"
#include "EditorObjectManager.h"
#include "Framework/SceneSerializer.h"
#include <imgui.h>
#include <filesystem>
#include <algorithm>
#include <cmath>

using namespace DirectX;
using namespace DirectX::SimpleMath;

void EditorObjectManager::Initialize(ID3D11Device* device)
{
    m_fxFactory = std::make_unique<EffectFactory>(device);
    m_fxFactory->SetDirectory(L"Resources/Models");
}

bool EditorObjectManager::LoadFromJson(ID3D11Device* device, EditorState& state, EditorCameraController& camera,
                                       const std::string& filePath)
{
    SceneData loadedData;
    if (!SceneSerializer::LoadFromJson(filePath, loadedData))
        return false;

    state.currentFilePath = filePath;

    if (filePath.find("title_scene.json") != std::string::npos ||
        filePath.find("select_scene.json") != std::string::npos)
    {
        state.editorMode = EditorConstants::MODE_SCENE_OBJECTS;
    }
    else
    {
        state.editorMode = EditorConstants::MODE_GRID;
    }
    camera.ResetForMode(state.editorMode);

    state.placedObjects.clear();
    state.selectedIndex = -1;

    for (const auto& objData : loadedData.objects)
    {
        PlacedObject newObj;
        newObj.cmoFileName = objData.modelName;
        newObj.tag = objData.tag;
        newObj.name = objData.modelName + "_" + std::to_string(state.placedObjects.size() + 1);
        newObj.position = objData.position;
        newObj.rotation = objData.rotation;
        newObj.scale = objData.scale;

        std::string fullPathStr = "Resources/Models/" + objData.modelName;
        std::wstring fullPath(fullPathStr.begin(), fullPathStr.end());

        try
        {
            newObj.model = Model::CreateFromCMO(device, fullPath.c_str(), *m_fxFactory);
        }
        catch (...)
        {
        }

        state.placedObjects.push_back(newObj);
    }
    return true;
}

void EditorObjectManager::SaveToJson(const EditorState& state, const std::string& filePath) const
{
    SceneData saveData;
    for (const auto& placedObj : state.placedObjects)
    {
        ObjectTransform transform;
        transform.modelName = placedObj.cmoFileName;
        transform.tag = placedObj.tag;
        transform.position = placedObj.position;
        transform.rotation = placedObj.rotation;
        transform.scale = placedObj.scale;
        saveData.objects.push_back(transform);
    }
    SceneSerializer::SaveToJson(filePath, saveData);
}

void EditorObjectManager::HandleFileDropped(ID3D11Device* device, EditorState& state, EditorCameraController& camera,
                                            const std::wstring& fullPath)
{
    std::filesystem::path path(fullPath);
    std::string ext = path.extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);

    if (ext == ".json")
    {
        LoadFromJson(device, state, camera, path.string());
        return;
    }

    if (ext == ".png" || ext == ".jpg" || ext == ".jpeg")
    {
        PlacedObject newObj;
        newObj.cmoFileName = path.filename().string();
        newObj.name = path.stem().string();

        std::string lowerStem = path.stem().string();
        std::transform(lowerStem.begin(), lowerStem.end(), lowerStem.begin(), ::tolower);

        if (lowerStem.find("start") != std::string::npos)
            newObj.tag = "StartButton";
        else if (lowerStem.find("exit") != std::string::npos)
            newObj.tag = "ExitButton";
        else
            newObj.tag = "TitleLogo";

        newObj.position = Vector3::Zero;
        newObj.rotation = Vector3::Zero;
        newObj.scale = Vector3(EditorStyleConstants::DEFAULT_2D_SCALE_X, EditorStyleConstants::DEFAULT_2D_SCALE_Y,
                               EditorStyleConstants::DEFAULT_2D_SCALE_Z);

        state.placedObjects.push_back(newObj);
        state.selectedIndex = static_cast<int>(state.placedObjects.size()) - 1;
        return;
    }

    if (ext == ".cmo")
    {
        try
        {
            PlacedObject newObj;
            newObj.cmoFileName = path.filename().string();
            newObj.name = newObj.cmoFileName + "_" + std::to_string(state.placedObjects.size() + 1);

            std::string lowerFileName = newObj.cmoFileName;
            std::transform(lowerFileName.begin(), lowerFileName.end(), lowerFileName.begin(), ::tolower);
            if (lowerFileName.find("sky") != std::string::npos)
            {
                newObj.tag = "Sky";
                newObj.scale = Vector3(EditorStyleConstants::SKY_MODEL_SCALE);
            }
            else
            {
                newObj.tag = "Default";
                newObj.scale = Vector3::One;
            }

            newObj.model = Model::CreateFromCMO(device, fullPath.c_str(), *m_fxFactory);
            newObj.position = Vector3::Zero;
            newObj.rotation = Vector3::Zero;

            state.placedObjects.push_back(newObj);
            state.selectedIndex = static_cast<int>(state.placedObjects.size()) - 1;
        }
        catch (...)
        {
        }
    }
}

void EditorObjectManager::CopySelected(const EditorState& state)
{
    if (state.selectedIndex >= 0 && state.selectedIndex < static_cast<int>(state.placedObjects.size()))
    {
        m_clipboardObject = state.placedObjects[state.selectedIndex];
        m_hasClipboard = true;
    }
}

void EditorObjectManager::Paste(EditorState& state)
{
    if (!m_hasClipboard)
        return;

    PlacedObject newObj = m_clipboardObject;
    newObj.name = newObj.cmoFileName + "_" + std::to_string(state.placedObjects.size() + 1);
    newObj.position.x += EditorConstants::DUP_OFFSET_X;
    newObj.position.y += EditorConstants::DUP_OFFSET_Y;

    state.placedObjects.push_back(newObj);
    state.selectedIndex = static_cast<int>(state.placedObjects.size()) - 1;
}

void EditorObjectManager::Duplicate(EditorState& state, int index)
{
    if (index >= 0 && index < static_cast<int>(state.placedObjects.size()))
    {
        PlacedObject newObj = state.placedObjects[index];
        newObj.name = newObj.cmoFileName + "_" + std::to_string(state.placedObjects.size() + 1);
        newObj.position.x += EditorConstants::DUP_OFFSET_X;
        newObj.position.y += EditorConstants::DUP_OFFSET_Y;

        state.placedObjects.push_back(newObj);
        state.selectedIndex = static_cast<int>(state.placedObjects.size()) - 1;
    }
}

void EditorObjectManager::UpdateSelectionAndShortcuts(EditorState& state, float viewWidth, float viewHeight)
{
    ImGuiIO& io = ImGui::GetIO();

    if (!io.WantCaptureKeyboard && io.KeyCtrl)
    {
        if (ImGui::IsKeyPressed(ImGuiKey_C))
            CopySelected(state);
        if (ImGui::IsKeyPressed(ImGuiKey_V))
            Paste(state);
        if (ImGui::IsKeyPressed(ImGuiKey_D) && state.selectedIndex >= 0)
            Duplicate(state, state.selectedIndex);
    }

    if (state.editorMode == EditorConstants::MODE_SCENE_OBJECTS && ImGui::IsMouseClicked(ImGuiMouseButton_Left) &&
        !io.WantCaptureMouse)
    {
        Vector2 mousePos(io.MousePos.x, io.MousePos.y);
        if (mousePos.x <= viewWidth)
        {
            float x = (2.0f * mousePos.x) / viewWidth - 1.0f;
            float y = 1.0f - (2.0f * mousePos.y) / viewHeight;
            Matrix invViewProj = (state.activeView * state.activeProj).Invert();

            Vector4 nearPoint = Vector4::Transform(Vector4(x, y, 0.0f, 1.0f), invViewProj);
            Vector4 farPoint = Vector4::Transform(Vector4(x, y, 1.0f, 1.0f), invViewProj);

            Vector3 rayOrigin(nearPoint.x / nearPoint.w, nearPoint.y / nearPoint.w, nearPoint.z / nearPoint.w);
            Vector3 rayFar(farPoint.x / farPoint.w, farPoint.y / farPoint.w, farPoint.z / farPoint.w);
            Vector3 rayDir = rayFar - rayOrigin;
            rayDir.Normalize();

            float closestT = FLT_MAX;
            int hitIndex = -1;

            for (size_t i = 0; i < state.placedObjects.size(); ++i)
            {
                const auto& obj = state.placedObjects[i];
                Vector3 minBounds = obj.position - (obj.scale * EditorConstants::AABB_HALF_SCALE);
                Vector3 maxBounds = obj.position + (obj.scale * EditorConstants::AABB_HALF_SCALE);

                float t = 0.0f;
                if (RayIntersectsAABB(rayOrigin, rayDir, minBounds, maxBounds, t) && t < closestT)
                {
                    closestT = t;
                    hitIndex = static_cast<int>(i);
                }
            }

            state.selectedIndex = hitIndex;
        }
    }
}

bool EditorObjectManager::RayIntersectsAABB(const Vector3& rayOrigin, const Vector3& rayDir, const Vector3& boxMin,
                                            const Vector3& boxMax, float& outT)
{
    float tmin = (boxMin.x - rayOrigin.x) /
                 (std::abs(rayDir.x) < EditorConstants::RAY_EPSILON ? EditorConstants::RAY_EPSILON : rayDir.x);
    float tmax = (boxMax.x - rayOrigin.x) /
                 (std::abs(rayDir.x) < EditorConstants::RAY_EPSILON ? EditorConstants::RAY_EPSILON : rayDir.x);
    if (tmin > tmax)
        std::swap(tmin, tmax);

    float tymin = (boxMin.y - rayOrigin.y) /
                  (std::abs(rayDir.y) < EditorConstants::RAY_EPSILON ? EditorConstants::RAY_EPSILON : rayDir.y);
    float tymax = (boxMax.y - rayOrigin.y) /
                  (std::abs(rayDir.y) < EditorConstants::RAY_EPSILON ? EditorConstants::RAY_EPSILON : rayDir.y);
    if (tymin > tymax)
        std::swap(tymin, tymax);

    if ((tmin > tymax) || (tymin > tmax))
        return false;
    if (tymin > tmin)
        tmin = tymin;
    if (tymax < tmax)
        tmax = tymax;

    float tzmin = (boxMin.z - rayOrigin.z) /
                  (std::abs(rayDir.z) < EditorConstants::RAY_EPSILON ? EditorConstants::RAY_EPSILON : rayDir.z);
    float tzmax = (boxMax.z - rayOrigin.z) /
                  (std::abs(rayDir.z) < EditorConstants::RAY_EPSILON ? EditorConstants::RAY_EPSILON : rayDir.z);
    if (tzmin > tzmax)
        std::swap(tzmin, tzmax);

    if ((tmin > tzmax) || (tzmin > tmax))
        return false;
    if (tzmin > tmin)
        tmin = tzmin;

    outT = tmin;
    return outT >= 0.0f;
}