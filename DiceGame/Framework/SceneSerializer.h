//--------------------------------------------------------------------------------------
// File: SceneSerializer.h
// 作成者: 福井爽太
// 概要: シーンデータのJSON形式での保存および読み込みを行うシリアライザークラス
//--------------------------------------------------------------------------------------
#pragma once

#include <string>
#include "ObjectData.h"

// ============================================================================
// シーンデータJSONシリアライザー（ユーティリティ静的クラス）
// ステージ配置やオブジェクト属性を人間が可読なJSON形式で永続化・復元する
// ============================================================================
class SceneSerializer
{
public:
    // 状態を持たない静的ユーティリティクラスのためインスタンス化を禁止
    SceneSerializer() = delete;
    ~SceneSerializer() = delete;

    /// @brief SceneData構造体を整形済みJSONファイルとしてディスクへ保存する
    /// @param filePath 保存先のJSONファイルパス
    /// @param sceneData 保存対象のシーンデータ
    /// @return 保存成功時 true（ディレクトリ作成失敗やファイルオープン失敗時 false）
    static bool SaveToJson(const std::string& filePath, const SceneData& sceneData);

    /// @brief 指定されたJSONファイルを読み込み、SceneData構造体へ復元する
    /// @param filePath 読み込むJSONファイルパス
    /// @param outSceneData 復元結果の格納先（読み込み前にクリアされる）
    /// @return 読み込み・JSONパース成功時 true
    static bool LoadFromJson(const std::string& filePath, SceneData& outSceneData);
};