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

//--------------------------------------------------------------------------------------
// JSONからの初期カメラ設定読み込み
//--------------------------------------------------------------------------------------
bool CameraManager::LoadFromJson(const std::string& filePath)
{
    std::ifstream cameraFile(filePath);
    if (!cameraFile.is_open())
    {
        return false;
    }

    try
    {
        nlohmann::json configJson = {};
        cameraFile >> configJson;
        if (configJson.contains("distance"))
        {
            SetDistance(configJson["distance"].get<float>());
        }
        if (configJson.contains("pitch"))
        {
            SetPitch(configJson["pitch"].get<float>());
        }
        if (configJson.contains("target"))
        {
            const DirectX::SimpleMath::Vector3 target(configJson["target"]["x"].get<float>(),
                                                      configJson["target"]["y"].get<float>(),
                                                      configJson["target"]["z"].get<float>());
            SetTarget(target);
        }
        return true;
    }
    catch (...)
    {
        return false;
    }
}

//--------------------------------------------------------------------------------------
// デバッグ操作・補間・カメラ座標更新
//--------------------------------------------------------------------------------------
void CameraManager::UpdateDebugControls(float deltaTime, const DirectX::Keyboard::State& keyboardState)
{
    const float distanceStep = CameraManagerConstants::DEBUG_MOVE_SPEED_DISTANCE * deltaTime;
    if (keyboardState.IsKeyDown(DirectX::Keyboard::Keys::I))
    {
        m_cameraDistance -= distanceStep;
    }
    if (keyboardState.IsKeyDown(DirectX::Keyboard::Keys::K))
    {
        m_cameraDistance += distanceStep;
    }
    if (keyboardState.IsKeyDown(DirectX::Keyboard::Keys::U))
    {
        m_cameraPitch += CameraManagerConstants::DEBUG_MOVE_SPEED_PITCH * deltaTime;
    }
    if (keyboardState.IsKeyDown(DirectX::Keyboard::Keys::J))
    {
        m_cameraPitch -= CameraManagerConstants::DEBUG_MOVE_SPEED_PITCH * deltaTime;
    }
}

void CameraManager::InterpolateAndClampAngles(float deltaTime, bool isCtrlPressed)
{
    // Ctrl押下中の手動デバッグ操作と衝突しないよう、通常時のみ目標角度へ補間する
    if (!isCtrlPressed)
    {
        m_cameraPitch += (m_targetPitch - m_cameraPitch) * CameraManagerConstants::INTERPOLATION_SPEED * deltaTime;
        m_cameraDistance +=
            (m_targetDistance - m_cameraDistance) * CameraManagerConstants::INTERPOLATION_SPEED * deltaTime;
    }

    m_cameraDistance =
        std::clamp(m_cameraDistance, CameraManagerConstants::MIN_DISTANCE, CameraManagerConstants::MAX_DISTANCE);
    m_cameraPitch = std::clamp(m_cameraPitch, CameraManagerConstants::MIN_PITCH, CameraManagerConstants::MAX_PITCH);
}

void CameraManager::UpdateCameraEyePosition(bool isClient)
{
    const float pitchRadians = DirectX::XMConvertToRadians(m_cameraPitch);
    // 2P（クライアント）側は自陣が手前に来るようZ符号を反転して配置する
    const float zSign = isClient ? 1.0f : -1.0f;

    m_cameraEye.x = m_cameraTarget.x;
    m_cameraEye.y = m_cameraTarget.y + m_cameraDistance * std::sin(pitchRadians);
    m_cameraEye.z = m_cameraTarget.z + (zSign * m_cameraDistance * std::cos(pitchRadians));
}

void CameraManager::Update(float deltaTime, const DirectX::Keyboard::State& keyboardState,
                           const DirectX::Keyboard::KeyboardStateTracker& keyboardTracker, bool isClient)
{
    const bool isCtrlPressed = keyboardState.IsKeyDown(DirectX::Keyboard::Keys::LeftControl) ||
                               keyboardState.IsKeyDown(DirectX::Keyboard::Keys::RightControl);

    if (isCtrlPressed)
    {
        UpdateDebugControls(deltaTime, keyboardState);
    }

    if (keyboardTracker.IsKeyPressed(DirectX::Keyboard::Keys::C))
    {
        ToggleView();
    }

    InterpolateAndClampAngles(deltaTime, isCtrlPressed);
    UpdateCameraEyePosition(isClient);
}

//--------------------------------------------------------------------------------------
// 行列生成・スクリーン座標からのレイ算出
//--------------------------------------------------------------------------------------
DirectX::SimpleMath::Matrix CameraManager::GetViewMatrix() const
{
    return DirectX::SimpleMath::Matrix::CreateLookAt(m_cameraEye, m_cameraTarget,
                                                     DirectX::SimpleMath::Vector3(0.0f, 1.0f, 0.0f));
}

DirectX::SimpleMath::Matrix CameraManager::GetProjectionMatrix(float screenWidth, float screenHeight, float fovDeg,
                                                               float nearPlane, float farPlane) const
{
    const float aspectRatio =
        (screenHeight > 0.0f) ? (screenWidth / screenHeight) : CameraManagerConstants::DEFAULT_ASPECT_RATIO;
    return DirectX::SimpleMath::Matrix::CreatePerspectiveFieldOfView(DirectX::XMConvertToRadians(fovDeg), aspectRatio,
                                                                     nearPlane, farPlane);
}

void CameraManager::ScreenPointToRay(int screenX, int screenY, float screenWidth, float screenHeight,
                                     DirectX::SimpleMath::Vector3& outOrigin,
                                     DirectX::SimpleMath::Vector3& outDirection) const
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
    outDirection = farPoint - nearPoint;
    outDirection.Normalize();
}