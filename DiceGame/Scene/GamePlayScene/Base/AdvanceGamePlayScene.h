//--------------------------------------------------------------------------------------
// File: AdvanceGamePlayScene.h
// 作成者: 福井爽太
// 概要: アドバンスモード（スキルカード要素を追加したゲームモード）のゲームプレイシーンを制御する派生クラス
//--------------------------------------------------------------------------------------
#pragma once

#include "../Base/GamePlaySceneBase.h"
#include "AdvanceModeCoordinator.h"

// アドバンスモード用ゲームプレイシーンクラス
class AdvanceGamePlayScene : public GamePlaySceneBase
{
public:
    AdvanceGamePlayScene() = default;
    ~AdvanceGamePlayScene() override = default;

protected:
    // アドバンスモード固有の開始時初期化を行う関数
    void OnModeEnter(GameContext& gameContext) override;

    // アドバンスモード固有のフレーム更新を行う関数
    void OnModeUpdate(float dt, GameContext& gameContext) override;

    // アドバンスモード固有の2D HUD・スキルUI描画を行う関数
    void OnModeRender2D(ID3D11DeviceContext* context, float screenWidth, float screenHeight,
                        GameContext& gameContext) override;

    // 現在スキルターゲット選択中かどうかを返す関数
    bool IsModeSelectingTarget() const override;

    // スキルターゲット選択時のグリッドクリックを処理する関数
    void OnModeGridClicked(int gridX, int gridY, GameContext& gameContext) override;

private:
    AdvanceModeCoordinator m_modeCoordinator = {};
};