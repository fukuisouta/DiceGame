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

namespace EditorConstants
{
    constexpr int MODE_GRID = 0;                // 盤面グリッド編集モード
    constexpr int MODE_SCENE_OBJECTS = 1;       // 3D/2Dオブジェクト配置編集モード
    constexpr int INVALID_SELECTION_INDEX = -1; // オブジェクト未選択時のインデックス

    constexpr float DEFAULT_GRID_CELL_SIZE = 2.0f;

    constexpr float DEFAULT_CAMERA_MOVE_SPEED = 15.0f;
    constexpr float FAST_CAMERA_MOVE_SPEED_SCALE = 2.5f;
    constexpr float DEFAULT_CAMERA_ROTATE_SPEED = 0.005f;
    constexpr float MOUSE_WHEEL_ZOOM_SCALE = 2.0f;
    constexpr float CAMERA_PITCH_LIMIT_MARGIN = 0.1f;

    constexpr float FOV_ANGLE_Y = 45.0f;
    constexpr float NEAR_PLANE = 0.1f;
    constexpr float FAR_PLANE = 1000.0f;
    constexpr float ORTHO_HEIGHT = 10.0f;

    constexpr float DUP_OFFSET_X = 0.5f;
    constexpr float DUP_OFFSET_Y = -0.5f;

    constexpr float RAY_EPSILON = 0.0001f;
    constexpr float AABB_HALF_SCALE = 0.5f;
    constexpr size_t TAG_BUFFER_SIZE = 64;
}

namespace EditorStyleConstants
{
    constexpr float RIGHT_PANEL_WIDTH = 320.0f;
    constexpr float TOP_TOOLBAR_HEIGHT = 38.0f;
    constexpr float RIGHT_PANEL_TOP_RATIO = 0.45f;

    constexpr float DEFAULT_2D_SCALE_X = 3.0f;
    constexpr float DEFAULT_2D_SCALE_Y = 1.5f;
    constexpr float DEFAULT_2D_SCALE_Z = 0.2f;
    constexpr float SKY_MODEL_SCALE = 100.0f;

    constexpr float CAM_RESET_2D_POS_Z = -10.0f;
    constexpr float CAM_RESET_3D_POS_Y = 22.0f;
    constexpr float CAM_RESET_3D_POS_Z = -20.0f;

    constexpr float DRAG_POS_SPEED = 0.1f;
    constexpr float DRAG_ROT_SPEED = 1.0f;
    constexpr float DRAG_SCALE_SPEED = 0.05f;

    constexpr float NDC_CENTER = 1.0f;
    constexpr float SCREEN_CENTER_RATIO = 0.5f;
}

// エディタコンポーネント間で共有する状態
struct EditorState
{
    int editorMode = EditorConstants::MODE_SCENE_OBJECTS;
    bool isPlaying = false;
    bool transitionToPlayScene = false;
    std::string currentFilePath = "Resources/Data/title_scene.json";

    std::vector<PlacedObject> placedObjects = {};
    int selectedIndex = EditorConstants::INVALID_SELECTION_INDEX;

    DirectX::SimpleMath::Vector3 sceneRootPosition = {0.0f, 0.0f, 0.0f};
    DirectX::SimpleMath::Vector3 sceneRootRotation = {0.0f, 0.0f, 0.0f};

    DirectX::SimpleMath::Matrix activeView = DirectX::SimpleMath::Matrix::Identity;
    DirectX::SimpleMath::Matrix activeProj = DirectX::SimpleMath::Matrix::Identity;

    bool isStartHovered = false;
    bool isExitHovered = false;
};