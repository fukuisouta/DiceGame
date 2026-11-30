#pragma once

#include <SimpleMath.h>
#include "EditorContext.h"

class EditorCameraController
{
public:
    void Update(float dt, int editorMode);
    void ResetForMode(int editorMode);

    DirectX::SimpleMath::Vector3 GetPosition() const
    {
        return m_cameraPos;
    }
    DirectX::SimpleMath::Matrix GetPerspectiveView() const;
    DirectX::SimpleMath::Matrix GetPerspectiveProj(float aspectRatio) const;

private:
    DirectX::SimpleMath::Vector3 m_cameraPos = {0.0f, 0.0f, -10.0f};
    float m_cameraYaw = 0.0f;
    float m_cameraPitch = 0.0f;
    float m_moveSpeed = EditorConstants::DEFAULT_CAMERA_MOVE_SPEED;
    float m_rotateSpeed = EditorConstants::DEFAULT_CAMERA_ROTATE_SPEED;
};