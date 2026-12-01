//--------------------------------------------------------------------------------------
// File: DiceGameNetworkManager.cpp
// 作成者: 福井爽太
// 概要: DiceGame専用のルーム管理・ゲーム内パケット送受信・コールバック配信を行う通信クラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "DiceGameNetworkManager.h"
#include <cstring>
#include <utility>

void DiceGameNetworkManager::ForceDisconnect()
{
    NetworkManager::ForceDisconnect();
    m_assignedPlayerType = DiceNetworkConstants::UNASSIGNED_PLAYER_TYPE;
    m_opponentName = "Opponent";
}

void DiceGameNetworkManager::SetLocalPlayerName(const std::string& name)
{
    m_localPlayerName = name.empty() ? "Player" : name;
}

void DiceGameNetworkManager::SendCreateRoom(uint8_t gameMode, bool isPrivate, const std::string& password)
{
    MsgCreateRoom pkt = {};
    pkt.header.size = sizeof(MsgCreateRoom);
    pkt.header.type = PacketType::CS_CreateRoom;
    pkt.gameMode = gameMode;
    pkt.isPrivate = isPrivate ? DiceNetworkConstants::FLAG_PRIVATE_ROOM : DiceNetworkConstants::FLAG_PUBLIC_ROOM;
    strncpy_s(pkt.password, sizeof(pkt.password), password.c_str(), _TRUNCATE);
    strncpy_s(pkt.hostName, sizeof(pkt.hostName), m_localPlayerName.c_str(), _TRUNCATE);
    SendPacket(&pkt, sizeof(pkt));
}

void DiceGameNetworkManager::SendCancelRoom()
{
    PacketHeader pkt = {};
    pkt.size = sizeof(PacketHeader);
    pkt.type = PacketType::CS_CancelRoom;
    SendPacket(&pkt, sizeof(pkt));
}

void DiceGameNetworkManager::SendRequestRoomList()
{
    PacketHeader pkt = {};
    pkt.size = sizeof(PacketHeader);
    pkt.type = PacketType::CS_RequestRoomList;
    SendPacket(&pkt, sizeof(pkt));
}

void DiceGameNetworkManager::SendJoinRoom(uint32_t roomId, const std::string& password)
{
    MsgJoinRoom pkt = {};
    pkt.header.size = sizeof(MsgJoinRoom);
    pkt.header.type = PacketType::CS_JoinRoom;
    pkt.roomId = roomId;
    strncpy_s(pkt.password, sizeof(pkt.password), password.c_str(), _TRUNCATE);
    strncpy_s(pkt.guestName, sizeof(pkt.guestName), m_localPlayerName.c_str(), _TRUNCATE);
    SendPacket(&pkt, sizeof(pkt));
}

bool DiceGameNetworkManager::SendFirstTurnRoll(int rollValue)
{
    MsgFirstTurnRoll msg = {};
    msg.header.size = sizeof(MsgFirstTurnRoll);
    msg.header.type = PacketType::CS_FirstTurnRoll;
    msg.rollValue = rollValue;
    return SendPacket(&msg, sizeof(msg));
}

bool DiceGameNetworkManager::SendDiceResult(int steps)
{
    MsgDiceResult msg = {};
    msg.header.size = sizeof(MsgDiceResult);
    msg.header.type = PacketType::SC_DiceResult;
    msg.steps = steps;
    return SendPacket(&msg, sizeof(msg));
}

bool DiceGameNetworkManager::SendMovePiece(int fromX, int fromY, int toX, int toY)
{
    MsgMovePiece msg = {};
    msg.header.size = sizeof(MsgMovePiece);
    msg.header.type = PacketType::CS_MovePiece;
    msg.fromX = fromX;
    msg.fromY = fromY;
    msg.toX = toX;
    msg.toY = toY;
    return SendPacket(&msg, sizeof(msg));
}

bool DiceGameNetworkManager::SendSkillUse(uint8_t skillType, int targetX, int targetY)
{
    MsgSkillUse msg = {};
    msg.header.size = sizeof(MsgSkillUse);
    msg.header.type = PacketType::CS_SkillUse;
    msg.skillType = skillType;
    msg.targetX = targetX;
    msg.targetY = targetY;
    return SendPacket(&msg, sizeof(msg));
}

bool DiceGameNetworkManager::SendEndTurn()
{
    PacketHeader msg = {};
    msg.size = sizeof(PacketHeader);
    msg.type = PacketType::CS_EndTurn;
    return SendPacket(&msg, sizeof(msg));
}

void DiceGameNetworkManager::DispatchPackets()
{
    Update();

    std::vector<uint8_t> packet = {};
    while (PopPacket(packet))
    {
        DispatchSinglePacket(packet);
    }
}

void DiceGameNetworkManager::DispatchSinglePacket(const std::vector<uint8_t>& packet)
{
    if (packet.size() < sizeof(PacketHeader))
    {
        return;
    }

    const PacketHeader* header = reinterpret_cast<const PacketHeader*>(packet.data());

    switch (header->type)
    {
        case PacketType::SC_MatchStart:
            HandleMatchStartPacket(packet);
            break;

        case PacketType::SC_FirstTurnResult:
            HandleFirstTurnResultPacket(packet);
            break;

        case PacketType::SC_DiceResult:
            HandleDiceResultPacket(packet);
            break;

        case PacketType::CS_MovePiece:
            HandleMovePiecePacket(packet);
            break;

        case PacketType::CS_EndTurn:
            if (m_onEndTurn)
            {
                m_onEndTurn();
            }
            break;

        case PacketType::CS_SkillUse:
            HandleSkillUsePacket(packet);
            break;

        case PacketType::SC_WorldSync:
            HandleWorldSyncPacket(packet);
            break;

        default:
            break;
    }
}

void DiceGameNetworkManager::HandleMatchStartPacket(const std::vector<uint8_t>& packet)
{
    if (packet.size() < sizeof(MsgMatchStart))
    {
        return;
    }

    const auto* msg = reinterpret_cast<const MsgMatchStart*>(packet.data());
    m_assignedPlayerType = msg->assignedPlayerType;
    m_opponentName = msg->opponentName;
    if (m_onMatchStart)
    {
        m_onMatchStart(m_assignedPlayerType);
    }
}

void DiceGameNetworkManager::HandleFirstTurnResultPacket(const std::vector<uint8_t>& packet) const
{
    if (!m_onFirstTurnResult || packet.size() < sizeof(MsgFirstTurnResult))
    {
        return;
    }

    const auto* msg = reinterpret_cast<const MsgFirstTurnResult*>(packet.data());
    m_onFirstTurnResult(msg->p1Roll, msg->p2Roll, msg->firstPlayer);
}

void DiceGameNetworkManager::HandleDiceResultPacket(const std::vector<uint8_t>& packet) const
{
    if (!m_onDiceResult || packet.size() < sizeof(MsgDiceResult))
    {
        return;
    }

    const auto* msg = reinterpret_cast<const MsgDiceResult*>(packet.data());
    m_onDiceResult(msg->steps);
}

void DiceGameNetworkManager::HandleMovePiecePacket(const std::vector<uint8_t>& packet) const
{
    if (!m_onMovePiece || packet.size() < sizeof(MsgMovePiece))
    {
        return;
    }

    const auto* msg = reinterpret_cast<const MsgMovePiece*>(packet.data());
    m_onMovePiece(msg->fromX, msg->fromY, msg->toX, msg->toY);
}

void DiceGameNetworkManager::HandleSkillUsePacket(const std::vector<uint8_t>& packet) const
{
    if (!m_onSkillUse || packet.size() < sizeof(MsgSkillUse))
    {
        return;
    }

    const auto* msg = reinterpret_cast<const MsgSkillUse*>(packet.data());
    m_onSkillUse(msg->skillType, msg->targetX, msg->targetY);
}

void DiceGameNetworkManager::HandleWorldSyncPacket(const std::vector<uint8_t>& packet) const
{
    if (!m_onWorldSync || packet.size() < sizeof(MsgWorldSync))
    {
        return;
    }

    const auto* msg = reinterpret_cast<const MsgWorldSync*>(packet.data());
    m_onWorldSync(*msg);
}