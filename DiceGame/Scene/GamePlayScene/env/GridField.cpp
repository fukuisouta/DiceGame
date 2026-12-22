//--------------------------------------------------------------------------------------
// File: GridField.cpp
// 作成者: 福井爽太
// 概要:
// ゲーム盤面のグリッド線・床面・陣地カラー・各種ハイライト・出目予測アイコン描画およびレイ交差判定を行うクラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "GridField.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <WICTextureLoader.h>

// ============================================================================
// 盤面描画スタイル定数定義
// Zファイティングを防ぐため、床・陣地・ハイライト・アイコンのY高さを段階的にずらす
// ============================================================================
namespace GridFieldStyleConstants
{
    constexpr float FLOOR_Y = -0.01f;         // 床ポリゴンのY座標
    constexpr float TERRITORY_Y = -0.005f;    // 陣地塗りポリゴンのY座標（床とグリッド線の間）
    constexpr float HIGHLIGHT_Y = 0.005f;     // ハイライト領域ポリゴンのY座標
    constexpr float BORDER_Y_OFFSET = 0.001f; // ハイライト外枠線のY座標オフセット
    constexpr float ICON_Y = 0.02f;           // 出目予測アイコンポリゴンのY座標
    constexpr float ICON_PADDING = 0.25f;     // 出目予測アイコンのマス端パディング

    constexpr float LUM_R_WEIGHT = 0.299f; // 輝度計算用赤色ウェイト（Rec.601）
    constexpr float LUM_G_WEIGHT = 0.587f; // 輝度計算用緑色ウェイト（Rec.601）
    constexpr float LUM_B_WEIGHT = 0.114f; // 輝度計算用青色ウェイト（Rec.601）
    constexpr float LUM_THRESHOLD = 0.5f;  // 輝度明暗判定スレッショルド

    constexpr float ICON_ALPHA = 0.65f;   // 出目アイコン表示アルファ値
    constexpr float DEFAULT_ALPHA = 1.0f; // 通常復元用アルファ値
}

//--------------------------------------------------------------------------------------
// 初期化・テクスチャ読み込み
//--------------------------------------------------------------------------------------
void GridField::Initialize(ID3D11Device* device, ID3D11DeviceContext* context, int width, int height, float cellSize)
{
    m_device = device;
    m_width = width;
    m_height = height;
    m_cellSize = cellSize;

    m_primitiveBatch = std::make_unique<DirectX::PrimitiveBatch<DirectX::VertexPositionColor>>(context);
    m_effect = std::make_unique<DirectX::BasicEffect>(device);
    m_effect->SetVertexColorEnabled(true);

    m_texPrimitiveBatch = std::make_unique<DirectX::PrimitiveBatch<DirectX::VertexPositionTexture>>(context);
    m_texEffect = std::make_unique<DirectX::BasicEffect>(device);
    m_texEffect->SetTextureEnabled(true);

    LoadFaceTextures(device);
}

void GridField::LoadFaceTextures(ID3D11Device* device)
{
    if (!device)
    {
        return;
    }

    for (int faceIndex = GridFieldConstants::MIN_DICE_FACE; faceIndex <= GridFieldConstants::MAX_DICE_FACE; ++faceIndex)
    {
        const std::wstring texturePath = L"Resources/Textures/Count" + std::to_wstring(faceIndex) + L".png";
        DirectX::CreateWICTextureFromFile(device, texturePath.c_str(), nullptr,
                                          m_faceTextures[faceIndex].ReleaseAndGetAddressOf());
    }
}

void GridField::Update(float deltaTime)
{
    (void)deltaTime;
}

//--------------------------------------------------------------------------------------
// 床面・陣地カラー・グリッド線描画
//--------------------------------------------------------------------------------------
void GridField::RenderFloorAndTerritories(float startX, float startZ, float endX, float endZ,
                                          const std::vector<std::vector<TileColor>>& tileColors)
{
    const float floorY = GridFieldStyleConstants::FLOOR_Y;
    const DirectX::VertexPositionColor floorTopLeft(DirectX::SimpleMath::Vector3(startX, floorY, startZ), m_floorColor);
    const DirectX::VertexPositionColor floorTopRight(DirectX::SimpleMath::Vector3(endX, floorY, startZ), m_floorColor);
    const DirectX::VertexPositionColor floorBottomLeft(DirectX::SimpleMath::Vector3(startX, floorY, endZ),
                                                       m_floorColor);
    const DirectX::VertexPositionColor floorBottomRight(DirectX::SimpleMath::Vector3(endX, floorY, endZ), m_floorColor);

    m_primitiveBatch->DrawTriangle(floorTopLeft, floorBottomLeft, floorTopRight);
    m_primitiveBatch->DrawTriangle(floorTopRight, floorBottomLeft, floorBottomRight);

    if (tileColors.empty())
    {
        return;
    }

    const DirectX::SimpleMath::Color p1TerritoryColor(0.15f, 0.45f, 0.95f, 0.75f);
    const DirectX::SimpleMath::Color p2TerritoryColor(0.95f, 0.22f, 0.25f, 0.75f);
    const float territoryY = GridFieldStyleConstants::TERRITORY_Y;

    const int maxRows = (std::min)(m_height, static_cast<int>(tileColors.size()));
    for (int row = 0; row < maxRows; ++row)
    {
        const int maxCols = (std::min)(m_width, static_cast<int>(tileColors[row].size()));
        for (int col = 0; col < maxCols; ++col)
        {
            const TileColor ownerColor = tileColors[row][col];
            if (ownerColor == TileColor::None)
            {
                continue;
            }

            const DirectX::SimpleMath::Color fillColor =
                (ownerColor == TileColor::Player1) ? p1TerritoryColor : p2TerritoryColor;

            const float minX = startX + col * m_cellSize;
            const float maxX = minX + m_cellSize;
            const float maxZ = startZ - row * m_cellSize;
            const float minZ = maxZ - m_cellSize;

            const DirectX::VertexPositionColor topLeft(DirectX::SimpleMath::Vector3(minX, territoryY, maxZ), fillColor);
            const DirectX::VertexPositionColor topRight(DirectX::SimpleMath::Vector3(maxX, territoryY, maxZ),
                                                        fillColor);
            const DirectX::VertexPositionColor bottomRight(DirectX::SimpleMath::Vector3(maxX, territoryY, minZ),
                                                           fillColor);
            const DirectX::VertexPositionColor bottomLeft(DirectX::SimpleMath::Vector3(minX, territoryY, minZ),
                                                          fillColor);

            m_primitiveBatch->DrawTriangle(topLeft, bottomLeft, topRight);
            m_primitiveBatch->DrawTriangle(topRight, bottomLeft, bottomRight);
        }
    }
}

void GridField::RenderGridLines(float startX, float startZ, float endX, float endZ)
{
    // 床色の明度に応じて格子線を暗色/明色へ自動切り替えし、視認性を確保する
    const float luminance = m_floorColor.R() * GridFieldStyleConstants::LUM_R_WEIGHT +
                            m_floorColor.G() * GridFieldStyleConstants::LUM_G_WEIGHT +
                            m_floorColor.B() * GridFieldStyleConstants::LUM_B_WEIGHT;

    const DirectX::SimpleMath::Color gridColor = (luminance > GridFieldStyleConstants::LUM_THRESHOLD)
                                                     ? DirectX::SimpleMath::Color(0.2f, 0.2f, 0.2f, 1.0f)
                                                     : DirectX::SimpleMath::Color(0.8f, 0.8f, 0.8f, 1.0f);

    for (int col = 0; col <= m_width; ++col)
    {
        const float currentX = startX + col * m_cellSize;
        const DirectX::VertexPositionColor lineStart(DirectX::SimpleMath::Vector3(currentX, 0.0f, startZ), gridColor);
        const DirectX::VertexPositionColor lineEnd(DirectX::SimpleMath::Vector3(currentX, 0.0f, endZ), gridColor);
        m_primitiveBatch->DrawLine(lineStart, lineEnd);
    }

    for (int row = 0; row <= m_height; ++row)
    {
        const float currentZ = startZ - row * m_cellSize;
        const DirectX::VertexPositionColor lineStart(DirectX::SimpleMath::Vector3(startX, 0.0f, currentZ), gridColor);
        const DirectX::VertexPositionColor lineEnd(DirectX::SimpleMath::Vector3(endX, 0.0f, currentZ), gridColor);
        m_primitiveBatch->DrawLine(lineStart, lineEnd);
    }
}

//--------------------------------------------------------------------------------------
// マス単位ハイライト描画
//--------------------------------------------------------------------------------------
void GridField::DrawCellFill(int gridX, int gridY, float startX, float startZ,
                             const DirectX::SimpleMath::Color& fillColor, const DirectX::SimpleMath::Color& borderColor)
{
    if (gridX < 0 || gridX >= m_width || gridY < 0 || gridY >= m_height)
    {
        return;
    }

    const float minX = startX + gridX * m_cellSize;
    const float maxX = minX + m_cellSize;
    const float maxZ = startZ - gridY * m_cellSize;
    const float minZ = maxZ - m_cellSize;
    const float highlightY = GridFieldStyleConstants::HIGHLIGHT_Y;

    const DirectX::VertexPositionColor topLeft(DirectX::SimpleMath::Vector3(minX, highlightY, maxZ), fillColor);
    const DirectX::VertexPositionColor topRight(DirectX::SimpleMath::Vector3(maxX, highlightY, maxZ), fillColor);
    const DirectX::VertexPositionColor bottomRight(DirectX::SimpleMath::Vector3(maxX, highlightY, minZ), fillColor);
    const DirectX::VertexPositionColor bottomLeft(DirectX::SimpleMath::Vector3(minX, highlightY, minZ), fillColor);

    m_primitiveBatch->DrawTriangle(topLeft, bottomLeft, topRight);
    m_primitiveBatch->DrawTriangle(topRight, bottomLeft, bottomRight);

    if (borderColor.A() > 0.0f)
    {
        const float borderY = highlightY + GridFieldStyleConstants::BORDER_Y_OFFSET;
        const DirectX::VertexPositionColor bTopLeft(DirectX::SimpleMath::Vector3(minX, borderY, maxZ), borderColor);
        const DirectX::VertexPositionColor bTopRight(DirectX::SimpleMath::Vector3(maxX, borderY, maxZ), borderColor);
        const DirectX::VertexPositionColor bBottomRight(DirectX::SimpleMath::Vector3(maxX, borderY, minZ), borderColor);
        const DirectX::VertexPositionColor bBottomLeft(DirectX::SimpleMath::Vector3(minX, borderY, minZ), borderColor);

        m_primitiveBatch->DrawLine(bTopLeft, bTopRight);
        m_primitiveBatch->DrawLine(bTopRight, bBottomRight);
        m_primitiveBatch->DrawLine(bBottomRight, bBottomLeft);
        m_primitiveBatch->DrawLine(bBottomLeft, bTopLeft);
    }
}

void GridField::RenderHighlights(float startX, float startZ, int cursorX, int cursorY, int selectedX, int selectedY,
                                 bool isReviveMode, const std::vector<MovableTileInfo>& movableTiles,
                                 int kingAllowedMinY, int kingAllowedMaxY)
{
    if (kingAllowedMinY >= 0 && kingAllowedMaxY >= 0)
    {
        const DirectX::SimpleMath::Color zoneFill(0.0f, 0.8f, 0.4f, 0.20f);
        const DirectX::SimpleMath::Color zoneBorder(0.0f, 0.9f, 0.5f, 0.60f);

        for (int row = kingAllowedMinY; row <= kingAllowedMaxY; ++row)
        {
            for (int col = 0; col < m_width; ++col)
            {
                DrawCellFill(col, row, startX, startZ, zoneFill, zoneBorder);
            }
        }
    }

    const DirectX::SimpleMath::Color moveFillColor(0.0f, 0.95f, 0.5f, 0.40f);
    const DirectX::SimpleMath::Color moveBorderColor(0.2f, 1.0f, 0.7f, 1.00f);

    for (const auto& tile : movableTiles)
    {
        DrawCellFill(tile.gridX, tile.gridY, startX, startZ, moveFillColor, moveBorderColor);
    }

    if (isReviveMode)
    {
        const DirectX::SimpleMath::Color reviveFill(0.8f, 0.2f, 1.0f, 0.45f);
        const DirectX::SimpleMath::Color reviveBorder(1.0f, 0.4f, 1.0f, 0.95f);
        for (int col = 0; col < m_width; ++col)
        {
            DrawCellFill(col, GridFieldConstants::REVIVE_ROW_1, startX, startZ, reviveFill, reviveBorder);
            DrawCellFill(col, GridFieldConstants::REVIVE_ROW_2, startX, startZ, reviveFill, reviveBorder);
        }
    }
    else
    {
        constexpr int INVALID = GridFieldConstants::INVALID_GRID_COORD;
        if (selectedX != INVALID && selectedY != INVALID)
        {
            DrawCellFill(selectedX, selectedY, startX, startZ, DirectX::SimpleMath::Color(1.0f, 0.8f, 0.0f, 0.55f),
                         DirectX::SimpleMath::Color(1.0f, 0.9f, 0.2f, 1.0f));
        }
        if (cursorX != INVALID && cursorY != INVALID)
        {
            DrawCellFill(cursorX, cursorY, startX, startZ, DirectX::SimpleMath::Color(0.0f, 0.8f, 0.0f, 0.35f),
                         DirectX::SimpleMath::Color(0.3f, 0.9f, 1.0f, 1.0f));
        }
    }
}

//--------------------------------------------------------------------------------------
// 移動先マスの出目予測アイコン描画
//--------------------------------------------------------------------------------------
void GridField::RenderExpectedFaceIcons(ID3D11DeviceContext* context, const DirectX::CommonStates& states,
                                        const DirectX::SimpleMath::Matrix& view,
                                        const DirectX::SimpleMath::Matrix& proj, float startX, float startZ,
                                        const std::vector<MovableTileInfo>& movableTiles)
{
    if (movableTiles.empty())
    {
        return;
    }

    m_texEffect->SetWorld(DirectX::SimpleMath::Matrix::Identity);
    m_texEffect->SetView(view);
    m_texEffect->SetProjection(proj);

    const void* texByteCode = nullptr;
    size_t texByteCodeLength = 0;
    m_texEffect->GetVertexShaderBytecode(&texByteCode, &texByteCodeLength);

    Microsoft::WRL::ComPtr<ID3D11InputLayout> texInputLayout = nullptr;
    m_device->CreateInputLayout(DirectX::VertexPositionTexture::InputElements,
                                DirectX::VertexPositionTexture::InputElementCount, texByteCode, texByteCodeLength,
                                texInputLayout.GetAddressOf());
    context->IASetInputLayout(texInputLayout.Get());

    const float padding = GridFieldStyleConstants::ICON_PADDING;
    const float iconY = GridFieldStyleConstants::ICON_Y;

    for (const auto& tile : movableTiles)
    {
        const int face = tile.expectedFace;
        if (face < GridFieldConstants::MIN_DICE_FACE || face > GridFieldConstants::MAX_DICE_FACE ||
            !m_faceTextures[face])
        {
            continue;
        }

        context->OMSetDepthStencilState(states.DepthNone(), 0);

        m_texEffect->SetTexture(m_faceTextures[face].Get());
        m_texEffect->SetAlpha(GridFieldStyleConstants::ICON_ALPHA);
        m_texEffect->Apply(context);

        const float minX = startX + tile.gridX * m_cellSize + padding;
        const float maxX = startX + (tile.gridX + 1) * m_cellSize - padding;
        const float maxZ = startZ - tile.gridY * m_cellSize - padding;
        const float minZ = startZ - (tile.gridY + 1) * m_cellSize + padding;

        m_texPrimitiveBatch->Begin();

        const DirectX::VertexPositionTexture topLeft(DirectX::SimpleMath::Vector3(minX, iconY, maxZ),
                                                     DirectX::SimpleMath::Vector2(0.0f, 0.0f));
        const DirectX::VertexPositionTexture topRight(DirectX::SimpleMath::Vector3(maxX, iconY, maxZ),
                                                      DirectX::SimpleMath::Vector2(1.0f, 0.0f));
        const DirectX::VertexPositionTexture bottomLeft(DirectX::SimpleMath::Vector3(minX, iconY, minZ),
                                                        DirectX::SimpleMath::Vector2(0.0f, 1.0f));
        const DirectX::VertexPositionTexture bottomRight(DirectX::SimpleMath::Vector3(maxX, iconY, minZ),
                                                         DirectX::SimpleMath::Vector2(1.0f, 1.0f));

        m_texPrimitiveBatch->DrawTriangle(topLeft, topRight, bottomLeft);
        m_texPrimitiveBatch->DrawTriangle(bottomLeft, topRight, bottomRight);

        m_texPrimitiveBatch->End();
    }

    m_texEffect->SetAlpha(GridFieldStyleConstants::DEFAULT_ALPHA);
    context->OMSetDepthStencilState(states.DepthDefault(), 0);
}

//--------------------------------------------------------------------------------------
// 盤面全体のレンダリング処理
//--------------------------------------------------------------------------------------
void GridField::Render(ID3D11DeviceContext* context, const DirectX::CommonStates& states,
                       const DirectX::SimpleMath::Matrix& view, const DirectX::SimpleMath::Matrix& proj, int cursorX,
                       int cursorY, int selectedX, int selectedY, bool isReviveMode,
                       const std::vector<MovableTileInfo>& movableTiles, int kingAllowedMinY, int kingAllowedMaxY,
                       const std::vector<std::vector<TileColor>>& tileColors)
{
    m_effect->SetWorld(DirectX::SimpleMath::Matrix::Identity);
    m_effect->SetView(view);
    m_effect->SetProjection(proj);

    context->RSSetState(states.CullNone());
    context->OMSetDepthStencilState(states.DepthDefault(), 0);
    context->OMSetBlendState(states.AlphaBlend(), nullptr, 0xFFFFFFFF);

    m_effect->Apply(context);

    const void* shaderByteCode = nullptr;
    size_t byteCodeLength = 0;
    m_effect->GetVertexShaderBytecode(&shaderByteCode, &byteCodeLength);

    Microsoft::WRL::ComPtr<ID3D11InputLayout> inputLayout = nullptr;
    m_device->CreateInputLayout(DirectX::VertexPositionColor::InputElements,
                                DirectX::VertexPositionColor::InputElementCount, shaderByteCode, byteCodeLength,
                                inputLayout.GetAddressOf());
    context->IASetInputLayout(inputLayout.Get());

    const float totalWidth = m_width * m_cellSize;
    const float totalHeight = m_height * m_cellSize;
    const float startX = -totalWidth * GridFieldConstants::HALF_SCALE;
    const float startZ = totalHeight * GridFieldConstants::HALF_SCALE;
    const float endX = totalWidth * GridFieldConstants::HALF_SCALE;
    const float endZ = -totalHeight * GridFieldConstants::HALF_SCALE;

    m_primitiveBatch->Begin();
    RenderFloorAndTerritories(startX, startZ, endX, endZ, tileColors);
    RenderGridLines(startX, startZ, endX, endZ);
    RenderHighlights(startX, startZ, cursorX, cursorY, selectedX, selectedY, isReviveMode, movableTiles,
                     kingAllowedMinY, kingAllowedMaxY);
    m_primitiveBatch->End();

    RenderExpectedFaceIcons(context, states, view, proj, startX, startZ, movableTiles);
}

//--------------------------------------------------------------------------------------
// レイと盤面平面(Y=0)の交点から格子座標を算出
//--------------------------------------------------------------------------------------
bool GridField::RayToGrid(const DirectX::SimpleMath::Vector3& rayOrigin,
                          const DirectX::SimpleMath::Vector3& rayDirection, int& outGridX, int& outGridY) const
{
    if (std::abs(rayDirection.y) <= GridFieldConstants::RAY_EPSILON || m_cellSize <= 0.0f)
    {
        outGridX = GridFieldConstants::INVALID_GRID_COORD;
        outGridY = GridFieldConstants::INVALID_GRID_COORD;
        return false;
    }

    const float hitDistance = -rayOrigin.y / rayDirection.y;
    const DirectX::SimpleMath::Vector3 hitPoint = rayOrigin + rayDirection * hitDistance;

    const float startX = -(m_width * m_cellSize * GridFieldConstants::HALF_SCALE);
    const float startZ = (m_height * m_cellSize * GridFieldConstants::HALF_SCALE);

    outGridX = static_cast<int>(std::floor((hitPoint.x - startX) / m_cellSize));
    outGridY = static_cast<int>(std::floor((startZ - hitPoint.z) / m_cellSize));
    return true;
}