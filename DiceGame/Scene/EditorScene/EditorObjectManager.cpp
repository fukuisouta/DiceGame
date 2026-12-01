//--------------------------------------------------------------------------------------
// File: EditorObjectManager.cpp
// 作成者: 福井爽太
// 概要: エディタ上の3D/2D配置オブジェクトの生成・複製・レイキャスト選択・JSON入出力を管理するクラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "EditorObjectManager.h"
#include "Framework/SceneSerializer.h"
#include <imgui.h>
#include <algorithm>
#include <cctype>
#include <cfloat>
#include <cmath>

void EditorObjectManager::Initialize(ID3D11Device* device)
{
    m_fxFactory = std::make_unique<DirectX::EffectFactory>(device);
    m_fxFactory->SetDirectory(EditorObjectConstants::MODEL_DIR_WIDE);
}

bool EditorObjectManager::LoadFromJson(ID3D11Device* device, EditorState& state, EditorCameraController& camera,
                                       const std::string& filePath)
{
    SceneData loadedData = {};
    if (!SceneSerializer::LoadFromJson(filePath, loadedData))
    {
        return false;
    }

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
    state.selectedIndex = EditorConstants::INVALID_SELECTION_INDEX;

    for (const auto& objData : loadedData.objects)
    {
        PlacedObject newObj = {};
        newObj.cmoFileName = objData.modelName;
        newObj.tag = objData.tag;
        newObj.name = objData.modelName + "_" + std::to_string(state.placedObjects.size() + 1);
        newObj.position = objData.position;
        newObj.rotation = objData.rotation;
        newObj.scale = objData.scale;

        const std::string fullPathStr = EditorObjectConstants::MODEL_DIR_NARROW + objData.modelName;
        const std::wstring fullPath(fullPathStr.begin(), fullPathStr.end());

        try
        {
            newObj.model = DirectX::Model::CreateFromCMO(device, fullPath.c_str(), *m_fxFactory);
        }
        catch (...)
        {
            // モデル読み込み失敗時はnullモデルのまま配置データのみ保持
        }

        state.placedObjects.push_back(newObj);
    }
    return true;
}

void EditorObjectManager::SaveToJson(const EditorState& state, const std::string& filePath) const
{
    SceneData saveData = {};
    for (const auto& placedObj : state.placedObjects)
    {
        ObjectTransform transform = {};
        transform.modelName = placedObj.cmoFileName;
        transform.tag = placedObj.tag;
        transform.position = placedObj.position;
        transform.rotation = placedObj.rotation;
        transform.scale = placedObj.scale;
        saveData.objects.push_back(transform);
    }
    SceneSerializer::SaveToJson(filePath, saveData);
}

void EditorObjectManager::AddImageObject(EditorState& state, const std::filesystem::path& filePath) const
{
    PlacedObject newObj = {};
    newObj.cmoFileName = filePath.filename().string();
    newObj.name = filePath.stem().string();

    std::string lowerStem = filePath.stem().string();
    std::transform(lowerStem.begin(), lowerStem.end(), lowerStem.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });

    if (lowerStem.find("start") != std::string::npos)
    {
        newObj.tag = "StartButton";
    }
    else if (lowerStem.find("exit") != std::string::npos)
    {
        newObj.tag = "ExitButton";
    }
    else
    {
        newObj.tag = "TitleLogo";
    }

    newObj.position = DirectX::SimpleMath::Vector3::Zero;
    newObj.rotation = DirectX::SimpleMath::Vector3::Zero;
    newObj.scale =
        DirectX::SimpleMath::Vector3(EditorStyleConstants::DEFAULT_2D_SCALE_X, EditorStyleConstants::DEFAULT_2D_SCALE_Y,
                                     EditorStyleConstants::DEFAULT_2D_SCALE_Z);

    state.placedObjects.push_back(newObj);
    state.selectedIndex = static_cast<int>(state.placedObjects.size()) - 1;
}

void EditorObjectManager::AddModelObject(ID3D11Device* device, EditorState& state,
                                         const std::filesystem::path& filePath) const
{
    try
    {
        PlacedObject newObj = {};
        newObj.cmoFileName = filePath.filename().string();
        newObj.name = newObj.cmoFileName + "_" + std::to_string(state.placedObjects.size() + 1);

        std::string lowerFileName = newObj.cmoFileName;
        std::transform(lowerFileName.begin(), lowerFileName.end(), lowerFileName.begin(),
                       [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });

        if (lowerFileName.find("sky") != std::string::npos)
        {
            newObj.tag = "Sky";
            newObj.scale = DirectX::SimpleMath::Vector3(EditorStyleConstants::SKY_MODEL_SCALE);
        }
        else
        {
            newObj.tag = "Default";
            newObj.scale = DirectX::SimpleMath::Vector3::One;
        }

        newObj.model = DirectX::Model::CreateFromCMO(device, filePath.c_str(), *m_fxFactory);
        newObj.position = DirectX::SimpleMath::Vector3::Zero;
        newObj.rotation = DirectX::SimpleMath::Vector3::Zero;

        state.placedObjects.push_back(newObj);
        state.selectedIndex = static_cast<int>(state.placedObjects.size()) - 1;
    }
    catch (...)
    {
        // CMOモデル生成失敗時の例外吸収
    }
}

void EditorObjectManager::HandleFileDropped(ID3D11Device* device, EditorState& state, EditorCameraController& camera,
                                            const std::wstring& fullPath)
{
    const std::filesystem::path path(fullPath);
    std::string ext = path.extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });

    if (ext == ".json")
    {
        LoadFromJson(device, state, camera, path.string());
    }
    else if (ext == ".png" || ext == ".jpg" || ext == ".jpeg")
    {
        AddImageObject(state, path);
    }
    else if (ext == ".cmo")
    {
        AddModelObject(device, state, path);
    }
}

void EditorObjectManager::CloneAndInsertObject(EditorState& state, const PlacedObject& sourceObj) const
{
    PlacedObject newObj = sourceObj;
    newObj.name = newObj.cmoFileName + "_" + std::to_string(state.placedObjects.size() + 1);
    newObj.position.x += EditorConstants::DUP_OFFSET_X;
    newObj.position.y += EditorConstants::DUP_OFFSET_Y;

    state.placedObjects.push_back(newObj);
    state.selectedIndex = static_cast<int>(state.placedObjects.size()) - 1;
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
    {
        return;
    }

    CloneAndInsertObject(state, m_clipboardObject);
}

void EditorObjectManager::Duplicate(EditorState& state, int index)
{
    if (index >= 0 && index < static_cast<int>(state.placedObjects.size()))
    {
        CloneAndInsertObject(state, state.placedObjects[index]);
    }
}

void EditorObjectManager::ProcessKeyboardShortcuts(EditorState& state)
{
    const ImGuiIO& io = ImGui::GetIO();
    if (io.WantCaptureKeyboard || !io.KeyCtrl)
    {
        return;
    }

    if (ImGui::IsKeyPressed(ImGuiKey_C))
    {
        CopySelected(state);
    }
    if (ImGui::IsKeyPressed(ImGuiKey_V))
    {
        Paste(state);
    }
    if (ImGui::IsKeyPressed(ImGuiKey_D) && state.selectedIndex >= 0)
    {
        Duplicate(state, state.selectedIndex);
    }
}

void EditorObjectManager::PickObjectByMouse(EditorState& state, float viewWidth, float viewHeight) const
{
    const ImGuiIO& io = ImGui::GetIO();
    if (state.editorMode != EditorConstants::MODE_SCENE_OBJECTS || !ImGui::IsMouseClicked(ImGuiMouseButton_Left) ||
        io.WantCaptureMouse)
    {
        return;
    }

    const DirectX::SimpleMath::Vector2 mousePos(io.MousePos.x, io.MousePos.y);
    if (mousePos.x > viewWidth || viewWidth <= 0.0f || viewHeight <= 0.0f)
    {
        return;
    }

    const float ndcX = (EditorObjectConstants::NDC_SCALE * mousePos.x) / viewWidth - EditorStyleConstants::NDC_CENTER;
    const float ndcY = EditorStyleConstants::NDC_CENTER - (EditorObjectConstants::NDC_SCALE * mousePos.y) / viewHeight;
    const DirectX::SimpleMath::Matrix invViewProj = (state.activeView * state.activeProj).Invert();

    const DirectX::SimpleMath::Vector4 nearPoint =
        DirectX::SimpleMath::Vector4::Transform(DirectX::SimpleMath::Vector4(ndcX, ndcY, 0.0f, 1.0f), invViewProj);
    const DirectX::SimpleMath::Vector4 farPoint =
        DirectX::SimpleMath::Vector4::Transform(DirectX::SimpleMath::Vector4(ndcX, ndcY, 1.0f, 1.0f), invViewProj);

    const DirectX::SimpleMath::Vector3 rayOrigin(nearPoint.x / nearPoint.w, nearPoint.y / nearPoint.w,
                                                 nearPoint.z / nearPoint.w);
    const DirectX::SimpleMath::Vector3 rayFar(farPoint.x / farPoint.w, farPoint.y / farPoint.w,
                                              farPoint.z / farPoint.w);
    DirectX::SimpleMath::Vector3 rayDir = rayFar - rayOrigin;
    rayDir.Normalize();

    float closestT = FLT_MAX;
    int hitIndex = EditorConstants::INVALID_SELECTION_INDEX;

    for (size_t i = 0; i < state.placedObjects.size(); ++i)
    {
        const PlacedObject& obj = state.placedObjects[i];
        const DirectX::SimpleMath::Vector3 minBounds = obj.position - (obj.scale * EditorConstants::AABB_HALF_SCALE);
        const DirectX::SimpleMath::Vector3 maxBounds = obj.position + (obj.scale * EditorConstants::AABB_HALF_SCALE);

        float hitDistance = 0.0f;
        if (RayIntersectsAABB(rayOrigin, rayDir, minBounds, maxBounds, hitDistance) && hitDistance < closestT)
        {
            closestT = hitDistance;
            hitIndex = static_cast<int>(i);
        }
    }

    state.selectedIndex = hitIndex;
}

void EditorObjectManager::UpdateSelectionAndShortcuts(EditorState& state, float viewWidth, float viewHeight)
{
    ProcessKeyboardShortcuts(state);
    PickObjectByMouse(state, viewWidth, viewHeight);
}

bool EditorObjectManager::RayIntersectsAABB(const DirectX::SimpleMath::Vector3& rayOrigin,
                                            const DirectX::SimpleMath::Vector3& rayDir,
                                            const DirectX::SimpleMath::Vector3& boxMin,
                                            const DirectX::SimpleMath::Vector3& boxMax, float& outT)
{
    const float invDirX =
        1.0f / (std::abs(rayDir.x) < EditorConstants::RAY_EPSILON ? EditorConstants::RAY_EPSILON : rayDir.x);
    float tmin = (boxMin.x - rayOrigin.x) * invDirX;
    float tmax = (boxMax.x - rayOrigin.x) * invDirX;
    if (tmin > tmax)
    {
        std::swap(tmin, tmax);
    }

    const float invDirY =
        1.0f / (std::abs(rayDir.y) < EditorConstants::RAY_EPSILON ? EditorConstants::RAY_EPSILON : rayDir.y);
    float tymin = (boxMin.y - rayOrigin.y) * invDirY;
    float tymax = (boxMax.y - rayOrigin.y) * invDirY;
    if (tymin > tymax)
    {
        std::swap(tymin, tymax);
    }

    if ((tmin > tymax) || (tymin > tmax))
    {
        return false;
    }
    if (tymin > tmin)
    {
        tmin = tymin;
    }
    if (tymax < tmax)
    {
        tmax = tymax;
    }

    const float invDirZ =
        1.0f / (std::abs(rayDir.z) < EditorConstants::RAY_EPSILON ? EditorConstants::RAY_EPSILON : rayDir.z);
    float tzmin = (boxMin.z - rayOrigin.z) * invDirZ;
    float tzmax = (boxMax.z - rayOrigin.z) * invDirZ;
    if (tzmin > tzmax)
    {
        std::swap(tzmin, tzmax);
    }

    if ((tmin > tzmax) || (tzmin > tmax))
    {
        return false;
    }
    if (tzmin > tmin)
    {
        tmin = tzmin;
    }

    outT = tmin;
    return outT >= 0.0f;
}