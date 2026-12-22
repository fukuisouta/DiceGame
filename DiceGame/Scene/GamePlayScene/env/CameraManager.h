//--------------------------------------------------------------------------------------
// File: CameraManager.h
// 作成者: 福井爽太
// 概要: ゲームプレイ中のカメラ視点切替・スムーズ補間・行列構築・スクリーンレイ変換を行う管理クラス
//--------------------------------------------------------------------------------------
#pragma once

#include <string>
#include <DirectXMath.h>
#include <Keyboard.h>
#include <SimpleMath.h>

// ============================================================================
// カメラマネージャー用定数定義
// ============================================================================
namespace CameraManagerConstants
{
    constexpr float CAM_DEFAULT_PITCH = 48.0f;    // 標準アングルの見下ろし仰角（度）
    constexpr float CAM_DEFAULT_DISTANCE = 30.0f; // 標準アングルの注視点からの距離
    constexpr float TOP_DOWN_PITCH = 85.0f;       // 真上俯瞰視点の見下ろし仰角（度）
    constexpr float TOP_DOWN_DISTANCE = 25.0f;    // 真上俯瞰視点の注視点からの距離

    constexpr float MIN_DISTANCE = 10.0f; // 許容最小カメラ距離
    constexpr float MAX_DISTANCE = 60.0f; // 許容最大カメラ距離
    constexpr float MIN_PITCH = 15.0f;    // 許容最小仰角（度）
    constexpr float MAX_PITCH = 88.0f;    // 許容最大仰角（度）

    constexpr float DEBUG_MOVE_SPEED_DISTANCE = 20.0f; // デバッグ時の距離変更速度（単位/秒）
    constexpr float DEBUG_MOVE_SPEED_PITCH = 25.0f;    // デバッグ時の仰角変更速度（度/秒）
    constexpr float INTERPOLATION_SPEED = 10.0f;       // 視点切替時の補間スピード

    constexpr float DEFAULT_EYE_Y = 22.0f;  // 起動時の初期カメラY座標
    constexpr float DEFAULT_EYE_Z = -20.0f; // 起動時の初期カメラZ座標

    constexpr float DEFAULT_FOV_DEG = 45.0f;     // 既定の垂直視野角（度）
    constexpr float DEFAULT_NEAR_PLANE = 0.1f;   // ニアクリップ距離
    constexpr float DEFAULT_FAR_PLANE = 1000.0f; // ファークリップ距離
    constexpr float DEFAULT_ASPECT_RATIO = 1.0f; // 画面高さ0時のフォールバック用アスペクト比
}

// ============================================================================
// ゲームプレイ用カメラ管理クラス
// 視点切替補間・陣営に応じた反転配置・レイキャスト用アンプロジェクションを担当する
// ============================================================================
class CameraManager
{
public:
    CameraManager() = default;
    ~CameraManager() = default;

    /// @brief カメラの初期仰角・距離・注視点を設定する
    void Initialize(float defaultPitch = CameraManagerConstants::CAM_DEFAULT_PITCH,
                    float defaultDistance = CameraManagerConstants::CAM_DEFAULT_DISTANCE,
                    const DirectX::SimpleMath::Vector3& target = DirectX::SimpleMath::Vector3(0.0f, 0.0f, 0.0f));

    /// @brief JSONファイルからカメラ初期パラメータ（distance, pitch, target）を読み込む
    /// @return 読み込み成功時 true
    bool LoadFromJson(const std::string& filePath = "Resources/Data/camera_config.json");

    /// @brief 毎フレームの入力処理・視点補間・カメラ座標計算を実行する
    /// @param deltaTime 前フレームからの経過時間（秒）
    /// @param isClient ゲスト（2P）側として盤面反対から映すか
    void Update(float deltaTime, const DirectX::Keyboard::State& keyboardState,
                const DirectX::Keyboard::KeyboardStateTracker& keyboardTracker, bool isClient);

    /// @brief 標準斜め見下ろし視点と真上俯瞰視点を切り替える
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

    /// @brief 現在のカメラ位置・注視点からビュー変換行列を構築して返す
    DirectX::SimpleMath::Matrix GetViewMatrix() const;

    /// @brief 画面サイズに応じた透視投影プロジェクション行列を構築して返す
    DirectX::SimpleMath::Matrix GetProjectionMatrix(float screenWidth, float screenHeight,
                                                    float fovDeg = CameraManagerConstants::DEFAULT_FOV_DEG,
                                                    float nearPlane = CameraManagerConstants::DEFAULT_NEAR_PLANE,
                                                    float farPlane = CameraManagerConstants::DEFAULT_FAR_PLANE) const;

    /// @brief スクリーン座標からワールド空間のレイ（始点・正規化方向ベクトル）を算出する
    void ScreenPointToRay(int screenX, int screenY, float screenWidth, float screenHeight,
                          DirectX::SimpleMath::Vector3& outOrigin, DirectX::SimpleMath::Vector3& outDirection) const;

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

    void SetDistance(float distance)
    {
        m_cameraDistance = distance;
        m_targetDistance = distance;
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
    /// @brief Ctrl押下中のデバッグカメラ距離・仰角操作（I/K/U/J）を処理する
    void UpdateDebugControls(float deltaTime, const DirectX::Keyboard::State& keyboardState);

    /// @brief ターゲット仰角・距離への線形補間と有効範囲クランプを行う
    void InterpolateAndClampAngles(float deltaTime, bool isCtrlPressed);

    /// @brief 現在の仰角・距離・陣営（ホスト/ゲスト）からカメラのワールド座標を再計算する
    void UpdateCameraEyePosition(bool isClient);

private:
    DirectX::SimpleMath::Vector3 m_cameraTarget = {0.0f, 0.0f, 0.0f}; // 注視点座標
    DirectX::SimpleMath::Vector3 m_cameraEye = {0.0f, CameraManagerConstants::DEFAULT_EYE_Y,
                                                CameraManagerConstants::DEFAULT_EYE_Z}; // カメラのワールド座標

    float m_cameraPitch = CameraManagerConstants::CAM_DEFAULT_PITCH;       // 現在の仰角（度）
    float m_cameraDistance = CameraManagerConstants::CAM_DEFAULT_DISTANCE; // 現在の注視点距離

    bool m_isTopDownView = false;                                          // 真上俯瞰モード中フラグ
    float m_targetPitch = CameraManagerConstants::CAM_DEFAULT_PITCH;       // 補間先の仰角（度）
    float m_targetDistance = CameraManagerConstants::CAM_DEFAULT_DISTANCE; // 補間先の距離
};