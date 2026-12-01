//--------------------------------------------------------------------------------------
// File: SceneSerializer.h
// 作成者: 福井爽太
// 概要: シーンデータのJSON形式での保存および読み込みを行うシリアライザークラス
//--------------------------------------------------------------------------------------
#pragma once

#include <string>
#include "ObjectData.h"

// シーンデータのJSON形式での保存および読み込みを行う静的クラス
class SceneSerializer
{
public:
    SceneSerializer() = delete;
    ~SceneSerializer() = delete;

    // 構成されたSceneData構造体をJSONファイルとしてディスクに保存する関数
    static bool SaveToJson(const std::string& filePath, const SceneData& sceneData);

    // 指定されたJSONファイルを解析してSceneData構造体へ展開する関数
    static bool LoadFromJson(const std::string& filePath, SceneData& outSceneData);
};