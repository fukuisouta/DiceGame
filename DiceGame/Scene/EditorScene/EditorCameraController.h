//--------------------------------------------------------------------------------------
// File: EditorCameraController.h
// 作成者: 福井爽太
// 概要: エディタ画面上の3D/2Dビューポートカメラの移動・回転・ズームおよびリセットを制御するクラス
//--------------------------------------------------------------------------------------
#pragma once

#include <SimpleMath.h>
#include "EditorContext.h"

// エディタカメラ固有定数定義
namespace EditorCameraConstants
{
    constexpr float DEFAULT_INITIAL_POS_Z = -10.0f; // 起動時の初期カメラZ座標
}

// エディタビューポート用カメラ制御クラス
class EditorCameraController
{
public:
    EditorCameraController() = default;
    ~EditorCameraController() = default;

    // 毎フレームの入力（マウス回転・WASDQE移動・ホイールズーム・リセット）に応じたカメラ更新
    void Update(float dt, int editorMode);

    // 指定されたエディタモードに合わせてカメラ位置・角度を初期位置へリセット
    void ResetForMode(int editorMode);

    // 現在のカメラワールド座標を取得
    DirectX::SimpleMath::Vector3 GetPosition() const
    {
        return m_cameraPos;
    }

    // 現在のカメラ姿勢から透視投影ビュー行列を生成して取得
    DirectX::SimpleMath::Matrix GetPerspectiveView() const;

    // 指定されたアスペクト比から透視投影プロジェクション行列を生成して取得
    DirectX::SimpleMath::Matrix GetPerspectiveProj(float aspectRatio) const;

private:
    // 現在のYaw/Pitch角からカメラの回転行列を生成する関数
    DirectX::SimpleMath::Matrix GetRotationMatrix() const;

    // 右ドラッグによるカメラ視点回転を更新する関数
    void UpdateRotation();

    // キーボード（WASDQE＋Shift加速）によるカメラ平行移動を更新する関数
    void UpdateKeyboardMovement(float dt, const DirectX::SimpleMath::Vector3& forward,
                                const DirectX::SimpleMath::Vector3& right);

    // マウスホイールによる前後ズーム移動を更新する関数
    void UpdateWheelZoom(const DirectX::SimpleMath::Vector3& forward);

private:
    DirectX::SimpleMath::Vector3 m_cameraPos = {0.0f, 0.0f, EditorCameraConstants::DEFAULT_INITIAL_POS_Z};
    float m_cameraYaw = 0.0f;
    float m_cameraPitch = 0.0f;
    float m_moveSpeed = EditorConstants::DEFAULT_CAMERA_MOVE_SPEED;
    float m_rotateSpeed = EditorConstants::DEFAULT_CAMERA_ROTATE_SPEED;
};