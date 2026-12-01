//--------------------------------------------------------------------------------------
// File: SceneModelManager.cpp
// 作成者: 福井爽太
// 概要: JSONデータからのステージモデル自動ロード・配置・レイアウト描画管理クラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "SceneModelManager.h"
#include <fstream>

namespace SceneModelStyleConstants
{
    constexpr const wchar_t* MODEL_DIR_WIDE = L"Resources/Models"; // CMOモデル検索ディレクトリ
    constexpr size_t VECTOR3_ELEMENT_COUNT = 3;                    // 3次元ベクトルJSON配列要素数

    constexpr const char* KEY_OBJECTS = "objects";
    constexpr const char* KEY_CMO_FILE_NAME = "cmoFileName";
    constexpr const char* KEY_MODEL_NAME = "modelName";
    constexpr const char* KEY_NAME = "name";
    constexpr const char* KEY_TAG = "tag";
    constexpr const char* KEY_POSITION = "position";
    constexpr const char* KEY_ROTATION = "rotation";
    constexpr const char* KEY_SCALE = "scale";

    constexpr const char* DEFAULT_TAG = "Default";
}

// 初期化
void SceneModelManager::Initialize(ID3D11Device* device)
{
    m_fxFactory = std::make_unique<DirectX::EffectFactory>(device);
    m_fxFactory->SetDirectory(SceneModelStyleConstants::MODEL_DIR_WIDE);
}

bool SceneModelManager::ParseVector3FromJson(const nlohmann::json& item, const char* key,
                                             DirectX::SimpleMath::Vector3& outVec)
{
    if (!item.contains(key) || !item[key].is_array() ||
        item[key].size() != SceneModelStyleConstants::VECTOR3_ELEMENT_COUNT)
    {
        return false;
    }

    outVec =
        DirectX::SimpleMath::Vector3(item[key][0].get<float>(), item[key][1].get<float>(), item[key][2].get<float>());
    return true;
}

PlacedObject SceneModelManager::CreatePlacedObjectFromJson(ID3D11Device* device, const nlohmann::json& item) const
{
    PlacedObject obj = {};
    const std::string fallbackModelName = item.value(SceneModelStyleConstants::KEY_MODEL_NAME, "");
    obj.cmoFileName = item.value(SceneModelStyleConstants::KEY_CMO_FILE_NAME, fallbackModelName);
    obj.name = item.value(SceneModelStyleConstants::KEY_NAME, obj.cmoFileName);
    obj.tag = item.value(SceneModelStyleConstants::KEY_TAG, SceneModelStyleConstants::DEFAULT_TAG);

    ParseVector3FromJson(item, SceneModelStyleConstants::KEY_POSITION, obj.position);
    ParseVector3FromJson(item, SceneModelStyleConstants::KEY_ROTATION, obj.rotation);
    ParseVector3FromJson(item, SceneModelStyleConstants::KEY_SCALE, obj.scale);

    if (!obj.cmoFileName.empty() && m_fxFactory)
    {
        const std::wstring wPath(obj.cmoFileName.begin(), obj.cmoFileName.end());
        try
        {
            obj.model = DirectX::Model::CreateFromCMO(device, wPath.c_str(), *m_fxFactory);
        }
        catch (...)
        {
            obj.model = nullptr;
        }
    }

    return obj;
}

// JSONからのモデル配置データ読み込み
bool SceneModelManager::LoadFromJson(ID3D11Device* device, const std::string& filePath)
{
    m_placedObjects.clear();

    std::ifstream file(filePath);
    if (!file.is_open())
    {
        return false;
    }

    nlohmann::json j = {};
    file >> j;

    if (j.contains(SceneModelStyleConstants::KEY_OBJECTS) && j[SceneModelStyleConstants::KEY_OBJECTS].is_array())
    {
        for (const auto& item : j[SceneModelStyleConstants::KEY_OBJECTS])
        {
            m_placedObjects.push_back(CreatePlacedObjectFromJson(device, item));
        }
    }

    return true;
}

// レンダリング描画処理
void SceneModelManager::Render(ID3D11DeviceContext* context, DirectX::CommonStates& states,
                               const DirectX::SimpleMath::Matrix& view,
                               const DirectX::SimpleMath::Matrix& projection) const
{
    for (const auto& obj : m_placedObjects)
    {
        if (!obj.model)
        {
            continue;
        }

        const DirectX::SimpleMath::Matrix world =
            DirectX::SimpleMath::Matrix::CreateScale(obj.scale) *
            DirectX::SimpleMath::Matrix::CreateRotationX(DirectX::XMConvertToRadians(obj.rotation.x)) *
            DirectX::SimpleMath::Matrix::CreateRotationY(DirectX::XMConvertToRadians(obj.rotation.y)) *
            DirectX::SimpleMath::Matrix::CreateRotationZ(DirectX::XMConvertToRadians(obj.rotation.z)) *
            DirectX::SimpleMath::Matrix::CreateTranslation(obj.position);

        obj.model->Draw(context, states, world, view, projection);
    }
}