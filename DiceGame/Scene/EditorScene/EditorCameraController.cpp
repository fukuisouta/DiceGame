//--------------------------------------------------------------------------------------
// File: EditorCameraController.cpp
// 作成者: 福井爽太
// 概要: エディタ画面上の3D/2Dビューポートカメラの移動・回転・ズームおよびリセットを制御するクラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "EditorCameraController.h"
#include <algorithm>
#include <cmath>
#include <imgui.h>
#include <Keyboard.h>

//--------------------------------------------------------------------------------------
// Yaw/Pitch角からカメラ回転行列を生成
//--------------------------------------------------------------------------------------
DirectX::SimpleMath::Matrix EditorCameraController::GetRotationMatrix() const
{
    return DirectX::SimpleMath::Matrix::CreateRotationX(m_cameraPitch) *
           DirectX::SimpleMath::Matrix::CreateRotationY(m_cameraYaw);
}

//--------------------------------------------------------------------------------------
// 編集モードに応じたカメラ初期位置・姿勢へのリセット
//--------------------------------------------------------------------------------------
void EditorCameraController::ResetForMode(int editorMode)
{
    if (editorMode == EditorConstants::MODE_SCENE_OBJECTS)
    {
        // 2D/オブジェクト配置モードは正面（+Z向き）から見渡す位置へ戻す
        m_cameraPos = DirectX::SimpleMath::Vector3(0.0f, 0.0f, EditorStyleConstants::CAM_RESET_2D_POS_Z);
        m_cameraYaw = 0.0f;
        m_cameraPitch = 0.0f;
    }
    else
    {
        // グリッド編集モードは斜め上後方から盤面原点を見下ろす角度を算出してセットする
        m_cameraPos = DirectX::SimpleMath::Vector3(0.0f, EditorStyleConstants::CAM_RESET_3D_POS_Y,
                                                   EditorStyleConstants::CAM_RESET_3D_POS_Z);
        DirectX::SimpleMath::Vector3 lookDirection = DirectX::SimpleMath::Vector3::Zero - m_cameraPos;
        lookDirection.Normalize();
        m_cameraYaw = std::atan2(lookDirection.x, lookDirection.z);
        m_cameraPitch = -std::asin(lookDirection.y);
    }
}

//--------------------------------------------------------------------------------------
// 右ドラッグによるカメラ視点回転
//--------------------------------------------------------------------------------------
void EditorCameraController::UpdateRotation()
{
    if (!ImGui::IsMouseDown(ImGuiMouseButton_Right))
    {
        return;
    }

    const ImGuiIO& io = ImGui::GetIO();
    m_cameraYaw += io.MouseDelta.x * m_rotateSpeed;
    m_cameraPitch += io.MouseDelta.y * m_rotateSpeed;

    // 真上・真下（±90度）まで回して視線が反転・不安定化するのを防ぐため余白を残して制限する
    constexpr float PITCH_LIMIT = DirectX::XM_PIDIV2 - EditorConstants::CAMERA_PITCH_LIMIT_MARGIN;
    m_cameraPitch = std::clamp(m_cameraPitch, -PITCH_LIMIT, PITCH_LIMIT);
}

//--------------------------------------------------------------------------------------
// キーボード（WASDQE＋Shift加速）によるカメラ平行移動
//--------------------------------------------------------------------------------------
void EditorCameraController::UpdateKeyboardMovement(float deltaTime, const DirectX::SimpleMath::Vector3& forward,
                                                    const DirectX::SimpleMath::Vector3& right)
{
    const ImGuiIO& io = ImGui::GetIO();
    // インスペクタのテキスト入力中などにWASD操作が誤動作しないようImGuiの占有を確認する
    if (io.WantCaptureKeyboard)
    {
        return;
    }

    float moveStep = m_moveSpeed * deltaTime;
    if (io.KeyShift)
    {
        moveStep *= EditorConstants::FAST_CAMERA_MOVE_SPEED_SCALE;
    }

    const DirectX::SimpleMath::Vector3 up = DirectX::SimpleMath::Vector3::Up;
    const DirectX::Keyboard::State keyboardState = DirectX::Keyboard::Get().GetState();

    if (keyboardState.IsKeyDown(DirectX::Keyboard::Keys::W))
    {
        m_cameraPos += forward * moveStep;
    }
    if (keyboardState.IsKeyDown(DirectX::Keyboard::Keys::S))
    {
        m_cameraPos -= forward * moveStep;
    }
    if (keyboardState.IsKeyDown(DirectX::Keyboard::Keys::D))
    {
        m_cameraPos += right * moveStep;
    }
    if (keyboardState.IsKeyDown(DirectX::Keyboard::Keys::A))
    {
        m_cameraPos -= right * moveStep;
    }
    if (keyboardState.IsKeyDown(DirectX::Keyboard::Keys::E))
    {
        m_cameraPos += up * moveStep;
    }
    if (keyboardState.IsKeyDown(DirectX::Keyboard::Keys::Q))
    {
        m_cameraPos -= up * moveStep;
    }
}

//--------------------------------------------------------------------------------------
// マウスホイールによる前後ズーム移動
//--------------------------------------------------------------------------------------
void EditorCameraController::UpdateWheelZoom(const DirectX::SimpleMath::Vector3& forward)
{
    const ImGuiIO& io = ImGui::GetIO();
    // パネル上のリストスクロール時にカメラがズームしないようImGuiのマウス占有を確認する
    if (!io.WantCaptureMouse && io.MouseWheel != 0.0f)
    {
        m_cameraPos += forward * (io.MouseWheel * EditorConstants::MOUSE_WHEEL_ZOOM_SCALE);
    }
}

//--------------------------------------------------------------------------------------
// 毎フレーム更新
//--------------------------------------------------------------------------------------
void EditorCameraController::Update(float deltaTime, int editorMode)
{
    UpdateRotation();

    const DirectX::SimpleMath::Matrix rotationMatrix = GetRotationMatrix();
    const DirectX::SimpleMath::Vector3 forward =
        DirectX::SimpleMath::Vector3::TransformNormal(DirectX::SimpleMath::Vector3(0.0f, 0.0f, 1.0f), rotationMatrix);
    const DirectX::SimpleMath::Vector3 right =
        DirectX::SimpleMath::Vector3::TransformNormal(DirectX::SimpleMath::Vector3(1.0f, 0.0f, 0.0f), rotationMatrix);

    UpdateKeyboardMovement(deltaTime, forward, right);
    UpdateWheelZoom(forward);

    if (ImGui::IsKeyPressed(ImGuiKey_F))
    {
        ResetForMode(editorMode);
    }
}

//--------------------------------------------------------------------------------------
// 透視投影ビュー行列・プロジェクション行列の取得
//--------------------------------------------------------------------------------------
DirectX::SimpleMath::Matrix EditorCameraController::GetPerspectiveView() const
{
    const DirectX::SimpleMath::Matrix rotationMatrix = GetRotationMatrix();
    const DirectX::SimpleMath::Vector3 forward =
        DirectX::SimpleMath::Vector3::TransformNormal(DirectX::SimpleMath::Vector3(0.0f, 0.0f, 1.0f), rotationMatrix);
    return DirectX::SimpleMath::Matrix::CreateLookAt(m_cameraPos, m_cameraPos + forward,
                                                     DirectX::SimpleMath::Vector3::Up);
}

DirectX::SimpleMath::Matrix EditorCameraController::GetPerspectiveProj(float aspectRatio) const
{
    return DirectX::SimpleMath::Matrix::CreatePerspectiveFieldOfView(
        DirectX::XMConvertToRadians(EditorConstants::FOV_ANGLE_Y), aspectRatio, EditorConstants::NEAR_PLANE,
        EditorConstants::FAR_PLANE);
}