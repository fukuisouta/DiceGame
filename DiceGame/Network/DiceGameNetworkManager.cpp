//--------------------------------------------------------------------------------------
// File: DiceGameNetworkManager.cpp
// 作成者: 福井爽太
// 概要: DiceGame専用のルーム管理・ゲーム内パケット送受信・コールバック配信を行う通信クラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "DiceGameNetworkManager.h"
#include <cstring>
#include <utility>

//--------------------------------------------------------------------------------------
// 切断処理（基底クラスの通信破棄とゲーム固有情報の初期化をまとめて行う）
//--------------------------------------------------------------------------------------
void DiceGameNetworkManager::ForceDisconnect()
{
    NetworkManager::ForceDisconnect();
    m_assignedPlayerType = DiceNetworkConstants::UNASSIGNED_PLAYER_TYPE;
    m_opponentName = "Opponent";
}

//--------------------------------------------------------------------------------------
// 自プレイヤー表示名の設定
//--------------------------------------------------------------------------------------
void DiceGameNetworkManager::SetLocalPlayerName(const std::string& name)
{
    m_localPlayerName = name.empty() ? "Player" : name;
}

//--------------------------------------------------------------------------------------
// ルーム管理パケット送信ヘルパー群
//--------------------------------------------------------------------------------------
void DiceGameNetworkManager::SendCreateRoom(uint8_t gameMode, bool isPrivate, const std::string& password)
{
    MsgCreateRoom createRoomPacket = {};
    createRoomPacket.header.size = sizeof(MsgCreateRoom);
    createRoomPacket.header.type = PacketType::CS_CreateRoom;
    createRoomPacket.gameMode = gameMode;
    createRoomPacket.isPrivate =
        isPrivate ? DiceNetworkConstants::FLAG_PRIVATE_ROOM : DiceNetworkConstants::FLAG_PUBLIC_ROOM;

    // バッファ溢れと終端文字欠落を防ぐため _TRUNCATE 指定で安全にコピーする
    strncpy_s(createRoomPacket.password, sizeof(createRoomPacket.password), password.c_str(), _TRUNCATE);
    strncpy_s(createRoomPacket.hostName, sizeof(createRoomPacket.hostName), m_localPlayerName.c_str(), _TRUNCATE);
    SendPacket(&createRoomPacket, sizeof(createRoomPacket));
}

void DiceGameNetworkManager::SendCancelRoom()
{
    PacketHeader cancelPacket = {};
    cancelPacket.size = sizeof(PacketHeader);
    cancelPacket.type = PacketType::CS_CancelRoom;
    SendPacket(&cancelPacket, sizeof(cancelPacket));
}

void DiceGameNetworkManager::SendRequestRoomList()
{
    PacketHeader requestPacket = {};
    requestPacket.size = sizeof(PacketHeader);
    requestPacket.type = PacketType::CS_RequestRoomList;
    SendPacket(&requestPacket, sizeof(requestPacket));
}

void DiceGameNetworkManager::SendJoinRoom(uint32_t roomId, const std::string& password)
{
    MsgJoinRoom joinRoomPacket = {};
    joinRoomPacket.header.size = sizeof(MsgJoinRoom);
    joinRoomPacket.header.type = PacketType::CS_JoinRoom;
    joinRoomPacket.roomId = roomId;

    strncpy_s(joinRoomPacket.password, sizeof(joinRoomPacket.password), password.c_str(), _TRUNCATE);
    strncpy_s(joinRoomPacket.guestName, sizeof(joinRoomPacket.guestName), m_localPlayerName.c_str(), _TRUNCATE);
    SendPacket(&joinRoomPacket, sizeof(joinRoomPacket));
}

//--------------------------------------------------------------------------------------
// ゲーム内パケット送信ヘルパー群
//--------------------------------------------------------------------------------------
bool DiceGameNetworkManager::SendFirstTurnRoll(int rollValue)
{
    MsgFirstTurnRoll message = {};
    message.header.size = sizeof(MsgFirstTurnRoll);
    message.header.type = PacketType::CS_FirstTurnRoll;
    message.rollValue = rollValue;
    return SendPacket(&message, sizeof(message));
}

bool DiceGameNetworkManager::SendDiceResult(int steps)
{
    MsgDiceResult message = {};
    message.header.size = sizeof(MsgDiceResult);
    message.header.type = PacketType::SC_DiceResult;
    message.steps = steps;
    return SendPacket(&message, sizeof(message));
}

bool DiceGameNetworkManager::SendMovePiece(int fromX, int fromY, int toX, int toY)
{
    MsgMovePiece message = {};
    message.header.size = sizeof(MsgMovePiece);
    message.header.type = PacketType::CS_MovePiece;
    message.fromX = fromX;
    message.fromY = fromY;
    message.toX = toX;
    message.toY = toY;
    return SendPacket(&message, sizeof(message));
}

bool DiceGameNetworkManager::SendEndTurn()
{
    PacketHeader message = {};
    message.size = sizeof(PacketHeader);
    message.type = PacketType::CS_EndTurn;
    return SendPacket(&message, sizeof(message));
}

//--------------------------------------------------------------------------------------
// 受信キュー内の全パケットを順番に取り出して処理
//--------------------------------------------------------------------------------------
void DiceGameNetworkManager::DispatchPackets()
{
    Update();

    std::vector<uint8_t> packet = {};
    while (PopPacket(packet))
    {
        DispatchSinglePacket(packet);
    }
}

//--------------------------------------------------------------------------------------
// 単一パケットの種別判定とハンドラ呼び出し
//--------------------------------------------------------------------------------------
void DiceGameNetworkManager::DispatchSinglePacket(const std::vector<uint8_t>& packet)
{
    if (packet.size() < sizeof(PacketHeader))
    {
        return;
    }

    const auto* header = reinterpret_cast<const PacketHeader*>(packet.data());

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

        case PacketType::SC_WorldSync:
            HandleWorldSyncPacket(packet);
            break;

        default:
            // ロビー画面側などで未登録のパケット種別は無視する
            break;
    }
}

//--------------------------------------------------------------------------------------
// 個別パケットハンドラ群（キャスト前に必ず最小バイト長を検証して不正アクセスを防ぐ）
//--------------------------------------------------------------------------------------
void DiceGameNetworkManager::HandleMatchStartPacket(const std::vector<uint8_t>& packet)
{
    if (packet.size() < sizeof(MsgMatchStart))
    {
        return;
    }

    const auto* message = reinterpret_cast<const MsgMatchStart*>(packet.data());
    m_assignedPlayerType = message->assignedPlayerType;
    m_opponentName = message->opponentName;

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

    const auto* message = reinterpret_cast<const MsgFirstTurnResult*>(packet.data());
    m_onFirstTurnResult(message->p1Roll, message->p2Roll, message->firstPlayer);
}

void DiceGameNetworkManager::HandleDiceResultPacket(const std::vector<uint8_t>& packet) const
{
    if (!m_onDiceResult || packet.size() < sizeof(MsgDiceResult))
    {
        return;
    }

    const auto* message = reinterpret_cast<const MsgDiceResult*>(packet.data());
    m_onDiceResult(message->steps);
}

void DiceGameNetworkManager::HandleMovePiecePacket(const std::vector<uint8_t>& packet) const
{
    if (!m_onMovePiece || packet.size() < sizeof(MsgMovePiece))
    {
        return;
    }

    const auto* message = reinterpret_cast<const MsgMovePiece*>(packet.data());
    m_onMovePiece(message->fromX, message->fromY, message->toX, message->toY);
}

void DiceGameNetworkManager::HandleWorldSyncPacket(const std::vector<uint8_t>& packet) const
{
    if (!m_onWorldSync || packet.size() < sizeof(MsgWorldSync))
    {
        return;
    }

    const auto* message = reinterpret_cast<const MsgWorldSync*>(packet.data());
    m_onWorldSync(*message);
}