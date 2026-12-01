//--------------------------------------------------------------------------------------
// File: DiceViewer.cpp
// 作成者: 福井爽太
// 概要: 単体ダイスの自由回転・ズーム詳細チェック用モデル・カメラビュー管理クラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "DiceViewer.h"
#include <algorithm>

void DiceViewer::UpdateDragRotation(const DirectX::Mouse::State& mouseState)
{
    if (mouseState.leftButton && !m_isDragging)
    {
        m_isDragging = true;
        m_lastMouseX = mouseState.x;
        m_lastMouseY = mouseState.y;
        return;
    }

    if (mouseState.leftButton && m_isDragging)
    {
        const float dx = static_cast<float>(mouseState.x - m_lastMouseX);
        const float dy = static_cast<float>(mouseState.y - m_lastMouseY);

        if (dx != 0.0f || dy != 0.0f)
        {
            const DirectX::SimpleMath::Quaternion rotX = DirectX::SimpleMath::Quaternion::CreateFromAxisAngle(
                DirectX::SimpleMath::Vector3::UnitX, -dy * m_sensitivity);
            const DirectX::SimpleMath::Quaternion rotY = DirectX::SimpleMath::Quaternion::CreateFromAxisAngle(
                DirectX::SimpleMath::Vector3::UnitY, dx * m_sensitivity);
            const DirectX::SimpleMath::Quaternion deltaRot = rotX * rotY;

            m_rotation = m_rotation * deltaRot;
            m_rotation.Normalize();
        }

        m_lastMouseX = mouseState.x;
        m_lastMouseY = mouseState.y;
        return;
    }

    if (!mouseState.leftButton)
    {
        m_isDragging = false;
    }
}

void DiceViewer::UpdateWheelZoom(int scrollWheelValue)
{
    const int scrollDelta = scrollWheelValue - m_lastScrollWheel;
    if (scrollDelta != 0)
    {
        const float zoomAmount = static_cast<float>(scrollDelta) * ViewerConstants::WHEEL_ZOOM_SCALE;
        m_cameraDistance -= zoomAmount;
        m_cameraDistance = std::clamp(m_cameraDistance, m_minDistance, m_maxDistance);
    }
    m_lastScrollWheel = scrollWheelValue;
}

// マウスドラッグ操作による回転およびホイールズーム処理
void DiceViewer::Update(const DirectX::Mouse::State& mouseState, float dt)
{
    (void)dt;
    if (!m_isOpen)
    {
        return;
    }

    UpdateDragRotation(mouseState);
    UpdateWheelZoom(mouseState.scrollWheelValue);
}

// ワールド行列の生成
DirectX::SimpleMath::Matrix DiceViewer::GetWorldMatrix() const
{
    return DirectX::SimpleMath::Matrix::CreateFromQuaternion(m_rotation);
}

// ビュー行列の生成
DirectX::SimpleMath::Matrix DiceViewer::GetViewMatrix() const
{
    const DirectX::SimpleMath::Vector3 eye(0.0f, 0.0f, -m_cameraDistance);
    const DirectX::SimpleMath::Vector3 target(0.0f, 0.0f, 0.0f);
    return DirectX::SimpleMath::Matrix::CreateLookAt(eye, target, DirectX::SimpleMath::Vector3::Up);
}

// プロジェクション行列の生成
DirectX::SimpleMath::Matrix DiceViewer::GetProjectionMatrix() const
{
    return DirectX::SimpleMath::Matrix::CreatePerspectiveFieldOfView(
        DirectX::XMConvertToRadians(ViewerConstants::FOV_ANGLE_DEGREE), m_aspectRatio, ViewerConstants::NEAR_Z,
        ViewerConstants::FAR_Z);
}