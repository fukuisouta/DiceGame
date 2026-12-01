//--------------------------------------------------------------------------------------
// File: EditorCameraController.cpp
// 作成者: 福井爽太
// 概要: エディタ画面上の3D/2Dビューポートカメラの移動・回転・ズームおよびリセットを制御するクラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "EditorCameraController.h"
#include <imgui.h>
#include <Keyboard.h>
#include <algorithm>
#include <cmath>

DirectX::SimpleMath::Matrix EditorCameraController::GetRotationMatrix() const
{
    return DirectX::SimpleMath::Matrix::CreateRotationX(m_cameraPitch) *
           DirectX::SimpleMath::Matrix::CreateRotationY(m_cameraYaw);
}

void EditorCameraController::ResetForMode(int editorMode)
{
    if (editorMode == EditorConstants::MODE_SCENE_OBJECTS)
    {
        m_cameraPos = DirectX::SimpleMath::Vector3(0.0f, 0.0f, EditorStyleConstants::CAM_RESET_2D_POS_Z);
        m_cameraYaw = 0.0f;
        m_cameraPitch = 0.0f;
    }
    else
    {
        m_cameraPos = DirectX::SimpleMath::Vector3(0.0f, EditorStyleConstants::CAM_RESET_3D_POS_Y,
                                                   EditorStyleConstants::CAM_RESET_3D_POS_Z);
        DirectX::SimpleMath::Vector3 dir = DirectX::SimpleMath::Vector3::Zero - m_cameraPos;
        dir.Normalize();
        m_cameraYaw = std::atan2(dir.x, dir.z);
        m_cameraPitch = -std::asin(dir.y);
    }
}

void EditorCameraController::UpdateRotation()
{
    if (!ImGui::IsMouseDown(ImGuiMouseButton_Right))
    {
        return;
    }

    const ImGuiIO& io = ImGui::GetIO();
    m_cameraYaw += io.MouseDelta.x * m_rotateSpeed;
    m_cameraPitch += io.MouseDelta.y * m_rotateSpeed;

    constexpr float PITCH_LIMIT = DirectX::XM_PIDIV2 - EditorConstants::CAMERA_PITCH_LIMIT_MARGIN;
    m_cameraPitch = std::clamp(m_cameraPitch, -PITCH_LIMIT, PITCH_LIMIT);
}

void EditorCameraController::UpdateKeyboardMovement(float dt, const DirectX::SimpleMath::Vector3& forward,
                                                    const DirectX::SimpleMath::Vector3& right)
{
    const ImGuiIO& io = ImGui::GetIO();
    if (io.WantCaptureKeyboard)
    {
        return;
    }

    float speed = m_moveSpeed * dt;
    if (io.KeyShift)
    {
        speed *= EditorConstants::FAST_CAMERA_MOVE_SPEED_SCALE;
    }

    const DirectX::SimpleMath::Vector3 up = DirectX::SimpleMath::Vector3::Up;
    const DirectX::Keyboard::State kbState = DirectX::Keyboard::Get().GetState();

    if (kbState.IsKeyDown(DirectX::Keyboard::Keys::W))
    {
        m_cameraPos += forward * speed;
    }
    if (kbState.IsKeyDown(DirectX::Keyboard::Keys::S))
    {
        m_cameraPos -= forward * speed;
    }
    if (kbState.IsKeyDown(DirectX::Keyboard::Keys::D))
    {
        m_cameraPos += right * speed;
    }
    if (kbState.IsKeyDown(DirectX::Keyboard::Keys::A))
    {
        m_cameraPos -= right * speed;
    }
    if (kbState.IsKeyDown(DirectX::Keyboard::Keys::E))
    {
        m_cameraPos += up * speed;
    }
    if (kbState.IsKeyDown(DirectX::Keyboard::Keys::Q))
    {
        m_cameraPos -= up * speed;
    }
}

void EditorCameraController::UpdateWheelZoom(const DirectX::SimpleMath::Vector3& forward)
{
    const ImGuiIO& io = ImGui::GetIO();
    if (!io.WantCaptureMouse && io.MouseWheel != 0.0f)
    {
        m_cameraPos += forward * (io.MouseWheel * EditorConstants::MOUSE_WHEEL_ZOOM_SCALE);
    }
}

void EditorCameraController::Update(float dt, int editorMode)
{
    UpdateRotation();

    const DirectX::SimpleMath::Matrix camRot = GetRotationMatrix();
    const DirectX::SimpleMath::Vector3 forward =
        DirectX::SimpleMath::Vector3::TransformNormal(DirectX::SimpleMath::Vector3(0.0f, 0.0f, 1.0f), camRot);
    const DirectX::SimpleMath::Vector3 right =
        DirectX::SimpleMath::Vector3::TransformNormal(DirectX::SimpleMath::Vector3(1.0f, 0.0f, 0.0f), camRot);

    UpdateKeyboardMovement(dt, forward, right);
    UpdateWheelZoom(forward);

    if (ImGui::IsKeyPressed(ImGuiKey_F))
    {
        ResetForMode(editorMode);
    }
}

DirectX::SimpleMath::Matrix EditorCameraController::GetPerspectiveView() const
{
    const DirectX::SimpleMath::Matrix camRot = GetRotationMatrix();
    const DirectX::SimpleMath::Vector3 forward =
        DirectX::SimpleMath::Vector3::TransformNormal(DirectX::SimpleMath::Vector3(0.0f, 0.0f, 1.0f), camRot);
    return DirectX::SimpleMath::Matrix::CreateLookAt(m_cameraPos, m_cameraPos + forward,
                                                     DirectX::SimpleMath::Vector3::Up);
}

DirectX::SimpleMath::Matrix EditorCameraController::GetPerspectiveProj(float aspectRatio) const
{
    return DirectX::SimpleMath::Matrix::CreatePerspectiveFieldOfView(
        DirectX::XMConvertToRadians(EditorConstants::FOV_ANGLE_Y), aspectRatio, EditorConstants::NEAR_PLANE,
        EditorConstants::FAR_PLANE);
}