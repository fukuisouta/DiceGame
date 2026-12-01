//--------------------------------------------------------------------------------------
// File: StepDice.cpp
// 作成者: 福井爽太
// 概要: 移動歩数（1～3）専用のサイコロを管理するクラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "StepDice.h"
#include <array>

int StepDice::GetStepValue() const
{
    // 軸インデックス (0:+Y, 1:-Y, 2:+Z, 3:-Z, 4:+X, 5:-X) に対応する移動歩数テーブル
    static const std::array<int, DiceConstants::FACE_DIRECTION_COUNT> STEP_VALUES = {3, 3, 2, 2, 1, 1};
    return STEP_VALUES[GetTopFaceAxisIndex(GetRotation())];
}