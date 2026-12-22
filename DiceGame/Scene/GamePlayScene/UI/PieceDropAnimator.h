//--------------------------------------------------------------------------------------
// File: PieceDropAnimator.h
// 作成者: 福井爽太
// 概要: ゲーム開始時にコマが上空から回転しながら盤面へ着地する演出アニメータークラス
//--------------------------------------------------------------------------------------
#pragma once

#include <memory>
#include <vector>
#include <d3d11.h>
#include <SimpleMath.h>
#include "Dice/Dice.h"
#include "DiceBattleGame.h"

// ============================================================================
// 落下演出用スタイル定数定義
// ============================================================================
namespace DropAnimatorConstants
{
    constexpr float DEFAULT_DROP_HEIGHT = 18.0f; // 標準の落下開始高度（ワールド座標）
    constexpr float DEFAULT_DURATION = 1.2f;     // 標準の落下所要時間（秒）
    constexpr float DELAY_MAX = 0.3f;            // 最大開始ディレイ時間（秒）
    constexpr float SPIN_TURNS = 4.0f;           // 落下中のスピン回転数
    constexpr float EASE_OUT_POWER = 3.0f;       // 落下減速イージング指数
    constexpr int SNAP_STEPS_MAX = 3;            // 90度単位スナップ回転ステップの最大値
}

// 落下アニメーション中の個々のコマ状態構造体
struct DropPieceState
{
    std::shared_ptr<Dice> diceInstance = nullptr;                                          // 対象のダイスモデル
    DirectX::SimpleMath::Vector3 startPos = {0.0f, 0.0f, 0.0f};                            // 落下開始（空中）座標
    DirectX::SimpleMath::Vector3 targetPos = {0.0f, 0.0f, 0.0f};                           // 着地ターゲット座標
    DirectX::SimpleMath::Quaternion targetRot = DirectX::SimpleMath::Quaternion::Identity; // 着地時の目標回転姿勢
    DirectX::SimpleMath::Vector3 randomRotAxis = {0.0f, 1.0f, 0.0f};                       // 落下中のスピン回転軸

    float progress = 0.0f;                                    // アニメーション進行度（0.0f 〜 1.0f）
    float duration = DropAnimatorConstants::DEFAULT_DURATION; // 落下所要時間（秒）
    float delay = 0.0f;                                       // 落下開始までの遅延時間（秒）
};

// ============================================================================
// ゲーム開始時のコマ落下・着地演出アニメータークラス
// ============================================================================
class PieceDropAnimator
{
public:
    PieceDropAnimator() = default;
    ~PieceDropAnimator() = default;

    /// @brief 既存状態をクリアし、盤面内の全生存コマを落下演出対象として一括登録する
    /// @param pieces 盤面上の全コマリスト
    /// @param dropHeight 上空落下開始高度
    void RegisterPieces(const std::vector<BoardPiece>& pieces,
                        float dropHeight = DropAnimatorConstants::DEFAULT_DROP_HEIGHT);

    /// @brief アニメーション対象コマを単体で追加登録する
    /// @param dice 対象ダイスインスタンス
    /// @param targetPos 着地目標座標
    /// @param dropHeight 上空落下開始高度
    void AddPiece(std::shared_ptr<Dice> dice, const DirectX::SimpleMath::Vector3& targetPos,
                  float dropHeight = DropAnimatorConstants::DEFAULT_DROP_HEIGHT);

    /// @brief 毎フレームの位置・スピン回転アニメーションを更新する
    /// @param dt 前フレームからの経過時間（秒）
    void Update(float dt);

    /// @brief 全コマの落下アニメーションが完了したかを返す
    /// @return 全コマが着地完了していれば true
    bool IsFinished() const;

    /// @brief 登録中の全アニメーション状態をクリアする
    void Clear();

private:
    /// @brief 単一コマのディレイ待機および落下イージング・回転アニメーションを更新する
    /// @param piece 更新対象のコマ落下状態参照
    /// @param dt 経過時間（秒）
    static void UpdateSinglePiece(DropPieceState& piece, float dt);

private:
    std::vector<DropPieceState> m_dropPieces = {}; // 登録中の全落下コマ状態リスト
};