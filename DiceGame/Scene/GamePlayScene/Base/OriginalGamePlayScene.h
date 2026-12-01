//--------------------------------------------------------------------------------------
// File: OriginalGamePlayScene.h
// 作成者: 福井爽太
// 概要: オリジナルルールモードのゲームプレイシーンを制御する派生クラス
//--------------------------------------------------------------------------------------
#pragma once

#include "GamePlaySceneBase.h"
#include "OriginalModeCoordinator.h"

// オリジナルモード用ゲームプレイシーンクラス
class OriginalGamePlayScene : public GamePlaySceneBase
{
public:
    OriginalGamePlayScene() = default;
    ~OriginalGamePlayScene() override = default;

protected:
    // オリジナルモード固有の開始時初期化を行う関数
    void OnModeEnter(GameContext& gameContext) override;

    // オリジナルモード固有のフレーム更新を行う関数
    void OnModeUpdate(float dt, GameContext& gameContext) override;

    // オリジナルモード固有の2D HUD描画を行う関数
    void OnModeRender2D(ID3D11DeviceContext* context, float screenWidth, float screenHeight,
                        GameContext& gameContext) override;

    // オリジナルモードは特殊スキルターゲット選択を持たないため常にfalseを返す関数
    bool IsModeSelectingTarget() const override
    {
        return false;
    }

    // オリジナルモード固有のグリッドクリック処理（未使用）
    void OnModeGridClicked(int gridX, int gridY, GameContext& gameContext) override
    {
        (void)gridX;
        (void)gridY;
        (void)gameContext;
    }

private:
    OriginalModeCoordinator m_modeCoordinator = {};
};