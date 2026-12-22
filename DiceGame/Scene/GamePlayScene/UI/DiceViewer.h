//--------------------------------------------------------------------------------------
// File: DiceViewer.h
// 作成者: 福井爽太
// 概要: 単体ダイスの自由回転・ズーム詳細チェック用モデル・カメラビュー管理クラス
//--------------------------------------------------------------------------------------
#pragma once

#include <DirectXMath.h>
#include <Mouse.h>
#include "SimpleMath.h"

// ============================================================================
// ダイスビューワー定数定義
// ============================================================================
namespace ViewerConstants
{
    constexpr float DEFAULT_CAMERA_DISTANCE = 5.0f;      // デフォルトカメラ距離
    constexpr float DEFAULT_DRAG_SENSITIVITY = 0.005f;   // マウスドラッグ回転感度（rad/px）
    constexpr float MIN_CAMERA_DISTANCE = 2.0f;          // カメラ最短距離
    constexpr float MAX_CAMERA_DISTANCE = 15.0f;         // カメラ最遠距離
    constexpr float DEFAULT_ASPECT_RATIO = 16.0f / 9.0f; // 標準アスペクト比
    constexpr float FOV_ANGLE_DEGREE = 45.0f;            // 画角（度）
    constexpr float NEAR_Z = 0.1f;                       // ニアクリップ距離
    constexpr float FAR_Z = 100.0f;                      // ファークリップ距離
    constexpr float WHEEL_ZOOM_SCALE = 0.003f;           // ホイールズーム倍率
}

// ============================================================================
// 単体ダイスの自由回転・ズーム詳細チェック用モデル・カメラビュー
// ============================================================================
class DiceViewer
{
public:
    DiceViewer() = default;
    ~DiceViewer() = default;

    /// @brief アスペクト比の設定およびカメラ姿勢の初期化を行う
    /// @param aspectRatio 画面アスペクト比
    void Initialize(float aspectRatio)
    {
        m_aspectRatio = aspectRatio;
        ResetCamera();
    }

    /// @brief アスペクト比を再設定する
    /// @param aspectRatio 画面アスペクト比
    void SetAspectRatio(float aspectRatio)
    {
        m_aspectRatio = aspectRatio;
    }

    /// @brief ビューワーモードを開始（表示）する
    void Open()
    {
        m_isOpen = true;
    }

    /// @brief ビューワーモードを終了（非表示）しドラッグ状態を解除する
    void Close()
    {
        m_isOpen = false;
        m_isDragging = false;
    }

    /// @brief ビューワーが開かれているかを返す
    /// @return 開いている場合 true
    bool IsOpen() const
    {
        return m_isOpen;
    }

    /// @brief カメラ距離および回転姿勢をデフォルトにリセットする
    void ResetCamera()
    {
        m_rotation = DirectX::SimpleMath::Quaternion::Identity;
        m_cameraDistance = ViewerConstants::DEFAULT_CAMERA_DISTANCE;
        m_isDragging = false;
    }

    /// @brief ダイスの元の向き（回転姿勢）を引き継いでカメラ距離と回転をリセットする
    /// @param initialRotation 引き継ぐ回転姿勢
    void ResetCameraWithRotation(const DirectX::SimpleMath::Quaternion& initialRotation)
    {
        m_rotation = initialRotation;
        m_cameraDistance = ViewerConstants::DEFAULT_CAMERA_DISTANCE;
        m_isDragging = false;
    }

    /// @brief ドラッグ回転およびホイールズームを更新する
    /// @param mouseState マウス状態
    /// @param dt 経過時間（秒）
    void Update(const DirectX::Mouse::State& mouseState, float dt);

    /// @brief ダイスモデルのワールド行列を取得する
    DirectX::SimpleMath::Matrix GetWorldMatrix() const;

    /// @brief ビューワーカメラのビュー行列を取得する
    DirectX::SimpleMath::Matrix GetViewMatrix() const;

    /// @brief ビューワーカメラのプロジェクション行列を取得する
    DirectX::SimpleMath::Matrix GetProjectionMatrix() const;

private:
    /// @brief マウス左ドラッグ操作によるダイス回転クォータニオン更新を行う
    void UpdateDragRotation(const DirectX::Mouse::State& mouseState);

    /// @brief マウスホイール操作によるカメラ距離ズーム更新を行う
    void UpdateWheelZoom(int scrollWheelValue);

private:
    bool m_isOpen = false;     // モードオープン表示フラグ
    bool m_isDragging = false; // ドラッグ状態フラグ
    int m_lastMouseX = 0;      // 前フレームのマウスX座標
    int m_lastMouseY = 0;      // 前フレームのマウスY座標
    int m_lastScrollWheel = 0; // 前フレームのホイール累計値

    float m_sensitivity = ViewerConstants::DEFAULT_DRAG_SENSITIVITY;   // マウスドラッグ回転感度
    float m_cameraDistance = ViewerConstants::DEFAULT_CAMERA_DISTANCE; // カメラ距離
    float m_minDistance = ViewerConstants::MIN_CAMERA_DISTANCE;        // 最短距離
    float m_maxDistance = ViewerConstants::MAX_CAMERA_DISTANCE;        // 最遠距離
    float m_aspectRatio = ViewerConstants::DEFAULT_ASPECT_RATIO;       // 画面アスペクト比

    DirectX::SimpleMath::Quaternion m_rotation = DirectX::SimpleMath::Quaternion::Identity; // 回転姿勢
};