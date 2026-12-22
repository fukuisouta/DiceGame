//--------------------------------------------------------------------------------------
// File: GameRoom.cpp
// 作成者: 福井爽太
// 概要: 1対1のオンライン対戦セッションおよび先攻決定・プレイヤー情報を管理するルームクラスの実装
//--------------------------------------------------------------------------------------
#include "GameRoom.h"

bool GameRoom::AddPlayer(uint32_t clientId)
{
    if (m_player1Id == GameRoomConstants::INVALID_CLIENT_ID)
    {
        m_player1Id = clientId;
        m_p1FirstRoll = GameRoomConstants::UNSET_ROLL_VALUE;
        m_state = RoomState::WaitingForPlayers;
        return true;
    }

    // 2人目が着席した時点でゲームを初期化し対戦状態へ遷移する
    if (m_player2Id == GameRoomConstants::INVALID_CLIENT_ID)
    {
        m_player2Id = clientId;
        ResetFirstTurnRolls();
        m_state = RoomState::Playing;
        m_gameLogic.Initialize();
        return true;
    }

    return false;
}

void GameRoom::RemovePlayer(uint32_t clientId)
{
    if (m_player1Id == clientId)
    {
        m_player1Id = GameRoomConstants::INVALID_CLIENT_ID;
        m_p1FirstRoll = GameRoomConstants::UNSET_ROLL_VALUE;
    }
    else if (m_player2Id == clientId)
    {
        m_player2Id = GameRoomConstants::INVALID_CLIENT_ID;
        m_p2FirstRoll = GameRoomConstants::UNSET_ROLL_VALUE;
    }

    if (m_player1Id == GameRoomConstants::INVALID_CLIENT_ID && m_player2Id == GameRoomConstants::INVALID_CLIENT_ID)
    {
        m_state = RoomState::Finished;
    }
    else
    {
        m_state = RoomState::WaitingForPlayers;
    }
}

void GameRoom::SetFirstTurnRoll(uint32_t clientId, int32_t value)
{
    if (clientId == m_player1Id)
    {
        m_p1FirstRoll = value;
    }
    else if (clientId == m_player2Id)
    {
        m_p2FirstRoll = value;
    }
}

ServerPlayerType GameRoom::GetPlayerType(uint32_t clientId) const
{
    if (clientId == m_player1Id)
    {
        return ServerPlayerType::Player1;
    }
    if (clientId == m_player2Id)
    {
        return ServerPlayerType::Player2;
    }
    return ServerPlayerType::None;
}

uint32_t GameRoom::GetOpponentId(uint32_t clientId) const
{
    if (clientId == m_player1Id)
    {
        return m_player2Id;
    }
    if (clientId == m_player2Id)
    {
        return m_player1Id;
    }
    return GameRoomConstants::INVALID_CLIENT_ID;
}