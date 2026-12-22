//--------------------------------------------------------------------------------------
// File: MovableTileCalculator.h
// 作成者: 福井爽太
// 概要: 選択中のコマ種別および残り歩数に応じた移動可能マスと予測上面出目を算出する計算クラス
//--------------------------------------------------------------------------------------
#pragma once

#include <vector>
#include <DirectXMath.h>
#include "../env/GridField.h"

class DiceBattleGame;
struct BoardPiece;

// ============================================================================
// 移動可能マスおよび予測出目の計算クラス
// ============================================================================
class MovableTileCalculator
{
public:
    /// @brief 選択されたコマの移動可能マス一覧および1歩目の予測上面出目を算出する
    /// @param selectedX 選択中コマの格子X座標
    /// @param selectedY 選択中コマの格子Y座標
    /// @param remainingSteps 残り移動歩数
    /// @param isWaitingForRoll ダイス投入演出中フラグ
    /// @param gameLogic ダイスバトルゲームロジック参照
    /// @return 移動可能マス情報（MovableTileInfo）のリスト
    static std::vector<MovableTileInfo> Calculate(int selectedX, int selectedY, int remainingSteps,
                                                  bool isWaitingForRoll, const DiceBattleGame& gameLogic);

private:
    /// @brief 王（King）の移動可能領域および移動先マス一覧を算出する
    static std::vector<MovableTileInfo> CalculateKingMovableTiles(int selectedX, int selectedY,
                                                                  const BoardPiece& kingPiece,
                                                                  const DiceBattleGame& gameLogic);

    /// @brief 一般コマ（Pawn）の残り歩数に応じた到達可能マスと1歩目の予測出目を幅優先探索で算出する
    static std::vector<MovableTileInfo> CalculatePawnMovableTiles(int selectedX, int selectedY, int remainingSteps,
                                                                  const BoardPiece& pawnPiece,
                                                                  const DiceBattleGame& gameLogic);
};