//--------------------------------------------------------------------------------------
// File: EditorSceneRenderer.cpp
// 作成者: 福井爽太
// 概要: エディタビューポート上の3Dモデル・2Dスプライト描画およびプレビュー時のUIボタン判定を行うクラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "EditorSceneRenderer.h"
#include <algorithm>
#include <cctype>
#include <Mouse.h>
#include <WICTextureLoader.h>

namespace
{
    /// @brief 3D空間上のAABB8頂点をスクリーン座標へ投影し、外接2D矩形（RECT）を算出する
    RECT ProjectAABBToScreen(const DirectX::SimpleMath::Vector3& minBounds,
                             const DirectX::SimpleMath::Vector3& maxBounds, const DirectX::SimpleMath::Matrix& view,
                             const DirectX::SimpleMath::Matrix& proj, float screenWidth, float screenHeight)
    {
        const DirectX::SimpleMath::Vector3 corners[EditorRendererConstants::AABB_CORNER_COUNT] = {
            DirectX::SimpleMath::Vector3(minBounds.x, minBounds.y, minBounds.z),
            DirectX::SimpleMath::Vector3(maxBounds.x, minBounds.y, minBounds.z),
            DirectX::SimpleMath::Vector3(minBounds.x, maxBounds.y, minBounds.z),
            DirectX::SimpleMath::Vector3(maxBounds.x, maxBounds.y, minBounds.z),
            DirectX::SimpleMath::Vector3(minBounds.x, minBounds.y, maxBounds.z),
            DirectX::SimpleMath::Vector3(maxBounds.x, minBounds.y, maxBounds.z),
            DirectX::SimpleMath::Vector3(minBounds.x, maxBounds.y, maxBounds.z),
            DirectX::SimpleMath::Vector3(maxBounds.x, maxBounds.y, maxBounds.z),
        };

        float minX = screenWidth;
        float minY = screenHeight;
        float maxX = 0.0f;
        float maxY = 0.0f;
        const DirectX::SimpleMath::Matrix viewProj = view * proj;

        for (int cornerIndex = 0; cornerIndex < EditorRendererConstants::AABB_CORNER_COUNT; ++cornerIndex)
        {
            const DirectX::SimpleMath::Vector4 clipPos = DirectX::SimpleMath::Vector4::Transform(
                DirectX::SimpleMath::Vector4(corners[cornerIndex].x, corners[cornerIndex].y, corners[cornerIndex].z,
                                             1.0f),
                viewProj);
            if (clipPos.w != 0.0f)
            {
                const float screenX = ((clipPos.x / clipPos.w) + EditorStyleConstants::NDC_CENTER) *
                                      EditorStyleConstants::SCREEN_CENTER_RATIO * screenWidth;
                const float screenY = (EditorStyleConstants::NDC_CENTER - (clipPos.y / clipPos.w)) *
                                      EditorStyleConstants::SCREEN_CENTER_RATIO * screenHeight;
                minX = (std::min)(minX, screenX);
                maxX = (std::max)(maxX, screenX);
                minY = (std::min)(minY, screenY);
                maxY = (std::max)(maxY, screenY);
            }
        }
        return RECT{static_cast<LONG>(minX), static_cast<LONG>(minY), static_cast<LONG>(maxX), static_cast<LONG>(maxY)};
    }

    /// @brief 文字列を小文字へ変換したコピーを返す（大文字小文字を区別しないタグ・ファイル名比較用）
    std::string ToLowerCopy(const std::string& source)
    {
        std::string result = source;
        std::transform(result.begin(), result.end(), result.begin(),
                       [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
        return result;
    }
}

void EditorSceneRenderer::Initialize(ID3D11Device* device, ID3D11DeviceContext* context)
{
    m_primitiveBatch = std::make_unique<DirectX::PrimitiveBatch<DirectX::VertexPositionNormalTexture>>(context);

    m_effect = std::make_unique<DirectX::BasicEffect>(device);
    m_effect->SetTextureEnabled(true);
    m_effect->SetVertexColorEnabled(false);
    m_effect->SetLightingEnabled(false);

    const void* shaderByteCode = nullptr;
    size_t byteCodeLength = 0;
    m_effect->GetVertexShaderBytecode(&shaderByteCode, &byteCodeLength);
    device->CreateInputLayout(DirectX::VertexPositionNormalTexture::InputElements,
                              DirectX::VertexPositionNormalTexture::InputElementCount, shaderByteCode, byteCodeLength,
                              m_inputLayout.ReleaseAndGetAddressOf());
}

void EditorSceneRenderer::DrawQuad()
{
    constexpr float HALF = EditorRendererConstants::QUAD_HALF_SIZE;
    const DirectX::VertexPositionNormalTexture topLeft(
        DirectX::XMFLOAT3(-HALF, HALF, 0.0f), DirectX::XMFLOAT3(0.0f, 0.0f, -1.0f), DirectX::XMFLOAT2(0.0f, 0.0f));
    const DirectX::VertexPositionNormalTexture topRight(
        DirectX::XMFLOAT3(HALF, HALF, 0.0f), DirectX::XMFLOAT3(0.0f, 0.0f, -1.0f), DirectX::XMFLOAT2(1.0f, 0.0f));
    const DirectX::VertexPositionNormalTexture bottomLeft(
        DirectX::XMFLOAT3(-HALF, -HALF, 0.0f), DirectX::XMFLOAT3(0.0f, 0.0f, -1.0f), DirectX::XMFLOAT2(0.0f, 1.0f));
    const DirectX::VertexPositionNormalTexture bottomRight(
        DirectX::XMFLOAT3(HALF, -HALF, 0.0f), DirectX::XMFLOAT3(0.0f, 0.0f, -1.0f), DirectX::XMFLOAT2(1.0f, 1.0f));

    m_primitiveBatch->Begin();
    m_primitiveBatch->DrawTriangle(topLeft, topRight, bottomLeft);
    m_primitiveBatch->DrawTriangle(topRight, bottomRight, bottomLeft);
    m_primitiveBatch->End();
}

Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> EditorSceneRenderer::GetOrLoadTexture(ID3D11Device* device,
                                                                                       const std::string& textureName)
{
    const auto cacheEntry = m_textureCache.find(textureName);
    if (cacheEntry != m_textureCache.end())
    {
        return cacheEntry->second;
    }

    const std::wstring wideName(textureName.begin(), textureName.end());
    const std::wstring primaryPath = EditorRendererConstants::TEX_DIR_PRIMARY + wideName;

    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> shaderResourceView = nullptr;
    HRESULT result =
        DirectX::CreateWICTextureFromFile(device, primaryPath.c_str(), nullptr, shaderResourceView.GetAddressOf());
    if (FAILED(result))
    {
        // Texturesフォルダにない場合はModelsフォルダ側もフォールバック検索する
        const std::wstring secondaryPath = EditorRendererConstants::TEX_DIR_SECONDARY + wideName;
        result = DirectX::CreateWICTextureFromFile(device, secondaryPath.c_str(), nullptr,
                                                   shaderResourceView.GetAddressOf());
    }

    if (SUCCEEDED(result))
    {
        m_textureCache[textureName] = shaderResourceView;
        return shaderResourceView;
    }
    return nullptr;
}

void EditorSceneRenderer::UpdateButtonScreenRects(const EditorState& state, float viewWidth, float viewHeight)
{
    for (const auto& placedObject : state.placedObjects)
    {
        const std::string lowerFileName = ToLowerCopy(placedObject.cmoFileName);
        const DirectX::SimpleMath::Vector3 minBounds =
            placedObject.position - (placedObject.scale * EditorConstants::AABB_HALF_SCALE);
        const DirectX::SimpleMath::Vector3 maxBounds =
            placedObject.position + (placedObject.scale * EditorConstants::AABB_HALF_SCALE);

        if (placedObject.tag == "StartButton" || lowerFileName.find("start") != std::string::npos)
        {
            m_startBtnRect =
                ProjectAABBToScreen(minBounds, maxBounds, state.activeView, state.activeProj, viewWidth, viewHeight);
        }
        else if (placedObject.tag == "ExitButton" || lowerFileName.find("exit") != std::string::npos)
        {
            m_exitBtnRect =
                ProjectAABBToScreen(minBounds, maxBounds, state.activeView, state.activeProj, viewWidth, viewHeight);
        }
    }
}

void EditorSceneRenderer::ProcessButtonMouseEvents(EditorState& state) const
{
    const DirectX::Mouse::State mouseState = DirectX::Mouse::Get().GetState();
    static DirectX::Mouse::ButtonStateTracker mouseTracker;
    mouseTracker.Update(mouseState);

    state.isStartHovered = (mouseState.x >= m_startBtnRect.left && mouseState.x <= m_startBtnRect.right &&
                            mouseState.y >= m_startBtnRect.top && mouseState.y <= m_startBtnRect.bottom);
    state.isExitHovered = (mouseState.x >= m_exitBtnRect.left && mouseState.x <= m_exitBtnRect.right &&
                           mouseState.y >= m_exitBtnRect.top && mouseState.y <= m_exitBtnRect.bottom);

    if (mouseTracker.leftButton == DirectX::Mouse::ButtonStateTracker::PRESSED)
    {
        if (state.isStartHovered)
        {
            state.transitionToPlayScene = true;
        }
        else if (state.isExitHovered)
        {
            PostQuitMessage(0);
        }
    }
}

void EditorSceneRenderer::UpdatePreviewInteraction(EditorState& state, float viewWidth, float viewHeight)
{
    UpdateButtonScreenRects(state, viewWidth, viewHeight);
    ProcessButtonMouseEvents(state);
}

void EditorSceneRenderer::Render3DModels(ID3D11DeviceContext* context, const DirectX::CommonStates& states,
                                         const EditorState& state, const EditorCameraController& camera,
                                         const DirectX::SimpleMath::Matrix& rootWorld,
                                         const DirectX::SimpleMath::Matrix& view,
                                         const DirectX::SimpleMath::Matrix& proj) const
{
    context->OMSetBlendState(states.Opaque(), nullptr, 0xFFFFFFFF);
    context->OMSetDepthStencilState(states.DepthDefault(), 0);

    for (const auto& placedObject : state.placedObjects)
    {
        if (!placedObject.model)
        {
            continue;
        }

        const std::string lowerTag = ToLowerCopy(placedObject.tag);
        const std::string lowerFileName = ToLowerCopy(placedObject.cmoFileName);

        // 天球モデルは常にカメラ位置へ追従させ、内側が見えるようカリングを無効化する
        const bool isSky =
            (lowerTag.find("sky") != std::string::npos || lowerFileName.find("sky") != std::string::npos);
        const DirectX::SimpleMath::Vector3 renderPosition = isSky ? camera.GetPosition() : placedObject.position;

        context->RSSetState(isSky ? states.CullNone() : states.CullCounterClockwise());

        const DirectX::SimpleMath::Matrix localWorld =
            DirectX::SimpleMath::Matrix::CreateScale(placedObject.scale) *
            DirectX::SimpleMath::Matrix::CreateRotationX(DirectX::XMConvertToRadians(placedObject.rotation.x)) *
            DirectX::SimpleMath::Matrix::CreateRotationY(DirectX::XMConvertToRadians(placedObject.rotation.y)) *
            DirectX::SimpleMath::Matrix::CreateRotationZ(DirectX::XMConvertToRadians(placedObject.rotation.z)) *
            DirectX::SimpleMath::Matrix::CreateTranslation(renderPosition);
        const DirectX::SimpleMath::Matrix finalWorld = localWorld * rootWorld;

        for (auto& mesh : placedObject.model->meshes)
        {
            for (auto& part : mesh->meshParts)
            {
                if (auto lightingEffect = std::dynamic_pointer_cast<DirectX::IEffectLights>(part->effect))
                {
                    lightingEffect->EnableDefaultLighting();
                }
            }
        }
        placedObject.model->Draw(context, states, finalWorld, view, proj);
    }
}

void EditorSceneRenderer::Render2DSprites(ID3D11Device* device, ID3D11DeviceContext* context,
                                          const DirectX::CommonStates& states, const EditorState& state,
                                          const DirectX::SimpleMath::Matrix& rootWorld,
                                          const DirectX::SimpleMath::Matrix& orthoView,
                                          const DirectX::SimpleMath::Matrix& orthoProj)
{
    context->OMSetBlendState(states.AlphaBlend(), nullptr, 0xFFFFFFFF);
    context->RSSetState(states.CullNone());
    context->OMSetDepthStencilState(states.DepthRead(), 0);

    for (size_t index = 0; index < state.placedObjects.size(); ++index)
    {
        const PlacedObject& placedObject = state.placedObjects[index];
        if (placedObject.model)
        {
            continue;
        }

        const DirectX::SimpleMath::Matrix localWorld =
            DirectX::SimpleMath::Matrix::CreateScale(placedObject.scale) *
            DirectX::SimpleMath::Matrix::CreateRotationX(DirectX::XMConvertToRadians(placedObject.rotation.x)) *
            DirectX::SimpleMath::Matrix::CreateRotationY(DirectX::XMConvertToRadians(placedObject.rotation.y)) *
            DirectX::SimpleMath::Matrix::CreateRotationZ(DirectX::XMConvertToRadians(placedObject.rotation.z)) *
            DirectX::SimpleMath::Matrix::CreateTranslation(placedObject.position);
        const DirectX::SimpleMath::Matrix finalWorld = localWorld * rootWorld;

        if (auto texture = GetOrLoadTexture(device, placedObject.cmoFileName))
        {
            m_effect->SetTexture(texture.Get());
            m_effect->SetWorld(finalWorld);
            m_effect->SetView(orthoView);
            m_effect->SetProjection(orthoProj);

            if (state.isPlaying && ((placedObject.tag == "StartButton" && state.isStartHovered) ||
                                    (placedObject.tag == "ExitButton" && state.isExitHovered)))
            {
                constexpr float BOOST = EditorRendererConstants::HOVER_DIFFUSE_BOOST;
                m_effect->SetDiffuseColor(DirectX::SimpleMath::Vector4(BOOST, BOOST, BOOST, 1.0f));
            }
            else if (!state.isPlaying && static_cast<int>(index) == state.selectedIndex)
            {
                // 編集モードで選択中の2Dオブジェクトを黄色味で強調表示する
                m_effect->SetDiffuseColor(DirectX::SimpleMath::Vector4(1.2f, 0.9f, 0.4f, 1.0f));
            }
            else
            {
                m_effect->SetDiffuseColor(DirectX::SimpleMath::Vector4(1.0f, 1.0f, 1.0f, 1.0f));
            }

            m_effect->Apply(context);
            context->IASetInputLayout(m_inputLayout.Get());
            DrawQuad();
        }
    }
}

void EditorSceneRenderer::RenderViewport(GameContext& gameContext, EditorState& state,
                                         const EditorCameraController& camera, GridField& field,
                                         DiceBattleGame& gameLogic, float viewWidth, float viewHeight, float workPosY)
{
    ID3D11Device* device = gameContext.deviceResources.GetD3DDevice();
    ID3D11DeviceContext* context = gameContext.deviceResources.GetD3DDeviceContext();
    const float aspectRatio = viewWidth / viewHeight;

    const D3D11_VIEWPORT viewportRect = {0.0f, workPosY, viewWidth, viewHeight, 0.0f, 1.0f};
    context->RSSetViewports(1, &viewportRect);

    const DirectX::SimpleMath::Matrix rootWorld =
        DirectX::SimpleMath::Matrix::CreateRotationX(DirectX::XMConvertToRadians(state.sceneRootRotation.x)) *
        DirectX::SimpleMath::Matrix::CreateRotationY(DirectX::XMConvertToRadians(state.sceneRootRotation.y)) *
        DirectX::SimpleMath::Matrix::CreateRotationZ(DirectX::XMConvertToRadians(state.sceneRootRotation.z)) *
        DirectX::SimpleMath::Matrix::CreateTranslation(state.sceneRootPosition);

    const DirectX::SimpleMath::Matrix perspectiveView = camera.GetPerspectiveView();
    const DirectX::SimpleMath::Matrix perspectiveProj = camera.GetPerspectiveProj(aspectRatio);

    if (state.editorMode == EditorConstants::MODE_GRID)
    {
        constexpr int INVALID = EditorRendererConstants::INVALID_GRID_COORD;
        field.Render(context, gameContext.commonStates, perspectiveView, perspectiveProj, INVALID, INVALID, INVALID,
                     INVALID);
        gameLogic.Render(context, gameContext.commonStates, perspectiveView, perspectiveProj);
    }

    Render3DModels(context, gameContext.commonStates, state, camera, rootWorld, perspectiveView, perspectiveProj);

    // 2Dスプライトが3Dモデルの奥に隠れないよう、深度バッファのみクリアして手前に重ね描画する
    context->ClearDepthStencilView(gameContext.deviceResources.GetDepthStencilView(), D3D11_CLEAR_DEPTH, 1.0f, 0);

    const DirectX::SimpleMath::Matrix orthoView = DirectX::SimpleMath::Matrix::CreateLookAt(
        DirectX::SimpleMath::Vector3(0.0f, 0.0f, EditorRendererConstants::ORTHO_CAM_POS_Z),
        DirectX::SimpleMath::Vector3::Zero, DirectX::SimpleMath::Vector3::Up);
    const float orthoHeight = EditorConstants::ORTHO_HEIGHT;
    const DirectX::SimpleMath::Matrix orthoProj = DirectX::SimpleMath::Matrix::CreateOrthographic(
        orthoHeight * aspectRatio, orthoHeight, EditorConstants::NEAR_PLANE, EditorConstants::FAR_PLANE);

    state.activeView = (state.editorMode == EditorConstants::MODE_SCENE_OBJECTS) ? orthoView : perspectiveView;
    state.activeProj = (state.editorMode == EditorConstants::MODE_SCENE_OBJECTS) ? orthoProj : perspectiveProj;

    Render2DSprites(device, context, gameContext.commonStates, state, rootWorld, orthoView, orthoProj);
}