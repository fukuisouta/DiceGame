#include "pch.h"
#include "EditorCameraController.h"
#include <imgui.h>
#include <Keyboard.h>
#include <algorithm>
#include <cmath>

using namespace DirectX;
using namespace DirectX::SimpleMath;

void EditorCameraController::ResetForMode(int editorMode)
{
    if (editorMode == EditorConstants::MODE_SCENE_OBJECTS)
    {
        m_cameraPos = Vector3(0.0f, 0.0f, EditorStyleConstants::CAM_RESET_2D_POS_Z);
        m_cameraYaw = 0.0f;
        m_cameraPitch = 0.0f;
    }
    else
    {
        m_cameraPos = Vector3(0.0f, EditorStyleConstants::CAM_RESET_3D_POS_Y, EditorStyleConstants::CAM_RESET_3D_POS_Z);
        Vector3 dir = Vector3::Zero - m_cameraPos;
        dir.Normalize();
        m_cameraYaw = std::atan2(dir.x, dir.z);
        m_cameraPitch = -std::asin(dir.y);
    }
}

void EditorCameraController::Update(float dt, int editorMode)
{
    ImGuiIO& io = ImGui::GetIO();

    if (ImGui::IsMouseDown(ImGuiMouseButton_Right))
    {
        m_cameraYaw += io.MouseDelta.x * m_rotateSpeed;
        m_cameraPitch += io.MouseDelta.y * m_rotateSpeed;

        constexpr float pitchLimit = XM_PIDIV2 - EditorConstants::CAMERA_PITCH_LIMIT_MARGIN;
        m_cameraPitch = std::clamp(m_cameraPitch, -pitchLimit, pitchLimit);
    }

    Matrix camRot = Matrix::CreateRotationX(m_cameraPitch) * Matrix::CreateRotationY(m_cameraYaw);
    Vector3 forward = Vector3::TransformNormal(Vector3(0.0f, 0.0f, 1.0f), camRot);
    Vector3 right = Vector3::TransformNormal(Vector3(1.0f, 0.0f, 0.0f), camRot);
    Vector3 up = Vector3::Up;

    if (!io.WantCaptureKeyboard)
    {
        float speed = m_moveSpeed * dt;
        if (io.KeyShift)
            speed *= EditorConstants::FAST_CAMERA_MOVE_SPEED_SCALE;

        auto kb = Keyboard::Get().GetState();
        if (kb.IsKeyDown(Keyboard::Keys::W))
            m_cameraPos += forward * speed;
        if (kb.IsKeyDown(Keyboard::Keys::S))
            m_cameraPos -= forward * speed;
        if (kb.IsKeyDown(Keyboard::Keys::D))
            m_cameraPos += right * speed;
        if (kb.IsKeyDown(Keyboard::Keys::A))
            m_cameraPos -= right * speed;
        if (kb.IsKeyDown(Keyboard::Keys::E))
            m_cameraPos += up * speed;
        if (kb.IsKeyDown(Keyboard::Keys::Q))
            m_cameraPos -= up * speed;
    }

    if (!io.WantCaptureMouse && io.MouseWheel != 0.0f)
    {
        m_cameraPos += forward * (io.MouseWheel * EditorConstants::MOUSE_WHEEL_ZOOM_SCALE);
    }

    if (ImGui::IsKeyPressed(ImGuiKey_F))
    {
        ResetForMode(editorMode);
    }
}

Matrix EditorCameraController::GetPerspectiveView() const
{
    Matrix camRot = Matrix::CreateRotationX(m_cameraPitch) * Matrix::CreateRotationY(m_cameraYaw);
    Vector3 forward = Vector3::TransformNormal(Vector3(0.0f, 0.0f, 1.0f), camRot);
    return Matrix::CreateLookAt(m_cameraPos, m_cameraPos + forward, Vector3::Up);
}

Matrix EditorCameraController::GetPerspectiveProj(float aspectRatio) const
{
    return Matrix::CreatePerspectiveFieldOfView(XMConvertToRadians(EditorConstants::FOV_ANGLE_Y), aspectRatio,
                                                EditorConstants::NEAR_PLANE, EditorConstants::FAR_PLANE);
}