//--------------------------------------------------------------------------------------
// File: EditorCameraController.h
// 作成者: 福井爽太
// 概要: エディタ画面上の3D/2Dビューポートカメラの移動・回転・ズームおよびリセットを制御するクラス
//--------------------------------------------------------------------------------------
#pragma once

#include <SimpleMath.h>
#include "EditorContext.h"

// ============================================================================
// エディタカメラ固有定数定義
// ============================================================================
namespace EditorCameraConstants
{
    constexpr float DEFAULT_INITIAL_POS_Z = -10.0f; // 起動時の初期カメラZ座標
}

// ============================================================================
// エディタビューポート用カメラ制御クラス
// 右ドラッグ視点回転・WASDQE平行移動（Shift加速）・ホイールズーム・Fキーリセットを担当する
// ============================================================================
class EditorCameraController
{
public:
    EditorCameraController() = default;
    ~EditorCameraController() = default;

    /// @brief 毎フレームの入力（回転・移動・ズーム・リセット）に応じてカメラ姿勢を更新する
    /// @param deltaTime 前フレームからの経過時間（秒）
    /// @param editorMode 現在のエディタモード（Fキーリセット時の基準位置切替に使用）
    void Update(float deltaTime, int editorMode);

    /// @brief 指定されたエディタモードに合わせてカメラの位置・角度を初期位置へ戻す
    /// @param editorMode リセット先のエディタモード（MODE_SCENE_OBJECTS / MODE_GRID）
    void ResetForMode(int editorMode);

    /// @brief 現在のカメラのワールド座標を取得する
    DirectX::SimpleMath::Vector3 GetPosition() const
    {
        return m_cameraPos;
    }

    /// @brief 現在のカメラ姿勢から透視投影ビュー行列を生成して返す
    DirectX::SimpleMath::Matrix GetPerspectiveView() const;

    /// @brief 指定したアスペクト比から透視投影プロジェクション行列を生成して返す
    /// @param aspectRatio ビューポートの横÷縦アスペクト比
    DirectX::SimpleMath::Matrix GetPerspectiveProj(float aspectRatio) const;

private:
    /// @brief 現在のYaw/Pitch角からカメラの回転行列を生成する
    DirectX::SimpleMath::Matrix GetRotationMatrix() const;

    /// @brief 右ドラッグ操作に応じてカメラのYaw/Pitch角を更新する
    void UpdateRotation();

    /// @brief キーボード（WASDQE＋Shift加速）に応じてカメラを平行移動する
    /// @param deltaTime 前フレームからの経過時間（秒）
    /// @param forward カメラの正面方向単位ベクトル
    /// @param right カメラの右方向単位ベクトル
    void UpdateKeyboardMovement(float deltaTime, const DirectX::SimpleMath::Vector3& forward,
                                const DirectX::SimpleMath::Vector3& right);

    /// @brief マウスホイール入力に応じてカメラを前後方向へズーム移動する
    /// @param forward カメラの正面方向単位ベクトル
    void UpdateWheelZoom(const DirectX::SimpleMath::Vector3& forward);

private:
    DirectX::SimpleMath::Vector3 m_cameraPos = {0.0f, 0.0f,
                                                EditorCameraConstants::DEFAULT_INITIAL_POS_Z}; // カメラのワールド座標
    float m_cameraYaw = 0.0f;                                                                  // 左右回転角（ラジアン）
    float m_cameraPitch = 0.0f;                                                                // 上下回転角（ラジアン）
    float m_moveSpeed = EditorConstants::DEFAULT_CAMERA_MOVE_SPEED;                            // 通常時の移動速度
    float m_rotateSpeed = EditorConstants::DEFAULT_CAMERA_ROTATE_SPEED;                        // マウスドラッグ回転感度
};