//--------------------------------------------------------------------------------------
// File: TrailerIntroScene.h
// 作成者: 福井爽太
// 概要: 冒頭の「暗転スポットライト演出」から、各駒が自然なバラバラの初期面で降臨し、
//       自軍王に逆王手が迫るギリギリの接戦から最後に「1」の目で大逆転するPV自動対戦シーンクラス
//--------------------------------------------------------------------------------------
#pragma once

#include <memory>
#include <vector>
#include <wrl/client.h>
#include <Effects.h>
#include <Keyboard.h>
#include <PrimitiveBatch.h>
#include <SimpleMath.h>
#include <VertexTypes.h>
#include "../SceneId.h"
#include "CameraManager.h"
#include "Dice/Dice.h"
#include "DiceBattleGame.h"
#include "Framework/ParticleManager.h"
#include "Framework/ScreenVideoRecorder.h"
#include "Framework/SoundManager.h"
#include "GameContext.h"
#include "GamePlayUIController.h"
#include "GridField.h"
#include "ImaseLib/SceneManager.h"
#include "KnockbackEffectManager.h"
#include "PieceDropAnimator.h"
#include "SceneEnvironmentRenderer.h"

// ============================================================================
// PV自動対戦シーン定数定義
// ============================================================================
namespace TrailerConstants
{
    constexpr float GRID_CELL_SIZE = 2.0f; // グリッド1マスのサイズ
}

// ============================================================================
// PV撮影用・接戦逆転自動対戦シーンクラス
// ============================================================================
class TrailerIntroScene : public Imase::SceneBase<SceneId, GameContext>
{
public:
    TrailerIntroScene() = default;
    ~TrailerIntroScene() override = default;

    /// @brief シーン進入時の初期化・逆算棋譜構築・PV録画開始を行う
    /// @param gameContext 共有ゲームコンテキスト参照
    void OnEnter(GameContext& gameContext) override;

    /// @brief シーン離脱時の録画停止クリーンアップを行う
    /// @param gameContext 共有ゲームコンテキスト参照
    void OnExit(GameContext& gameContext) override;

    /// @brief 毎フレームの冒頭プロローグ演出・自動対戦進行・カメラ制御を行う
    /// @param sceneController シーンコントローラー参照
    /// @param gameContext 共有ゲームコンテキスト参照
    void Update(Imase::ISceneController<SceneId>& sceneController, GameContext& gameContext) override;

    /// @brief 毎フレームの盤面・演出描画および動画フレームキャプチャを行う
    /// @param gameContext 共有ゲームコンテキスト参照
    void Render(GameContext& gameContext) override;

private:
    // スクリプト棋譜の1マス移動ステップ構造体
    struct ScriptedMove
    {
        int fromX = -1; // 移動元グリッドX座標
        int fromY = -1; // 移動元グリッドY座標
        int toX = -1;   // 移動先グリッドX座標
        int toY = -1;   // 移動先グリッドY座標
    };

    /// @brief 冒頭プロローグ演出（暗転スポットライト・主役ダイス投擲着地・カメラ突進）を更新する
    /// @param dt フレーム経過時間（秒）
    /// @param screenWidth スクリーン幅（px）
    /// @param screenHeight スクリーン高さ（px）
    void UpdateIntroPrologue(float dt, float screenWidth, float screenHeight);

    /// @brief 冒頭プロローグ演出（暗転背景・スポットライト扇形・主役ダイス3D・フェード）を描画する
    /// @param context デバイスコンテキスト
    /// @param states コモンステート参照
    /// @param screenWidth スクリーン幅（px）
    /// @param screenHeight スクリーン高さ（px）
    void RenderIntroPrologue(ID3D11DeviceContext* context, DirectX::CommonStates& states, float screenWidth,
                             float screenHeight);

    /// @brief 計算済みの自然なバラバラ初期面を全駒に確定適用する
    void LockAllPiecesToInitialOrientation();

    /// @brief 自然なバラバラ初期面から出発し、必ず「1」で王(4,0)を倒すルートを検証して逆転棋譜を構築する
    void BuildDynamicScriptedMatch();

    /// @brief 現在のPV進行フェーズに応じたカメラのシネマティック制御を行う
    /// @param dt フレーム経過時間（秒）
    /// @param elapsedTime 本編開始からの累計経過時間（秒）
    void UpdateTrailerCamera(float dt, float elapsedTime);

    /// @brief フルスクリーンフェード／白フラッシュを描画する
    /// @param context デバイスコンテキスト
    /// @param states コモンステート参照
    void RenderScreenFade(ID3D11DeviceContext* context, DirectX::CommonStates& states);

private:
    GridField m_field = {};                              // 盤面グリッド描画管理
    DiceBattleGame m_gameLogic = {};                     // ダイスバトル進行ロジック
    PieceDropAnimator m_dropAnimator = {};               // 開始時の駒降臨アニメーター
    SceneEnvironmentRenderer m_environmentRenderer = {}; // 背景環境3Dモデル描画器
    KnockbackEffectManager m_knockbackManager = {};      // 撃破時ノックバック演出管理
    GamePlayUIController m_uiController = {};            // ゲームプレイUIコントローラー
    ParticleManager m_particleManager = {};              // パーティクル演出管理
    CameraManager m_cameraManager = {};                  // 3Dカメラ制御マネージャー
    ScreenVideoRecorder m_videoRecorder = {};            // PV動画キャプチャレコーダー

    // 冒頭スポットライト演出用の主役ダイス
    std::unique_ptr<Dice> m_introDice = nullptr; // プロローグ主役ダイスモデル
    bool m_isIntroPrologue = true;               // 冒頭プロローグ演出中フラグ
    float m_introTimer = 0.0f;                   // プロローグ経過タイマー（秒）
    bool m_introLandedSEPlayed = false;          // ダイス着地SE再生済みフラグ
    bool m_introRollSEPlayed = false;            // ダイス突進転がりSE再生済みフラグ
    DirectX::SimpleMath::Vector3 m_introDicePos = DirectX::SimpleMath::Vector3::Zero; // プロローグダイスワールド座標
    DirectX::SimpleMath::Quaternion m_introDiceRot =
        DirectX::SimpleMath::Quaternion::Identity; // プロローグダイス回転姿勢
    float m_introDiceScale = 1.0f;                 // プロローグダイス拡大スケール
    float m_spotlightAlpha = 0.0f;                 // スポットライト不透明度

    // 画面フェード描画リソース
    std::unique_ptr<DirectX::BasicEffect> m_fadeEffect = nullptr;      // 画面フェード用ベーシックエフェクト
    Microsoft::WRL::ComPtr<ID3D11InputLayout> m_inputLayout = nullptr; // フェード頂点入力レイアウト
    std::unique_ptr<DirectX::PrimitiveBatch<DirectX::VertexPositionColor>> m_fadeBatch =
        nullptr; // フェード矩形描画バッチ

    DirectX::Keyboard::KeyboardStateTracker m_keyboardTracker = {}; // キーボード入力トラッカー

    float m_elapsedTime = 0.0f;        // 本編フェーズ累計経過時間（秒）
    float m_fadeAlpha = 1.0f;          // 画面フェードアルファ値（0.0〜1.0）
    bool m_isWhiteFlash = false;       // 白フラッシュモードフラグ（false時は黒フェード）
    bool m_initialFacesLocked = false; // 降臨完了後の初期回転ロック済みフラグ

    // 各駒の確定済み初期回転姿勢（8x9盤面分）
    DirectX::SimpleMath::Quaternion m_plannedInitialRots[DiceBattleGame::BOARD_WIDTH][DiceBattleGame::BOARD_HEIGHT] =
        {};

    // 動的構築された固定棋譜と進行インデックス
    std::vector<std::vector<ScriptedMove>> m_scriptedTurns = {}; // 全ターン分のスクリプト移動リスト
    int m_turnCount = 0;                                         // 現在実行中のターン番号
    int m_stepInTurnIndex = 0;                                   // ターン内の現在ステップインデックス
    float m_stepIntervalTimer = 0.0f;                            // ステップ間待機タイマー（秒）
    bool m_hasRolledCurrentTurn = false;                         // 現在ターンの歩数確定済みフラグ

    bool m_enemyBlownOccurred = false;   // 初回敵駒撃破演出発生済みフラグ
    bool m_kingDefeatedOccurred = false; // 敵王撃破決着発生済みフラグ
    float m_postDefeatTimer = 0.0f;      // 決着後余韻演出タイマー（秒）
    bool m_spawnedKingParticles = false; // 王撃破パーティクル発生済みフラグ

    DirectX::SimpleMath::Vector3 m_heroPos =
        DirectX::SimpleMath::Vector3::Zero; // カメラ注視用・移動中駒の現在ワールド座標
    DirectX::SimpleMath::Vector3 m_enemyKingPos =
        DirectX::SimpleMath::Vector3::Zero; // カメラ注視用・敵王(4,0)のワールド座標
};