//--------------------------------------------------------------------------------------
// File: DiceBattleGame.cpp
// 作成者: 福井爽太
// 概要: ダイスバトルのゲームルール・状態遷移・戦闘解決・勝敗判定・全コマ管理を行うメインモデルクラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "DiceBattleGame.h"
#include <algorithm>
#include <cmath>
#include <random>
#include "Framework/SoundManager.h"

namespace
{
    DirectX::SimpleMath::Quaternion GetStepDiceQuaternion(int stepValue)
    {
        switch (stepValue)
        {
            case 1:
                return DirectX::SimpleMath::Quaternion::CreateFromAxisAngle(DirectX::SimpleMath::Vector3::UnitZ,
                                                                            DirectX::XM_PIDIV2);
            case 2:
                return DirectX::SimpleMath::Quaternion::CreateFromAxisAngle(DirectX::SimpleMath::Vector3::UnitX,
                                                                            -DirectX::XM_PIDIV2);
            case 3:
                return DirectX::SimpleMath::Quaternion::Identity;
            default:
                return DirectX::SimpleMath::Quaternion::Identity;
        }
    }

    DirectX::SimpleMath::Quaternion SnapToNearest90Degrees(const DirectX::SimpleMath::Quaternion& q)
    {
        const DirectX::SimpleMath::Vector3 angles = q.ToEuler();
        constexpr float HALF_PI = DirectX::XM_PIDIV2;

        const float rx = std::round(angles.x / HALF_PI) * HALF_PI;
        const float ry = std::round(angles.y / HALF_PI) * HALF_PI;
        const float rz = std::round(angles.z / HALF_PI) * HALF_PI;

        return DirectX::SimpleMath::Quaternion::CreateFromYawPitchRoll(ry, rx, rz);
    }
}

int GetFaceFromRotation(const DirectX::SimpleMath::Quaternion& rot)
{
    DirectX::SimpleMath::Quaternion normalizedRot = rot;
    normalizedRot.Normalize();
    const DirectX::SimpleMath::Quaternion snappedRot = SnapToNearest90Degrees(normalizedRot);

    Dice tempDice = {};
    return tempDice.GetTopFaceFromRotation(snappedRot);
}

std::string DiceBattleGame::GetPieceModelPath(PlayerType owner, PieceType type)
{
    if (owner == PlayerType::Player1)
    {
        return (type == PieceType::King) ? "Resources/Models/KDice.cmo" : "Resources/Models/BlueDice.cmo";
    }
    return (type == PieceType::King) ? "Resources/Models/EKDice.cmo" : "Resources/Models/RedDice.cmo";
}

void DiceBattleGame::SetAdvanceMode(bool isAdvance)
{
    m_isAdvanceMode = isAdvance;
    m_tileColors.assign(m_boardHeight, std::vector<TileColor>(m_boardWidth, TileColor::None));

    if (m_isAdvanceMode)
    {
        for (const auto& piece : m_pieces)
        {
            if (piece.isActive)
            {
                PaintTile(piece.gridX, piece.gridY, piece.owner);
            }
        }
    }
}

void DiceBattleGame::Initialize(ID3D11Device* device, ID3D11DeviceContext* context)
{
    m_device = device;
    m_context = context;

    m_pieces.clear();
    m_firstTurnPlayer = PlayerType::Player1;
    m_currentTurn = PlayerType::Player1;
    m_turnCount = 0;
    m_isGameOver = false;
    m_isDraw = false;

    m_isWaitingForRoll = false;
    m_hasRolledThisTurn = false;
    m_remainingSteps = 0;
    m_targetFixedSteps = 0;
    m_justLandedSteps = 0;
    m_rollAnimTimer = 0.0f;

    m_killCounts[PlayerType::Player1] = 0;
    m_killCounts[PlayerType::Player2] = 0;

    m_tileColors.assign(m_boardHeight, std::vector<TileColor>(m_boardWidth, TileColor::None));

    const auto bindDiceSound = [](float volume) { SoundManager::GetInstance().PlaySE(SEType::DiceRoll, volume); };

    const float cellSize = DiceBattleConstants::CELL_SIZE;
    const float leftEdgeX =
        -(BOARD_WIDTH * cellSize * DiceBattleConstants::HALF_SCALE) - DiceBattleConstants::STEP_DICE_EDGE_OFFSET_X;
    m_stepDice.Initialize(device, context, "Resources/Models/hDice.cmo");
    m_stepDice.SetOnPlaySoundCallback(bindDiceSound);
    m_stepDice.SetPosition(DirectX::SimpleMath::Vector3(leftEdgeX, DiceBattleConstants::STEP_DICE_HIDDEN_Y,
                                                        -DiceBattleConstants::STEP_DICE_THROW_OFFSET_Z));

    AddPieceAt(0, 0, PlayerType::Player2, PieceType::Pawn, DiceBattleConstants::DEFAULT_DICE_FACE);
    AddPieceAt(2, 0, PlayerType::Player2, PieceType::Pawn, DiceBattleConstants::DEFAULT_DICE_FACE);
    AddPieceAt(4, 0, PlayerType::Player2, PieceType::King, DiceBattleConstants::DEFAULT_DICE_FACE);
    AddPieceAt(6, 0, PlayerType::Player2, PieceType::Pawn, DiceBattleConstants::DEFAULT_DICE_FACE);
    AddPieceAt(8, 0, PlayerType::Player2, PieceType::Pawn, DiceBattleConstants::DEFAULT_DICE_FACE);

    AddPieceAt(0, 7, PlayerType::Player1, PieceType::Pawn, DiceBattleConstants::DEFAULT_DICE_FACE);
    AddPieceAt(2, 7, PlayerType::Player1, PieceType::Pawn, DiceBattleConstants::DEFAULT_DICE_FACE);
    AddPieceAt(4, 7, PlayerType::Player1, PieceType::King, DiceBattleConstants::DEFAULT_DICE_FACE);
    AddPieceAt(6, 7, PlayerType::Player1, PieceType::Pawn, DiceBattleConstants::DEFAULT_DICE_FACE);
    AddPieceAt(8, 7, PlayerType::Player1, PieceType::Pawn, DiceBattleConstants::DEFAULT_DICE_FACE);
}

//--------------------------------------------------------------------------------------
// ネットワーク同期パケット構築・反映
//--------------------------------------------------------------------------------------
void DiceBattleGame::BuildWorldSyncPacket(MsgWorldSync& outPacket) const
{
    outPacket.header.size = sizeof(MsgWorldSync);
    outPacket.header.type = PacketType::SC_WorldSync;

    const DirectX::SimpleMath::Vector3 sPos = m_stepDice.GetPosition();
    const DirectX::SimpleMath::Quaternion sRot = m_stepDice.GetRotation();
    outPacket.stepDiceTransform = {sPos.x, sPos.y, sPos.z, sRot.x, sRot.y, sRot.z, sRot.w};

    outPacket.pieceCount = static_cast<uint8_t>(m_pieces.size());
    for (size_t i = 0; i < m_pieces.size() && i < DiceBattleConstants::MAX_SYNC_PIECES; ++i)
    {
        const BoardPiece& p = m_pieces[i];
        outPacket.pieces[i].owner = static_cast<uint8_t>(p.owner);
        outPacket.pieces[i].type = static_cast<uint8_t>(p.type);
        outPacket.pieces[i].gridX = static_cast<int8_t>(p.gridX);
        outPacket.pieces[i].gridY = static_cast<int8_t>(p.gridY);
        outPacket.pieces[i].isActive = p.isActive;

        if (p.diceInstance)
        {
            const DirectX::SimpleMath::Vector3 pos = p.diceInstance->GetPosition();
            const DirectX::SimpleMath::Quaternion rot = p.diceInstance->GetRotation();
            outPacket.pieces[i].transform = {pos.x, pos.y, pos.z, rot.x, rot.y, rot.z, rot.w};
        }
    }
}

void DiceBattleGame::ApplyWorldSyncFromHost(const MsgWorldSync& syncData)
{
    if (!m_isWaitingForRoll && m_currentTurn == PlayerType::Player1)
    {
        const DirectX::SimpleMath::Vector3 sPos(syncData.stepDiceTransform.posX, syncData.stepDiceTransform.posY,
                                                syncData.stepDiceTransform.posZ);
        const DirectX::SimpleMath::Quaternion sRot(syncData.stepDiceTransform.rotX, syncData.stepDiceTransform.rotY,
                                                   syncData.stepDiceTransform.rotZ, syncData.stepDiceTransform.rotW);
        m_stepDice.SetPosition(sPos);
        m_stepDice.SetRotation(sRot);
    }

    for (size_t i = 0; i < syncData.pieceCount && i < m_pieces.size(); ++i)
    {
        BoardPiece& p = m_pieces[i];
        const auto& src = syncData.pieces[i];

        if (p.isActive && !src.isActive)
        {
            const PlayerType killer = (p.owner == PlayerType::Player1) ? PlayerType::Player2 : PlayerType::Player1;
            m_killCounts[killer]++;
        }

        if (p.isActive && src.isActive && (p.gridX != src.gridX || p.gridY != src.gridY))
        {
            PaintTile(src.gridX, src.gridY, p.owner);
        }

        p.gridX = src.gridX;
        p.gridY = src.gridY;
        p.isActive = src.isActive;

        if (p.diceInstance && p.rotProgress >= 1.0f)
        {
            const DirectX::SimpleMath::Vector3 pos(src.transform.posX, src.transform.posY, src.transform.posZ);
            const DirectX::SimpleMath::Quaternion rot(src.transform.rotX, src.transform.rotY, src.transform.rotZ,
                                                      src.transform.rotW);
            p.diceInstance->SetPosition(pos);
            p.diceInstance->SetRotation(rot);
            p.startRot = rot;
            p.targetRot = rot;
            p.startPos = pos;
            p.targetPos = pos;
        }
    }
}

DirectX::SimpleMath::Vector3 DiceBattleGame::GridToWorldPosition(int gridX, int gridY) const
{
    const float cellSize = DiceBattleConstants::CELL_SIZE;
    const float offsetX = -(BOARD_WIDTH - 1) * cellSize * DiceBattleConstants::HALF_SCALE;
    const float offsetZ = (BOARD_HEIGHT - 1) * cellSize * DiceBattleConstants::HALF_SCALE;

    const float x = offsetX + gridX * cellSize;
    const float z = offsetZ - gridY * cellSize;

    return DirectX::SimpleMath::Vector3(x, DiceBattleConstants::PIECE_WORLD_Y, z);
}

//--------------------------------------------------------------------------------------
// ターン開始・歩数ダイス投擲アニメーション
//--------------------------------------------------------------------------------------
void DiceBattleGame::StartTurn()
{
    if (m_isGameOver || m_isWaitingForRoll || m_hasRolledThisTurn || m_remainingSteps > 0)
    {
        return;
    }

    m_isWaitingForRoll = true;
    m_hasRolledThisTurn = true;
    m_rollAnimTimer = DiceBattleConstants::ROLL_ANIM_DURATION;
    m_remainingSteps = 0;
    m_justLandedSteps = 0;

    const float cellSize = DiceBattleConstants::CELL_SIZE;
    const float halfBoardWidth = BOARD_WIDTH * cellSize * DiceBattleConstants::HALF_SCALE;
    const float leftEdgeX = -halfBoardWidth - DiceBattleConstants::STEP_DICE_EDGE_OFFSET_X;
    const float rightEdgeX = halfBoardWidth + DiceBattleConstants::STEP_DICE_EDGE_OFFSET_X;

    if (m_currentTurn == PlayerType::Player1)
    {
        m_throwStartPos = DirectX::SimpleMath::Vector3(leftEdgeX, DiceBattleConstants::PIECE_WORLD_Y,
                                                       -DiceBattleConstants::STEP_DICE_THROW_OFFSET_Z);
        m_throwTargetPos = DirectX::SimpleMath::Vector3(leftEdgeX, DiceBattleConstants::PIECE_WORLD_Y, 0.0f);
    }
    else
    {
        m_throwStartPos = DirectX::SimpleMath::Vector3(rightEdgeX, DiceBattleConstants::PIECE_WORLD_Y,
                                                       DiceBattleConstants::STEP_DICE_THROW_OFFSET_Z);
        m_throwTargetPos = DirectX::SimpleMath::Vector3(rightEdgeX, DiceBattleConstants::PIECE_WORLD_Y, 0.0f);
    }

    m_stepDice.SetPosition(m_throwStartPos);
    SoundManager::GetInstance().PlaySE(SEType::DiceRoll);
}

void DiceBattleGame::StartTurnWithSteps(int fixedSteps)
{
    if (m_isGameOver || m_isWaitingForRoll || m_hasRolledThisTurn || m_remainingSteps > 0)
    {
        return;
    }

    m_targetFixedSteps = fixedSteps;
    StartTurn();
}

void DiceBattleGame::SetDiceResultImmediately(int steps)
{
    m_isWaitingForRoll = false;
    m_hasRolledThisTurn = true;
    m_remainingSteps = steps;
    m_targetFixedSteps = 0;

    m_stepDice.SetRotation(GetStepDiceQuaternion(steps));

    const float cellSize = DiceBattleConstants::CELL_SIZE;
    const float halfBoardWidth = BOARD_WIDTH * cellSize * DiceBattleConstants::HALF_SCALE;
    const float edgeX = (m_currentTurn == PlayerType::Player1)
                            ? (-halfBoardWidth - DiceBattleConstants::STEP_DICE_EDGE_OFFSET_X)
                            : (halfBoardWidth + DiceBattleConstants::STEP_DICE_EDGE_OFFSET_X);

    m_stepDice.SetPosition(DirectX::SimpleMath::Vector3(edgeX, DiceBattleConstants::PIECE_WORLD_Y, 0.0f));
}

void DiceBattleGame::UpdateStepDiceRoll(float dt)
{
    if (!m_isWaitingForRoll)
    {
        return;
    }

    m_rollAnimTimer -= dt;

    if (m_rollAnimTimer > 0.0f)
    {
        const float t = 1.0f - (m_rollAnimTimer / DiceBattleConstants::ROLL_ANIM_DURATION);
        DirectX::SimpleMath::Vector3 currentPos =
            DirectX::SimpleMath::Vector3::Lerp(m_throwStartPos, m_throwTargetPos, t);

        currentPos.y += std::sin(t * DirectX::XM_PI) * DiceBattleConstants::STEP_DICE_THROW_ARC_HEIGHT;
        m_stepDice.SetPosition(currentPos);

        static std::mt19937 rng(std::random_device{}());
        std::uniform_real_distribution<float> dist(-DirectX::XM_PI, DirectX::XM_PI);
        const DirectX::SimpleMath::Quaternion spinRot =
            DirectX::SimpleMath::Quaternion::CreateFromYawPitchRoll(dist(rng), dist(rng), dist(rng));
        m_stepDice.SetRotation(spinRot);
    }
    else
    {
        int targetVal = 0;
        if (m_targetFixedSteps > 0)
        {
            targetVal = m_targetFixedSteps;
            m_remainingSteps = targetVal;
            m_targetFixedSteps = 0;
        }
        else
        {
            static std::mt19937 rng(std::random_device{}());
            std::uniform_int_distribution<int> dist(DiceBattleConstants::MIN_STEP_VALUE,
                                                    DiceBattleConstants::MAX_STEP_VALUE);
            targetVal = dist(rng);
            m_remainingSteps = targetVal;
        }

        m_stepDice.SetRotation(GetStepDiceQuaternion(targetVal));
        m_stepDice.SetPosition(m_throwTargetPos);
        m_isWaitingForRoll = false;

        SoundManager::GetInstance().PlaySE(SEType::DiceRoll, DiceBattleConstants::DICE_SE_VOLUME_LAND);
        m_justLandedSteps = targetVal;
    }
}

void DiceBattleGame::UpdatePiecesAnimation(float dt)
{
    static float pulseTimer = 0.0f;
    pulseTimer += dt * DiceBattleConstants::SELECT_PULSE_SPEED;
    const float pulseIntensity = (std::sin(pulseTimer) * 0.5f + 0.5f) * 0.8f + 0.2f;

    for (auto& piece : m_pieces)
    {
        if (!piece.isActive || !piece.diceInstance)
        {
            continue;
        }

        if (piece.rotProgress < 1.0f)
        {
            piece.rotProgress += dt * DiceBattleConstants::ROTATION_SPEED;
            if (piece.rotProgress >= 1.0f)
            {
                piece.rotProgress = 1.0f;
                piece.diceInstance->SetRotation(piece.targetRot);
                piece.diceInstance->SetPosition(piece.targetPos);

                SoundManager::GetInstance().PlaySE(SEType::DiceRoll, DiceBattleConstants::DICE_SE_VOLUME_NORMAL);
            }
            else
            {
                const DirectX::SimpleMath::Quaternion currentRot =
                    DirectX::SimpleMath::Quaternion::Slerp(piece.startRot, piece.targetRot, piece.rotProgress);
                piece.diceInstance->SetRotation(currentRot);

                const DirectX::SimpleMath::Vector3 currentPos =
                    DirectX::SimpleMath::Vector3::Lerp(piece.startPos, piece.targetPos, piece.rotProgress);
                piece.diceInstance->SetPosition(currentPos);
            }
        }

        const bool isSelected = (piece.gridX == m_cursorX && piece.gridY == m_cursorY && piece.owner == m_currentTurn);
        if (isSelected)
        {
            const DirectX::SimpleMath::Vector3 emissive =
                DirectX::SimpleMath::Vector3(1.0f, 0.9f, 0.3f) * pulseIntensity;
            piece.diceInstance->SetEmissiveColor(emissive);
        }
        else
        {
            piece.diceInstance->SetEmissiveColor(DirectX::SimpleMath::Vector3::Zero);
        }

        piece.diceInstance->Update(dt);
    }
}

void DiceBattleGame::Update(float dt)
{
    UpdateStepDiceRoll(dt);
    UpdatePiecesAnimation(dt);
}

void DiceBattleGame::Render(ID3D11DeviceContext* context, DirectX::CommonStates& states,
                            const DirectX::SimpleMath::Matrix& view, const DirectX::SimpleMath::Matrix& proj)
{
    if (m_isWaitingForRoll || m_remainingSteps > 0)
    {
        m_stepDice.Render(context, states, view, proj);
    }

    for (auto& piece : m_pieces)
    {
        if (piece.isActive && piece.diceInstance)
        {
            piece.diceInstance->Render(context, states, view, proj);
        }
    }
}

const BoardPiece* DiceBattleGame::GetPieceAt(int x, int y) const
{
    for (const auto& piece : m_pieces)
    {
        if (piece.isActive && piece.gridX == x && piece.gridY == y)
        {
            return &piece;
        }
    }
    return nullptr;
}

BoardPiece* DiceBattleGame::GetPieceAt(int x, int y)
{
    for (auto& piece : m_pieces)
    {
        if (piece.isActive && piece.gridX == x && piece.gridY == y)
        {
            return &piece;
        }
    }
    return nullptr;
}

Dice* DiceBattleGame::FindTargetDiceInstance(int selectedX, int selectedY, int cursorX, int cursorY) const
{
    if (const auto* piece = GetPieceAt(selectedX, selectedY); piece && piece->isActive && piece->diceInstance)
    {
        return piece->diceInstance.get();
    }

    if (const auto* piece = GetPieceAt(cursorX, cursorY); piece && piece->isActive && piece->diceInstance)
    {
        return piece->diceInstance.get();
    }

    for (const auto& piece : m_pieces)
    {
        if (piece.isActive && piece.diceInstance)
        {
            return piece.diceInstance.get();
        }
    }
    return nullptr;
}

//--------------------------------------------------------------------------------------
// 陣地塗装・ターン進行・戦闘解決・勝敗判定
//--------------------------------------------------------------------------------------
void DiceBattleGame::PaintTile(int x, int y, PlayerType owner)
{
    if (!m_isAdvanceMode)
    {
        return;
    }
    if (y < 0 || y >= static_cast<int>(m_tileColors.size()))
    {
        return;
    }
    if (x < 0 || x >= static_cast<int>(m_tileColors[y].size()))
    {
        return;
    }

    m_tileColors[y][x] = (owner == PlayerType::Player1) ? TileColor::Player1 : TileColor::Player2;
}

void DiceBattleGame::AdvanceTurnAndCheckLimit()
{
    if (m_currentTurn != m_firstTurnPlayer)
    {
        m_turnCount++;

        if (m_turnCount >= DiceBattleConstants::MAX_TURNS)
        {
            m_isGameOver = true;

            if (m_isAdvanceMode)
            {
                const int p1Score = GetTotalScore(PlayerType::Player1);
                const int p2Score = GetTotalScore(PlayerType::Player2);

                if (p1Score > p2Score)
                {
                    m_isDraw = false;
                    m_winner = PlayerType::Player1;
                }
                else if (p2Score > p1Score)
                {
                    m_isDraw = false;
                    m_winner = PlayerType::Player2;
                }
                else
                {
                    m_isDraw = true;
                }
            }
            else
            {
                int p1Pawns = 0;
                int p2Pawns = 0;
                for (const auto& piece : m_pieces)
                {
                    if (!piece.isActive || piece.type == PieceType::King)
                    {
                        continue;
                    }
                    if (piece.owner == PlayerType::Player1)
                    {
                        p1Pawns++;
                    }
                    else
                    {
                        p2Pawns++;
                    }
                }

                if (p1Pawns > p2Pawns)
                {
                    m_isDraw = false;
                    m_winner = PlayerType::Player1;
                }
                else if (p2Pawns > p1Pawns)
                {
                    m_isDraw = false;
                    m_winner = PlayerType::Player2;
                }
                else
                {
                    m_isDraw = true;
                }
            }
            return;
        }
    }

    m_currentTurn = (m_currentTurn == PlayerType::Player1) ? PlayerType::Player2 : PlayerType::Player1;
    m_hasRolledThisTurn = false;
}

void DiceBattleGame::StartPieceRollAnimation(BoardPiece& piece, int fromX, int fromY, int toX, int toY) const
{
    if (!piece.diceInstance)
    {
        return;
    }

    const int dx = toX - fromX;
    const int dy = toY - fromY;
    const DirectX::SimpleMath::Quaternion currentRot = piece.diceInstance->GetRotation();
    DirectX::SimpleMath::Quaternion deltaRot = DirectX::SimpleMath::Quaternion::Identity;

    if (dx == 1)
    {
        deltaRot = DirectX::SimpleMath::Quaternion::CreateFromAxisAngle(DirectX::SimpleMath::Vector3::UnitZ,
                                                                        -DirectX::XM_PIDIV2);
    }
    else if (dx == -1)
    {
        deltaRot = DirectX::SimpleMath::Quaternion::CreateFromAxisAngle(DirectX::SimpleMath::Vector3::UnitZ,
                                                                        DirectX::XM_PIDIV2);
    }
    else if (dy == 1)
    {
        deltaRot = DirectX::SimpleMath::Quaternion::CreateFromAxisAngle(DirectX::SimpleMath::Vector3::UnitX,
                                                                        -DirectX::XM_PIDIV2);
    }
    else if (dy == -1)
    {
        deltaRot = DirectX::SimpleMath::Quaternion::CreateFromAxisAngle(DirectX::SimpleMath::Vector3::UnitX,
                                                                        DirectX::XM_PIDIV2);
    }

    piece.startRot = currentRot;
    piece.targetRot = SnapToNearest90Degrees(currentRot * deltaRot);
    piece.startPos = GridToWorldPosition(fromX, fromY);
    piece.targetPos = GridToWorldPosition(toX, toY);
    piece.rotProgress = 0.0f;

    SoundManager::GetInstance().PlaySE(SEType::DiceRoll, DiceBattleConstants::DICE_SE_VOLUME_NORMAL);
}

bool DiceBattleGame::MovePiece(int fromX, int fromY, int toX, int toY)
{
    if (m_isGameOver || m_isWaitingForRoll || m_remainingSteps <= 0)
    {
        return false;
    }

    BoardPiece* attacker = GetPieceAt(fromX, fromY);
    if (!attacker || attacker->owner != m_currentTurn || attacker->rotProgress < 1.0f)
    {
        return false;
    }

    if (toX < 0 || toX >= m_boardWidth || toY < 0 || toY >= m_boardHeight)
    {
        return false;
    }

    const int dx = toX - fromX;
    const int dy = toY - fromY;
    if ((std::abs(dx) + std::abs(dy)) != 1)
    {
        return false;
    }

    BoardPiece* targetPiece = GetPieceAt(toX, toY);
    if (targetPiece && targetPiece->owner == m_currentTurn)
    {
        return false;
    }

    StartPieceRollAnimation(*attacker, fromX, fromY, toX, toY);

    if (targetPiece && targetPiece->owner != m_currentTurn)
    {
        ResolveBattle(*attacker, *targetPiece, toX, toY);

        if (attacker->isActive && attacker->gridX == toX && attacker->gridY == toY)
        {
            PaintTile(toX, toY, m_currentTurn);
        }
    }
    else
    {
        attacker->gridX = toX;
        attacker->gridY = toY;
        PaintTile(toX, toY, m_currentTurn);
    }

    CheckGameEndConditions();

    if (m_isGameOver)
    {
        return true;
    }

    m_remainingSteps--;
    if (m_remainingSteps <= 0)
    {
        AdvanceTurnAndCheckLimit();
    }

    return true;
}

void DiceBattleGame::ResolveBattle(BoardPiece& attacker, BoardPiece& defender, int targetX, int targetY)
{
    const int attackerX = attacker.gridX;
    const int attackerY = attacker.gridY;

    if (IsPlayerShielded(defender.owner))
    {
        RemovePieceAt(attackerX, attackerY, targetX, targetY);
        m_killCounts[defender.owner]++;
        return;
    }

    if (attacker.type == PieceType::King && defender.type == PieceType::King)
    {
        RemovePieceAt(attackerX, attackerY, targetX, targetY);
        RemovePieceAt(targetX, targetY, attackerX, attackerY);
        m_killCounts[attacker.owner]++;
        m_killCounts[defender.owner]++;

        m_isGameOver = true;
        m_isDraw = true;
        return;
    }

    if (attacker.type == PieceType::King)
    {
        const int defFace =
            defender.diceInstance ? GetFaceFromRotation(defender.targetRot) : DiceBattleConstants::DEFAULT_DICE_FACE;
        if (defFace == DiceBattleConstants::DEFAULT_DICE_FACE)
        {
            RemovePieceAt(attackerX, attackerY, targetX, targetY);
            m_killCounts[defender.owner]++;
        }
        else
        {
            RemovePieceAt(targetX, targetY, attackerX, attackerY);
            m_killCounts[attacker.owner]++;
            attacker.gridX = targetX;
            attacker.gridY = targetY;
        }
        return;
    }

    if (defender.type == PieceType::King)
    {
        const int atkFace =
            attacker.diceInstance ? GetFaceFromRotation(attacker.targetRot) : DiceBattleConstants::DEFAULT_DICE_FACE;
        if (atkFace == DiceBattleConstants::DEFAULT_DICE_FACE)
        {
            RemovePieceAt(targetX, targetY, attackerX, attackerY);
            m_killCounts[attacker.owner]++;
            attacker.gridX = targetX;
            attacker.gridY = targetY;
        }
        else
        {
            RemovePieceAt(attackerX, attackerY, targetX, targetY);
            m_killCounts[defender.owner]++;
        }
        return;
    }

    const int atkFace =
        attacker.diceInstance ? GetFaceFromRotation(attacker.targetRot) : DiceBattleConstants::DEFAULT_DICE_FACE;
    const int defFace =
        defender.diceInstance ? GetFaceFromRotation(defender.targetRot) : DiceBattleConstants::DEFAULT_DICE_FACE;

    if (atkFace >= defFace)
    {
        RemovePieceAt(targetX, targetY, attackerX, attackerY);
        m_killCounts[attacker.owner]++;
        attacker.gridX = targetX;
        attacker.gridY = targetY;
    }
    else
    {
        RemovePieceAt(attackerX, attackerY, targetX, targetY);
        m_killCounts[defender.owner]++;
    }
}

void DiceBattleGame::CheckGameEndConditions()
{
    if (m_isGameOver)
    {
        return;
    }

    bool p1KingAlive = false;
    bool p2KingAlive = false;
    int p1NonKingCount = 0;
    int p2NonKingCount = 0;

    for (const auto& piece : m_pieces)
    {
        if (!piece.isActive)
        {
            continue;
        }

        if (piece.owner == PlayerType::Player1)
        {
            if (piece.type == PieceType::King)
            {
                p1KingAlive = true;
            }
            else
            {
                p1NonKingCount++;
            }
        }
        else if (piece.owner == PlayerType::Player2)
        {
            if (piece.type == PieceType::King)
            {
                p2KingAlive = true;
            }
            else
            {
                p2NonKingCount++;
            }
        }
    }

    if ((!p1KingAlive && !p2KingAlive) || (p1KingAlive && p2KingAlive && p1NonKingCount == 0 && p2NonKingCount == 0))
    {
        m_isGameOver = true;
        m_isDraw = true;
        return;
    }

    if (!p1KingAlive || p1NonKingCount == 0)
    {
        m_isGameOver = true;
        m_isDraw = false;
        m_winner = PlayerType::Player2;
        return;
    }

    if (!p2KingAlive || p2NonKingCount == 0)
    {
        m_isGameOver = true;
        m_isDraw = false;
        m_winner = PlayerType::Player1;
        return;
    }
}

void DiceBattleGame::RemovePieceAt(int x, int y, int impactFromX, int impactFromY)
{
    for (auto& piece : m_pieces)
    {
        if (piece.isActive && piece.gridX == x && piece.gridY == y)
        {
            piece.isActive = false;

            if (m_onPieceDefeated)
            {
                const std::string modelPath = GetPieceModelPath(piece.owner, piece.type);
                const int fromX = (impactFromX >= 0) ? impactFromX : m_cursorX;
                const int fromY = (impactFromY >= 0) ? impactFromY : m_cursorY;
                const DirectX::SimpleMath::Vector3 attackerPos = GridToWorldPosition(fromX, fromY);
                const DirectX::SimpleMath::Vector3 victimPos = GridToWorldPosition(x, y);

                m_onPieceDefeated(attackerPos, victimPos, modelPath);
            }
            break;
        }
    }
}

void DiceBattleGame::AddPieceAt(int x, int y, PlayerType owner, PieceType type, int topValue)
{
    (void)topValue;
    BoardPiece piece = {};
    piece.owner = owner;
    piece.type = type;
    piece.gridX = x;
    piece.gridY = y;
    piece.initialX = x;
    piece.initialY = y;
    piece.isActive = true;
    piece.rotProgress = 1.0f;

    piece.diceInstance = std::make_shared<Dice>();

    const std::string modelPath = GetPieceModelPath(owner, type);
    piece.diceInstance->Initialize(m_device, m_context, modelPath);
    piece.diceInstance->SetOnPlaySoundCallback([](float volume)
                                               { SoundManager::GetInstance().PlaySE(SEType::DiceRoll, volume); });

    const DirectX::SimpleMath::Vector3 initialPos = GridToWorldPosition(x, y);
    piece.diceInstance->SetPosition(initialPos);

    piece.startRot = DirectX::SimpleMath::Quaternion::Identity;
    piece.targetRot = DirectX::SimpleMath::Quaternion::Identity;
    piece.diceInstance->SetRotation(DirectX::SimpleMath::Quaternion::Identity);

    piece.startPos = initialPos;
    piece.targetPos = initialPos;

    PaintTile(x, y, owner);
    m_pieces.push_back(piece);
}