//--------------------------------------------------------------------------------------
// File: CameraManager.cpp
// 作成者: 福井爽太
// 概要: ゲームプレイ中のカメラ視点切替・スムーズ補間・行列構築・スクリーンレイ変換を行う管理クラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "CameraManager.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <nlohmann/json.hpp>

void CameraManager::Initialize(float defaultPitch, float defaultDistance, const DirectX::SimpleMath::Vector3& target)
{
    m_cameraPitch = defaultPitch;
    m_cameraDistance = defaultDistance;
    m_targetPitch = defaultPitch;
    m_targetDistance = defaultDistance;
    m_cameraTarget = target;
    m_isTopDownView = false;
}

bool CameraManager::LoadFromJson(const std::string& filePath)
{
    std::ifstream camFile(filePath);
    if (!camFile.is_open())
    {
        return false;
    }

    try
    {
        nlohmann::json j = {};
        camFile >> j;
        if (j.contains("distance"))
        {
            SetDistance(j["distance"].get<float>());
        }
        if (j.contains("pitch"))
        {
            SetPitch(j["pitch"].get<float>());
        }
        if (j.contains("target"))
        {
            const DirectX::SimpleMath::Vector3 target(j["target"]["x"].get<float>(), j["target"]["y"].get<float>(),
                                                      j["target"]["z"].get<float>());
            SetTarget(target);
        }
        return true;
    }
    catch (...)
    {
        return false;
    }
}

void CameraManager::UpdateDebugControls(float dt, const DirectX::Keyboard::State& kbState)
{
    const float cameraSpeed = CameraManagerConstants::DEBUG_MOVE_SPEED_DISTANCE * dt;
    if (kbState.IsKeyDown(DirectX::Keyboard::Keys::I))
    {
        m_cameraDistance -= cameraSpeed;
    }
    if (kbState.IsKeyDown(DirectX::Keyboard::Keys::K))
    {
        m_cameraDistance += cameraSpeed;
    }
    if (kbState.IsKeyDown(DirectX::Keyboard::Keys::U))
    {
        m_cameraPitch += CameraManagerConstants::DEBUG_MOVE_SPEED_PITCH * dt;
    }
    if (kbState.IsKeyDown(DirectX::Keyboard::Keys::J))
    {
        m_cameraPitch -= CameraManagerConstants::DEBUG_MOVE_SPEED_PITCH * dt;
    }
}

void CameraManager::InterpolateAndClampAngles(float dt, bool isCtrlPressed)
{
    if (!isCtrlPressed)
    {
        m_cameraPitch += (m_targetPitch - m_cameraPitch) * CameraManagerConstants::INTERPOLATION_SPEED * dt;
        m_cameraDistance += (m_targetDistance - m_cameraDistance) * CameraManagerConstants::INTERPOLATION_SPEED * dt;
    }

    m_cameraDistance =
        std::clamp(m_cameraDistance, CameraManagerConstants::MIN_DISTANCE, CameraManagerConstants::MAX_DISTANCE);
    m_cameraPitch = std::clamp(m_cameraPitch, CameraManagerConstants::MIN_PITCH, CameraManagerConstants::MAX_PITCH);
}

void CameraManager::UpdateCameraEyePosition(bool isClient)
{
    const float radPitch = DirectX::XMConvertToRadians(m_cameraPitch);
    const float zSign = isClient ? 1.0f : -1.0f;

    m_cameraEye.x = m_cameraTarget.x;
    m_cameraEye.y = m_cameraTarget.y + m_cameraDistance * std::sin(radPitch);
    m_cameraEye.z = m_cameraTarget.z + (zSign * m_cameraDistance * std::cos(radPitch));
}

void CameraManager::Update(float dt, const DirectX::Keyboard::State& kbState,
                           const DirectX::Keyboard::KeyboardStateTracker& kbTracker, bool isClient)
{
    const bool isCtrlPressed = kbState.IsKeyDown(DirectX::Keyboard::Keys::LeftControl) ||
                               kbState.IsKeyDown(DirectX::Keyboard::Keys::RightControl);

    if (isCtrlPressed)
    {
        UpdateDebugControls(dt, kbState);
    }

    if (kbTracker.IsKeyPressed(DirectX::Keyboard::Keys::C))
    {
        ToggleView();
    }

    InterpolateAndClampAngles(dt, isCtrlPressed);
    UpdateCameraEyePosition(isClient);
}

DirectX::SimpleMath::Matrix CameraManager::GetViewMatrix() const
{
    return DirectX::SimpleMath::Matrix::CreateLookAt(m_cameraEye, m_cameraTarget,
                                                     DirectX::SimpleMath::Vector3(0.0f, 1.0f, 0.0f));
}

DirectX::SimpleMath::Matrix CameraManager::GetProjectionMatrix(float screenWidth, float screenHeight, float fovDeg,
                                                               float nearPlane, float farPlane) const
{
    const float aspect =
        (screenHeight > 0.0f) ? (screenWidth / screenHeight) : CameraManagerConstants::DEFAULT_ASPECT_RATIO;
    return DirectX::SimpleMath::Matrix::CreatePerspectiveFieldOfView(DirectX::XMConvertToRadians(fovDeg), aspect,
                                                                     nearPlane, farPlane);
}

void CameraManager::ScreenPointToRay(int screenX, int screenY, float screenWidth, float screenHeight,
                                     DirectX::SimpleMath::Vector3& outOrigin,
                                     DirectX::SimpleMath::Vector3& outDir) const
{
    const DirectX::SimpleMath::Viewport viewport(0.0f, 0.0f, screenWidth, screenHeight);
    const DirectX::SimpleMath::Matrix view = GetViewMatrix();
    const DirectX::SimpleMath::Matrix proj = GetProjectionMatrix(screenWidth, screenHeight);

    const DirectX::SimpleMath::Vector3 nearPoint =
        viewport.Unproject(DirectX::SimpleMath::Vector3(static_cast<float>(screenX), static_cast<float>(screenY), 0.0f),
                           proj, view, DirectX::SimpleMath::Matrix::Identity);
    const DirectX::SimpleMath::Vector3 farPoint =
        viewport.Unproject(DirectX::SimpleMath::Vector3(static_cast<float>(screenX), static_cast<float>(screenY), 1.0f),
                           proj, view, DirectX::SimpleMath::Matrix::Identity);

    outOrigin = nearPoint;
    outDir = farPoint - nearPoint;
    outDir.Normalize();
}