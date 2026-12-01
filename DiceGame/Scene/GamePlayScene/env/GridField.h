//--------------------------------------------------------------------------------------
// File: GridField.h
// 作成者: 福井爽太
// 概要: ゲーム盤面のグリッド線・床面・陣地カラー・各種ハイライト・出目予測アイコン描画およびレイ交差判定を行うクラス
//--------------------------------------------------------------------------------------
#pragma once

#include <array>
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

// グリッド盤面基本定数定義
namespace GridFieldConstants
{
    constexpr int REVIVE_ROW_1 = 6;               // 蘇生可能行1
    constexpr int REVIVE_ROW_2 = 7;               // 蘇生可能行2
    constexpr int MIN_DICE_FACE = 1;              // ダイス最小出目
    constexpr int MAX_DICE_FACE = 6;              // ダイス最大出目
    constexpr size_t DICE_TEXTURE_ARRAY_SIZE = 7; // 1〜6添字アクセス用テクスチャ配列サイズ
    constexpr int INVALID_GRID_COORD = -1;        // 無効・未指定時のグリッド座標値
    constexpr float HALF_SCALE = 0.5f;            // 中心基準座標算出用の半分係数
    constexpr float RAY_EPSILON = 0.0001f;        // レイ平面交差判定のゼロ除算防止閾値
}

// 移動可能マス情報構造体
struct MovableTileInfo
{
    int gridX = 0;
    int gridY = 0;
    int expectedFace = 0;
};

// 盤面グリッドフィールド描画・座標変換クラス
class GridField
{
public:
    GridField() = default;
    ~GridField() = default;

    // 盤面サイズおよび描画用プリミティブバッチ・シェーダーの初期化を行う関数
    void Initialize(ID3D11Device* device, ID3D11DeviceContext* context, int width, int height, float cellSize);

    // フレーム更新処理を行う関数
    void Update(float dt);

    // 盤面全体の床・陣地カラー・格子線・各種ハイライト・出目予測アイコンを描画する関数
    void Render(ID3D11DeviceContext* context, const DirectX::CommonStates& states,
                const DirectX::SimpleMath::Matrix& view, const DirectX::SimpleMath::Matrix& proj, int cursorX,
                int cursorY, int selectedX, int selectedY, bool isReviveMode = false,
                const std::vector<MovableTileInfo>& movableTiles = {},
                int kingAllowedMinY = GridFieldConstants::INVALID_GRID_COORD,
                int kingAllowedMaxY = GridFieldConstants::INVALID_GRID_COORD,
                const std::vector<std::vector<TileColor>>& tileColors = {});

    // ワールド空間のレイと盤面平面(Y=0)の交点から格子座標(gridX, gridY)を算出する関数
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
    // ダイス出目予測アイコン用テクスチャ（1〜6）を読み込む関数
    void LoadFaceTextures(ID3D11Device* device);

    // 床面ポリゴンとプレイヤー陣地カラーを描画する関数
    void RenderFloorAndTerritories(float startX, float startZ, float endX, float endZ,
                                   const std::vector<std::vector<TileColor>>& tileColors);

    // 床面輝度に応じた色でグリッド格子線を描画する関数
    void RenderGridLines(float startX, float startZ, float endX, float endZ);

    // 指定した1マスの塗りつぶしおよび外枠線を描画するヘルパー関数
    void DrawCellFill(int gridX, int gridY, float startX, float startZ, const DirectX::SimpleMath::Color& fillColor,
                      const DirectX::SimpleMath::Color& borderColor);

    // 移動可能範囲・蘇生エリア・選択中マス・カーソルマスのハイライトを描画する関数
    void RenderHighlights(float startX, float startZ, int cursorX, int cursorY, int selectedX, int selectedY,
                          bool isReviveMode, const std::vector<MovableTileInfo>& movableTiles, int kingAllowedMinY,
                          int kingAllowedMaxY);

    // 移動先マス上へ出目予測アイコンテクスチャを描画する関数
    void RenderExpectedFaceIcons(ID3D11DeviceContext* context, const DirectX::CommonStates& states,
                                 const DirectX::SimpleMath::Matrix& view, const DirectX::SimpleMath::Matrix& proj,
                                 float startX, float startZ, const std::vector<MovableTileInfo>& movableTiles);

private:
    ID3D11Device* m_device = nullptr;
    int m_width = 0;
    int m_height = 0;
    float m_cellSize = 0.0f;

    DirectX::SimpleMath::Color m_floorColor = DirectX::SimpleMath::Color(1.0f, 1.0f, 1.0f, 1.0f);

    std::unique_ptr<DirectX::PrimitiveBatch<DirectX::VertexPositionColor>> m_primitiveBatch = nullptr;
    std::unique_ptr<DirectX::BasicEffect> m_effect = nullptr;

    std::unique_ptr<DirectX::PrimitiveBatch<DirectX::VertexPositionTexture>> m_texPrimitiveBatch = nullptr;
    std::unique_ptr<DirectX::BasicEffect> m_texEffect = nullptr;

    std::array<Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>, GridFieldConstants::DICE_TEXTURE_ARRAY_SIZE>
        m_faceTextures = {};
};