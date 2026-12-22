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
#include <SimpleMath.h>
#include <VertexTypes.h>
#include "DiceBattleGame.h"

// ============================================================================
// グリッド盤面基本定数定義
// ============================================================================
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

// ============================================================================
// 移動可能マス情報構造体
// ============================================================================
struct MovableTileInfo
{
    int gridX = 0;        // 移動先のグリッドX座標
    int gridY = 0;        // 移動先のグリッドY座標
    int expectedFace = 0; // そのマスへ移動した際に上面へ来る予測出目
};

// ============================================================================
// 盤面グリッドフィールド描画・座標変換クラス
// ============================================================================
class GridField
{
public:
    GridField() = default;
    ~GridField() = default;

    /// @brief 盤面サイズおよび描画用プリミティブバッチ・シェーダーを初期化する
    void Initialize(ID3D11Device* device, ID3D11DeviceContext* context, int width, int height, float cellSize);

    /// @brief フレーム更新処理を行う
    void Update(float deltaTime);

    /// @brief 盤面全体の床・陣地カラー・格子線・各種ハイライト・出目予測アイコンを描画する
    void Render(ID3D11DeviceContext* context, const DirectX::CommonStates& states,
                const DirectX::SimpleMath::Matrix& view, const DirectX::SimpleMath::Matrix& proj, int cursorX,
                int cursorY, int selectedX, int selectedY, bool isReviveMode = false,
                const std::vector<MovableTileInfo>& movableTiles = {},
                int kingAllowedMinY = GridFieldConstants::INVALID_GRID_COORD,
                int kingAllowedMaxY = GridFieldConstants::INVALID_GRID_COORD,
                const std::vector<std::vector<TileColor>>& tileColors = {});

    /// @brief ワールド空間のレイと盤面平面(Y=0)の交点から格子座標(gridX, gridY)を算出する
    /// @return 盤面と交差して座標を算出できた場合 true
    bool RayToGrid(const DirectX::SimpleMath::Vector3& rayOrigin, const DirectX::SimpleMath::Vector3& rayDirection,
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
    /// @brief ダイス出目予測アイコン用テクスチャ（1〜6）を読み込む
    void LoadFaceTextures(ID3D11Device* device);

    /// @brief 床面ポリゴンとプレイヤー陣地カラーを描画する
    void RenderFloorAndTerritories(float startX, float startZ, float endX, float endZ,
                                   const std::vector<std::vector<TileColor>>& tileColors);

    /// @brief 床面輝度に応じたコントラスト色でグリッド格子線を描画する
    void RenderGridLines(float startX, float startZ, float endX, float endZ);

    /// @brief 指定した1マスの塗りつぶしおよび外枠線を描画する
    void DrawCellFill(int gridX, int gridY, float startX, float startZ, const DirectX::SimpleMath::Color& fillColor,
                      const DirectX::SimpleMath::Color& borderColor);

    /// @brief 移動可能範囲・蘇生エリア・選択中マス・カーソルマスのハイライトを描画する
    void RenderHighlights(float startX, float startZ, int cursorX, int cursorY, int selectedX, int selectedY,
                          bool isReviveMode, const std::vector<MovableTileInfo>& movableTiles, int kingAllowedMinY,
                          int kingAllowedMaxY);

    /// @brief 移動先マス上へ出目予測アイコンテクスチャを描画する
    void RenderExpectedFaceIcons(ID3D11DeviceContext* context, const DirectX::CommonStates& states,
                                 const DirectX::SimpleMath::Matrix& view, const DirectX::SimpleMath::Matrix& proj,
                                 float startX, float startZ, const std::vector<MovableTileInfo>& movableTiles);

private:
    ID3D11Device* m_device = nullptr;
    int m_width = 0;         // 盤面の横マス数
    int m_height = 0;        // 盤面の縦マス数
    float m_cellSize = 0.0f; // 1マスのワールド幅

    DirectX::SimpleMath::Color m_floorColor = DirectX::SimpleMath::Color(1.0f, 1.0f, 1.0f, 1.0f);

    std::unique_ptr<DirectX::PrimitiveBatch<DirectX::VertexPositionColor>> m_primitiveBatch = nullptr;
    std::unique_ptr<DirectX::BasicEffect> m_effect = nullptr;

    std::unique_ptr<DirectX::PrimitiveBatch<DirectX::VertexPositionTexture>> m_texPrimitiveBatch = nullptr;
    std::unique_ptr<DirectX::BasicEffect> m_texEffect = nullptr;

    std::array<Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>, GridFieldConstants::DICE_TEXTURE_ARRAY_SIZE>
        m_faceTextures = {};
};