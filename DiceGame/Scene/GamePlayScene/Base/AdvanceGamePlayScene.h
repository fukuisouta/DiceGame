//--------------------------------------------------------------------------------------
// File: AdvanceGamePlayScene.h
// 作成者: 福井爽太
// 概要: アドバンスモード（陣地色塗り＋総合スコア判定ルール）のゲームプレイシーンを制御する派生クラス
//--------------------------------------------------------------------------------------
#pragma once

#include "../Base/GamePlaySceneBase.h"
#include "AdvanceModeCoordinator.h"

// ============================================================================
// アドバンスモード用ゲームプレイシーンクラス
// 共通のゲーム進行は GamePlaySceneBase に委譲し、モード固有処理のみ Coordinator へ中継する
// ============================================================================
class AdvanceGamePlayScene : public GamePlaySceneBase
{
public:
    AdvanceGamePlayScene() = default;
    ~AdvanceGamePlayScene() override = default;

protected:
    /// @brief アドバンスモード固有の開始時初期化（陣地塗りルール有効化・ロール判定）を行う
    void OnModeEnter(GameContext& gameContext) override;

    /// @brief アドバンスモード固有の毎フレーム更新（オンラインターン同期）を行う
    /// @param deltaTime 前フレームからの経過時間（秒）
    void OnModeUpdate(float deltaTime, GameContext& gameContext) override;

    /// @brief アドバンスモード固有の2D HUD（相手思考中表示など）を描画する
    void OnModeRender2D(ID3D11DeviceContext* context, float screenWidth, float screenHeight,
                        GameContext& gameContext) override;

    /// @brief モード固有の盤面ターゲット選択中かどうかを返す
    bool IsModeSelectingTarget() const override;

    /// @brief モード固有のグリッドクリック入力を処理する
    void OnModeGridClicked(int gridX, int gridY, GameContext& gameContext) override;

private:
    AdvanceModeCoordinator m_modeCoordinator = {};
};