//--------------------------------------------------------------------------------------
// File: RoomManager.cpp
// 作成者: 福井爽太
// 概要: オンライン対戦ルームの作成・検索・参加認証・退出管理を行うマネージャークラスの実装
//--------------------------------------------------------------------------------------
#include "RoomManager.h"

std::shared_ptr<GameRoom> RoomManager::CreateRoom(uint32_t hostClientId, uint8_t gameMode, bool isPrivate,
    const std::string& password, const std::string& hostName)
{
    RemovePlayerFromRoom(hostClientId);

    const uint32_t roomId = m_nextRoomId++;
    auto room = std::make_shared<GameRoom>(roomId);
    room->ConfigureRoom(gameMode, isPrivate, password, hostName);
    room->AddPlayer(hostClientId);

    m_rooms[roomId] = room;
    m_clientToRoomId[hostClientId] = roomId;
    return room;
}

uint8_t RoomManager::JoinRoom(uint32_t guestClientId, uint32_t roomId, const std::string& password,
    const std::string& guestName, std::shared_ptr<GameRoom>& outRoom)
{
    const auto it = m_rooms.find(roomId);
    if (it == m_rooms.end())
    {
        return RoomManagerConstants::JOIN_RESULT_UNAVAILABLE;
    }

    const auto& room = it->second;
    if (room->GetState() != RoomState::WaitingForPlayers ||
        room->GetPlayer2Id() != GameRoomConstants::INVALID_CLIENT_ID)
    {
        return RoomManagerConstants::JOIN_RESULT_UNAVAILABLE;
    }

    if (room->IsPrivate() && room->GetPassword() != password)
    {
        return RoomManagerConstants::JOIN_RESULT_WRONG_PASSWORD;
    }

    RemovePlayerFromRoom(guestClientId);

    room->SetGuestName(guestName);
    if (!room->AddPlayer(guestClientId))
    {
        return RoomManagerConstants::JOIN_RESULT_UNAVAILABLE;
    }

    m_clientToRoomId[guestClientId] = roomId;
    outRoom = room;
    return RoomManagerConstants::JOIN_RESULT_SUCCESS;
}

std::vector<std::shared_ptr<GameRoom>> RoomManager::GetWaitingRooms() const
{
    std::vector<std::shared_ptr<GameRoom>> result = {};
    for (const auto& pair : m_rooms)
    {
        if (pair.second->GetState() == RoomState::WaitingForPlayers &&
            pair.second->GetPlayer1Id() != GameRoomConstants::INVALID_CLIENT_ID)
        {
            result.push_back(pair.second);
        }
    }
    return result;
}

void RoomManager::RemovePlayerFromRoom(uint32_t clientId)
{
    const auto mapIt = m_clientToRoomId.find(clientId);
    if (mapIt == m_clientToRoomId.end())
    {
        return;
    }

    const uint32_t roomId = mapIt->second;
    m_clientToRoomId.erase(mapIt);

    const auto roomIt = m_rooms.find(roomId);
    if (roomIt != m_rooms.end())
    {
        const auto& room = roomIt->second;
        room->RemovePlayer(clientId);
        // 両プレイヤーがいなくなり終了状態になったルームを解放する
        if (room->GetState() == RoomState::Finished ||
            (room->GetPlayer1Id() == GameRoomConstants::INVALID_CLIENT_ID &&
                room->GetPlayer2Id() == GameRoomConstants::INVALID_CLIENT_ID))
        {
            m_rooms.erase(roomIt);
        }
    }
}

std::shared_ptr<GameRoom> RoomManager::GetRoomByClientId(uint32_t clientId) const
{
    const auto mapIt = m_clientToRoomId.find(clientId);
    if (mapIt == m_clientToRoomId.end())
    {
        return nullptr;
    }

    const auto roomIt = m_rooms.find(mapIt->second);
    if (roomIt == m_rooms.end())
    {
        return nullptr;
    }

    return roomIt->second;
}