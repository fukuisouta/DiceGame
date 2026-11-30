#include "pch.h"
#include "EditorSceneRenderer.h"
#include <WICTextureLoader.h>
#include <Mouse.h>
#include <algorithm>

using namespace DirectX;
using namespace DirectX::SimpleMath;

namespace
{
    RECT ProjectAABBToScreen(const Vector3& minBounds, const Vector3& maxBounds, const Matrix& view, const Matrix& proj,
                             float screenWidth, float screenHeight)
    {
        const Vector3 corners[8] = {
            Vector3(minBounds.x, minBounds.y, minBounds.z), Vector3(maxBounds.x, minBounds.y, minBounds.z),
            Vector3(minBounds.x, maxBounds.y, minBounds.z), Vector3(maxBounds.x, maxBounds.y, minBounds.z),
            Vector3(minBounds.x, minBounds.y, maxBounds.z), Vector3(maxBounds.x, minBounds.y, maxBounds.z),
            Vector3(minBounds.x, maxBounds.y, maxBounds.z), Vector3(maxBounds.x, maxBounds.y, maxBounds.z),
        };

        float minX = screenWidth, minY = screenHeight, maxX = 0.0f, maxY = 0.0f;
        const Matrix viewProj = view * proj;

        for (int i = 0; i < 8; ++i)
        {
            Vector4 clip = Vector4::Transform(Vector4(corners[i].x, corners[i].y, corners[i].z, 1.0f), viewProj);
            if (clip.w != 0.0f)
            {
                float screenX = ((clip.x / clip.w) + EditorStyleConstants::NDC_CENTER) *
                                EditorStyleConstants::SCREEN_CENTER_RATIO * screenWidth;
                float screenY = (EditorStyleConstants::NDC_CENTER - (clip.y / clip.w)) *
                                EditorStyleConstants::SCREEN_CENTER_RATIO * screenHeight;
                minX = (std::min)(minX, screenX);
                maxX = (std::max)(maxX, screenX);
                minY = (std::min)(minY, screenY);
                maxY = (std::max)(maxY, screenY);
            }
        }
        return RECT{static_cast<LONG>(minX), static_cast<LONG>(minY), static_cast<LONG>(maxX), static_cast<LONG>(maxY)};
    }
}

void EditorSceneRenderer::Initialize(ID3D11Device* device, ID3D11DeviceContext* context)
{
    m_primitiveBatch = std::make_unique<PrimitiveBatch<VertexPositionNormalTexture>>(context);

    m_effect = std::make_unique<BasicEffect>(device);
    m_effect->SetTextureEnabled(true);
    m_effect->SetVertexColorEnabled(false);
    m_effect->SetLightingEnabled(false);

    void const* shaderByteCode = nullptr;
    size_t byteCodeLength = 0;
    m_effect->GetVertexShaderBytecode(&shaderByteCode, &byteCodeLength);
    device->CreateInputLayout(VertexPositionNormalTexture::InputElements,
                              VertexPositionNormalTexture::InputElementCount, shaderByteCode, byteCodeLength,
                              m_inputLayout.ReleaseAndGetAddressOf());
}

void EditorSceneRenderer::DrawQuad()
{
    const VertexPositionNormalTexture v1(XMFLOAT3(-0.5f, 0.5f, 0.0f), XMFLOAT3(0, 0, -1), XMFLOAT2(0.0f, 0.0f));
    const VertexPositionNormalTexture v2(XMFLOAT3(0.5f, 0.5f, 0.0f), XMFLOAT3(0, 0, -1), XMFLOAT2(1.0f, 0.0f));
    const VertexPositionNormalTexture v3(XMFLOAT3(-0.5f, -0.5f, 0.0f), XMFLOAT3(0, 0, -1), XMFLOAT2(0.0f, 1.0f));
    const VertexPositionNormalTexture v4(XMFLOAT3(0.5f, -0.5f, 0.0f), XMFLOAT3(0, 0, -1), XMFLOAT2(1.0f, 1.0f));

    m_primitiveBatch->Begin();
    m_primitiveBatch->DrawTriangle(v1, v2, v3);
    m_primitiveBatch->DrawTriangle(v2, v4, v3);
    m_primitiveBatch->End();
}

Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> EditorSceneRenderer::GetOrLoadTexture(ID3D11Device* device,
                                                                                       const std::string& texName)
{
    auto it = m_textureCache.find(texName);
    if (it != m_textureCache.end())
        return it->second;

    std::wstring path1(texName.begin(), texName.end());
    path1 = L"Resources/Textures/" + path1;

    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> srv;
    HRESULT hr = DirectX::CreateWICTextureFromFile(device, path1.c_str(), nullptr, srv.GetAddressOf());
    if (FAILED(hr))
    {
        std::wstring path2(texName.begin(), texName.end());
        path2 = L"Resources/Models/" + path2;
        hr = DirectX::CreateWICTextureFromFile(device, path2.c_str(), nullptr, srv.GetAddressOf());
    }

    if (SUCCEEDED(hr))
    {
        m_textureCache[texName] = srv;
        return srv;
    }
    return nullptr;
}

void EditorSceneRenderer::UpdatePreviewInteraction(EditorState& state, float viewWidth, float viewHeight)
{
    for (const auto& obj : state.placedObjects)
    {
        std::string nameLower = obj.cmoFileName;
        std::transform(nameLower.begin(), nameLower.end(), nameLower.begin(), ::tolower);

        Vector3 minB = obj.position - (obj.scale * EditorConstants::AABB_HALF_SCALE);
        Vector3 maxB = obj.position + (obj.scale * EditorConstants::AABB_HALF_SCALE);

        if (obj.tag == "StartButton" || nameLower.find("start") != std::string::npos)
            m_startBtnRect = ProjectAABBToScreen(minB, maxB, state.activeView, state.activeProj, viewWidth, viewHeight);
        else if (obj.tag == "ExitButton" || nameLower.find("exit") != std::string::npos)
            m_exitBtnRect = ProjectAABBToScreen(minB, maxB, state.activeView, state.activeProj, viewWidth, viewHeight);
    }

    auto mouseState = DirectX::Mouse::Get().GetState();
    static DirectX::Mouse::ButtonStateTracker mouseTracker;
    mouseTracker.Update(mouseState);

    state.isStartHovered = (mouseState.x >= m_startBtnRect.left && mouseState.x <= m_startBtnRect.right &&
                            mouseState.y >= m_startBtnRect.top && mouseState.y <= m_startBtnRect.bottom);
    state.isExitHovered = (mouseState.x >= m_exitBtnRect.left && mouseState.x <= m_exitBtnRect.right &&
                           mouseState.y >= m_exitBtnRect.top && mouseState.y <= m_exitBtnRect.bottom);

    if (mouseTracker.leftButton == DirectX::Mouse::ButtonStateTracker::PRESSED)
    {
        if (state.isStartHovered)
            state.transitionToPlayScene = true;
        else if (state.isExitHovered)
            PostQuitMessage(0);
    }
}

void EditorSceneRenderer::RenderViewport(GameContext& gameContext, EditorState& state,
                                         const EditorCameraController& camera, GridField& field,
                                         DiceBattleGame& gameLogic, float viewWidth, float viewHeight, float workPosY)
{
    ID3D11Device* device = gameContext.deviceResources.GetD3DDevice();
    ID3D11DeviceContext* context = gameContext.deviceResources.GetD3DDeviceContext();
    float aspectRatio = viewWidth / viewHeight;

    D3D11_VIEWPORT vp = {0.0f, workPosY, viewWidth, viewHeight, 0.0f, 1.0f};
    context->RSSetViewports(1, &vp);

    Matrix rootWorld = Matrix::CreateRotationX(XMConvertToRadians(state.sceneRootRotation.x)) *
                       Matrix::CreateRotationY(XMConvertToRadians(state.sceneRootRotation.y)) *
                       Matrix::CreateRotationZ(XMConvertToRadians(state.sceneRootRotation.z)) *
                       Matrix::CreateTranslation(state.sceneRootPosition);

    Matrix perspectiveView = camera.GetPerspectiveView();
    Matrix perspectiveProj = camera.GetPerspectiveProj(aspectRatio);

    if (state.editorMode == EditorConstants::MODE_GRID)
    {
        field.Render(context, gameContext.commonStates, perspectiveView, perspectiveProj, -1, -1, -1, -1);
        gameLogic.Render(context, gameContext.commonStates, perspectiveView, perspectiveProj);
    }

    context->OMSetBlendState(gameContext.commonStates.Opaque(), nullptr, 0xFFFFFFFF);
    context->OMSetDepthStencilState(gameContext.commonStates.DepthDefault(), 0);

    for (const auto& obj : state.placedObjects)
    {
        if (!obj.model)
            continue;

        std::string tagLower = obj.tag;
        std::string nameLower = obj.cmoFileName;
        std::transform(tagLower.begin(), tagLower.end(), tagLower.begin(), ::tolower);
        std::transform(nameLower.begin(), nameLower.end(), nameLower.begin(), ::tolower);

        bool isSky = (tagLower.find("sky") != std::string::npos || nameLower.find("sky") != std::string::npos);
        Vector3 pos = isSky ? camera.GetPosition() : obj.position;

        context->RSSetState(isSky ? gameContext.commonStates.CullNone()
                                  : gameContext.commonStates.CullCounterClockwise());

        Matrix localWorld =
            Matrix::CreateScale(obj.scale) * Matrix::CreateRotationX(XMConvertToRadians(obj.rotation.x)) *
            Matrix::CreateRotationY(XMConvertToRadians(obj.rotation.y)) *
            Matrix::CreateRotationZ(XMConvertToRadians(obj.rotation.z)) * Matrix::CreateTranslation(pos);
        Matrix finalWorld = localWorld * rootWorld;

        for (auto& mesh : obj.model->meshes)
        {
            for (auto& part : mesh->meshParts)
            {
                if (auto effect = std::dynamic_pointer_cast<IEffectLights>(part->effect))
                    effect->EnableDefaultLighting();
            }
        }
        obj.model->Draw(context, gameContext.commonStates, finalWorld, perspectiveView, perspectiveProj);
    }

    context->ClearDepthStencilView(gameContext.deviceResources.GetDepthStencilView(), D3D11_CLEAR_DEPTH, 1.0f, 0);

    Matrix orthoView = Matrix::CreateLookAt(Vector3(0.0f, 0.0f, -10.0f), Vector3::Zero, Vector3::Up);
    float orthoHeight = EditorConstants::ORTHO_HEIGHT;
    Matrix orthoProj = Matrix::CreateOrthographic(orthoHeight * aspectRatio, orthoHeight, EditorConstants::NEAR_PLANE,
                                                  EditorConstants::FAR_PLANE);

    state.activeView = (state.editorMode == EditorConstants::MODE_SCENE_OBJECTS) ? orthoView : perspectiveView;
    state.activeProj = (state.editorMode == EditorConstants::MODE_SCENE_OBJECTS) ? orthoProj : perspectiveProj;

    context->OMSetBlendState(gameContext.commonStates.AlphaBlend(), nullptr, 0xFFFFFFFF);
    context->RSSetState(gameContext.commonStates.CullNone());
    context->OMSetDepthStencilState(gameContext.commonStates.DepthRead(), 0);

    for (size_t i = 0; i < state.placedObjects.size(); ++i)
    {
        const auto& obj = state.placedObjects[i];
        if (obj.model)
            continue;

        Matrix localWorld =
            Matrix::CreateScale(obj.scale) * Matrix::CreateRotationX(XMConvertToRadians(obj.rotation.x)) *
            Matrix::CreateRotationY(XMConvertToRadians(obj.rotation.y)) *
            Matrix::CreateRotationZ(XMConvertToRadians(obj.rotation.z)) * Matrix::CreateTranslation(obj.position);
        Matrix finalWorld = localWorld * rootWorld;

        if (auto tex = GetOrLoadTexture(device, obj.cmoFileName))
        {
            m_effect->SetTexture(tex.Get());
            m_effect->SetWorld(finalWorld);
            m_effect->SetView(orthoView);
            m_effect->SetProjection(orthoProj);

            if (state.isPlaying && ((obj.tag == "StartButton" && state.isStartHovered) ||
                                    (obj.tag == "ExitButton" && state.isExitHovered)))
            {
                m_effect->SetDiffuseColor(Vector4(1.4f, 1.4f, 1.4f, 1.0f));
            }
            else if (!state.isPlaying && static_cast<int>(i) == state.selectedIndex)
            {
                m_effect->SetDiffuseColor(Vector4(1.2f, 0.9f, 0.4f, 1.0f));
            }
            else
            {
                m_effect->SetDiffuseColor(Vector4(1.0f, 1.0f, 1.0f, 1.0f));
            }

            m_effect->Apply(context);
            context->IASetInputLayout(m_inputLayout.Get());
            DrawQuad();
        }
    }
}