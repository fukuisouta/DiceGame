//--------------------------------------------------------------------------------------
// File: CameraController.h
// 作成者: 福井爽太
// 概要: カメラのパラメーター設定・行列計算およびキー入力操作を行う制御クラス（ヘッダオンリー実装）
//--------------------------------------------------------------------------------------
#pragma once

#include <string>
#include <fstream>
#include <cmath>
#include <algorithm>
#include <DirectXMath.h>
#include <SimpleMath.h>
#include <Keyboard.h>
#include <nlohmann/json.hpp>

// カメラコントローラー用定数定義
namespace CameraControllerConstants
{
    constexpr float DEFAULT_EYE_X = 0.0f;     // カメラ初期位置X
    constexpr float DEFAULT_EYE_Y = 22.0f;    // カメラ初期位置Y
    constexpr float DEFAULT_EYE_Z = -20.0f;   // カメラ初期位置Z
    constexpr float DEFAULT_PITCH = 48.0f;    // デフォルトの見下ろし仰角（度）
    constexpr float DEFAULT_DISTANCE = 30.0f; // デフォルトの注視点からの距離

    constexpr float MIN_PITCH_DEGREE = 15.0f;   // 仰角の最小値（度）
    constexpr float MAX_PITCH_DEGREE = 85.0f;   // 仰角の最大値（度）
    constexpr float MIN_DISTANCE = 8.0f;        // 注視点距離の最小値
    constexpr float MAX_DISTANCE = 60.0f;       // 注視点距離の最大値
    constexpr float PITCH_ADJUST_SPEED = 45.0f; // 仰角調整速度（度/秒）
    constexpr float ZOOM_ADJUST_SPEED = 20.0f;  // ズーム距離調整速度（単位/秒）

    constexpr float FOV_ANGLE_DEGREE = 45.0f; // 透視投影画角（度）
    constexpr float NEAR_Z = 0.1f;            // ニアクリップ距離
    constexpr float FAR_Z = 200.0f;           // ファークリップ距離
    constexpr int JSON_INDENT_SPACES = 4;     // JSON保存時のインデント幅
}

// カメラのパラメーター設定・行列計算およびキー入力操作を行う制御クラス
class CameraController
{
public:
    CameraController() = default;
    ~CameraController() = default;

    // カメラ設定（ピッチ角・距離・ターゲット等）をJSONファイルから読み込む関数
    // 引数 filePath: 読み込み対象のJSONファイルパス
    void LoadConfig(const std::string& filePath)
    {
        std::ifstream file(filePath);
        if (!file.is_open())
        {
            return;
        }

        try
        {
            nlohmann::json j = {};
            file >> j;

            m_pitch = j.value("pitch", m_pitch);
            m_distance = j.value("distance", m_distance);

            if (j.contains("target") && j["target"].is_array() && j["target"].size() >= 3)
            {
                m_target.x = j["target"][0].get<float>();
                m_target.y = j["target"][1].get<float>();
                m_target.z = j["target"][2].get<float>();
            }

            UpdateEyePosition();
        }
        catch (...)
        {
        }
    }

    // 現在のカメラ設定をJSONファイルへ書き出し保存する関数
    // 引数 filePath: 出力先のJSONファイルパス
    void SaveConfig(const std::string& filePath) const
    {
        nlohmann::json j = {};
        j["pitch"] = m_pitch;
        j["distance"] = m_distance;
        j["target"] = {m_target.x, m_target.y, m_target.z};
        j["eye"] = {m_eye.x, m_eye.y, m_eye.z};

        std::ofstream file(filePath);
        if (!file.is_open())
        {
            return;
        }
        file << j.dump(CameraControllerConstants::JSON_INDENT_SPACES);
    }

    // 毎フレームのキーボード入力による視点操作更新を実行する関数
    // 引数 dt: デルタタイム, kbState: キーボード状態, isCtrlPressed: Ctrlキーが押下されているかのフラグ
    void Update(float dt, const DirectX::Keyboard::State& kbState, bool isCtrlPressed)
    {
        if (!isCtrlPressed)
        {
            return;
        }

        if (kbState.Up)
        {
            m_pitch += CameraControllerConstants::PITCH_ADJUST_SPEED * dt;
        }
        if (kbState.Down)
        {
            m_pitch -= CameraControllerConstants::PITCH_ADJUST_SPEED * dt;
        }
        if (kbState.PageUp)
        {
            m_distance -= CameraControllerConstants::ZOOM_ADJUST_SPEED * dt;
        }
        if (kbState.PageDown)
        {
            m_distance += CameraControllerConstants::ZOOM_ADJUST_SPEED * dt;
        }

        m_pitch = std::clamp(m_pitch, CameraControllerConstants::MIN_PITCH_DEGREE,
                             CameraControllerConstants::MAX_PITCH_DEGREE);
        m_distance =
            std::clamp(m_distance, CameraControllerConstants::MIN_DISTANCE, CameraControllerConstants::MAX_DISTANCE);

        UpdateEyePosition();
    }

    // 算出したビュー行列を取得する関数
    // 戻り値: ビュー変換行列
    DirectX::SimpleMath::Matrix GetViewMatrix() const
    {
        return DirectX::SimpleMath::Matrix::CreateLookAt(m_eye, m_target, DirectX::SimpleMath::Vector3::Up);
    }

    // 画面のアスペクト比に応じた透視投影（Perspective）プロジェクション行列を算出して取得する関数
    // 引数 aspectRatio: 画面のアスペクト比（幅 / 高さ）
    // 戻り値: プロジェクション変換行列
    DirectX::SimpleMath::Matrix GetProjectionMatrix(float aspectRatio) const
    {
        return DirectX::SimpleMath::Matrix::CreatePerspectiveFieldOfView(
            DirectX::XMConvertToRadians(CameraControllerConstants::FOV_ANGLE_DEGREE), aspectRatio,
            CameraControllerConstants::NEAR_Z, CameraControllerConstants::FAR_Z);
    }

private:
    // 現在のピッチ角・距離・注視点からカメラのワールド座標（m_eye）を再計算するヘルパー関数
    void UpdateEyePosition()
    {
        const float pitchRad = DirectX::XMConvertToRadians(m_pitch);
        m_eye.x = m_target.x;
        m_eye.y = m_target.y + m_distance * std::sin(pitchRad);
        m_eye.z = m_target.z - m_distance * std::cos(pitchRad);
    }

private:
    DirectX::SimpleMath::Vector3 m_eye = {CameraControllerConstants::DEFAULT_EYE_X,
                                          CameraControllerConstants::DEFAULT_EYE_Y,
                                          CameraControllerConstants::DEFAULT_EYE_Z}; // カメラのワールド空間座標位置

    DirectX::SimpleMath::Vector3 m_target = {0.0f, 0.0f, 0.0f}; // カメラが注視するターゲット座標

    float m_pitch = CameraControllerConstants::DEFAULT_PITCH;       // カメラの見下ろし仰角（度）
    float m_distance = CameraControllerConstants::DEFAULT_DISTANCE; // 注視点からの距離
};