//--------------------------------------------------------------------------------------
// File: PieceDropAnimator.cpp
// 作成者: 福井爽太
// 概要: ゲーム開始時にコマが上空から回転しながら盤面へ着地する演出アニメータークラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "PieceDropAnimator.h"
#include <algorithm>
#include <cmath>
#include <random>

void PieceDropAnimator::RegisterPieces(const std::vector<BoardPiece>& pieces, float dropHeight)
{
    Clear();
    for (const auto& piece : pieces)
    {
        if (piece.isActive)
        {
            AddPiece(piece.diceInstance, piece.targetPos, dropHeight);
        }
    }
}

void PieceDropAnimator::AddPiece(std::shared_ptr<Dice> dice, const DirectX::SimpleMath::Vector3& targetPos,
                                 float dropHeight)
{
    if (!dice)
    {
        return;
    }

    static std::mt19937 rng(std::random_device{}());
    std::uniform_real_distribution<float> rotDist(0.0f, DirectX::XM_2PI);
    std::uniform_real_distribution<float> delayDist(0.0f, DropAnimatorConstants::DELAY_MAX);
    std::uniform_int_distribution<int> snapDist(0, DropAnimatorConstants::SNAP_STEPS_MAX);

    DropPieceState state = {};
    state.diceInstance = dice;
    state.targetPos = targetPos;
    state.startPos = targetPos + DirectX::SimpleMath::Vector3(0.0f, dropHeight, 0.0f);
    state.delay = delayDist(rng);

    DirectX::SimpleMath::Vector3 axis(rotDist(rng), rotDist(rng), rotDist(rng));
    if (axis.LengthSquared() > 0.0f)
    {
        axis.Normalize();
    }
    else
    {
        axis = DirectX::SimpleMath::Vector3::UnitY;
    }
    state.randomRotAxis = axis;

    // 着地時に盤面へ水平に収まるよう、最終目標姿勢を90度単位で決定する
    const int rotXSteps = snapDist(rng);
    const int rotYSteps = snapDist(rng);
    state.targetRot = DirectX::SimpleMath::Quaternion::CreateFromYawPitchRoll(rotYSteps * DirectX::XM_PIDIV2,
                                                                              rotXSteps * DirectX::XM_PIDIV2, 0.0f);

    m_dropPieces.push_back(state);
}

void PieceDropAnimator::UpdateSinglePiece(DropPieceState& piece, float dt)
{
    if (piece.delay > 0.0f)
    {
        piece.delay -= dt;
        if (piece.diceInstance)
        {
            piece.diceInstance->SetPosition(piece.startPos);
        }
        return;
    }

    if (piece.progress >= 1.0f)
    {
        return;
    }

    piece.progress = (std::min)(1.0f, piece.progress + (dt / piece.duration));

    const float t = piece.progress;
    const float easeY = 1.0f - std::pow(1.0f - t, DropAnimatorConstants::EASE_OUT_POWER);
    const DirectX::SimpleMath::Vector3 currentPos =
        DirectX::SimpleMath::Vector3::Lerp(piece.startPos, piece.targetPos, easeY);

    // 終盤に向けてスピン角度を0へ収束させつつ、目標姿勢へ球面線形補間する
    const float spinAngle = (1.0f - t) * DirectX::XM_2PI * DropAnimatorConstants::SPIN_TURNS;
    const DirectX::SimpleMath::Quaternion spinRot =
        DirectX::SimpleMath::Quaternion::CreateFromAxisAngle(piece.randomRotAxis, spinAngle);
    const DirectX::SimpleMath::Quaternion currentRot =
        DirectX::SimpleMath::Quaternion::Slerp(spinRot * piece.targetRot, piece.targetRot, t);

    if (piece.diceInstance)
    {
        piece.diceInstance->SetPosition(currentPos);
        piece.diceInstance->SetRotation(currentRot);
    }
}

void PieceDropAnimator::Update(float dt)
{
    for (auto& piece : m_dropPieces)
    {
        UpdateSinglePiece(piece, dt);
    }
}

bool PieceDropAnimator::IsFinished() const
{
    for (const auto& piece : m_dropPieces)
    {
        if (piece.progress < 1.0f)
        {
            return false;
        }
    }
    return true;
}

void PieceDropAnimator::Clear()
{
    m_dropPieces.clear();
}