//--------------------------------------------------------------------------------------
// File: ServerGameLogic.cpp
// 作成者: 福井爽太
// 概要: サーバー権限でゲームの進行・盤面・コマ移動および勝敗判定を行うクラスの実装
//--------------------------------------------------------------------------------------
#include "ServerGameLogic.h"
#include <cmath>

// ============================================================================
// 内部定数定義
// ============================================================================
namespace ServerGameLogicConstants
{
    constexpr uint8_t PIECE_TYPE_KING = 0;  // キング（王将）コマ種別
    constexpr uint8_t PIECE_TYPE_PAWN = 1;  // ポーン（一般）コマ種別
    constexpr uint8_t INITIAL_TOP_FACE = 1; // コマ初期上面の出目
    constexpr int INVALID_PIECE_INDEX = -1; // コマ未発見時のインデックス
    constexpr int MANHATTAN_STEP_UNIT = 1;  // 1歩あたりのマンハッタン距離

    constexpr int PLAYER2_INITIAL_ROW = 0; // 2P側初期配置Y座標
    constexpr int PLAYER1_INITIAL_ROW = 7; // 1P側初期配置Y座標
    constexpr int INITIAL_COL_PAWN_0 = 0;  // 初期配置X座標（左端ポーン）
    constexpr int INITIAL_COL_PAWN_1 = 2;  // 初期配置X座標（左中ポーン）
    constexpr int INITIAL_COL_KING = 4;    // 初期配置X座標（中央キング）
    constexpr int INITIAL_COL_PAWN_2 = 6;  // 初期配置X座標（右中ポーン）
    constexpr int INITIAL_COL_PAWN_3 = 8;  // 初期配置X座標（右端ポーン）
}

void ServerGameLogic::Initialize(const BoardConfig& config)
{
    m_config = config;
    m_pieces.clear();
    m_currentTurn = ServerPlayerType::Player1;
    m_remainingSteps = 0;
    m_isGameOver = false;
    m_winner = ServerPlayerType::None;

    auto addPiece = [this](ServerPlayerType owner, uint8_t type, int gx, int gy)
        {
            ServerBoardPiece p = {};
            p.owner = owner;
            p.type = type;
            p.gridX = static_cast<int8_t>(gx);
            p.gridY = static_cast<int8_t>(gy);
            p.isActive = true;
            p.topFace = ServerGameLogicConstants::INITIAL_TOP_FACE;
            m_pieces.push_back(p);
        };

    // 2P初期配置
    addPiece(ServerPlayerType::Player2, ServerGameLogicConstants::PIECE_TYPE_PAWN,
        ServerGameLogicConstants::INITIAL_COL_PAWN_0, ServerGameLogicConstants::PLAYER2_INITIAL_ROW);
    addPiece(ServerPlayerType::Player2, ServerGameLogicConstants::PIECE_TYPE_PAWN,
        ServerGameLogicConstants::INITIAL_COL_PAWN_1, ServerGameLogicConstants::PLAYER2_INITIAL_ROW);
    addPiece(ServerPlayerType::Player2, ServerGameLogicConstants::PIECE_TYPE_KING,
        ServerGameLogicConstants::INITIAL_COL_KING, ServerGameLogicConstants::PLAYER2_INITIAL_ROW);
    addPiece(ServerPlayerType::Player2, ServerGameLogicConstants::PIECE_TYPE_PAWN,
        ServerGameLogicConstants::INITIAL_COL_PAWN_2, ServerGameLogicConstants::PLAYER2_INITIAL_ROW);
    addPiece(ServerPlayerType::Player2, ServerGameLogicConstants::PIECE_TYPE_PAWN,
        ServerGameLogicConstants::INITIAL_COL_PAWN_3, ServerGameLogicConstants::PLAYER2_INITIAL_ROW);

    // 1P初期配置
    addPiece(ServerPlayerType::Player1, ServerGameLogicConstants::PIECE_TYPE_PAWN,
        ServerGameLogicConstants::INITIAL_COL_PAWN_0, ServerGameLogicConstants::PLAYER1_INITIAL_ROW);
    addPiece(ServerPlayerType::Player1, ServerGameLogicConstants::PIECE_TYPE_PAWN,
        ServerGameLogicConstants::INITIAL_COL_PAWN_1, ServerGameLogicConstants::PLAYER1_INITIAL_ROW);
    addPiece(ServerPlayerType::Player1, ServerGameLogicConstants::PIECE_TYPE_KING,
        ServerGameLogicConstants::INITIAL_COL_KING, ServerGameLogicConstants::PLAYER1_INITIAL_ROW);
    addPiece(ServerPlayerType::Player1, ServerGameLogicConstants::PIECE_TYPE_PAWN,
        ServerGameLogicConstants::INITIAL_COL_PAWN_2, ServerGameLogicConstants::PLAYER1_INITIAL_ROW);
    addPiece(ServerPlayerType::Player1, ServerGameLogicConstants::PIECE_TYPE_PAWN,
        ServerGameLogicConstants::INITIAL_COL_PAWN_3, ServerGameLogicConstants::PLAYER1_INITIAL_ROW);
}

int ServerGameLogic::RollStepDice()
{
    std::uniform_int_distribution<int> dist(m_config.minDiceValue, m_config.maxDiceValue);
    m_remainingSteps = dist(m_rng);
    return m_remainingSteps;
}

int ServerGameLogic::FindActivePieceIndex(int gx, int gy) const
{
    for (size_t i = 0; i < m_pieces.size(); ++i)
    {
        if (m_pieces[i].isActive && m_pieces[i].gridX == gx && m_pieces[i].gridY == gy)
        {
            return static_cast<int>(i);
        }
    }
    return ServerGameLogicConstants::INVALID_PIECE_INDEX;
}

bool ServerGameLogic::IsValidMoveTarget(int fromX, int fromY, int toX, int toY) const
{
    if (toX < 0 || toX >= m_config.width || toY < 0 || toY >= m_config.height)
    {
        return false;
    }
    const int distance = std::abs(toX - fromX) + std::abs(toY - fromY);
    return (distance == ServerGameLogicConstants::MANHATTAN_STEP_UNIT);
}

bool ServerGameLogic::ValidateAndExecuteMove(ServerPlayerType player, int fromX, int fromY, int toX, int toY)
{
    if (m_isGameOver || player != m_currentTurn || m_remainingSteps <= 0)
    {
        return false;
    }

    const int attackerIdx = FindActivePieceIndex(fromX, fromY);
    if (attackerIdx == ServerGameLogicConstants::INVALID_PIECE_INDEX || m_pieces[attackerIdx].owner != player)
    {
        return false;
    }

    if (!IsValidMoveTarget(fromX, fromY, toX, toY))
    {
        return false;
    }

    const int defenderIdx = FindActivePieceIndex(toX, toY);
    if (defenderIdx != ServerGameLogicConstants::INVALID_PIECE_INDEX && m_pieces[defenderIdx].owner == player)
    {
        return false;
    }

    if (defenderIdx != ServerGameLogicConstants::INVALID_PIECE_INDEX)
    {
        ResolveBattle(static_cast<size_t>(attackerIdx), static_cast<size_t>(defenderIdx));
    }
    else
    {
        m_pieces[attackerIdx].gridX = static_cast<int8_t>(toX);
        m_pieces[attackerIdx].gridY = static_cast<int8_t>(toY);
    }

    m_remainingSteps--;
    if (m_remainingSteps <= 0)
    {
        SwitchTurn();
    }

    return true;
}

void ServerGameLogic::ResolveBattle(size_t attackerIdx, size_t defenderIdx)
{
    auto& attacker = m_pieces[attackerIdx];
    auto& defender = m_pieces[defenderIdx];

    if (defender.type == ServerGameLogicConstants::PIECE_TYPE_KING || attacker.topFace >= defender.topFace)
    {
        defender.isActive = false;
        attacker.gridX = defender.gridX;
        attacker.gridY = defender.gridY;
    }
    else
    {
        attacker.isActive = false;
    }
}

void ServerGameLogic::SwitchTurn()
{
    m_currentTurn =
        (m_currentTurn == ServerPlayerType::Player1) ? ServerPlayerType::Player2 : ServerPlayerType::Player1;
    m_remainingSteps = 0;
}

bool ServerGameLogic::CheckGameOver()
{
    bool p1King = false;
    bool p2King = false;
    for (const auto& p : m_pieces)
    {
        if (p.isActive && p.type == ServerGameLogicConstants::PIECE_TYPE_KING)
        {
            if (p.owner == ServerPlayerType::Player1)
            {
                p1King = true;
            }
            if (p.owner == ServerPlayerType::Player2)
            {
                p2King = true;
            }
        }
    }

    if (!p1King)
    {
        m_isGameOver = true;
        m_winner = ServerPlayerType::Player2;
        return true;
    }
    if (!p2King)
    {
        m_isGameOver = true;
        m_winner = ServerPlayerType::Player1;
        return true;
    }
    return false;
}