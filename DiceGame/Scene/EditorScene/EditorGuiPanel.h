#pragma once

#include "GameContext.h"
#include "DiceBattleGame.h"
#include "EditorContext.h"
#include "EditorCameraController.h"
#include "EditorObjectManager.h"

class EditorGuiPanel
{
public:
    void Render(GameContext& gameContext, EditorState& state, EditorCameraController& camera,
                EditorObjectManager& objManager, const DiceBattleGame& gameLogic);
};