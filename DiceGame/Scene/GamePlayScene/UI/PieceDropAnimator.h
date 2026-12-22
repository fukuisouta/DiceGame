//--------------------------------------------------------------------------------------
// File: PieceDropAnimator.h
// 作成者: 福井爽太
// 概要: ゲーム開始時にコマが上空から回転しながら盤面へ着地する演出アニメータークラス
//--------------------------------------------------------------------------------------
#pragma once

#include <d3d11.h>
#include <SimpleMath.h>
#include <vector>
#include <memory>
#include "Dice/Dice.h"
#include "DiceBattleGame.h"

// 落下演出用スタイル定数定義
namespace DropAnimatorConstants
{
    constexpr float DEFAULT_DROP_HEIGHT = 18.0f; // 標準の落下高度
    constexpr float DEFAULT_DURATION = 1.2f;     // 標準の落下所要時間 (秒)
    constexpr float DELAY_MAX = 0.3f;            // 最大開始ディレイ時間 (秒)
    constexpr float SPIN_TURNS = 4.0f;           // 落下中の回転数
    constexpr float EASE_OUT_POWER = 3.0f;       // 落下減速イージング指数
    constexpr int SNAP_STEPS_MAX = 3;            // スナップ角度ステップの最大値
}

// 落下アニメーション中の個々のコマ状態構造体
struct DropPieceState
{
    std::shared_ptr<Dice> diceInstance = nullptr;                // アニメーション対象のダイスモデル
    DirectX::SimpleMath::Vector3 startPos = {0.0f, 0.0f, 0.0f};  // 落下開始（空中）の初期位置
    DirectX::SimpleMath::Vector3 targetPos = {0.0f, 0.0f, 0.0f}; // 着地ターゲット位置
    DirectX::SimpleMath::Quaternion targetRot = DirectX::SimpleMath::Quaternion::Identity; // 着地時の目標回転姿勢
    DirectX::SimpleMath::Vector3 randomRotAxis = {0.0f, 1.0f, 0.0f};                       // 落下中のスピン回転軸

    float progress = 0.0f;                                    // アニメーション進行度 (0.0f ～ 1.0f)
    float duration = DropAnimatorConstants::DEFAULT_DURATION; // 落下にかかる時間 (秒)
    float delay = 0.0f;                                       // 落下開始までのディレイ（時間差バラつき）
};

// ゲーム開始時にコマが上空から回転しながら盤面へ着地する演出アニメーター
class PieceDropAnimator
{
public:
    PieceDropAnimator() = default;
    ~PieceDropAnimator() = default;

    // 盤面の全生存コマを一括クリア＆登録する関数
    // 引数 pieces: 盤面上の全コマリスト, dropHeight: 上空落下開始高度
    void RegisterPieces(const std::vector<BoardPiece>& pieces,
                        float dropHeight = DropAnimatorConstants::DEFAULT_DROP_HEIGHT);

    // アニメーション対象コマを追加登録する関数
    // 引数 dice: 対象ダイスインスタンス, targetPos: 着地目標座標, dropHeight: 上空落下開始高度
    void AddPiece(std::shared_ptr<Dice> dice, const DirectX::SimpleMath::Vector3& targetPos,
                  float dropHeight = DropAnimatorConstants::DEFAULT_DROP_HEIGHT);

    // 毎フレームのアニメーション・位置・スピン回転を更新する関数
    // 引数 dt: 前フレームからの経過時間（デルタタイム）
    void Update(float dt);

    // 全コマの落下アニメーションが完了したかを取得する関数
    // 戻り値: 全コマが着地完了していれば true
    bool IsFinished() const;

    // アニメーション状態をクリアリセットする関数
    void Clear();

private:
    // 単一コマのディレイ待機および落下イージング・回転アニメーションを更新するヘルパー関数
    // 引数 piece: 更新対象のコマ落下状態参照, dt: デルタタイム
    static void UpdateSinglePiece(DropPieceState& piece, float dt);

private:
    std::vector<DropPieceState> m_dropPieces = {}; // 登録中の全落下面リスト
};