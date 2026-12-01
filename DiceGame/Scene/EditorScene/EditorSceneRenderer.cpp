//--------------------------------------------------------------------------------------
// File: EditorSceneRenderer.cpp
// 作成者: 福井爽太
// 概要: エディタビューポート上の3Dモデル・2Dスプライト描画およびプレビュー時のUIボタン判定を行うクラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "EditorSceneRenderer.h"
#include <WICTextureLoader.h>
#include <Mouse.h>
#include <algorithm>
#include <cctype>

namespace
{
    // 3D空間上のAABB境界をスクリーン座標系の2D矩形（RECT）へ投影変換するヘルパー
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

        for (int i = 0; i < EditorRendererConstants::AABB_CORNER_COUNT; ++i)
        {
            const DirectX::SimpleMath::Vector4 clip = DirectX::SimpleMath::Vector4::Transform(
                DirectX::SimpleMath::Vector4(corners[i].x, corners[i].y, corners[i].z, 1.0f), viewProj);
            if (clip.w != 0.0f)
            {
                const float screenX = ((clip.x / clip.w) + EditorStyleConstants::NDC_CENTER) *
                                      EditorStyleConstants::SCREEN_CENTER_RATIO * screenWidth;
                const float screenY = (EditorStyleConstants::NDC_CENTER - (clip.y / clip.w)) *
                                      EditorStyleConstants::SCREEN_CENTER_RATIO * screenHeight;
                minX = (std::min)(minX, screenX);
                maxX = (std::max)(maxX, screenX);
                minY = (std::min)(minY, screenY);
                maxY = (std::max)(maxY, screenY);
            }
        }
        return RECT{static_cast<LONG>(minX), static_cast<LONG>(minY), static_cast<LONG>(maxX), static_cast<LONG>(maxY)};
    }

    // 文字列を小文字に変換したコピーを返すヘルパー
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
    const DirectX::VertexPositionNormalTexture v1(DirectX::XMFLOAT3(-HALF, HALF, 0.0f),
                                                  DirectX::XMFLOAT3(0.0f, 0.0f, -1.0f), DirectX::XMFLOAT2(0.0f, 0.0f));
    const DirectX::VertexPositionNormalTexture v2(DirectX::XMFLOAT3(HALF, HALF, 0.0f),
                                                  DirectX::XMFLOAT3(0.0f, 0.0f, -1.0f), DirectX::XMFLOAT2(1.0f, 0.0f));
    const DirectX::VertexPositionNormalTexture v3(DirectX::XMFLOAT3(-HALF, -HALF, 0.0f),
                                                  DirectX::XMFLOAT3(0.0f, 0.0f, -1.0f), DirectX::XMFLOAT2(0.0f, 1.0f));
    const DirectX::VertexPositionNormalTexture v4(DirectX::XMFLOAT3(HALF, -HALF, 0.0f),
                                                  DirectX::XMFLOAT3(0.0f, 0.0f, -1.0f), DirectX::XMFLOAT2(1.0f, 1.0f));

    m_primitiveBatch->Begin();
    m_primitiveBatch->DrawTriangle(v1, v2, v3);
    m_primitiveBatch->DrawTriangle(v2, v4, v3);
    m_primitiveBatch->End();
}

Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> EditorSceneRenderer::GetOrLoadTexture(ID3D11Device* device,
                                                                                       const std::string& texName)
{
    const auto it = m_textureCache.find(texName);
    if (it != m_textureCache.end())
    {
        return it->second;
    }

    const std::wstring wideName(texName.begin(), texName.end());
    const std::wstring primaryPath = EditorRendererConstants::TEX_DIR_PRIMARY + wideName;

    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> srv = nullptr;
    HRESULT hr = DirectX::CreateWICTextureFromFile(device, primaryPath.c_str(), nullptr, srv.GetAddressOf());
    if (FAILED(hr))
    {
        const std::wstring secondaryPath = EditorRendererConstants::TEX_DIR_SECONDARY + wideName;
        hr = DirectX::CreateWICTextureFromFile(device, secondaryPath.c_str(), nullptr, srv.GetAddressOf());
    }

    if (SUCCEEDED(hr))
    {
        m_textureCache[texName] = srv;
        return srv;
    }
    return nullptr;
}

void EditorSceneRenderer::UpdateButtonScreenRects(const EditorState& state, float viewWidth, float viewHeight)
{
    for (const auto& obj : state.placedObjects)
    {
        const std::string nameLower = ToLowerCopy(obj.cmoFileName);
        const DirectX::SimpleMath::Vector3 minBounds = obj.position - (obj.scale * EditorConstants::AABB_HALF_SCALE);
        const DirectX::SimpleMath::Vector3 maxBounds = obj.position + (obj.scale * EditorConstants::AABB_HALF_SCALE);

        if (obj.tag == "StartButton" || nameLower.find("start") != std::string::npos)
        {
            m_startBtnRect =
                ProjectAABBToScreen(minBounds, maxBounds, state.activeView, state.activeProj, viewWidth, viewHeight);
        }
        else if (obj.tag == "ExitButton" || nameLower.find("exit") != std::string::npos)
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

    for (const auto& obj : state.placedObjects)
    {
        if (!obj.model)
        {
            continue;
        }

        const std::string tagLower = ToLowerCopy(obj.tag);
        const std::string nameLower = ToLowerCopy(obj.cmoFileName);

        const bool isSky = (tagLower.find("sky") != std::string::npos || nameLower.find("sky") != std::string::npos);
        const DirectX::SimpleMath::Vector3 pos = isSky ? camera.GetPosition() : obj.position;

        context->RSSetState(isSky ? states.CullNone() : states.CullCounterClockwise());

        const DirectX::SimpleMath::Matrix localWorld =
            DirectX::SimpleMath::Matrix::CreateScale(obj.scale) *
            DirectX::SimpleMath::Matrix::CreateRotationX(DirectX::XMConvertToRadians(obj.rotation.x)) *
            DirectX::SimpleMath::Matrix::CreateRotationY(DirectX::XMConvertToRadians(obj.rotation.y)) *
            DirectX::SimpleMath::Matrix::CreateRotationZ(DirectX::XMConvertToRadians(obj.rotation.z)) *
            DirectX::SimpleMath::Matrix::CreateTranslation(pos);
        const DirectX::SimpleMath::Matrix finalWorld = localWorld * rootWorld;

        for (auto& mesh : obj.model->meshes)
        {
            for (auto& part : mesh->meshParts)
            {
                if (auto effect = std::dynamic_pointer_cast<DirectX::IEffectLights>(part->effect))
                {
                    effect->EnableDefaultLighting();
                }
            }
        }
        obj.model->Draw(context, states, finalWorld, view, proj);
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

    for (size_t i = 0; i < state.placedObjects.size(); ++i)
    {
        const PlacedObject& obj = state.placedObjects[i];
        if (obj.model)
        {
            continue;
        }

        const DirectX::SimpleMath::Matrix localWorld =
            DirectX::SimpleMath::Matrix::CreateScale(obj.scale) *
            DirectX::SimpleMath::Matrix::CreateRotationX(DirectX::XMConvertToRadians(obj.rotation.x)) *
            DirectX::SimpleMath::Matrix::CreateRotationY(DirectX::XMConvertToRadians(obj.rotation.y)) *
            DirectX::SimpleMath::Matrix::CreateRotationZ(DirectX::XMConvertToRadians(obj.rotation.z)) *
            DirectX::SimpleMath::Matrix::CreateTranslation(obj.position);
        const DirectX::SimpleMath::Matrix finalWorld = localWorld * rootWorld;

        if (auto tex = GetOrLoadTexture(device, obj.cmoFileName))
        {
            m_effect->SetTexture(tex.Get());
            m_effect->SetWorld(finalWorld);
            m_effect->SetView(orthoView);
            m_effect->SetProjection(orthoProj);

            if (state.isPlaying && ((obj.tag == "StartButton" && state.isStartHovered) ||
                                    (obj.tag == "ExitButton" && state.isExitHovered)))
            {
                constexpr float BOOST = EditorRendererConstants::HOVER_DIFFUSE_BOOST;
                m_effect->SetDiffuseColor(DirectX::SimpleMath::Vector4(BOOST, BOOST, BOOST, 1.0f));
            }
            else if (!state.isPlaying && static_cast<int>(i) == state.selectedIndex)
            {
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

    const D3D11_VIEWPORT vp = {0.0f, workPosY, viewWidth, viewHeight, 0.0f, 1.0f};
    context->RSSetViewports(1, &vp);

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