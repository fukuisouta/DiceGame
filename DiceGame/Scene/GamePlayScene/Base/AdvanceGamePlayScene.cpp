//--------------------------------------------------------------------------------------
// File: AdvanceGamePlayScene.cpp
// 作成者: 福井爽太
// 概要: アドバンスモード（陣地色塗り＋総合スコア判定ルール）のゲームプレイシーンを制御する派生クラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "AdvanceGamePlayScene.h"

void AdvanceGamePlayScene::OnModeEnter(GameContext& gameContext)
{
    m_modeCoordinator.OnEnter(gameContext, *this, GetGameLogic(), GetMovementController(), GetNetworkSyncCoordinator());
}

void AdvanceGamePlayScene::OnModeUpdate(float deltaTime, GameContext& gameContext)
{
    m_modeCoordinator.Update(deltaTime, gameContext, *this, GetGameLogic(), GetMovementController(),
                             GetNetworkSyncCoordinator(), GetParticleManager());
}

void AdvanceGamePlayScene::OnModeRender2D(ID3D11DeviceContext* context, float screenWidth, float screenHeight,
                                          GameContext& gameContext)
{
    m_modeCoordinator.Render2D(context, screenWidth, screenHeight, gameContext, GetGameLogic(), GetMovementController(),
                               GetCameraManager(), GetUIController());
}

bool AdvanceGamePlayScene::IsModeSelectingTarget() const
{
    return m_modeCoordinator.IsSelectingTarget();
}

void AdvanceGamePlayScene::OnModeGridClicked(int gridX, int gridY, GameContext& gameContext)
{
    m_modeCoordinator.OnGridClicked(gridX, gridY, gameContext, *this, GetGameLogic(), GetNetworkSyncCoordinator());
}