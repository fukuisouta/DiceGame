#pragma once

#include <memory>
#include <vector>
#include <wrl/client.h>
#include <d3d11.h>
#include <CommonStates.h>
#include <Effects.h>
#include <PrimitiveBatch.h>
#include <VertexTypes.h>
#include <SimpleMath.h>
#include "DiceBattleGame.h"

namespace GridFieldConstants
{
    constexpr int REVIVE_ROW_1 = 6;
    constexpr int REVIVE_ROW_2 = 7;
    constexpr int MIN_DICE_FACE = 1;
    constexpr int MAX_DICE_FACE = 6;
    constexpr float HALF_SCALE = 0.5f;
}

struct MovableTileInfo
{
    int gridX;
    int gridY;
    int expectedFace;
};

class GridField
{
public:
    GridField() = default;
    ~GridField() = default;

    void Initialize(ID3D11Device* device, ID3D11DeviceContext* context, int width, int height, float cellSize);
    void Update(float dt);

    void Render(ID3D11DeviceContext* context, const DirectX::CommonStates& states,
                const DirectX::SimpleMath::Matrix& view, const DirectX::SimpleMath::Matrix& proj, int cursorX,
                int cursorY, int selectedX, int selectedY, bool isReviveMode = false,
                const std::vector<MovableTileInfo>& movableTiles = {},
                ID3D11ShaderResourceView** faceTextures = nullptr, int kingAllowedMinY = -1, int kingAllowedMaxY = -1,
                const std::vector<std::vector<TileColor>>& tileColors = {});

    // ワールド空間のレイと盤面平面(Y=0)の交点から格子座標(gridX, gridY)を算出する
    bool RayToGrid(const DirectX::SimpleMath::Vector3& rayOrigin, const DirectX::SimpleMath::Vector3& rayDir,
                   int& outGridX, int& outGridY) const;

    float GetCellSize() const
    {
        return m_cellSize;
    }
    void SetFloorColor(const DirectX::SimpleMath::Color& color)
    {
        m_floorColor = color;
    }
    DirectX::SimpleMath::Color GetFloorColor() const
    {
        return m_floorColor;
    }

private:
    ID3D11Device* m_device = nullptr;
    int m_width = 0;
    int m_height = 0;
    float m_cellSize = 0.0f;

    DirectX::SimpleMath::Color m_floorColor = DirectX::SimpleMath::Color(1.0f, 1.0f, 1.0f, 1.0f);

    std::unique_ptr<DirectX::PrimitiveBatch<DirectX::VertexPositionColor>> m_primitiveBatch;
    std::unique_ptr<DirectX::BasicEffect> m_effect;

    std::unique_ptr<DirectX::PrimitiveBatch<DirectX::VertexPositionTexture>> m_texPrimitiveBatch;
    std::unique_ptr<DirectX::BasicEffect> m_texEffect;
};