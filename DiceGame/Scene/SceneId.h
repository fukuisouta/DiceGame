//--------------------------------------------------------------------------------------
// File: SceneId.h
//
// シーンID
//
// Date: 2026.3.21
// Author: Hideyasu Imase
//--------------------------------------------------------------------------------------
#pragma once

#include <cstdint>

enum class SceneId : uint8_t
{
	BaseScene,
    TitleScene,
    SelectScene,
	ModelTestScene,
    EditorScene,
    //GamePlayScene
    OriginalGamePlayScene, 
    AdvanceGamePlayScene ,
    LobbyScene,
    MultiSearchScene,
    //動画作成用
    TrailerIntroScene
};
