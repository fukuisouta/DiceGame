//--------------------------------------------------------------------------------------
// File: OriginalGamePlayScene.cpp
// 作成者: 福井爽太
// 概要: オリジナルルールモードのゲームプレイシーンを制御する派生クラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "OriginalGamePlayScene.h"

void OriginalGamePlayScene::OnModeEnter(GameContext& gameContext)
{
    m_modeCoordinator.OnEnter(gameContext, GetLogManager());
}

void OriginalGamePlayScene::OnModeUpdate(float deltaTime, GameContext& gameContext)
{
    (void)deltaTime;
    m_modeCoordinator.Update(gameContext, GetGameLogic(), GetMovementController(), GetNetworkSyncCoordinator());
}

void OriginalGamePlayScene::OnModeRender2D(ID3D11DeviceContext* context, float screenWidth, float screenHeight,
                                           GameContext& gameContext)
{
    (void)context;
    (void)screenHeight;
    m_modeCoordinator.Render2D(screenWidth, gameContext, GetGameLogic());
}