//--------------------------------------------------------------------------------------
// File: TitleScene.cpp
// 作成者: 福井爽太
// 概要: タイトル画面シーン（シングル・マルチ・終了ボタンおよび背景演出の制御）クラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "TitleScene.h"
#include "Framework/SceneSerializer.h"
#include "Network/NetworkPackets.h"

#include <algorithm>
#include <cctype>

// タイトルシーンスタイル定数定義
namespace TitleStyleConstants
{
    constexpr const wchar_t* MODEL_DIR_WIDE = L"Resources/Models"; // CMOモデル検索ディレクトリ（ワイド）
    constexpr const char* MODEL_DIR_NARROW = "Resources/Models/";  // CMOモデル検索ディレクトリ（ナロー）
    constexpr const char* TEX_DIR_NARROW = "Resources/Textures/";  // テクスチャ検索ディレクトリ
    constexpr const char* TITLE_LAYOUT_JSON_PATH = "Resources/Data/title_scene.json"; // タイトル画面レイアウトJSONパス

    constexpr const char* TAG_SOLO_BUTTON = "SoloButton";   // ソロプレイボタン識別タグ
    constexpr const char* TAG_START_BUTTON = "StartButton"; // スタートボタン識別タグ
    constexpr const char* TAG_MULTI_BUTTON = "MultiButton"; // マルチプレイボタン識別タグ
    constexpr const char* TAG_EXIT_BUTTON = "ExitButton";   // ゲーム終了ボタン識別タグ

    constexpr float CAMERA_Z_POS = -10.0f;   // カメラのZ位置座標
    constexpr float HALF_SCALE = 0.5f;       // 中心位置算出係数
    constexpr int CLICK_PARTICLE_COUNT = 20; // クリック発生粒子数
    constexpr int AABB_CORNER_COUNT = 8;     // AABBの頂点数

    const DirectX::SimpleMath::Vector4 HOVER_COLOR_HIGHLIGHT(1.3f, 1.3f, 1.3f, 1.0f); // ホバー強調時カラー
    const DirectX::SimpleMath::Vector4 NORMAL_COLOR(1.0f, 1.0f, 1.0f, 1.0f);          // 通常時カラー
}

namespace
{
    // 文字列内のASCII大文字をすべて小文字に変換した新しい文字列を返すヘルパー関数
    // 引数 str: 変換元の文字列
    // 戻り値: 小文字化された文字列
    std::string ToLowerString(const std::string& str)
    {
        std::string result = str;
        std::transform(result.begin(), result.end(), result.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return result;
    }

    // 指定したスクリーン座標(x, y)が矩形領域(rect)の内側に含まれるかを判定するヘルパー関数
    // 引数 x: 判定X座標, y: 判定Y座標, rect: 判定対象の矩形
    // 戻り値: 矩形内であれば true
    bool IsPointInRect(LONG x, LONG y, const RECT& rect)
    {
        return (x >= rect.left && x <= rect.right && y >= rect.top && y <= rect.bottom);
    }

    // 3Dオブジェクトの軸平行境界ボックス（AABB）を投影しスクリーンの2D領域（RECT）に変換する内部ヘルパー関数
    // 引数 minBounds: AABB最小座標, maxBounds: AABB最大座標, view: ビュー行列, proj: プロジェクション行列,
    //      screenWidth: スクリーン幅(px), screenHeight: スクリーン高さ(px)
    // 戻り値: 投影後の2Dスクリーン矩形領域
    RECT ProjectAABBToScreen(const DirectX::SimpleMath::Vector3& minBounds,
                             const DirectX::SimpleMath::Vector3& maxBounds, const DirectX::SimpleMath::Matrix& view,
                             const DirectX::SimpleMath::Matrix& proj, float screenWidth, float screenHeight)
    {
        const DirectX::SimpleMath::Vector3 corners[TitleStyleConstants::AABB_CORNER_COUNT] = {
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

        for (int i = 0; i < TitleStyleConstants::AABB_CORNER_COUNT; ++i)
        {
            const DirectX::SimpleMath::Vector4 clip = DirectX::SimpleMath::Vector4::Transform(
                DirectX::SimpleMath::Vector4(corners[i].x, corners[i].y, corners[i].z, 1.0f), viewProj);
            if (clip.w != 0.0f)
            {
                const float ndcX = clip.x / clip.w;
                const float ndcY = clip.y / clip.w;

                const float screenX = (ndcX + 1.0f) * TitleStyleConstants::HALF_SCALE * screenWidth;
                const float screenY = (1.0f - ndcY) * TitleStyleConstants::HALF_SCALE * screenHeight;

                minX = (std::min)(minX, screenX);
                maxX = (std::max)(maxX, screenX);
                minY = (std::min)(minY, screenY);
                maxY = (std::max)(maxY, screenY);
            }
        }

        return RECT{static_cast<LONG>(minX), static_cast<LONG>(minY), static_cast<LONG>(maxX), static_cast<LONG>(maxY)};
    }
}

// タイトル画面レイアウトJSONを読み込み、3D背景モデルおよび2DUIボタン配置データを構築する
void TitleScene::LoadSceneObjects(ID3D11Device* device)
{
    SceneData loadedData = {};
    m_placedObjects.clear();

    if (!SceneSerializer::LoadFromJson(TitleStyleConstants::TITLE_LAYOUT_JSON_PATH, loadedData))
    {
        return;
    }

    for (const auto& objData : loadedData.objects)
    {
        PlacedObject newObj = {};
        newObj.cmoFileName = objData.modelName;
        newObj.tag = objData.tag;
        newObj.position = objData.position;
        newObj.rotation = objData.rotation;
        newObj.scale = objData.scale;

        const std::string fullPathStr = std::string(TitleStyleConstants::MODEL_DIR_NARROW) + objData.modelName;
        const std::wstring fullPath(fullPathStr.begin(), fullPathStr.end());

        try
        {
            newObj.model = DirectX::Model::CreateFromCMO(device, fullPath.c_str(), *m_fxFactory);
        }
        catch (...)
        {
        }

        m_placedObjects.push_back(std::move(newObj));
    }
}

// シーン進入時にタイトルBGM再生・描画バッチ/エフェクト・パーティクル・JSON配置データを初期化する
void TitleScene::OnEnter(GameContext& gameContext)
{
    SoundManager::GetInstance().PlayBGM(BGMType::Title, true);

    ID3D11Device* device = gameContext.deviceResources.GetD3DDevice();
    ID3D11DeviceContext* context = gameContext.deviceResources.GetD3DDeviceContext();

    m_fxFactory = std::make_unique<DirectX::EffectFactory>(device);
    m_fxFactory->SetDirectory(TitleStyleConstants::MODEL_DIR_WIDE);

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

    m_mouseTracker.Reset();

    m_particleManager.Initialize(device, context);
    m_particleManager.Clear();

    LoadSceneObjects(device);
}

// 単位サイズ（1x1）の板ポリゴン（クワッド）をPrimitiveBatchで2三角形として描画する
void TitleScene::DrawQuadWithPrimitiveBatch(ID3D11DeviceContext* context, const DirectX::SimpleMath::Matrix& world)
{
    (void)context;
    (void)world;
    const DirectX::VertexPositionNormalTexture v1(DirectX::XMFLOAT3(-0.5f, 0.5f, 0.0f),
                                                  DirectX::XMFLOAT3(0.0f, 0.0f, -1.0f), DirectX::XMFLOAT2(0.0f, 0.0f));
    const DirectX::VertexPositionNormalTexture v2(DirectX::XMFLOAT3(0.5f, 0.5f, 0.0f),
                                                  DirectX::XMFLOAT3(0.0f, 0.0f, -1.0f), DirectX::XMFLOAT2(1.0f, 0.0f));
    const DirectX::VertexPositionNormalTexture v3(DirectX::XMFLOAT3(-0.5f, -0.5f, 0.0f),
                                                  DirectX::XMFLOAT3(0.0f, 0.0f, -1.0f), DirectX::XMFLOAT2(0.0f, 1.0f));
    const DirectX::VertexPositionNormalTexture v4(DirectX::XMFLOAT3(0.5f, -0.5f, 0.0f),
                                                  DirectX::XMFLOAT3(0.0f, 0.0f, -1.0f), DirectX::XMFLOAT2(1.0f, 1.0f));

    m_primitiveBatch->Begin();
    m_primitiveBatch->DrawTriangle(v1, v2, v3);
    m_primitiveBatch->DrawTriangle(v2, v4, v3);
    m_primitiveBatch->End();
}

// テクスチャ名からSRVをキャッシュ検索し、未ロードの場合はTextures/ModelsディレクトリからWIC読み込みする
Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> TitleScene::GetOrLoadTexture(ID3D11Device* device,
                                                                              const std::string& texName)
{
    const auto it = m_textureCache.find(texName);
    if (it != m_textureCache.end())
    {
        return it->second;
    }

    const std::string texPathStr = std::string(TitleStyleConstants::TEX_DIR_NARROW) + texName;
    const std::wstring texPathWide(texPathStr.begin(), texPathStr.end());

    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> srv = nullptr;
    HRESULT hr = DirectX::CreateWICTextureFromFile(device, texPathWide.c_str(), nullptr, srv.GetAddressOf());

    if (FAILED(hr))
    {
        const std::string modelPathStr = std::string(TitleStyleConstants::MODEL_DIR_NARROW) + texName;
        const std::wstring modelPathWide(modelPathStr.begin(), modelPathStr.end());
        hr = DirectX::CreateWICTextureFromFile(device, modelPathWide.c_str(), nullptr, srv.GetAddressOf());
    }

    if (SUCCEEDED(hr))
    {
        m_textureCache[texName] = srv;
        return srv;
    }

    return nullptr;
}

// ソロ・マルチ・終了各ボタンのAABBをスクリーン領域へ投影し、現在のマウス座標とのホバー状態を更新する
void TitleScene::UpdateButtonStates(const DirectX::Mouse::State& mouseState, const DirectX::SimpleMath::Matrix& view,
                                    const DirectX::SimpleMath::Matrix& projection, float screenWidth,
                                    float screenHeight)
{
    for (const auto& obj : m_placedObjects)
    {
        const std::string nameLower = ToLowerString(obj.cmoFileName);
        const DirectX::SimpleMath::Vector3 minB = obj.position - (obj.scale * TitleStyleConstants::HALF_SCALE);
        const DirectX::SimpleMath::Vector3 maxB = obj.position + (obj.scale * TitleStyleConstants::HALF_SCALE);

        if (obj.tag == TitleStyleConstants::TAG_SOLO_BUTTON || obj.tag == TitleStyleConstants::TAG_START_BUTTON ||
            nameLower.find("solo") != std::string::npos || nameLower.find("start") != std::string::npos)
        {
            m_soloBtnRect = ProjectAABBToScreen(minB, maxB, view, projection, screenWidth, screenHeight);
        }
        else if (obj.tag == TitleStyleConstants::TAG_MULTI_BUTTON || nameLower.find("multi") != std::string::npos)
        {
            m_multiBtnRect = ProjectAABBToScreen(minB, maxB, view, projection, screenWidth, screenHeight);
        }
        else if (obj.tag == TitleStyleConstants::TAG_EXIT_BUTTON || nameLower.find("exit") != std::string::npos)
        {
            m_exitBtnRect = ProjectAABBToScreen(minB, maxB, view, projection, screenWidth, screenHeight);
        }
    }

    m_isSoloHovered = IsPointInRect(mouseState.x, mouseState.y, m_soloBtnRect);
    m_isMultiHovered = IsPointInRect(mouseState.x, mouseState.y, m_multiBtnRect);
    m_isExitHovered = IsPointInRect(mouseState.x, mouseState.y, m_exitBtnRect);
}

// マウス左クリック時にクリックパーティクルを生成し、ソロ遷移・ロビー遷移・アプリ終了を実行する
void TitleScene::HandleMouseClick(Imase::ISceneController<SceneId>& sceneController, GameContext& gameContext,
                                  const DirectX::Mouse::State& mouseState)
{
    if (m_mouseTracker.leftButton != DirectX::Mouse::ButtonStateTracker::PRESSED)
    {
        return;
    }

    m_particleManager.SpawnClickParticles(static_cast<float>(mouseState.x), static_cast<float>(mouseState.y),
                                          TitleStyleConstants::CLICK_PARTICLE_COUNT);

    if (m_isSoloHovered)
    {
        gameContext.networkManager.Shutdown();
        sceneController.RequestSwitch(SceneId::SelectScene);
    }
    else if (m_isMultiHovered)
    {
        sceneController.RequestSwitch(SceneId::LobbyScene);
    }
    else if (m_isExitHovered)
    {
        PostQuitMessage(0);
    }
}

// サウンド更新・パーティクル更新・デバッグ/PV用ショートカットキー・マウスボタン判定を毎フレーム更新する
void TitleScene::Update(Imase::ISceneController<SceneId>& sceneController, GameContext& gameContext)
{
    const float dt = static_cast<float>(gameContext.timer.GetElapsedSeconds());
    SoundManager::GetInstance().Update();

    m_particleManager.Update(dt);

    // ビデオ用
    if (DirectX::Keyboard::Get().GetState().IsKeyDown(DirectX::Keyboard::Keys::F9))
    {
        sceneController.RequestSwitch(SceneId::TrailerIntroScene);
        return;
    }

    const auto kbState = DirectX::Keyboard::Get().GetState();
    if (kbState.IsKeyDown(DirectX::Keyboard::Keys::Tab) && kbState.IsKeyDown(DirectX::Keyboard::Keys::E))
    {
        sceneController.RequestSwitch(SceneId::EditorScene);
        return;
    }

    const RECT outputSize = gameContext.deviceResources.GetOutputSize();
    const float screenWidth = static_cast<float>(outputSize.right - outputSize.left);
    const float screenHeight = static_cast<float>(outputSize.bottom - outputSize.top);
    const float aspectRatio = (screenHeight > 0.0f) ? (screenWidth / screenHeight) : (16.0f / 9.0f);

    const DirectX::SimpleMath::Matrix view = DirectX::SimpleMath::Matrix::CreateLookAt(
        DirectX::SimpleMath::Vector3(0.0f, 0.0f, TitleStyleConstants::CAMERA_Z_POS), DirectX::SimpleMath::Vector3::Zero,
        DirectX::SimpleMath::Vector3::Up);
    const float orthoHeight = TitleConstants::ORTHO_HEIGHT;
    const float orthoWidth = orthoHeight * aspectRatio;
    const DirectX::SimpleMath::Matrix projection = DirectX::SimpleMath::Matrix::CreateOrthographic(
        orthoWidth, orthoHeight, TitleConstants::CAMERA_NEAR_Z, TitleConstants::CAMERA_FAR_Z);

    const auto mouseState = DirectX::Mouse::Get().GetState();
    m_mouseTracker.Update(mouseState);

    UpdateButtonStates(mouseState, view, projection, screenWidth, screenHeight);
    HandleMouseClick(sceneController, gameContext, mouseState);
}

// 配置リスト内の3Dモデル（スカイボックスはカメラ追従＋両面描画、通常オブジェクトは背面カリング）を描画する
void TitleScene::Render3DObjects(ID3D11DeviceContext* context, DirectX::CommonStates& states,
                                 const DirectX::SimpleMath::Vector3& cameraPos, const DirectX::SimpleMath::Matrix& view,
                                 const DirectX::SimpleMath::Matrix& proj) const
{
    for (const auto& obj : m_placedObjects)
    {
        if (!obj.model)
        {
            continue;
        }

        const std::string tagLower = ToLowerString(obj.tag);
        const std::string nameLower = ToLowerString(obj.cmoFileName);
        const bool isSky = (tagLower.find("sky") != std::string::npos || nameLower.find("sky") != std::string::npos);

        const DirectX::SimpleMath::Vector3 translation = isSky ? cameraPos : obj.position;
        const DirectX::SimpleMath::Matrix localWorld =
            DirectX::SimpleMath::Matrix::CreateScale(obj.scale) *
            DirectX::SimpleMath::Matrix::CreateRotationX(DirectX::XMConvertToRadians(obj.rotation.x)) *
            DirectX::SimpleMath::Matrix::CreateRotationY(DirectX::XMConvertToRadians(obj.rotation.y)) *
            DirectX::SimpleMath::Matrix::CreateRotationZ(DirectX::XMConvertToRadians(obj.rotation.z)) *
            DirectX::SimpleMath::Matrix::CreateTranslation(translation);

        context->RSSetState(isSky ? states.CullNone() : states.CullCounterClockwise());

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

        obj.model->Draw(context, states, localWorld, view, proj);
    }
}

// 正射影空間に配置された2DUIボタン（ソロ・マルチ・終了）をホバーハイライト色付きで板ポリゴン描画する
void TitleScene::Render2DUIButtons(ID3D11Device* device, ID3D11DeviceContext* context,
                                   const DirectX::SimpleMath::Matrix& orthoView,
                                   const DirectX::SimpleMath::Matrix& orthoProj)
{
    for (const auto& obj : m_placedObjects)
    {
        if (obj.model)
        {
            continue;
        }

        const std::string tagLower = ToLowerString(obj.tag);
        const std::string nameLower = ToLowerString(obj.cmoFileName);

        const DirectX::SimpleMath::Matrix localWorld =
            DirectX::SimpleMath::Matrix::CreateScale(obj.scale) *
            DirectX::SimpleMath::Matrix::CreateRotationX(DirectX::XMConvertToRadians(obj.rotation.x)) *
            DirectX::SimpleMath::Matrix::CreateRotationY(DirectX::XMConvertToRadians(obj.rotation.y)) *
            DirectX::SimpleMath::Matrix::CreateRotationZ(DirectX::XMConvertToRadians(obj.rotation.z)) *
            DirectX::SimpleMath::Matrix::CreateTranslation(obj.position);

        const auto tex = GetOrLoadTexture(device, obj.cmoFileName);
        if (tex)
        {
            m_effect->SetTexture(tex.Get());
            m_effect->SetWorld(localWorld);
            m_effect->SetView(orthoView);
            m_effect->SetProjection(orthoProj);

            const bool isSolo =
                (tagLower.find("solo") != std::string::npos || nameLower.find("solo") != std::string::npos ||
                 tagLower.find("start") != std::string::npos);
            const bool isMulti =
                (tagLower.find("multi") != std::string::npos || nameLower.find("multi") != std::string::npos);
            const bool isExit =
                (tagLower.find("exit") != std::string::npos || nameLower.find("exit") != std::string::npos);

            if ((isSolo && m_isSoloHovered) || (isMulti && m_isMultiHovered) || (isExit && m_isExitHovered))
            {
                m_effect->SetDiffuseColor(TitleStyleConstants::HOVER_COLOR_HIGHLIGHT);
            }
            else
            {
                m_effect->SetDiffuseColor(TitleStyleConstants::NORMAL_COLOR);
            }

            m_effect->Apply(context);
            context->IASetInputLayout(m_inputLayout.Get());

            DrawQuadWithPrimitiveBatch(context, localWorld);
        }
    }
}

// 3D背景オブジェクト・正射影2DUIボタン・クリックパーティクル・デバッグオーバーレイを順に描画する
void TitleScene::Render(GameContext& gameContext)
{
    ID3D11Device* device = gameContext.deviceResources.GetD3DDevice();
    ID3D11DeviceContext* context = gameContext.deviceResources.GetD3DDeviceContext();

    const RECT outputSize = gameContext.deviceResources.GetOutputSize();
    const float screenWidth = static_cast<float>(outputSize.right - outputSize.left);
    const float screenHeight = static_cast<float>(outputSize.bottom - outputSize.top);
    const float aspectRatio = (screenHeight > 0.0f) ? (screenWidth / screenHeight) : (16.0f / 9.0f);

    const DirectX::SimpleMath::Vector3 cameraPos(0.0f, 0.0f, TitleStyleConstants::CAMERA_Z_POS);
    const DirectX::SimpleMath::Matrix perspectiveView = DirectX::SimpleMath::Matrix::CreateLookAt(
        cameraPos, DirectX::SimpleMath::Vector3::Zero, DirectX::SimpleMath::Vector3::Up);
    const DirectX::SimpleMath::Matrix perspectiveProj = DirectX::SimpleMath::Matrix::CreatePerspectiveFieldOfView(
        DirectX::XMConvertToRadians(TitleConstants::DEFAULT_FOV_DEGREE), aspectRatio, TitleConstants::CAMERA_NEAR_Z,
        TitleConstants::CAMERA_FAR_Z);

    context->OMSetBlendState(gameContext.commonStates.Opaque(), nullptr, 0xFFFFFFFF);
    context->OMSetDepthStencilState(gameContext.commonStates.DepthDefault(), 0);

    Render3DObjects(context, gameContext.commonStates, cameraPos, perspectiveView, perspectiveProj);

    context->ClearDepthStencilView(gameContext.deviceResources.GetDepthStencilView(), D3D11_CLEAR_DEPTH, 1.0f, 0);

    const DirectX::SimpleMath::Matrix orthoView = DirectX::SimpleMath::Matrix::CreateLookAt(
        cameraPos, DirectX::SimpleMath::Vector3::Zero, DirectX::SimpleMath::Vector3::Up);
    const float orthoHeight = TitleConstants::ORTHO_HEIGHT;
    const float orthoWidth = orthoHeight * aspectRatio;
    const DirectX::SimpleMath::Matrix orthoProj = DirectX::SimpleMath::Matrix::CreateOrthographic(
        orthoWidth, orthoHeight, TitleConstants::CAMERA_NEAR_Z, TitleConstants::CAMERA_FAR_Z);

    context->OMSetBlendState(gameContext.commonStates.AlphaBlend(), nullptr, 0xFFFFFFFF);
    context->RSSetState(gameContext.commonStates.CullNone());
    context->OMSetDepthStencilState(gameContext.commonStates.DepthRead(), 0);

    Render2DUIButtons(device, context, orthoView, orthoProj);

    m_particleManager.Render(context, screenWidth, screenHeight, gameContext.commonStates);

    context->OMSetBlendState(gameContext.commonStates.Opaque(), nullptr, 0xFFFFFFFF);
    context->OMSetDepthStencilState(gameContext.commonStates.DepthDefault(), 0);
    context->RSSetState(gameContext.commonStates.CullCounterClockwise());

    Imase::DebugRenderer& debugRenderer = gameContext.debugRenderer;
    debugRenderer.Render(context, &gameContext.commonStates);
}