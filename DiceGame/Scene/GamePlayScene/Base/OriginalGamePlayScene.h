//--------------------------------------------------------------------------------------
// File: OriginalGamePlayScene.h
// 作成者: 福井爽太
// 概要: オリジナルルールモードのゲームプレイシーンを制御する派生クラス
//--------------------------------------------------------------------------------------
#pragma once

#include "GamePlaySceneBase.h"
#include "OriginalModeCoordinator.h"

// ============================================================================
// オリジナルモード用ゲームプレイシーンクラス
// 共通のゲーム進行は GamePlaySceneBase に委譲し、モード固有処理のみ Coordinator へ中継する
// ============================================================================
class OriginalGamePlayScene : public GamePlaySceneBase
{
public:
    OriginalGamePlayScene() = default;
    ~OriginalGamePlayScene() override = default;

protected:
    /// @brief オリジナルモード固有の開始時初期化（接続ロールログ出力）を行う
    void OnModeEnter(GameContext& gameContext) override;

    /// @brief オリジナルモード固有の毎フレーム更新（オンラインターン同期）を行う
    /// @param deltaTime 前フレームからの経過時間（秒）
    void OnModeUpdate(float deltaTime, GameContext& gameContext) override;

    /// @brief オリジナルモード固有の2D HUD（相手思考中表示など）を描画する
    void OnModeRender2D(ID3D11DeviceContext* context, float screenWidth, float screenHeight,
                        GameContext& gameContext) override;

    /// @brief オリジナルモードは特殊スキルターゲット選択を持たないため常に false を返す
    bool IsModeSelectingTarget() const override
    {
        return false;
    }

    /// @brief オリジナルモード固有のグリッドクリック処理（未使用）
    void OnModeGridClicked(int gridX, int gridY, GameContext& gameContext) override
    {
        (void)gridX;
        (void)gridY;
        (void)gameContext;
    }

private:
    OriginalModeCoordinator m_modeCoordinator = {};
};