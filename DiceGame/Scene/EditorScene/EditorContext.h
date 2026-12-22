//--------------------------------------------------------------------------------------
// File: EditorContext.h
// 作成者: 福井爽太
// 概要: エディタコンポーネント間で共有する各種定数および状態構造体（EditorState）を定義するヘッダ
//--------------------------------------------------------------------------------------
#pragma once

#include <SimpleMath.h>
#include <string>
#include <vector>
#include "Framework/ObjectData.h"

// ============================================================================
// エディタのモード・カメラ・当たり判定に関する共通定数
// ============================================================================
namespace EditorConstants
{
    constexpr int MODE_GRID = 0;                // 盤面グリッド編集モード
    constexpr int MODE_SCENE_OBJECTS = 1;       // 3D/2Dオブジェクト配置編集モード
    constexpr int INVALID_SELECTION_INDEX = -1; // オブジェクト未選択状態を示すインデックス

    constexpr float DEFAULT_GRID_CELL_SIZE = 2.0f; // 盤面1マスのワールド幅

    constexpr float DEFAULT_CAMERA_MOVE_SPEED = 15.0f;    // カメラ通常移動速度
    constexpr float FAST_CAMERA_MOVE_SPEED_SCALE = 2.5f;  // Shift押下時のカメラ高速移動倍率
    constexpr float DEFAULT_CAMERA_ROTATE_SPEED = 0.005f; // マウスドラッグ時のカメラ回転感度
    constexpr float MOUSE_WHEEL_ZOOM_SCALE = 2.0f;        // ホイール操作時のズーム倍率
    constexpr float CAMERA_PITCH_LIMIT_MARGIN = 0.1f;     // 真上・真下でのジンバルロックを防ぐピッチ余白

    constexpr float FOV_ANGLE_Y = 45.0f;  // 透視投影の垂直視野角（度）
    constexpr float NEAR_PLANE = 0.1f;    // ニアクリップ距離
    constexpr float FAR_PLANE = 1000.0f;  // ファークリップ距離
    constexpr float ORTHO_HEIGHT = 10.0f; // 2D正射影ビューの表示高さ（ワールド単位）

    constexpr float DUP_OFFSET_X = 0.5f;  // 複製・貼り付け時に元と重ならないようずらすX距離
    constexpr float DUP_OFFSET_Y = -0.5f; // 複製・貼り付け時に元と重ならないようずらすY距離

    constexpr float RAY_EPSILON = 0.0001f;  // レイ交差判定でのゼロ除算防止用イプシロン
    constexpr float AABB_HALF_SCALE = 0.5f; // スケールから中心→境界までの半幅を求める係数
    constexpr size_t TAG_BUFFER_SIZE = 64;  // ImGuiタグ入力欄のバッファ長
}

// ============================================================================
// エディタUIレイアウト・初期スケール・操作感度に関する定数
// ============================================================================
namespace EditorStyleConstants
{
    constexpr float RIGHT_PANEL_WIDTH = 320.0f;    // 右側サイドパネルの固定幅 (px)
    constexpr float TOP_TOOLBAR_HEIGHT = 38.0f;    // 上部ツールバーの高さ (px)
    constexpr float RIGHT_PANEL_TOP_RATIO = 0.45f; // 右パネル全体に対する上段（Info）の高さ比率

    constexpr float DEFAULT_2D_SCALE_X = 3.0f; // ドロップ直後の2D画像オブジェクトの初期幅
    constexpr float DEFAULT_2D_SCALE_Y = 1.5f; // ドロップ直後の2D画像オブジェクトの初期高さ
    constexpr float DEFAULT_2D_SCALE_Z = 0.2f; // 2D画像オブジェクトの当たり判定用厚み
    constexpr float SKY_MODEL_SCALE = 100.0f;  // 天球モデル追加時の初期拡大率

    constexpr float CAM_RESET_2D_POS_Z = -10.0f; // 2Dモードへ切り替えた際のカメラZ位置
    constexpr float CAM_RESET_3D_POS_Y = 22.0f;  // 3Dモードへ切り替えた際のカメラY位置
    constexpr float CAM_RESET_3D_POS_Z = -20.0f; // 3Dモードへ切り替えた際のカメラZ位置

    constexpr float DRAG_POS_SPEED = 0.1f;    // インスペクタでの位置ドラッグ感度
    constexpr float DRAG_ROT_SPEED = 1.0f;    // インスペクタでの回転ドラッグ感度（度）
    constexpr float DRAG_SCALE_SPEED = 0.05f; // インスペクタでのスケールドラッグ感度

    constexpr float NDC_CENTER = 1.0f;          // NDC[-1, +1] を [0, 2] へシフトする基準値
    constexpr float SCREEN_CENTER_RATIO = 0.5f; // [0, 2] を [0, 1] へ正規化する係数
}

// ============================================================================
// エディタコンポーネント間で共有する実行時状態構造体
// ============================================================================
struct EditorState
{
    int editorMode = EditorConstants::MODE_SCENE_OBJECTS; // 現在の編集モード（MODE_GRID / MODE_SCENE_OBJECTS）
    bool isPlaying = false;                               // プレビュー再生モード中か
    bool transitionToPlayScene = false;                   // プレビュー中のStart押下によるゲーム本編遷移要求
    std::string currentFilePath = "Resources/Data/title_scene.json"; // 現在開いているシーンJSONのパス

    std::vector<PlacedObject> placedObjects = {};                 // シーン上に配置されている全オブジェクト
    int selectedIndex = EditorConstants::INVALID_SELECTION_INDEX; // 現在選択中オブジェクトのインデックス

    DirectX::SimpleMath::Vector3 sceneRootPosition = {0.0f, 0.0f, 0.0f}; // シーン全体の平行移動オフセット
    DirectX::SimpleMath::Vector3 sceneRootRotation = {0.0f, 0.0f, 0.0f}; // シーン全体の回転オフセット（度）

    DirectX::SimpleMath::Matrix activeView =
        DirectX::SimpleMath::Matrix::Identity; // レイキャスト・ボタン投影で使う現在のビュー行列
    DirectX::SimpleMath::Matrix activeProj =
        DirectX::SimpleMath::Matrix::Identity; // レイキャスト・ボタン投影で使う現在の射影行列

    bool isStartHovered = false; // プレビュー時にStartボタンへマウスが乗っているか
    bool isExitHovered = false;  // プレビュー時にExitボタンへマウスが乗っているか
};