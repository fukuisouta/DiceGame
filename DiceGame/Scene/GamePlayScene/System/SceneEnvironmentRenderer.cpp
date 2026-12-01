//--------------------------------------------------------------------------------------
// File: SceneEnvironmentRenderer.cpp
// 作成者: 福井爽太
// 概要: JSONレイアウトから読み込んだ背景3Dモデル・プリミティブの構築と描画を担うクラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "SceneEnvironmentRenderer.h"
#include "GameContext.h"
#include "GamePlayUIController.h"
#include <algorithm>
#include <cctype>

namespace
{
    constexpr const wchar_t* MODEL_DIR = L"Resources/Models";     // モデル格納ディレクトリ
    constexpr const char* TAG_PLAYER = "Player";                  // 背景配置から除外するプレイヤータグ
    constexpr const char* TAG_CAMERA_LOWER = "camera";            // カメラボタン位置同期用タグ（小文字）
    constexpr const char* PRIMITIVE_CUBE_NAME = "Primitive_Cube"; // プリミティブキューブ識別名
    constexpr float BASE_ORTHO_HEIGHT = 10.0f;                    // 基準正射影高さ
    constexpr float PRIMITIVE_CUBE_SIZE = 1.0f;                   // プリミティブキューブの一辺サイズ
}

void SceneEnvironmentRenderer::Clear()
{
    m_loadedObjects.clear();
}

bool SceneEnvironmentRenderer::IsCameraTag(const std::string& tag)
{
    std::string tagLower = tag;
    std::transform(tagLower.begin(), tagLower.end(), tagLower.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return (tagLower == TAG_CAMERA_LOWER);
}

void SceneEnvironmentRenderer::CreatePlacedObject(ID3D11Device* device, ID3D11DeviceContext* context,
                                                  DirectX::EffectFactory& fx, const SceneObjectEntry& objData,
                                                  GamePlayUIController& uiController, float orthoWidth,
                                                  float orthoHeight, float screenWidth, float screenHeight)
{
    PlacedObject obj = {};
    obj.cmoFileName = objData.modelName;
    obj.tag = objData.tag;
    obj.position = objData.position;
    obj.rotation = objData.rotation;
    obj.scale = objData.scale;

    if (IsCameraTag(objData.tag))
    {
        uiController.SetCameraBtnFromPlacedObject(obj, orthoWidth, orthoHeight, screenWidth, screenHeight);
    }

    if (objData.modelName == PRIMITIVE_CUBE_NAME)
    {
        obj.primitive = DirectX::GeometricPrimitive::CreateCube(context, PRIMITIVE_CUBE_SIZE);
        m_loadedObjects.push_back(std::move(obj));
        return;
    }

    const std::wstring modelNameWide(objData.modelName.begin(), objData.modelName.end());
    const std::wstring fullPath = std::wstring(MODEL_DIR) + L"/" + modelNameWide;
    try
    {
        std::unique_ptr<DirectX::Model> loadedModel = DirectX::Model::CreateFromCMO(device, fullPath.c_str(), fx);
        if (loadedModel)
        {
            obj.model = std::move(loadedModel);
            m_loadedObjects.push_back(std::move(obj));
        }
    }
    catch (...)
    {
    }
}

DirectX::SimpleMath::Matrix SceneEnvironmentRenderer::CalcObjectWorldMatrix(const PlacedObject& obj)
{
    return DirectX::SimpleMath::Matrix::CreateScale(obj.scale) *
           DirectX::SimpleMath::Matrix::CreateRotationX(DirectX::XMConvertToRadians(obj.rotation.x)) *
           DirectX::SimpleMath::Matrix::CreateRotationY(DirectX::XMConvertToRadians(obj.rotation.y)) *
           DirectX::SimpleMath::Matrix::CreateRotationZ(DirectX::XMConvertToRadians(obj.rotation.z)) *
           DirectX::SimpleMath::Matrix::CreateTranslation(obj.position);
}

void SceneEnvironmentRenderer::LoadFromJson(GameContext& gameContext, const std::string& filePath,
                                            GamePlayUIController& uiController)
{
    SceneData loadedData = {};
    if (!SceneSerializer::LoadFromJson(filePath, loadedData))
    {
        return;
    }

    ID3D11Device* device = gameContext.deviceResources.GetD3DDevice();
    ID3D11DeviceContext* context = gameContext.deviceResources.GetD3DDeviceContext();
    DirectX::EffectFactory fx(device);
    fx.SetDirectory(MODEL_DIR);

    m_loadedObjects.clear();

    const RECT outputSize = gameContext.deviceResources.GetOutputSize();
    const float screenWidth = static_cast<float>(outputSize.right - outputSize.left);
    const float screenHeight = static_cast<float>(outputSize.bottom - outputSize.top);
    const float orthoHeight = BASE_ORTHO_HEIGHT;
    const float orthoWidth = orthoHeight * (screenWidth / screenHeight);

    for (const auto& objData : loadedData.objects)
    {
        if (objData.tag == TAG_PLAYER)
        {
            continue;
        }

        CreatePlacedObject(device, context, fx, objData, uiController, orthoWidth, orthoHeight, screenWidth,
                           screenHeight);
    }
}

void SceneEnvironmentRenderer::Render(ID3D11DeviceContext* context, DirectX::CommonStates& states,
                                      const DirectX::SimpleMath::Matrix& view,
                                      const DirectX::SimpleMath::Matrix& proj) const
{
    for (const auto& obj : m_loadedObjects)
    {
        const DirectX::SimpleMath::Matrix world = CalcObjectWorldMatrix(obj);
        if (obj.model)
        {
            obj.model->Draw(context, states, world, view, proj);
        }
        else if (obj.primitive)
        {
            obj.primitive->Draw(world, view, proj, DirectX::Colors::White);
        }
    }
}