//--------------------------------------------------------------------------------------
// File: ModelTestScene.cpp
// 作成者: 福井爽太
// 概要: 3Dモデルの配置テストや挙動・コライダー表示の検証を行うためのテストシーンクラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "ModelTestScene.h"

// モデルテストシーンスタイル定数定義
namespace ModelTestStyleConstants
{
    constexpr const char* DICE_MODEL_PATH = "Resources/Models/Dice.cmo";          // テスト用ダイスモデルパス
    constexpr const char* SCENE_LAYOUT_PATH = "Resources/Data/scene_layout.json"; // ステージレイアウトJSONパス
    constexpr const wchar_t* MODEL_DIR_WIDE = L"Resources/Models";                // CMOモデル格納ディレクトリ（ワイド）
    constexpr const char* MODEL_DIR_NARROW = "Resources/Models/";                 // CMOモデル格納ディレクトリ（ナロー）

    constexpr const char* TAG_DICE = "Dice";                      // ダイス識別タグ
    constexpr const char* DICE_MODEL_NAME = "Dice.cmo";           // ダイスモデルファイル名
    constexpr const char* PRIMITIVE_CUBE_NAME = "Primitive_Cube"; // プリミティブキューブ識別名
    constexpr const char* PRIMITIVE_CUBE_PREFIX = "ProCube_";     // プリミティブキューブ生成名プレフィックス
    constexpr float PRIMITIVE_CUBE_SIZE = 1.0f;                   // プリミティブキューブ一辺サイズ

    const DirectX::SimpleMath::Vector3 ROLL_IMPULSE_FORCE(0.0f, 5.0f, 0.0f); // ダイス転がし時の衝撃力ベクトル
    constexpr float EXTENT_SCALE_FACTOR = 0.5f;                              // バウンディングボックス半幅算出倍率
}

// シーン進入時の初期化処理
void ModelTestScene::OnEnter(GameContext& gameContext)
{
    ID3D11Device* device = gameContext.deviceResources.GetD3DDevice();
    ID3D11DeviceContext* context = gameContext.deviceResources.GetD3DDeviceContext();
    const RECT rect = gameContext.deviceResources.GetOutputSize();

    m_debugCamera = std::make_unique<Imase::DebugCamera>(rect.right, rect.bottom);
    m_gridFloor = std::make_unique<Imase::GridFloor>(device, context, &gameContext.commonStates);
    m_collisionRenderer = std::make_unique<Imase::CollisionRenderer>(device, context, true, true);

    const float aspectRatio = static_cast<float>(rect.right) / static_cast<float>(rect.bottom);
    m_projection = DirectX::SimpleMath::Matrix::CreatePerspectiveFieldOfView(
        DirectX::XMConvertToRadians(ModelTestConstants::DEFAULT_FOV_DEGREE), aspectRatio, ModelTestConstants::NEAR_Z,
        ModelTestConstants::FAR_Z);

    m_dice.Initialize(device, context, ModelTestStyleConstants::DICE_MODEL_PATH);

    LoadSceneFromJson(gameContext, ModelTestStyleConstants::SCENE_LAYOUT_PATH);
}

// 毎フレームの更新処理
void ModelTestScene::Update(Imase::ISceneController<SceneId>& sceneController, GameContext& gameContext)
{
    const float elapsedTime = static_cast<float>(gameContext.timer.GetElapsedSeconds());
    const ImGuiIO& io = ImGui::GetIO();

    const auto keyboardState = DirectX::Keyboard::Get().GetState();
    m_keyboardTracker.Update(keyboardState);

    if (m_keyboardTracker.IsKeyPressed(DirectX::Keyboard::Space))
    {
        m_dice.Roll(ModelTestStyleConstants::ROLL_IMPULSE_FORCE);
    }

    m_dice.Update(elapsedTime);

    if (m_debugCamera)
    {
        if (!io.WantCaptureMouse)
        {
            m_debugCamera->Update(elapsedTime);
        }

        const DirectX::SimpleMath::Matrix baseView = m_debugCamera->GetCameraMatrix();
        const DirectX::SimpleMath::Vector3 dicePos = m_dice.GetPosition();
        m_view = DirectX::SimpleMath::Matrix::CreateTranslation(-dicePos) * baseView;
    }

    if (m_keyboardTracker.IsKeyPressed(DirectX::Keyboard::E))
    {
        sceneController.RequestSwitch(SceneId::EditorScene);
    }
}

void ModelTestScene::RenderStageObjects(ID3D11DeviceContext* context, DirectX::CommonStates& states) const
{
    for (const auto& obj : m_stageObjects)
    {
        const DirectX::SimpleMath::Matrix world =
            DirectX::SimpleMath::Matrix::CreateScale(obj.scale) *
            DirectX::SimpleMath::Matrix::CreateRotationX(DirectX::XMConvertToRadians(obj.rotation.x)) *
            DirectX::SimpleMath::Matrix::CreateRotationY(DirectX::XMConvertToRadians(obj.rotation.y)) *
            DirectX::SimpleMath::Matrix::CreateRotationZ(DirectX::XMConvertToRadians(obj.rotation.z)) *
            DirectX::SimpleMath::Matrix::CreateTranslation(obj.position);

        if (obj.model)
        {
            obj.model->Draw(context, states, world, m_view, m_projection);
        }
        else if (obj.primitive)
        {
            obj.primitive->Draw(world, m_view, m_projection, DirectX::Colors::LightGray, nullptr, false,
                                [&]()
                                {
                                    context->OMSetDepthStencilState(states.DepthDefault(), 0);
                                    context->RSSetState(states.CullCounterClockwise());
                                });
        }
    }
}

void ModelTestScene::RenderCollisions(ID3D11DeviceContext* context, DirectX::CommonStates& states)
{
    if (!m_showCollision || !m_collisionRenderer)
    {
        return;
    }

    for (const auto& obj : m_stageObjects)
    {
        const DirectX::SimpleMath::Vector3 rotRad(DirectX::XMConvertToRadians(obj.rotation.x),
                                                  DirectX::XMConvertToRadians(obj.rotation.y),
                                                  DirectX::XMConvertToRadians(obj.rotation.z));
        const DirectX::SimpleMath::Quaternion rotation =
            DirectX::SimpleMath::Quaternion::CreateFromYawPitchRoll(rotRad.y, rotRad.x, rotRad.z);

        const DirectX::SimpleMath::Vector3 finalScale(
            obj.scale.x * obj.collisionScale.x, obj.scale.y * obj.collisionScale.y, obj.scale.z * obj.collisionScale.z);

        const DirectX::XMFLOAT3 extents(finalScale.x * ModelTestStyleConstants::EXTENT_SCALE_FACTOR,
                                        finalScale.y * ModelTestStyleConstants::EXTENT_SCALE_FACTOR,
                                        finalScale.z * ModelTestStyleConstants::EXTENT_SCALE_FACTOR);

        const DirectX::BoundingOrientedBox objBox(obj.position, extents, rotation);
        m_collisionRenderer->AddBoundingVolume(objBox);
    }

    const DirectX::SimpleMath::Vector3 dicePos = m_dice.GetPosition();
    const DirectX::SimpleMath::Quaternion diceRot = m_dice.GetRotation();
    const DirectX::SimpleMath::Vector3 diceScale = m_dice.GetScale();
    const DirectX::SimpleMath::Vector3 diceColScale = m_dice.GetCollisionScale();

    const DirectX::SimpleMath::Vector3 finalScale(diceScale.x * diceColScale.x, diceScale.y * diceColScale.y,
                                                  diceScale.z * diceColScale.z);

    const DirectX::XMFLOAT3 diceExtents(finalScale.x * ModelTestStyleConstants::EXTENT_SCALE_FACTOR,
                                        finalScale.y * ModelTestStyleConstants::EXTENT_SCALE_FACTOR,
                                        finalScale.z * ModelTestStyleConstants::EXTENT_SCALE_FACTOR);

    const DirectX::BoundingOrientedBox diceBox(dicePos, diceExtents, diceRot);
    m_collisionRenderer->AddBoundingVolume(diceBox);

    m_collisionRenderer->DrawCollision(context, states, m_view, m_projection);
}

void ModelTestScene::RenderDebugUI()
{
    ImGui::Begin("Model Test Scene");

    const DirectX::SimpleMath::Vector3 dicePos = m_dice.GetPosition();
    ImGui::Text("Dice Position: (%.2f, %.2f, %.2f)", dicePos.x, dicePos.y, dicePos.z);

    const int currentFace = m_dice.GetUpwardFace();
    ImGui::Text("Current Dice Face: [ %d ]", currentFace);

    if (ImGui::Button("Roll Dice (Space)"))
    {
        m_dice.Roll(ModelTestStyleConstants::ROLL_IMPULSE_FORCE);
    }

    ImGui::Checkbox("Show Collision Volumes", &m_showCollision);

    ImGui::End();
}

// 毎フレームの描画処理
void ModelTestScene::Render(GameContext& gameContext)
{
    ID3D11DeviceContext* context = gameContext.deviceResources.GetD3DDeviceContext();

    if (m_gridFloor)
    {
        m_gridFloor->Render(context, m_view, m_projection);
    }

    RenderStageObjects(context, gameContext.commonStates);
    m_dice.Render(context, gameContext.commonStates, m_view, m_projection);
    RenderCollisions(context, gameContext.commonStates);
    RenderDebugUI();
}

void ModelTestScene::CreateStageObject(ID3D11Device* device, ID3D11DeviceContext* context, DirectX::EffectFactory& fx,
                                       const SceneObjectEntry& objData)
{
    if (objData.tag == ModelTestStyleConstants::TAG_DICE ||
        objData.modelName == ModelTestStyleConstants::DICE_MODEL_NAME)
    {
        m_dice.SetPosition(objData.position);

        const DirectX::SimpleMath::Vector3 rotRad(DirectX::XMConvertToRadians(objData.rotation.x),
                                                  DirectX::XMConvertToRadians(objData.rotation.y),
                                                  DirectX::XMConvertToRadians(objData.rotation.z));
        m_dice.SetRotation(DirectX::SimpleMath::Quaternion::CreateFromYawPitchRoll(rotRad.y, rotRad.x, rotRad.z));

        m_dice.SetScale(objData.scale);
        m_dice.SetCollisionScale(objData.collisionScale);
        return;
    }

    PlacedObject newObj = {};
    newObj.cmoFileName = objData.modelName;
    newObj.tag = objData.tag;
    newObj.name = (objData.modelName == ModelTestStyleConstants::PRIMITIVE_CUBE_NAME
                       ? ModelTestStyleConstants::PRIMITIVE_CUBE_PREFIX
                       : objData.modelName + "_") +
                  std::to_string(m_stageObjects.size() + 1);
    newObj.position = objData.position;
    newObj.rotation = objData.rotation;
    newObj.scale = objData.scale;
    newObj.collisionScale = objData.collisionScale;
    newObj.rigidBody = objData.rigidBody;

    if (objData.modelName == ModelTestStyleConstants::PRIMITIVE_CUBE_NAME)
    {
        newObj.primitive =
            DirectX::GeometricPrimitive::CreateCube(context, ModelTestStyleConstants::PRIMITIVE_CUBE_SIZE);
        m_stageObjects.push_back(std::move(newObj));
        return;
    }

    const std::string fullPathStr = std::string(ModelTestStyleConstants::MODEL_DIR_NARROW) + objData.modelName;
    const std::wstring fullPath(fullPathStr.begin(), fullPathStr.end());

    try
    {
        newObj.model = DirectX::Model::CreateFromCMO(device, fullPath.c_str(), fx);
        m_stageObjects.push_back(std::move(newObj));
    }
    catch (...)
    {
    }
}

// 外部JSONファイルからのステージレイアウト読み込み
void ModelTestScene::LoadSceneFromJson(GameContext& gameContext, const std::string& filePath)
{
    SceneData loadedData = {};
    if (!SceneSerializer::LoadFromJson(filePath, loadedData))
    {
        return;
    }

    ID3D11Device* device = gameContext.deviceResources.GetD3DDevice();
    ID3D11DeviceContext* context = gameContext.deviceResources.GetD3DDeviceContext();

    DirectX::EffectFactory fx(device);
    fx.SetDirectory(ModelTestStyleConstants::MODEL_DIR_WIDE);

    m_stageObjects.clear();

    for (const auto& objData : loadedData.objects)
    {
        CreateStageObject(device, context, fx, objData);
    }
}