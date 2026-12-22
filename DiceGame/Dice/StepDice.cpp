//--------------------------------------------------------------------------------------
// File: StepDice.cpp
// 作成者: 福井爽太
// 概要: 1ターンに進める移動歩数（1〜3マス）専用のサイコロクラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "StepDice.h"
#include <array>

//--------------------------------------------------------------------------------------
// 現在の姿勢で最も真上(+Y)を向いている軸から、対応する移動歩数（1〜3）を返す
//--------------------------------------------------------------------------------------
int StepDice::GetStepValue() const
{
    // 軸インデックス（0:+Y, 1:-Y, 2:+Z, 3:-Z, 4:+X, 5:-X）と歩数ダイス面の対応表
    static const std::array<int, DiceConstants::FACE_DIRECTION_COUNT> STEP_VALUES_BY_AXIS = {
        3, // +Y
        3, // -Y
        2, // +Z
        2, // -Z
        1, // +X
        1  // -X
    };

    const int topAxisIndex = GetTopFaceAxisIndex(GetRotation());
    return STEP_VALUES_BY_AXIS[topAxisIndex];
}