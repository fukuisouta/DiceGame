//--------------------------------------------------------------------------------------
// File: Skybox.cpp
// 作成者: 福井爽太
// 概要: 3D空間の遠景・空（スカイボックス）を描画・管理するクラスの実装
//--------------------------------------------------------------------------------------
#include "Skybox.h"
#include <d3dcompiler.h>
#include "DDSTextureLoader.h"

// スカイボックス構成定数定義
namespace SkyboxStyleConstants
{
    constexpr UINT CUBE_VERTEX_COUNT = 8;                             // 立方体の頂点数
    constexpr UINT INPUT_LAYOUT_COUNT = 1;                            // 入力レイアウト要素数
    constexpr const wchar_t* SHADER_FILE_PATH = L"SkyboxShader.hlsl"; // シェーダーファイルパス
    constexpr const char* VS_ENTRY_POINT = "VS";                      // 頂点シェーダーエントリー名
    constexpr const char* PS_ENTRY_POINT = "PS";                      // ピクセルシェーダーエントリー名
    constexpr const char* VS_TARGET_PROFILE = "vs_5_0";               // 頂点シェーダープロファイル
    constexpr const char* PS_TARGET_PROFILE = "ps_5_0";               // ピクセルシェーダープロファイル
    constexpr const char* SEMANTIC_POSITION = "POSITION";             // 頂点位置セマンティクス名
}

// スカイボックス用立方体の頂点バッファ・インデックスバッファ・WVP定数バッファを生成する
bool Skybox::CreateBuffers(ID3D11Device* device)
{
    const Vertex vertices[SkyboxStyleConstants::CUBE_VERTEX_COUNT] = {
        {DirectX::XMFLOAT3(-1.0f, 1.0f, -1.0f)},  // 0: 左上奥
        {DirectX::XMFLOAT3(1.0f, 1.0f, -1.0f)},   // 1: 右上奥
        {DirectX::XMFLOAT3(1.0f, 1.0f, 1.0f)},    // 2: 右上手前
        {DirectX::XMFLOAT3(-1.0f, 1.0f, 1.0f)},   // 3: 左上手前
        {DirectX::XMFLOAT3(-1.0f, -1.0f, -1.0f)}, // 4: 左下奥
        {DirectX::XMFLOAT3(1.0f, -1.0f, -1.0f)},  // 5: 右下奥
        {DirectX::XMFLOAT3(1.0f, -1.0f, 1.0f)},   // 6: 右下手前
        {DirectX::XMFLOAT3(-1.0f, -1.0f, 1.0f)},  // 7: 左下手前
    };

    D3D11_BUFFER_DESC vbd = {};
    vbd.Usage = D3D11_USAGE_DEFAULT;
    vbd.ByteWidth = sizeof(Vertex) * SkyboxStyleConstants::CUBE_VERTEX_COUNT;
    vbd.BindFlags = D3D11_BIND_VERTEX_BUFFER;

    D3D11_SUBRESOURCE_DATA vInitData = {};
    vInitData.pSysMem = vertices;
    if (FAILED(device->CreateBuffer(&vbd, &vInitData, m_vertexBuffer.GetAddressOf())))
    {
        return false;
    }

    const UINT indices[SkyboxConstants::INDEX_COUNT_CUBE] = {
        3, 1, 0, 2, 1, 3, // 上面 (Top)
        4, 5, 7, 5, 6, 7, // 下面 (Bottom)
        0, 7, 4, 0, 3, 7, // 左面 (Left)
        1, 2, 5, 2, 6, 5, // 右面 (Right)
        0, 1, 4, 1, 5, 4, // 前面 (Front)
        2, 3, 6, 3, 7, 6  // 背面 (Back)
    };

    m_indexCount = SkyboxConstants::INDEX_COUNT_CUBE;

    D3D11_BUFFER_DESC ibd = {};
    ibd.Usage = D3D11_USAGE_DEFAULT;
    ibd.ByteWidth = sizeof(UINT) * m_indexCount;
    ibd.BindFlags = D3D11_BIND_INDEX_BUFFER;

    D3D11_SUBRESOURCE_DATA iInitData = {};
    iInitData.pSysMem = indices;
    if (FAILED(device->CreateBuffer(&ibd, &iInitData, m_indexBuffer.GetAddressOf())))
    {
        return false;
    }

    D3D11_BUFFER_DESC cbd = {};
    cbd.Usage = D3D11_USAGE_DEFAULT;
    cbd.ByteWidth = sizeof(ConstantBuffer);
    cbd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    if (FAILED(device->CreateBuffer(&cbd, nullptr, m_constantBuffer.GetAddressOf())))
    {
        return false;
    }

    return true;
}

// HLSLファイルから頂点・ピクセルシェーダーをコンパイルし、頂点入力レイアウトを生成する
bool Skybox::CreateShadersAndLayout(ID3D11Device* device)
{
    Microsoft::WRL::ComPtr<ID3DBlob> vsBlob = nullptr;
    Microsoft::WRL::ComPtr<ID3DBlob> psBlob = nullptr;

    if (FAILED(D3DCompileFromFile(SkyboxStyleConstants::SHADER_FILE_PATH, nullptr, nullptr,
                                  SkyboxStyleConstants::VS_ENTRY_POINT, SkyboxStyleConstants::VS_TARGET_PROFILE, 0, 0,
                                  vsBlob.GetAddressOf(), nullptr)))
    {
        return false;
    }

    if (FAILED(D3DCompileFromFile(SkyboxStyleConstants::SHADER_FILE_PATH, nullptr, nullptr,
                                  SkyboxStyleConstants::PS_ENTRY_POINT, SkyboxStyleConstants::PS_TARGET_PROFILE, 0, 0,
                                  psBlob.GetAddressOf(), nullptr)))
    {
        return false;
    }

    if (FAILED(device->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), nullptr,
                                          m_vertexShader.GetAddressOf())))
    {
        return false;
    }

    if (FAILED(device->CreatePixelShader(psBlob->GetBufferPointer(), psBlob->GetBufferSize(), nullptr,
                                         m_pixelShader.GetAddressOf())))
    {
        return false;
    }

    const D3D11_INPUT_ELEMENT_DESC layout[SkyboxStyleConstants::INPUT_LAYOUT_COUNT] = {
        {SkyboxStyleConstants::SEMANTIC_POSITION, 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA,
         0}};

    if (FAILED(device->CreateInputLayout(layout, SkyboxStyleConstants::INPUT_LAYOUT_COUNT, vsBlob->GetBufferPointer(),
                                         vsBlob->GetBufferSize(), m_inputLayout.GetAddressOf())))
    {
        return false;
    }

    return true;
}

// DDSキューブマップテクスチャの読み込みおよびサンプラー・深度無効書き込み・両面描画ステートを生成する
bool Skybox::CreateTextureAndStates(ID3D11Device* device, const wchar_t* cubeMapTexturePath)
{
    if (FAILED(DirectX::CreateDDSTextureFromFile(device, cubeMapTexturePath, nullptr, m_textureSRV.GetAddressOf())))
    {
        return false;
    }

    D3D11_SAMPLER_DESC sampDesc = {};
    sampDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sampDesc.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
    sampDesc.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
    sampDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    if (FAILED(device->CreateSamplerState(&sampDesc, m_samplerState.GetAddressOf())))
    {
        return false;
    }

    D3D11_DEPTH_STENCIL_DESC dsd = {};
    dsd.DepthEnable = TRUE;
    dsd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
    dsd.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
    if (FAILED(device->CreateDepthStencilState(&dsd, m_depthStencilState.GetAddressOf())))
    {
        return false;
    }

    D3D11_RASTERIZER_DESC rd = {};
    rd.FillMode = D3D11_FILL_SOLID;
    rd.CullMode = D3D11_CULL_NONE;
    if (FAILED(device->CreateRasterizerState(&rd, m_rasterizerState.GetAddressOf())))
    {
        return false;
    }

    return true;
}

// バッファ・シェーダー・キューブマップテクスチャおよび描画ステートの全初期化を順次実行する
bool Skybox::Initialize(ID3D11Device* device, const wchar_t* cubeMapTexturePath)
{
    if (!CreateBuffers(device))
    {
        return false;
    }
    if (!CreateShadersAndLayout(device))
    {
        return false;
    }
    if (!CreateTextureAndStates(device, cubeMapTexturePath))
    {
        return false;
    }
    return true;
}

// カメラ中心座標にスカイボックス立方体を配置し、最遠景（深度書き込みなし）として描画する
void Skybox::Render(ID3D11DeviceContext* context, const DirectX::XMFLOAT4X4& viewMatrix,
                    const DirectX::XMFLOAT4X4& projectionMatrix, const DirectX::XMFLOAT3& cameraPosition) const
{
    const DirectX::XMMATRIX world = DirectX::XMMatrixTranslation(cameraPosition.x, cameraPosition.y, cameraPosition.z);
    const DirectX::XMMATRIX view = DirectX::XMLoadFloat4x4(&viewMatrix);
    const DirectX::XMMATRIX proj = DirectX::XMLoadFloat4x4(&projectionMatrix);
    const DirectX::XMMATRIX wvp = world * view * proj;

    ConstantBuffer cb = {};
    cb.worldViewProjection = DirectX::XMMatrixTranspose(wvp);
    context->UpdateSubresource(m_constantBuffer.Get(), 0, nullptr, &cb, 0, 0);

    const UINT stride = sizeof(Vertex);
    const UINT offset = 0;
    context->IASetVertexBuffers(0, 1, m_vertexBuffer.GetAddressOf(), &stride, &offset);
    context->IASetIndexBuffer(m_indexBuffer.Get(), DXGI_FORMAT_R32_UINT, 0);
    context->IASetInputLayout(m_inputLayout.Get());
    context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    context->VSSetShader(m_vertexShader.Get(), nullptr, 0);
    context->VSSetConstantBuffers(0, 1, m_constantBuffer.GetAddressOf());

    context->PSSetShader(m_pixelShader.Get(), nullptr, 0);
    context->PSSetShaderResources(0, 1, m_textureSRV.GetAddressOf());
    context->PSSetSamplers(0, 1, m_samplerState.GetAddressOf());

    context->OMSetDepthStencilState(m_depthStencilState.Get(), 0);
    context->RSSetState(m_rasterizerState.Get());

    context->DrawIndexed(m_indexCount, 0, 0);

    ID3D11ShaderResourceView* nullSRV[1] = {nullptr};
    context->PSSetShaderResources(0, 1, nullSRV);
    context->OMSetDepthStencilState(nullptr, 0);
    context->RSSetState(nullptr);
}