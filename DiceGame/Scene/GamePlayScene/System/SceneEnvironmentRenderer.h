#pragma once

#include <d3d11.h>
#include <SimpleMath.h>
#include <CommonStates.h>
#include <vector>
#include <string>
#include "Framework/ObjectData.h"

struct GameContext;
class GamePlayUIController;

// JSONレイアウトから読み込んだ背景3Dモデル・プリミティブの構築と描画を担うクラス
class SceneEnvironmentRenderer
{
public:
    SceneEnvironmentRenderer() = default;
    ~SceneEnvironmentRenderer() = default;

    // JSONファイルから配置データを読み込み、モデル生成およびカメラボタン座標を同期する
    void LoadFromJson(GameContext& gameContext, const std::string& filePath, GamePlayUIController& uiController);

    // 読み込み済み背景オブジェクト一式の3D描画
    void Render(ID3D11DeviceContext* context, DirectX::CommonStates& states, const DirectX::SimpleMath::Matrix& view,
                const DirectX::SimpleMath::Matrix& proj) const;

    void Clear();

private:
    std::vector<PlacedObject> m_loadedObjects;
};