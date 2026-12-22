//--------------------------------------------------------------------------------------
// File: Skybox.h
// 作成者: 福井爽太
// 概要: 3D空間の遠景・空（スカイボックス）を描画・管理するクラス
//--------------------------------------------------------------------------------------
#pragma once

#include <d3d11.h>
#include <directxmath.h>
#include <vector>
#include <wrl/client.h>

// ============================================================================
// スカイボックス定数定義
// ============================================================================
namespace SkyboxConstants
{
    constexpr UINT INDEX_COUNT_CUBE = 36; // スカイボックス立方体の総インデックス数（6面 × 2三角形 × 3頂点）
}

// ============================================================================
// 3D空間の遠景・空（スカイボックス）を描画・管理するクラス
// ============================================================================
class Skybox
{
public:
    Skybox() = default;
    ~Skybox() = default;

    /// @brief スカイボックスを初期化する
    /// @param device Direct3D11デバイス
    /// @param cubeMapTexturePath キューブマップテクスチャファイルパス
    /// @return 初期化成功時 true
    bool Initialize(ID3D11Device* device, const wchar_t* cubeMapTexturePath);

    /// @brief スカイボックスを描画する
    /// @param context デバイスコンテキスト
    /// @param viewMatrix ビュー行列
    /// @param projectionMatrix プロジェクション行列
    /// @param cameraPosition カメラ位置座標
    void Render(ID3D11DeviceContext* context, const DirectX::XMFLOAT4X4& viewMatrix,
                const DirectX::XMFLOAT4X4& projectionMatrix, const DirectX::XMFLOAT3& cameraPosition) const;

private:
    /// @brief 頂点バッファ・インデックスバッファ・定数バッファを生成する
    /// @param device Direct3D11デバイスポインタ
    /// @return 全バッファ生成成功時 true
    bool CreateBuffers(ID3D11Device* device);

    /// @brief 頂点シェーダー・ピクセルシェーダー・入力レイアウトを生成する
    /// @param device Direct3D11デバイスポインタ
    /// @return シェーダーコンパイルおよび入力レイアウト生成成功時 true
    bool CreateShadersAndLayout(ID3D11Device* device);

    /// @brief キューブマップテクスチャおよびサンプラー・深度・ラスタライザーステートを生成する
    /// @param device Direct3D11デバイスポインタ
    /// @param cubeMapTexturePath キューブマップDDSファイルパス
    /// @return テクスチャおよび各ステート生成成功時 true
    bool CreateTextureAndStates(ID3D11Device* device, const wchar_t* cubeMapTexturePath);

private:
    // HLSLに送る定数バッファ構造体（16バイトアライメント）
    struct ConstantBuffer
    {
        DirectX::XMMATRIX worldViewProjection =
            DirectX::XMMatrixIdentity(); // ワールド・ビュー・プロジェクション結合行列
    };

    // 頂点データ構造体
    struct Vertex
    {
        DirectX::XMFLOAT3 position = {0.0f, 0.0f, 0.0f}; // 頂点位置座標
    };

    Microsoft::WRL::ComPtr<ID3D11Buffer> m_vertexBuffer = nullptr;   // 頂点バッファ
    Microsoft::WRL::ComPtr<ID3D11Buffer> m_indexBuffer = nullptr;    // インデックスバッファ
    Microsoft::WRL::ComPtr<ID3D11Buffer> m_constantBuffer = nullptr; // 定数バッファ

    Microsoft::WRL::ComPtr<ID3D11VertexShader> m_vertexShader = nullptr; // 頂点シェーダー
    Microsoft::WRL::ComPtr<ID3D11PixelShader> m_pixelShader = nullptr;   // ピクセルシェーダー
    Microsoft::WRL::ComPtr<ID3D11InputLayout> m_inputLayout = nullptr;   // 入力レイアウト

    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_textureSRV = nullptr; // キューブマップテクスチャリソース
    Microsoft::WRL::ComPtr<ID3D11SamplerState> m_samplerState = nullptr;     // サンプラーステート

    Microsoft::WRL::ComPtr<ID3D11DepthStencilState> m_depthStencilState = nullptr; // 深度ステンシルステート
    Microsoft::WRL::ComPtr<ID3D11RasterizerState> m_rasterizerState = nullptr;     // ラスタライザーステート

    UINT m_indexCount = 0; // インデックス数
};