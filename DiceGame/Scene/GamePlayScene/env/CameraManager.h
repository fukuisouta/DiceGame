//--------------------------------------------------------------------------------------
// File: CameraManager.h
// 作成者: 福井爽太
// 概要: ゲームプレイ中のカメラ視点切替・スムーズ補間・行列構築・スクリーンレイ変換を行う管理クラス
//--------------------------------------------------------------------------------------
#pragma once

#include <string>
#include <DirectXMath.h>
#include <SimpleMath.h>
#include <Keyboard.h>

// カメラマネージャー用定数定義
namespace CameraManagerConstants
{
    constexpr float CAM_DEFAULT_PITCH = 48.0f;    // 標準アングルの見下ろし仰角（度）
    constexpr float CAM_DEFAULT_DISTANCE = 30.0f; // 標準アングルの注視点からの距離
    constexpr float TOP_DOWN_PITCH = 85.0f;       // 真上俯瞰視点の見下ろし仰角（度）
    constexpr float TOP_DOWN_DISTANCE = 25.0f;    // 真上俯瞰視点の注視点からの距離

    constexpr float MIN_DISTANCE = 10.0f;
    constexpr float MAX_DISTANCE = 60.0f;
    constexpr float MIN_PITCH = 15.0f;
    constexpr float MAX_PITCH = 88.0f;

    constexpr float DEBUG_MOVE_SPEED_DISTANCE = 20.0f;
    constexpr float DEBUG_MOVE_SPEED_PITCH = 25.0f;
    constexpr float INTERPOLATION_SPEED = 10.0f;

    constexpr float DEFAULT_EYE_Y = 22.0f;
    constexpr float DEFAULT_EYE_Z = -20.0f;

    constexpr float DEFAULT_FOV_DEG = 45.0f;
    constexpr float DEFAULT_NEAR_PLANE = 0.1f;
    constexpr float DEFAULT_FAR_PLANE = 1000.0f;
    constexpr float DEFAULT_ASPECT_RATIO = 1.0f; // 画面高さ0時のフォールバック用アスペクト比
}

// ゲームプレイ用カメラ管理クラス
class CameraManager
{
public:
    CameraManager() = default;
    ~CameraManager() = default;

    // カメラの初期仰角・距離・注視点を設定する関数
    void Initialize(float defaultPitch = CameraManagerConstants::CAM_DEFAULT_PITCH,
                    float defaultDistance = CameraManagerConstants::CAM_DEFAULT_DISTANCE,
                    const DirectX::SimpleMath::Vector3& target = DirectX::SimpleMath::Vector3(0.0f, 0.0f, 0.0f));

    // JSONファイルからカメラ初期パラメータ（distance, pitch, target）を読み込む関数
    bool LoadFromJson(const std::string& filePath = "Resources/Data/camera_config.json");

    // 毎フレームの入力処理・視点補間・カメラ座標計算を実行する関数
    void Update(float dt, const DirectX::Keyboard::State& kbState,
                const DirectX::Keyboard::KeyboardStateTracker& kbTracker, bool isClient);

    // 標準斜め見下ろし視点と真上俯瞰視点を切り替える関数
    void ToggleView()
    {
        m_isTopDownView = !m_isTopDownView;
        if (m_isTopDownView)
        {
            m_targetPitch = CameraManagerConstants::TOP_DOWN_PITCH;
            m_targetDistance = CameraManagerConstants::TOP_DOWN_DISTANCE;
        }
        else
        {
            m_targetPitch = CameraManagerConstants::CAM_DEFAULT_PITCH;
            m_targetDistance = CameraManagerConstants::CAM_DEFAULT_DISTANCE;
        }
    }

    // 現在のカメラ位置・注視点からビュー行列を構築して取得する関数
    DirectX::SimpleMath::Matrix GetViewMatrix() const;

    // 画面サイズに応じた透視投影プロジェクション行列を構築して取得する関数
    DirectX::SimpleMath::Matrix GetProjectionMatrix(float screenWidth, float screenHeight,
                                                    float fovDeg = CameraManagerConstants::DEFAULT_FOV_DEG,
                                                    float nearPlane = CameraManagerConstants::DEFAULT_NEAR_PLANE,
                                                    float farPlane = CameraManagerConstants::DEFAULT_FAR_PLANE) const;

    // スクリーン座標からワールド空間のレイ（始点・正規化方向ベクトル）を算出する関数
    void ScreenPointToRay(int screenX, int screenY, float screenWidth, float screenHeight,
                          DirectX::SimpleMath::Vector3& outOrigin, DirectX::SimpleMath::Vector3& outDir) const;

    DirectX::SimpleMath::Vector3 GetEye() const
    {
        return m_cameraEye;
    }
    DirectX::SimpleMath::Vector3 GetTarget() const
    {
        return m_cameraTarget;
    }
    float GetPitch() const
    {
        return m_cameraPitch;
    }
    float GetDistance() const
    {
        return m_cameraDistance;
    }

    void SetPitch(float pitch)
    {
        m_cameraPitch = pitch;
        m_targetPitch = pitch;
    }

    void SetDistance(float dist)
    {
        m_cameraDistance = dist;
        m_targetDistance = dist;
    }

    void SetTarget(const DirectX::SimpleMath::Vector3& target)
    {
        m_cameraTarget = target;
    }

    bool IsTopDownView() const
    {
        return m_isTopDownView;
    }

private:
    // Ctrl押下中のデバッグカメラ距離・仰角操作を処理する関数
    void UpdateDebugControls(float dt, const DirectX::Keyboard::State& kbState);

    // ターゲット仰角・距離への線形補間と有効範囲クランプを行う関数
    void InterpolateAndClampAngles(float dt, bool isCtrlPressed);

    // 現在の仰角・距離・プレイヤー陣営（ホスト/ゲスト）からカメラのワールド座標を再計算する関数
    void UpdateCameraEyePosition(bool isClient);

private:
    DirectX::SimpleMath::Vector3 m_cameraTarget = {0.0f, 0.0f, 0.0f};
    DirectX::SimpleMath::Vector3 m_cameraEye = {0.0f, CameraManagerConstants::DEFAULT_EYE_Y,
                                                CameraManagerConstants::DEFAULT_EYE_Z};

    float m_cameraPitch = CameraManagerConstants::CAM_DEFAULT_PITCH;
    float m_cameraDistance = CameraManagerConstants::CAM_DEFAULT_DISTANCE;

    bool m_isTopDownView = false;
    float m_targetPitch = CameraManagerConstants::CAM_DEFAULT_PITCH;
    float m_targetDistance = CameraManagerConstants::CAM_DEFAULT_DISTANCE;
};