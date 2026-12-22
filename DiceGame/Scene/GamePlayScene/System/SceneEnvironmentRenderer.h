//--------------------------------------------------------------------------------------
// File: SceneEnvironmentRenderer.h
// 作成者: 福井爽太
// 概要: JSONレイアウトから読み込んだ背景3Dモデル・プリミティブの構築と描画を担うクラス
//--------------------------------------------------------------------------------------
#pragma once

#include <d3d11.h>
#include <SimpleMath.h>
#include <CommonStates.h>
#include <Effects.h>
#include <string>
#include <vector>
#include "Framework/ObjectData.h"
#include "Framework/SceneSerializer.h"

struct GameContext;
class GamePlayUIController;

// ============================================================================
// 背景3Dモデル・プリミティブ構築および描画クラス
// ============================================================================
class SceneEnvironmentRenderer
{
public:
    SceneEnvironmentRenderer() = default;
    ~SceneEnvironmentRenderer() = default;

    /// @brief JSONファイルから配置データを読み込み、3Dモデル生成およびカメラボタン座標を同期する
    void LoadFromJson(GameContext& gameContext, const std::string& filePath, GamePlayUIController& uiController);

    /// @brief 読み込み済み背景オブジェクト一式の3D描画を行う
    void Render(ID3D11DeviceContext* context, DirectX::CommonStates& states, const DirectX::SimpleMath::Matrix& view,
                const DirectX::SimpleMath::Matrix& proj) const;

    /// @brief 読み込み済み背景オブジェクトリストをクリアする
    void Clear()
    {
        m_loadedObjects.clear();
    }

private:
    using SceneObjectEntry = decltype(SceneData::objects)::value_type;

    /// @brief タグ文字列（大文字小文字無視）がカメラオブジェクトを示すかを判定する
    static bool IsCameraTag(const std::string& tag);

    /// @brief 単一の配置データからCMOモデルまたはプリミティブを構築しリストへ追加する
    void CreatePlacedObject(ID3D11Device* device, ID3D11DeviceContext* context, DirectX::EffectFactory& fx,
                            const SceneObjectEntry& objData, GamePlayUIController& uiController, float orthoWidth,
                            float orthoHeight, float screenWidth, float screenHeight);

    /// @brief 配置オブジェクトのスケール・回転・平行移動からワールド変換行列を算出する
    static DirectX::SimpleMath::Matrix CalcObjectWorldMatrix(const PlacedObject& obj);

private:
    std::vector<PlacedObject> m_loadedObjects = {}; // 読み込み済み背景オブジェクト一覧
};