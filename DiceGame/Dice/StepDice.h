#pragma once

#include "Dice.h"

// ============================================================================
// 移動歩数（1〜3）専用ダイスクラス
// Base: Dice
// ============================================================================
class StepDice : public Dice
{
public:
    StepDice() = default;
    ~StepDice() override = default;

    // 現在のダイス姿勢から、上面を向いている移動歩数（1～3）を判定して取得
    int GetStepValue() const;
};