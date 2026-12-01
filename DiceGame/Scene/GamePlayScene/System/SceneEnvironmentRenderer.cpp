#include "pch.h"
#include "SceneEnvironmentRenderer.h"
#include "GameContext.h"
#include "GamePlayUIController.h"
#include "Framework/SceneSerializer.h"
#include <algorithm>
#include <cctype>

using namespace DirectX;
using namespace DirectX::SimpleMath;

namespace
{
    constexpr const wchar_t* MODEL_DIR = L"Resources/Models";
    constexpr float BASE_ORTHO_HEIGHT = 10.0f;
}

void SceneEnvironmentRenderer::Clear()
{
    m_loadedObjects.clear();
}

void SceneEnvironmentRenderer::LoadFromJson(GameContext& gameContext, const std::string& filePath,
                                            GamePlayUIController& uiController)
{
    SceneData loadedData;
    if (!SceneSerializer::LoadFromJson(filePath, loadedData))
        return;

    auto device = gameContext.deviceResources.GetD3DDevice();
    auto context = gameContext.deviceResources.GetD3DDeviceContext();
    EffectFactory fx(device);
    fx.SetDirectory(MODEL_DIR);

    m_loadedObjects.clear();

    auto outputSize = gameContext.deviceResources.GetOutputSize();
    float screenWidth = static_cast<float>(outputSize.right - outputSize.left);
    float screenHeight = static_cast<float>(outputSize.bottom - outputSize.top);
    float orthoHeight = BASE_ORTHO_HEIGHT;
    float orthoWidth = orthoHeight * (screenWidth / screenHeight);

    for (const auto& objData : loadedData.objects)
    {
        if (objData.tag == "Player")
            continue;

        PlacedObject obj;
        obj.cmoFileName = objData.modelName;
        obj.tag = objData.tag;
        obj.position = objData.position;
        obj.rotation = objData.rotation;
        obj.scale = objData.scale;

        std::string tagLower = objData.tag;
        std::transform(tagLower.begin(), tagLower.end(), tagLower.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (tagLower == "camera")
        {
            uiController.SetCameraBtnFromPlacedObject(obj, orthoWidth, orthoHeight, screenWidth, screenHeight);
        }

        if (objData.modelName == "Primitive_Cube")
        {
            obj.primitive = DirectX::GeometricPrimitive::CreateCube(context, 1.0f);
            m_loadedObjects.push_back(std::move(obj));
        }
        else
        {
            std::wstring fullPath(objData.modelName.begin(), objData.modelName.end());
            fullPath = std::wstring(MODEL_DIR) + L"/" + fullPath;
            try
            {
                auto loadedModel = Model::CreateFromCMO(device, fullPath.c_str(), fx);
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
    }
}

void SceneEnvironmentRenderer::Render(ID3D11DeviceContext* context, CommonStates& states, const Matrix& view,
                                      const Matrix& proj) const
{
    for (const auto& obj : m_loadedObjects)
    {
        Matrix world = Matrix::CreateScale(obj.scale) * Matrix::CreateRotationX(XMConvertToRadians(obj.rotation.x)) *
                       Matrix::CreateRotationY(XMConvertToRadians(obj.rotation.y)) *
                       Matrix::CreateRotationZ(XMConvertToRadians(obj.rotation.z)) *
                       Matrix::CreateTranslation(obj.position);
        if (obj.model)
            obj.model->Draw(context, states, world, view, proj);
        else if (obj.primitive)
            obj.primitive->Draw(world, view, proj, Colors::White);
    }
}