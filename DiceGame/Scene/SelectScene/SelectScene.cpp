//--------------------------------------------------------------------------------------
// File: SelectScene.cpp
// 作成者: 福井爽太
// 概要: ゲームモード選択画面（オリジナルモード／アドバンスモードおよびルール説明パネル）のシーンクラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "SelectScene.h"
#include "Framework/SceneSerializer.h"
#include "Network/NetworkPackets.h"

#include <algorithm>
#include <cctype>

// モード選択シーン描画スタイル定数定義（マクロ衝突回避のため SELECT_COLOR_ に変更）
namespace SelectStyleConstants
{
    constexpr const wchar_t* MODEL_DIR_WIDE = L"Resources/Models"; // CMOモデル格納ディレクトリ（ワイド）
    constexpr const char* MODEL_DIR_NARROW = "Resources/Models/";  // CMOモデル格納ディレクトリ（ナロー）
    constexpr const char* TEX_DIR_NARROW = "Resources/Textures/";  // テクスチャ格納ディレクトリ
    constexpr const char* SELECT_LAYOUT_JSON_PATH =
        "Resources/Data/select_scene.json"; // セレクト画面レイアウトJSONパス

    constexpr const wchar_t* GIF_ROLL_PATH = L"Resources/Textures/Roll.gif";  // ルール解説GIF1（サイコロ振り）パス
    constexpr const wchar_t* GIF_MOVE_PATH = L"Resources/Textures/Move.gif";  // ルール解説GIF2（コマ移動）パス
    constexpr const wchar_t* GIF_CLASH_PATH = L"Resources/Textures/Kill.gif"; // ルール解説GIF3（撃破）パス
    constexpr const char* TEX_LEFT_ARROW = "Left.png";                        // 左ページ送り矢印テクスチャ名
    constexpr const char* TEX_RIGHT_ARROW = "Right.png";                      // 右ページ送り矢印テクスチャ名

    constexpr uint8_t MODE_PACKET_ORIGINAL = 0; // オリジナルモード通信識別値
    constexpr uint8_t MODE_PACKET_ADVANCE = 1;  // アドバンスモード通信識別値

    constexpr int GUIDE_PAGE_ROLL = 0;  // ガイド1ページ目：サイコロ振り
    constexpr int GUIDE_PAGE_MOVE = 1;  // ガイド2ページ目：コマ移動
    constexpr int GUIDE_PAGE_CLASH = 2; // ガイド3ページ目：撃破

    constexpr float NORMAL_SCALE = 1.0f;       // 通常時ボタン倍率
    constexpr float HOVER_SCALE_NORMAL = 1.1f; // 通常ボタンホバー時スケール
    constexpr float HOVER_SCALE_ARROW = 1.25f; // 矢印ボタンホバー時スケール
    constexpr float HALF_SCALE = 0.5f;         // 中心位置算出係数
    constexpr float CAMERA_Z_POS = -10.0f;     // カメラのZ位置座標
    constexpr int CLICK_PARTICLE_COUNT = 20;   // クリック発生粒子数

    const DirectX::SimpleMath::Vector3 LEFT_ARROW_POS(-4.5f, -0.2f, 0.0f); // 左矢印ワールド座標
    const DirectX::SimpleMath::Vector3 RIGHT_ARROW_POS(4.5f, -0.2f, 0.0f); // 右矢印ワールド座標
    const DirectX::SimpleMath::Vector3 ARROW_SCALE(1.3f, 1.3f, 1.0f);      // 矢印描画スケール
    const DirectX::SimpleMath::Vector3 GIF_PANEL_SCALE(-7.2f, 4.2f, 1.0f); // GIF表示枠スケール
    const DirectX::SimpleMath::Vector3 GIF_PANEL_POS(0.0f, -0.2f, 0.0f);   // GIF表示枠位置

    // Windows API マクロとの衝突を避けるため COLOR_ から SELECT_COLOR_ へ変更
    const DirectX::SimpleMath::Vector4 SELECT_COLOR_DIMMED(0.4f, 0.4f, 0.4f, 1.0f);    // 非表示/暗転時カラー
    const DirectX::SimpleMath::Vector4 SELECT_COLOR_HIGHLIGHT(1.4f, 1.4f, 1.4f, 1.0f); // ホバー強調時カラー
    const DirectX::SimpleMath::Vector4 SELECT_COLOR_NORMAL(1.0f, 1.0f, 1.0f, 1.0f);    // 通常時カラー

    constexpr float TEXT_TITLE_X_OFFSET_STEP1 = 110.0f; // STEP 1 タイトルテキストXオフセット
    constexpr float TEXT_TITLE_X_OFFSET_STEP2 = 95.0f;  // STEP 2 タイトルテキストXオフセット
    constexpr float TEXT_TITLE_X_OFFSET_STEP3 = 95.0f;  // STEP 3 タイトルテキストXオフセット
    constexpr float TEXT_TITLE_Y_RATIO = 0.08f;         // タイトルテキスト表示Y比率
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

    // 正射影（Ortho）空間座標を画面座標系の矩形（RECT）へ変換する内部関数
    // 引数 pos: オブジェクト中心座標, scale: オブジェクトスケール, orthoWidth: 正射影幅, orthoHeight: 正射影高さ,
    //      screenWidth: スクリーン幅(px), screenHeight: スクリーン高さ(px)
    // 戻り値: スクリーン座標系でのヒット判定矩形
    RECT ConvertOrthoToScreenRect(const DirectX::SimpleMath::Vector3& pos, const DirectX::SimpleMath::Vector3& scale,
                                  float orthoWidth, float orthoHeight, float screenWidth, float screenHeight)
    {
        const float leftW = pos.x - (scale.x * SelectStyleConstants::HALF_SCALE);
        const float rightW = pos.x + (scale.x * SelectStyleConstants::HALF_SCALE);
        const float topW = pos.y + (scale.y * SelectStyleConstants::HALF_SCALE);
        const float bottomW = pos.y - (scale.y * SelectStyleConstants::HALF_SCALE);

        const float x1 = (SelectStyleConstants::HALF_SCALE - leftW / orthoWidth) * screenWidth;
        const float x2 = (SelectStyleConstants::HALF_SCALE - rightW / orthoWidth) * screenWidth;
        const float y1 = (SelectStyleConstants::HALF_SCALE - topW / orthoHeight) * screenHeight;
        const float y2 = (SelectStyleConstants::HALF_SCALE - bottomW / orthoHeight) * screenHeight;

        const LONG minX = static_cast<LONG>((std::min)(x1, x2));
        const LONG maxX = static_cast<LONG>((std::max)(x1, x2));
        const LONG minY = static_cast<LONG>((std::min)(y1, y2));
        const LONG maxY = static_cast<LONG>((std::max)(y1, y2));

        return RECT{minX, minY, maxX, maxY};
    }

    // 指定したスクリーン座標(x, y)が矩形領域(rect)の内側に含まれるかを判定するヘルパー関数
    // 引数 x: 判定X座標, y: 判定Y座標, rect: 判定対象の矩形
    // 戻り値: 矩形内であれば true
    bool IsPointInRect(LONG x, LONG y, const RECT& rect)
    {
        return (x >= rect.left && x <= rect.right && y >= rect.top && y <= rect.bottom);
    }
}

// セレクト画面レイアウトJSONを読み込み、3D背景モデルおよび2Dボタン配置データを構築する
void SelectScene::LoadSceneObjects(ID3D11Device* device)
{
    SceneData loadedData = {};
    m_placedObjects.clear();

    if (!SceneSerializer::LoadFromJson(SelectStyleConstants::SELECT_LAYOUT_JSON_PATH, loadedData))
    {
        return;
    }

    for (const auto& objData : loadedData.objects)
    {
        const std::string tagLower = ToLowerString(objData.tag);
        if (tagLower == "gif_roll" || tagLower == "gif_move" || tagLower == "gif_clash" || tagLower == "roll" ||
            tagLower == "move" || tagLower == "clash" || tagLower == "kill")
        {
            continue;
        }

        PlacedObject newObj = {};
        newObj.cmoFileName = objData.modelName;
        newObj.tag = objData.tag;
        newObj.position = objData.position;
        newObj.rotation = objData.rotation;
        newObj.scale = objData.scale;

        const std::string fullPathStr = std::string(SelectStyleConstants::MODEL_DIR_NARROW) + objData.modelName;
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

// シーン進入時にBGM再生・描画バッチ/エフェクト・GIF解説アニメ・UIテクスチャ・JSON配置データを初期化する
void SelectScene::OnEnter(GameContext& gameContext)
{
    SoundManager::GetInstance().PlayBGM(BGMType::Select);

    ID3D11Device* device = gameContext.deviceResources.GetD3DDevice();
    ID3D11DeviceContext* context = gameContext.deviceResources.GetD3DDeviceContext();

    m_fxFactory = std::make_unique<DirectX::EffectFactory>(device);
    m_fxFactory->SetDirectory(SelectStyleConstants::MODEL_DIR_WIDE);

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

    m_gifRoll.LoadFromFile(device, SelectStyleConstants::GIF_ROLL_PATH);
    m_gifMove.LoadFromFile(device, SelectStyleConstants::GIF_MOVE_PATH);
    m_gifClash.LoadFromFile(device, SelectStyleConstants::GIF_CLASH_PATH);

    GetOrLoadTexture(device, SelectStyleConstants::TEX_LEFT_ARROW);
    GetOrLoadTexture(device, SelectStyleConstants::TEX_RIGHT_ARROW);

    m_showRulePanel = false;
    m_currentGuidePage = SelectStyleConstants::GUIDE_PAGE_ROLL;

    LoadSceneObjects(device);
}

// 単位サイズ（1x1）の板ポリゴン（クワッド）をPrimitiveBatchで2三角形として描画する
void SelectScene::DrawQuadWithPrimitiveBatch(ID3D11DeviceContext* context)
{
    (void)context;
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
Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> SelectScene::GetOrLoadTexture(ID3D11Device* device,
                                                                               const std::string& texName)
{
    const auto it = m_textureCache.find(texName);
    if (it != m_textureCache.end())
    {
        return it->second;
    }

    const std::string texPathStr = std::string(SelectStyleConstants::TEX_DIR_NARROW) + texName;
    const std::wstring texPathWide(texPathStr.begin(), texPathStr.end());

    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> srv = nullptr;
    HRESULT hr = DirectX::CreateWICTextureFromFile(device, texPathWide.c_str(), nullptr, srv.GetAddressOf());

    if (FAILED(hr))
    {
        const std::string modelPathStr = std::string(SelectStyleConstants::MODEL_DIR_NARROW) + texName;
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

// オンライン接続中に相手側からのモード選択パケット（CS_SelectMode）を受信した場合、対応するゲームシーンへ遷移する
bool SelectScene::ProcessNetworkPackets(Imase::ISceneController<SceneId>& sceneController, GameContext& gameContext)
{
    if (!gameContext.networkManager.IsConnected())
    {
        return false;
    }

    std::vector<uint8_t> packet = {};
    while (gameContext.networkManager.PopPacket(packet))
    {
        if (packet.size() < sizeof(PacketHeader))
        {
            continue;
        }

        const auto* header = reinterpret_cast<const PacketHeader*>(packet.data());
        if (header->type == PacketType::CS_SelectMode && packet.size() >= sizeof(MsgSelectMode))
        {
            const auto* msg = reinterpret_cast<const MsgSelectMode*>(packet.data());
            if (msg->mode == SelectStyleConstants::MODE_PACKET_ORIGINAL)
            {
                gameContext.selectedMode = GameMode::Original;
                sceneController.RequestSwitch(SceneId::OriginalGamePlayScene);
            }
            else
            {
                gameContext.selectedMode = GameMode::Advance;
                sceneController.RequestSwitch(SceneId::AdvanceGamePlayScene);
            }
            return true;
        }
    }
    return false;
}

// 各モードボタン・ルールボタン・左右矢印ボタンのスクリーン矩形を算出し、現在のマウス座標とのホバー状態を更新する
void SelectScene::UpdateButtonStates(const DirectX::Mouse::State& mouseState, float orthoWidth, float orthoHeight,
                                     float screenWidth, float screenHeight)
{
    for (const auto& obj : m_placedObjects)
    {
        const std::string tagLower = ToLowerString(obj.tag);
        const std::string nameLower = ToLowerString(obj.cmoFileName);

        if (tagLower == "originalbutton" || tagLower == "original" || nameLower.find("original") != std::string::npos)
        {
            m_originalBtnRect =
                ConvertOrthoToScreenRect(obj.position, obj.scale, orthoWidth, orthoHeight, screenWidth, screenHeight);
        }
        else if (tagLower == "advancebutton" || tagLower == "advance" || nameLower.find("advance") != std::string::npos)
        {
            m_advanceBtnRect =
                ConvertOrthoToScreenRect(obj.position, obj.scale, orthoWidth, orthoHeight, screenWidth, screenHeight);
        }
        else if (tagLower == "guide" || tagLower == "rule" || nameLower.find("guide") != std::string::npos ||
                 nameLower.find("rule") != std::string::npos)
        {
            m_ruleBtnRect =
                ConvertOrthoToScreenRect(obj.position, obj.scale, orthoWidth, orthoHeight, screenWidth, screenHeight);
        }
    }

    m_prevArrowRect = ConvertOrthoToScreenRect(SelectStyleConstants::LEFT_ARROW_POS, SelectStyleConstants::ARROW_SCALE,
                                               orthoWidth, orthoHeight, screenWidth, screenHeight);
    m_nextArrowRect = ConvertOrthoToScreenRect(SelectStyleConstants::RIGHT_ARROW_POS, SelectStyleConstants::ARROW_SCALE,
                                               orthoWidth, orthoHeight, screenWidth, screenHeight);

    m_isOriginalHovered = IsPointInRect(mouseState.x, mouseState.y, m_originalBtnRect);
    m_isAdvanceHovered = IsPointInRect(mouseState.x, mouseState.y, m_advanceBtnRect);
    m_isRuleBtnHovered = IsPointInRect(mouseState.x, mouseState.y, m_ruleBtnRect);
    m_isPrevHovered = IsPointInRect(mouseState.x, mouseState.y, m_prevArrowRect);
    m_isNextHovered = IsPointInRect(mouseState.x, mouseState.y, m_nextArrowRect);
}

// マウス左クリック時のクリックパーティクル生成、ルール表示トグル、ガイドページ送り、ゲームモード決定・遷移を処理する
void SelectScene::HandleMouseClick(Imase::ISceneController<SceneId>& sceneController, GameContext& gameContext,
                                   const DirectX::Mouse::State& mouseState)
{
    if (m_mouseTracker.leftButton != DirectX::Mouse::ButtonStateTracker::PRESSED)
    {
        return;
    }

    m_particleManager.SpawnClickParticles(static_cast<float>(mouseState.x), static_cast<float>(mouseState.y),
                                          SelectStyleConstants::CLICK_PARTICLE_COUNT);

    if (m_isRuleBtnHovered)
    {
        m_showRulePanel = !m_showRulePanel;
        return;
    }

    if (m_showRulePanel)
    {
        if (m_isPrevHovered)
        {
            m_currentGuidePage = (m_currentGuidePage + 1) % SelectConstants::TOTAL_GUIDE_PAGES;
        }
        else if (m_isNextHovered)
        {
            m_currentGuidePage =
                (m_currentGuidePage + (SelectConstants::TOTAL_GUIDE_PAGES - 1)) % SelectConstants::TOTAL_GUIDE_PAGES;
        }
        return;
    }

    auto SendModePacket = [&](uint8_t modeVal)
    {
        if (gameContext.networkManager.IsConnected() &&
            gameContext.networkManager.GetMode() == NetworkManager::Mode::Host)
        {
            MsgSelectMode msg = {};
            msg.header.size = sizeof(MsgSelectMode);
            msg.header.type = PacketType::CS_SelectMode;
            msg.mode = modeVal;
            gameContext.networkManager.SendPacket(&msg, sizeof(msg));
        }
    };

    if (m_isOriginalHovered)
    {
        SendModePacket(SelectStyleConstants::MODE_PACKET_ORIGINAL);
        gameContext.selectedMode = GameMode::Original;
        sceneController.RequestSwitch(SceneId::OriginalGamePlayScene);
    }
    else if (m_isAdvanceHovered)
    {
        SendModePacket(SelectStyleConstants::MODE_PACKET_ADVANCE);
        gameContext.selectedMode = GameMode::Advance;
        sceneController.RequestSwitch(SceneId::AdvanceGamePlayScene);
    }
}

// パーティクル更新・ネットワークパケット同期・ショートカット遷移・ガイドGIFアニメ・マウス判定を毎フレーム更新する
void SelectScene::Update(Imase::ISceneController<SceneId>& sceneController, GameContext& gameContext)
{
    const float dt = static_cast<float>(gameContext.timer.GetElapsedSeconds());

    m_particleManager.Update(dt);

    if (ProcessNetworkPackets(sceneController, gameContext))
    {
        return;
    }

    const auto kbState = DirectX::Keyboard::Get().GetState();
    if (kbState.IsKeyDown(DirectX::Keyboard::Keys::Tab) && kbState.IsKeyDown(DirectX::Keyboard::Keys::E))
    {
        sceneController.RequestSwitch(SceneId::EditorScene);
        return;
    }

    if (m_showRulePanel)
    {
        if (m_currentGuidePage == SelectStyleConstants::GUIDE_PAGE_ROLL)
        {
            m_gifRoll.Update(dt);
        }
        else if (m_currentGuidePage == SelectStyleConstants::GUIDE_PAGE_MOVE)
        {
            m_gifMove.Update(dt);
        }
        else if (m_currentGuidePage == SelectStyleConstants::GUIDE_PAGE_CLASH)
        {
            m_gifClash.Update(dt);
        }
    }

    const RECT outputSize = gameContext.deviceResources.GetOutputSize();
    const float screenWidth = static_cast<float>(outputSize.right - outputSize.left);
    const float screenHeight = static_cast<float>(outputSize.bottom - outputSize.top);
    const float aspectRatio = (screenHeight > 0.0f) ? (screenWidth / screenHeight) : (16.0f / 9.0f);

    const float orthoHeight = SelectConstants::ORTHO_HEIGHT;
    const float orthoWidth = orthoHeight * aspectRatio;

    const auto mouseState = DirectX::Mouse::Get().GetState();
    m_mouseTracker.Update(mouseState);

    UpdateButtonStates(mouseState, orthoWidth, orthoHeight, screenWidth, screenHeight);
    HandleMouseClick(sceneController, gameContext, mouseState);
}

// 配置リスト内の3Dモデル（スカイボックスはカメラ追従＋両面描画、通常オブジェクトは背面カリング）を描画する
void SelectScene::Render3DObjects(ID3D11DeviceContext* context, DirectX::CommonStates& states,
                                  const DirectX::SimpleMath::Vector3& cameraPos,
                                  const DirectX::SimpleMath::Matrix& view,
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

// 正射影空間に配置された2DUIボタン（オリジナル・アドバンス・ルール）をホバー拡大・暗転色付きで描画する
void SelectScene::Render2DUIButtons(ID3D11Device* device, ID3D11DeviceContext* context,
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

        const bool isOriginal =
            (tagLower.find("original") != std::string::npos || nameLower.find("original") != std::string::npos);
        const bool isAdvance =
            (tagLower.find("advance") != std::string::npos || nameLower.find("advance") != std::string::npos);
        const bool isGuide =
            (tagLower.find("guide") != std::string::npos || tagLower.find("rule") != std::string::npos ||
             nameLower.find("guide") != std::string::npos || nameLower.find("rule") != std::string::npos);

        const bool isHovered =
            (isOriginal && m_isOriginalHovered) || (isAdvance && m_isAdvanceHovered) || (isGuide && m_isRuleBtnHovered);
        const float scaleMul =
            isHovered ? SelectStyleConstants::HOVER_SCALE_NORMAL : SelectStyleConstants::NORMAL_SCALE;

        const DirectX::SimpleMath::Matrix localWorld =
            DirectX::SimpleMath::Matrix::CreateScale(obj.scale * scaleMul) *
            DirectX::SimpleMath::Matrix::CreateRotationX(DirectX::XMConvertToRadians(obj.rotation.x)) *
            DirectX::SimpleMath::Matrix::CreateRotationY(DirectX::XMConvertToRadians(obj.rotation.y)) *
            DirectX::SimpleMath::Matrix::CreateRotationZ(DirectX::XMConvertToRadians(obj.rotation.z)) *
            DirectX::SimpleMath::Matrix::CreateTranslation(obj.position);

        const auto texRef = GetOrLoadTexture(device, obj.cmoFileName);
        if (texRef)
        {
            m_effect->SetTexture(texRef.Get());
            m_effect->SetWorld(localWorld);
            m_effect->SetView(orthoView);
            m_effect->SetProjection(orthoProj);

            if (m_showRulePanel)
            {
                m_effect->SetDiffuseColor(SelectStyleConstants::SELECT_COLOR_DIMMED);
            }
            else if (isHovered)
            {
                m_effect->SetDiffuseColor(SelectStyleConstants::SELECT_COLOR_HIGHLIGHT);
            }
            else
            {
                m_effect->SetDiffuseColor(SelectStyleConstants::SELECT_COLOR_NORMAL);
            }

            m_effect->Apply(context);
            context->IASetInputLayout(m_inputLayout.Get());
            DrawQuadWithPrimitiveBatch(context);
        }
    }
}

// ルールパネル表示中に、現在選択中の解説GIFテクスチャおよび左右のページ送り矢印テクスチャを描画する
void SelectScene::RenderRulePanel(ID3D11Device* device, ID3D11DeviceContext* context,
                                  const DirectX::SimpleMath::Matrix& orthoView,
                                  const DirectX::SimpleMath::Matrix& orthoProj)
{
    if (!m_showRulePanel)
    {
        return;
    }

    m_effect->SetTextureEnabled(true);

    ID3D11ShaderResourceView* currentGifTex = nullptr;
    if (m_currentGuidePage == SelectStyleConstants::GUIDE_PAGE_ROLL)
    {
        currentGifTex = m_gifRoll.GetCurrentTexture();
    }
    else if (m_currentGuidePage == SelectStyleConstants::GUIDE_PAGE_MOVE)
    {
        currentGifTex = m_gifMove.GetCurrentTexture();
    }
    else if (m_currentGuidePage == SelectStyleConstants::GUIDE_PAGE_CLASH)
    {
        currentGifTex = m_gifClash.GetCurrentTexture();
    }

    if (currentGifTex)
    {
        const DirectX::SimpleMath::Matrix gifWorld =
            DirectX::SimpleMath::Matrix::CreateScale(SelectStyleConstants::GIF_PANEL_SCALE) *
            DirectX::SimpleMath::Matrix::CreateTranslation(SelectStyleConstants::GIF_PANEL_POS);
        m_effect->SetTexture(currentGifTex);
        m_effect->SetWorld(gifWorld);
        m_effect->SetView(orthoView);
        m_effect->SetProjection(orthoProj);
        m_effect->SetDiffuseColor(SelectStyleConstants::SELECT_COLOR_NORMAL);
        m_effect->Apply(context);
        context->IASetInputLayout(m_inputLayout.Get());
        DrawQuadWithPrimitiveBatch(context);
    }

    const auto leftTex = GetOrLoadTexture(device, SelectStyleConstants::TEX_LEFT_ARROW);
    if (leftTex)
    {
        const float scaleMul =
            m_isPrevHovered ? SelectStyleConstants::HOVER_SCALE_ARROW : SelectStyleConstants::NORMAL_SCALE;
        const DirectX::SimpleMath::Matrix leftWorld =
            DirectX::SimpleMath::Matrix::CreateScale(SelectStyleConstants::ARROW_SCALE * scaleMul) *
            DirectX::SimpleMath::Matrix::CreateTranslation(SelectStyleConstants::LEFT_ARROW_POS);
        m_effect->SetTexture(leftTex.Get());
        m_effect->SetWorld(leftWorld);
        m_effect->SetView(orthoView);
        m_effect->SetProjection(orthoProj);
        m_effect->SetDiffuseColor(m_isPrevHovered ? SelectStyleConstants::SELECT_COLOR_HIGHLIGHT
                                                  : SelectStyleConstants::SELECT_COLOR_NORMAL);
        m_effect->Apply(context);
        context->IASetInputLayout(m_inputLayout.Get());
        DrawQuadWithPrimitiveBatch(context);
    }

    const auto rightTex = GetOrLoadTexture(device, SelectStyleConstants::TEX_RIGHT_ARROW);
    if (rightTex)
    {
        const float scaleMul =
            m_isNextHovered ? SelectStyleConstants::HOVER_SCALE_ARROW : SelectStyleConstants::NORMAL_SCALE;
        const DirectX::SimpleMath::Matrix rightWorld =
            DirectX::SimpleMath::Matrix::CreateScale(SelectStyleConstants::ARROW_SCALE * scaleMul) *
            DirectX::SimpleMath::Matrix::CreateTranslation(SelectStyleConstants::RIGHT_ARROW_POS);
        m_effect->SetTexture(rightTex.Get());
        m_effect->SetWorld(rightWorld);
        m_effect->SetView(orthoView);
        m_effect->SetProjection(orthoProj);
        m_effect->SetDiffuseColor(m_isNextHovered ? SelectStyleConstants::SELECT_COLOR_HIGHLIGHT
                                                  : SelectStyleConstants::SELECT_COLOR_NORMAL);
        m_effect->Apply(context);
        context->IASetInputLayout(m_inputLayout.Get());
        DrawQuadWithPrimitiveBatch(context);
    }
}

// ルール説明パネル表示中に現在のガイドページ番号（STEP 1〜3）に応じた見出しテキストを描画する
void SelectScene::RenderGuideTexts(Imase::DebugRenderer& debugRenderer, float screenWidth, float screenHeight) const
{
    if (!m_showRulePanel)
    {
        return;
    }

    const float textCenterX = screenWidth * SelectStyleConstants::HALF_SCALE;
    const float textCenterY = screenHeight * SelectStyleConstants::TEXT_TITLE_Y_RATIO;

    if (m_currentGuidePage == SelectStyleConstants::GUIDE_PAGE_ROLL)
    {
        debugRenderer.DrawText({textCenterX - SelectStyleConstants::TEXT_TITLE_X_OFFSET_STEP1, textCenterY},
                               DirectX::Colors::White, L"STEP 1 : ROLL DICE");
    }
    else if (m_currentGuidePage == SelectStyleConstants::GUIDE_PAGE_MOVE)
    {
        debugRenderer.DrawText({textCenterX - SelectStyleConstants::TEXT_TITLE_X_OFFSET_STEP2, textCenterY},
                               DirectX::Colors::White, L"STEP 2 : MOVE PIECE");
    }
    else if (m_currentGuidePage == SelectStyleConstants::GUIDE_PAGE_CLASH)
    {
        debugRenderer.DrawText({textCenterX - SelectStyleConstants::TEXT_TITLE_X_OFFSET_STEP3, textCenterY},
                               DirectX::Colors::White, L"STEP 3 : CLASH / KILL");
    }
}

// 3D背景・正射影2Dボタン・ルール説明パネル・パーティクル・ガイド見出し文字を順に描画する
void SelectScene::Render(GameContext& gameContext)
{
    ID3D11Device* device = gameContext.deviceResources.GetD3DDevice();
    ID3D11DeviceContext* context = gameContext.deviceResources.GetD3DDeviceContext();

    const RECT outputSize = gameContext.deviceResources.GetOutputSize();
    const float screenWidth = static_cast<float>(outputSize.right - outputSize.left);
    const float screenHeight = static_cast<float>(outputSize.bottom - outputSize.top);
    const float aspectRatio = (screenHeight > 0.0f) ? (screenWidth / screenHeight) : (16.0f / 9.0f);

    const DirectX::SimpleMath::Vector3 cameraPos(0.0f, 0.0f, SelectStyleConstants::CAMERA_Z_POS);
    const DirectX::SimpleMath::Matrix perspectiveView = DirectX::SimpleMath::Matrix::CreateLookAt(
        cameraPos, DirectX::SimpleMath::Vector3::Zero, DirectX::SimpleMath::Vector3::Up);
    const DirectX::SimpleMath::Matrix perspectiveProj = DirectX::SimpleMath::Matrix::CreatePerspectiveFieldOfView(
        DirectX::XMConvertToRadians(SelectConstants::DEFAULT_FOV_DEGREE), aspectRatio, SelectConstants::CAMERA_NEAR_Z,
        SelectConstants::CAMERA_FAR_Z);

    context->OMSetBlendState(gameContext.commonStates.Opaque(), nullptr, 0xFFFFFFFF);
    context->OMSetDepthStencilState(gameContext.commonStates.DepthDefault(), 0);

    Render3DObjects(context, gameContext.commonStates, cameraPos, perspectiveView, perspectiveProj);

    context->ClearDepthStencilView(gameContext.deviceResources.GetDepthStencilView(), D3D11_CLEAR_DEPTH, 1.0f, 0);

    const DirectX::SimpleMath::Matrix orthoView = DirectX::SimpleMath::Matrix::CreateLookAt(
        cameraPos, DirectX::SimpleMath::Vector3::Zero, DirectX::SimpleMath::Vector3::Up);
    const float orthoHeight = SelectConstants::ORTHO_HEIGHT;
    const float orthoWidth = orthoHeight * aspectRatio;
    const DirectX::SimpleMath::Matrix orthoProj = DirectX::SimpleMath::Matrix::CreateOrthographic(
        orthoWidth, orthoHeight, SelectConstants::CAMERA_NEAR_Z, SelectConstants::CAMERA_FAR_Z);

    context->OMSetBlendState(gameContext.commonStates.AlphaBlend(), nullptr, 0xFFFFFFFF);
    context->RSSetState(gameContext.commonStates.CullNone());
    context->OMSetDepthStencilState(gameContext.commonStates.DepthRead(), 0);

    m_effect->SetTextureEnabled(true);

    Render2DUIButtons(device, context, orthoView, orthoProj);
    RenderRulePanel(device, context, orthoView, orthoProj);

    m_particleManager.Render(context, screenWidth, screenHeight, gameContext.commonStates);

    context->OMSetBlendState(gameContext.commonStates.Opaque(), nullptr, 0xFFFFFFFF);
    context->OMSetDepthStencilState(gameContext.commonStates.DepthDefault(), 0);
    context->RSSetState(gameContext.commonStates.CullCounterClockwise());

    Imase::DebugRenderer& debugRenderer = gameContext.debugRenderer;
    RenderGuideTexts(debugRenderer, screenWidth, screenHeight);
    debugRenderer.Render(context, &gameContext.commonStates);
}