//--------------------------------------------------------------------------------------
// File: EditorObjectManager.cpp
// 作成者: 福井爽太
// 概要: エディタ上の3D/2D配置オブジェクトの生成・複製・レイキャスト選択・JSON入出力を管理するクラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "EditorObjectManager.h"
#include <algorithm>
#include <cctype>
#include <cfloat>
#include <cmath>
#include <imgui.h>
#include "Framework/SceneSerializer.h"

void EditorObjectManager::Initialize(ID3D11Device* device)
{
    m_fxFactory = std::make_unique<DirectX::EffectFactory>(device);
    m_fxFactory->SetDirectory(EditorObjectConstants::MODEL_DIR_WIDE);
}

//--------------------------------------------------------------------------------------
// JSON読み込み・オブジェクト構築
//--------------------------------------------------------------------------------------
bool EditorObjectManager::LoadFromJson(ID3D11Device* device, EditorState& state, EditorCameraController& camera,
                                       const std::string& filePath)
{
    SceneData loadedData = {};
    if (!SceneSerializer::LoadFromJson(filePath, loadedData))
    {
        return false;
    }

    state.currentFilePath = filePath;

    // タイトル・セレクト系は2D/オブジェクト配置モード、それ以外は盤面グリッドモードとして開く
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

    for (const auto& objectData : loadedData.objects)
    {
        PlacedObject newObject = {};
        newObject.cmoFileName = objectData.modelName;
        newObject.tag = objectData.tag;
        newObject.name = objectData.modelName + "_" + std::to_string(state.placedObjects.size() + 1);
        newObject.position = objectData.position;
        newObject.rotation = objectData.rotation;
        newObject.scale = objectData.scale;

        const std::string fullPathText = EditorObjectConstants::MODEL_DIR_NARROW + objectData.modelName;
        const std::wstring fullPath(fullPathText.begin(), fullPathText.end());

        try
        {
            newObject.model = DirectX::Model::CreateFromCMO(device, fullPath.c_str(), *m_fxFactory);
        }
        catch (...)
        {
            // 2D画像などCMO以外のファイルはmodel=nullptrのまま配置データとして保持する
        }

        state.placedObjects.push_back(newObject);
    }
    return true;
}

//--------------------------------------------------------------------------------------
// JSON保存
//--------------------------------------------------------------------------------------
void EditorObjectManager::SaveToJson(const EditorState& state, const std::string& filePath) const
{
    SceneData saveData = {};
    for (const auto& placedObject : state.placedObjects)
    {
        ObjectTransform transform = {};
        transform.modelName = placedObject.cmoFileName;
        transform.tag = placedObject.tag;
        transform.position = placedObject.position;
        transform.rotation = placedObject.rotation;
        transform.scale = placedObject.scale;
        saveData.objects.push_back(transform);
    }
    SceneSerializer::SaveToJson(filePath, saveData);
}

//--------------------------------------------------------------------------------------
// ドラッグ＆ドロップされた2D画像・3Dモデルの追加
//--------------------------------------------------------------------------------------
void EditorObjectManager::AddImageObject(EditorState& state, const std::filesystem::path& filePath) const
{
    PlacedObject newObject = {};
    newObject.cmoFileName = filePath.filename().string();
    newObject.name = filePath.stem().string();

    std::string lowerStem = filePath.stem().string();
    std::transform(lowerStem.begin(), lowerStem.end(), lowerStem.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });

    // ファイル名に含まれるキーワードから初期UIタグを自動推測する
    if (lowerStem.find("start") != std::string::npos)
    {
        newObject.tag = "StartButton";
    }
    else if (lowerStem.find("exit") != std::string::npos)
    {
        newObject.tag = "ExitButton";
    }
    else
    {
        newObject.tag = "TitleLogo";
    }

    newObject.position = DirectX::SimpleMath::Vector3::Zero;
    newObject.rotation = DirectX::SimpleMath::Vector3::Zero;
    newObject.scale =
        DirectX::SimpleMath::Vector3(EditorStyleConstants::DEFAULT_2D_SCALE_X, EditorStyleConstants::DEFAULT_2D_SCALE_Y,
                                     EditorStyleConstants::DEFAULT_2D_SCALE_Z);

    state.placedObjects.push_back(newObject);
    state.selectedIndex = static_cast<int>(state.placedObjects.size()) - 1;
}

void EditorObjectManager::AddModelObject(ID3D11Device* device, EditorState& state,
                                         const std::filesystem::path& filePath) const
{
    try
    {
        PlacedObject newObject = {};
        newObject.cmoFileName = filePath.filename().string();
        newObject.name = newObject.cmoFileName + "_" + std::to_string(state.placedObjects.size() + 1);

        std::string lowerFileName = newObject.cmoFileName;
        std::transform(lowerFileName.begin(), lowerFileName.end(), lowerFileName.begin(),
                       [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });

        if (lowerFileName.find("sky") != std::string::npos)
        {
            newObject.tag = "Sky";
            newObject.scale = DirectX::SimpleMath::Vector3(EditorStyleConstants::SKY_MODEL_SCALE);
        }
        else
        {
            newObject.tag = "Default";
            newObject.scale = DirectX::SimpleMath::Vector3::One;
        }

        newObject.model = DirectX::Model::CreateFromCMO(device, filePath.c_str(), *m_fxFactory);
        newObject.position = DirectX::SimpleMath::Vector3::Zero;
        newObject.rotation = DirectX::SimpleMath::Vector3::Zero;

        state.placedObjects.push_back(newObject);
        state.selectedIndex = static_cast<int>(state.placedObjects.size()) - 1;
    }
    catch (...)
    {
        // 不正・破損CMOファイル投入時もエディタ全体を落とさないよう例外を吸収する
    }
}

void EditorObjectManager::HandleFileDropped(ID3D11Device* device, EditorState& state, EditorCameraController& camera,
                                            const std::wstring& fullPath)
{
    const std::filesystem::path path(fullPath);
    std::string extension = path.extension().string();
    std::transform(extension.begin(), extension.end(), extension.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });

    if (extension == ".json")
    {
        LoadFromJson(device, state, camera, path.string());
    }
    else if (extension == ".png" || extension == ".jpg" || extension == ".jpeg")
    {
        AddImageObject(state, path);
    }
    else if (extension == ".cmo")
    {
        AddModelObject(device, state, path);
    }
}

//--------------------------------------------------------------------------------------
// コピー・貼り付け・複製
//--------------------------------------------------------------------------------------
void EditorObjectManager::CloneAndInsertObject(EditorState& state, const PlacedObject& sourceObject) const
{
    PlacedObject newObject = sourceObject;
    newObject.name = newObject.cmoFileName + "_" + std::to_string(state.placedObjects.size() + 1);
    newObject.position.x += EditorConstants::DUP_OFFSET_X;
    newObject.position.y += EditorConstants::DUP_OFFSET_Y;

    state.placedObjects.push_back(newObject);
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

//--------------------------------------------------------------------------------------
// キーボードショートカット・マウスレイキャスト選択
//--------------------------------------------------------------------------------------
void EditorObjectManager::ProcessKeyboardShortcuts(EditorState& state)
{
    const ImGuiIO& io = ImGui::GetIO();
    // テキスト入力中などにCtrl+C/Vが誤爆しないようImGuiのキーボード占有を確認する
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

    // スクリーン座標をNDC[-1, +1]へ変換し、逆ビュー射影行列でワールド空間のレイを求める
    const float ndcX = (EditorObjectConstants::NDC_SCALE * mousePos.x) / viewWidth - EditorStyleConstants::NDC_CENTER;
    const float ndcY = EditorStyleConstants::NDC_CENTER - (EditorObjectConstants::NDC_SCALE * mousePos.y) / viewHeight;
    const DirectX::SimpleMath::Matrix inverseViewProj = (state.activeView * state.activeProj).Invert();

    const DirectX::SimpleMath::Vector4 nearPoint =
        DirectX::SimpleMath::Vector4::Transform(DirectX::SimpleMath::Vector4(ndcX, ndcY, 0.0f, 1.0f), inverseViewProj);
    const DirectX::SimpleMath::Vector4 farPoint =
        DirectX::SimpleMath::Vector4::Transform(DirectX::SimpleMath::Vector4(ndcX, ndcY, 1.0f, 1.0f), inverseViewProj);

    const DirectX::SimpleMath::Vector3 rayOrigin(nearPoint.x / nearPoint.w, nearPoint.y / nearPoint.w,
                                                 nearPoint.z / nearPoint.w);
    const DirectX::SimpleMath::Vector3 rayFar(farPoint.x / farPoint.w, farPoint.y / farPoint.w,
                                              farPoint.z / farPoint.w);
    DirectX::SimpleMath::Vector3 rayDirection = rayFar - rayOrigin;
    rayDirection.Normalize();

    float closestDistance = FLT_MAX;
    int hitIndex = EditorConstants::INVALID_SELECTION_INDEX;

    for (size_t index = 0; index < state.placedObjects.size(); ++index)
    {
        const PlacedObject& placedObject = state.placedObjects[index];
        const DirectX::SimpleMath::Vector3 minBounds =
            placedObject.position - (placedObject.scale * EditorConstants::AABB_HALF_SCALE);
        const DirectX::SimpleMath::Vector3 maxBounds =
            placedObject.position + (placedObject.scale * EditorConstants::AABB_HALF_SCALE);

        float hitDistance = 0.0f;
        if (RayIntersectsAABB(rayOrigin, rayDirection, minBounds, maxBounds, hitDistance) &&
            hitDistance < closestDistance)
        {
            closestDistance = hitDistance;
            hitIndex = static_cast<int>(index);
        }
    }

    state.selectedIndex = hitIndex;
}

void EditorObjectManager::UpdateSelectionAndShortcuts(EditorState& state, float viewWidth, float viewHeight)
{
    ProcessKeyboardShortcuts(state);
    PickObjectByMouse(state, viewWidth, viewHeight);
}

//--------------------------------------------------------------------------------------
// スラブ法によるレイ・AABB交差判定
//--------------------------------------------------------------------------------------
bool EditorObjectManager::RayIntersectsAABB(const DirectX::SimpleMath::Vector3& rayOrigin,
                                            const DirectX::SimpleMath::Vector3& rayDirection,
                                            const DirectX::SimpleMath::Vector3& boxMin,
                                            const DirectX::SimpleMath::Vector3& boxMax, float& outDistance)
{
    const float invDirX = 1.0f / (std::abs(rayDirection.x) < EditorConstants::RAY_EPSILON ? EditorConstants::RAY_EPSILON
                                                                                          : rayDirection.x);
    float tMin = (boxMin.x - rayOrigin.x) * invDirX;
    float tMax = (boxMax.x - rayOrigin.x) * invDirX;
    if (tMin > tMax)
    {
        std::swap(tMin, tMax);
    }

    const float invDirY = 1.0f / (std::abs(rayDirection.y) < EditorConstants::RAY_EPSILON ? EditorConstants::RAY_EPSILON
                                                                                          : rayDirection.y);
    float tYMin = (boxMin.y - rayOrigin.y) * invDirY;
    float tYMax = (boxMax.y - rayOrigin.y) * invDirY;
    if (tYMin > tYMax)
    {
        std::swap(tYMin, tYMax);
    }

    if ((tMin > tYMax) || (tYMin > tMax))
    {
        return false;
    }
    if (tYMin > tMin)
    {
        tMin = tYMin;
    }
    if (tYMax < tMax)
    {
        tMax = tYMax;
    }

    const float invDirZ = 1.0f / (std::abs(rayDirection.z) < EditorConstants::RAY_EPSILON ? EditorConstants::RAY_EPSILON
                                                                                          : rayDirection.z);
    float tZMin = (boxMin.z - rayOrigin.z) * invDirZ;
    float tZMax = (boxMax.z - rayOrigin.z) * invDirZ;
    if (tZMin > tZMax)
    {
        std::swap(tZMin, tZMax);
    }

    if ((tMin > tZMax) || (tZMin > tMax))
    {
        return false;
    }
    if (tZMin > tMin)
    {
        tMin = tZMin;
    }

    outDistance = tMin;
    return outDistance >= 0.0f;
}