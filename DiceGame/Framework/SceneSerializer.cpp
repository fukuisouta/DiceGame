//--------------------------------------------------------------------------------------
// File: SceneSerializer.cpp
// 作成者: 福井爽太
// 概要: シーンデータのJSON形式での保存および読み込みを行うシリアライザークラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "SceneSerializer.h"
#include <filesystem>
#include <fstream>
#include <iomanip>
#include "nlohmann/json.hpp"

// ============================================================================
// JSONシリアライズ・デシリアライズ用定数定義
// ============================================================================
namespace SerializerConstants
{
    constexpr int JSON_INDENT_SPACES = 4;       // JSONファイル出力時の整形インデント幅（スペース数）
    constexpr size_t VECTOR3_ELEMENT_COUNT = 3; // 3次元ベクトル配列の要素数（X, Y, Z）
}

namespace
{
    //----------------------------------------------------------------------------------
    // 単一のObjectTransform構造体をnlohmann::jsonオブジェクトへ変換する
    //----------------------------------------------------------------------------------
    nlohmann::json SerializeObject(const ObjectTransform& obj)
    {
        nlohmann::json objJson = nlohmann::json::object();
        objJson["modelName"] = obj.modelName;
        objJson["tag"] = obj.tag;
        objJson["position"] = {obj.position.x, obj.position.y, obj.position.z};
        objJson["rotation"] = {obj.rotation.x, obj.rotation.y, obj.rotation.z};
        objJson["scale"] = {obj.scale.x, obj.scale.y, obj.scale.z};
        objJson["collisionScale"] = {obj.collisionScale.x, obj.collisionScale.y, obj.collisionScale.z};

        // 物理演算コンポーネントのシリアライズ
        nlohmann::json rbJson = nlohmann::json::object();
        rbJson["enabled"] = obj.rigidBody.enabled;
        rbJson["useGravity"] = obj.rigidBody.useGravity;
        rbJson["isStatic"] = obj.rigidBody.isStatic;
        rbJson["mass"] = obj.rigidBody.mass;
        rbJson["damping"] = obj.rigidBody.damping;
        objJson["rigidBody"] = rbJson;

        return objJson;
    }

    //----------------------------------------------------------------------------------
    // JSONオブジェクト内の指定キーから3次元ベクトルを安全に読み取る（型・要素数チェック付き）
    //----------------------------------------------------------------------------------
    void ParseVector3(const nlohmann::json& parentJson, const char* key, DirectX::SimpleMath::Vector3& outVec)
    {
        if (parentJson.contains(key) && parentJson[key].is_array() &&
            parentJson[key].size() >= SerializerConstants::VECTOR3_ELEMENT_COUNT)
        {
            outVec = {parentJson[key][0].get<float>(), parentJson[key][1].get<float>(),
                      parentJson[key][2].get<float>()};
        }
    }

    //----------------------------------------------------------------------------------
    // 単一のJSONオブジェクトからObjectTransform構造体を復元する（欠損キーはデフォルト値を使用）
    //----------------------------------------------------------------------------------
    ObjectTransform DeserializeObject(const nlohmann::json& objJson)
    {
        ObjectTransform obj = {};
        obj.modelName = objJson.value("modelName", "");
        obj.tag = objJson.value("tag", "Default");

        ParseVector3(objJson, "position", obj.position);
        ParseVector3(objJson, "rotation", obj.rotation);
        ParseVector3(objJson, "scale", obj.scale);
        ParseVector3(objJson, "collisionScale", obj.collisionScale);

        // 物理演算コンポーネントの復元
        if (objJson.contains("rigidBody") && objJson["rigidBody"].is_object())
        {
            const auto& rbJson = objJson["rigidBody"];
            obj.rigidBody.enabled = rbJson.value("enabled", false);
            obj.rigidBody.useGravity = rbJson.value("useGravity", true);
            obj.rigidBody.isStatic = rbJson.value("isStatic", false);
            obj.rigidBody.mass = rbJson.value("mass", PhysicsConstants::DEFAULT_MASS);
            obj.rigidBody.damping = rbJson.value("damping", PhysicsConstants::DEFAULT_DAMPING);
        }

        return obj;
    }

    //----------------------------------------------------------------------------------
    // 保存先ファイルの親ディレクトリが存在しない場合に自動作成する
    //----------------------------------------------------------------------------------
    bool EnsureParentDirectory(const std::string& filePath)
    {
        const std::filesystem::path parentPath = std::filesystem::path(filePath).parent_path();
        if (parentPath.empty())
        {
            return true;
        }

        try
        {
            std::filesystem::create_directories(parentPath);
            return true;
        }
        catch (...)
        {
            return false;
        }
    }
}

//--------------------------------------------------------------------------------------
// シーン全体のJSONファイル書き出し
//--------------------------------------------------------------------------------------
bool SceneSerializer::SaveToJson(const std::string& filePath, const SceneData& sceneData)
{
    nlohmann::json root = nlohmann::json::object();
    root["objects"] = nlohmann::json::array();

    for (const auto& obj : sceneData.objects)
    {
        root["objects"].push_back(SerializeObject(obj));
    }

    if (!EnsureParentDirectory(filePath))
    {
        return false;
    }

    std::ofstream file(filePath);
    if (!file.is_open())
    {
        return false;
    }

    // 4スペースインデントで整形出力し、書き込み完了状態を検証
    file << std::setw(SerializerConstants::JSON_INDENT_SPACES) << root << std::endl;
    return file.good();
}

//--------------------------------------------------------------------------------------
// JSONファイルからのシーン全体読み込み・復元
//--------------------------------------------------------------------------------------
bool SceneSerializer::LoadFromJson(const std::string& filePath, SceneData& outSceneData)
{
    std::ifstream file(filePath);
    if (!file.is_open())
    {
        return false;
    }

    // 構文エラーのある不正JSONファイルでもクラッシュしないよう例外を捕捉
    nlohmann::json root = nlohmann::json::object();
    try
    {
        file >> root;
    }
    catch (...)
    {
        return false;
    }

    outSceneData.objects.clear();

    if (root.contains("objects") && root["objects"].is_array())
    {
        outSceneData.objects.reserve(root["objects"].size());
        for (const auto& objJson : root["objects"])
        {
            if (objJson.is_object())
            {
                outSceneData.objects.push_back(DeserializeObject(objJson));
            }
        }
    }

    return true;
}