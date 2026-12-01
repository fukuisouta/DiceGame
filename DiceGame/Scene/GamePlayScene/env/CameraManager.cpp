#include "pch.h"
#include "CameraManager.h"
#include <fstream>
#include <nlohmann/json.hpp>

using namespace DirectX;
using namespace DirectX::SimpleMath;

void CameraManager::Initialize(float defaultPitch, float defaultDistance, const Vector3& target)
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
        return false;

    try
    {
        nlohmann::json j;
        camFile >> j;
        if (j.contains("distance"))
            SetDistance(j["distance"].get<float>());
        if (j.contains("pitch"))
            SetPitch(j["pitch"].get<float>());
        if (j.contains("target"))
        {
            Vector3 target(j["target"]["x"].get<float>(), j["target"]["y"].get<float>(), j["target"]["z"].get<float>());
            SetTarget(target);
        }
        return true;
    }
    catch (...)
    {
        return false;
    }
}

void CameraManager::Update(float dt, const Keyboard::State& kbState, const Keyboard::KeyboardStateTracker& kbTracker,
                           bool isClient)
{
    bool isCtrlPressed =
        kbState.IsKeyDown(Keyboard::Keys::LeftControl) || kbState.IsKeyDown(Keyboard::Keys::RightControl);

    if (isCtrlPressed)
    {
        float cameraSpeed = CameraManagerConstants::DEBUG_MOVE_SPEED_DISTANCE * dt;
        if (kbState.IsKeyDown(Keyboard::Keys::I))
            m_cameraDistance -= cameraSpeed;
        if (kbState.IsKeyDown(Keyboard::Keys::K))
            m_cameraDistance += cameraSpeed;
        if (kbState.IsKeyDown(Keyboard::Keys::U))
            m_cameraPitch += CameraManagerConstants::DEBUG_MOVE_SPEED_PITCH * dt;
        if (kbState.IsKeyDown(Keyboard::Keys::J))
            m_cameraPitch -= CameraManagerConstants::DEBUG_MOVE_SPEED_PITCH * dt;
    }

    if (kbTracker.IsKeyPressed(Keyboard::Keys::C))
    {
        ToggleView();
    }

    if (!isCtrlPressed)
    {
        m_cameraPitch += (m_targetPitch - m_cameraPitch) * CameraManagerConstants::INTERPOLATION_SPEED * dt;
        m_cameraDistance += (m_targetDistance - m_cameraDistance) * CameraManagerConstants::INTERPOLATION_SPEED * dt;
    }

    m_cameraDistance =
        std::clamp(m_cameraDistance, CameraManagerConstants::MIN_DISTANCE, CameraManagerConstants::MAX_DISTANCE);
    m_cameraPitch = std::clamp(m_cameraPitch, CameraManagerConstants::MIN_PITCH, CameraManagerConstants::MAX_PITCH);

    float radPitch = XMConvertToRadians(m_cameraPitch);

    if (isClient)
    {
        m_cameraEye.y = m_cameraTarget.y + m_cameraDistance * sinf(radPitch);
        m_cameraEye.z = m_cameraTarget.z + m_cameraDistance * cosf(radPitch);
        m_cameraEye.x = m_cameraTarget.x;
    }
    else
    {
        m_cameraEye.y = m_cameraTarget.y + m_cameraDistance * sinf(radPitch);
        m_cameraEye.z = m_cameraTarget.z - m_cameraDistance * cosf(radPitch);
        m_cameraEye.x = m_cameraTarget.x;
    }
}

Matrix CameraManager::GetViewMatrix() const
{
    return Matrix::CreateLookAt(m_cameraEye, m_cameraTarget, Vector3(0.0f, 1.0f, 0.0f));
}

Matrix CameraManager::GetProjectionMatrix(float screenWidth, float screenHeight, float fovDeg, float nearPlane,
                                          float farPlane) const
{
    float aspect = (screenHeight > 0.0f) ? (screenWidth / screenHeight) : 1.0f;
    return Matrix::CreatePerspectiveFieldOfView(XMConvertToRadians(fovDeg), aspect, nearPlane, farPlane);
}

void CameraManager::ScreenPointToRay(int screenX, int screenY, float screenWidth, float screenHeight,
                                     Vector3& outOrigin, Vector3& outDir) const
{
    Viewport viewport(0.0f, 0.0f, screenWidth, screenHeight);
    Matrix view = GetViewMatrix();
    Matrix proj = GetProjectionMatrix(screenWidth, screenHeight);

    Vector3 nearPoint = viewport.Unproject(Vector3(static_cast<float>(screenX), static_cast<float>(screenY), 0.0f),
                                           proj, view, Matrix::Identity);
    Vector3 farPoint = viewport.Unproject(Vector3(static_cast<float>(screenX), static_cast<float>(screenY), 1.0f), proj,
                                          view, Matrix::Identity);

    outOrigin = nearPoint;
    outDir = farPoint - nearPoint;
    outDir.Normalize();
}