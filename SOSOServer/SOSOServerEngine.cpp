//--------------------------------------------------------------------------------------
// File: SOSOServerEngine.cpp
// 作成者: 福井爽太
// 概要: 専用ゲームサーバーのメインループ・ロビー管理・対戦パケット中継を制御するエンジンクラスの実装
//--------------------------------------------------------------------------------------
#include "SOSOServerEngine.h"
#include <algorithm>
#include <chrono>
#include <cstring>
#include <iostream>
#include <thread>
#include "NetworkUtils.h"
#include "PacketType.h"

#ifndef _WIN32
#include <csignal>
#endif

// ============================================================================
// 内部定数・文字列コピーヘルパー
// ============================================================================
namespace SOSOServerStyleConstants
{
    constexpr int MILLISECONDS_PER_SECOND = 1000; // 1秒あたりのミリ秒数
    constexpr uint8_t GAME_MODE_ADVANCE = 1;      // アドバンスモード識別値
    constexpr uint8_t ASSIGNED_PLAYER1 = 1;       // 1P（ホスト）割り当て識別値
    constexpr uint8_t ASSIGNED_PLAYER2 = 2;       // 2P（ゲスト）割り当て識別値
    constexpr uint8_t FIRST_PLAYER_DRAW = 0;      // 先攻決め引き分け識別値
    constexpr uint8_t FIRST_PLAYER_1P = 1;        // 先攻プレイヤー1P識別値
    constexpr uint8_t FIRST_PLAYER_2P = 2;        // 先攻プレイヤー2P識別値
    constexpr uint8_t JOIN_SUCCESS_FLAG = 1;      // ルーム参加成功フラグ
    constexpr uint8_t JOIN_FAILURE_FLAG = 0;      // ルーム参加失敗フラグ
}

namespace
{
    SOSOServerEngine* g_engineInstance = nullptr;

    void SafeCopyString(char* dest, size_t destSize, const std::string& src)
    {
        if (destSize == 0)
        {
            return;
        }
        const size_t maxCopy = destSize - 1;
        const size_t copyLen = (src.size() < maxCopy) ? src.size() : maxCopy;
        std::memcpy(dest, src.data(), copyLen);
        dest[copyLen] = '\0';
    }
}

SOSOServerEngine::~SOSOServerEngine()
{
    Shutdown();
}

#ifdef _WIN32
BOOL WINAPI SOSOServerEngine::ConsoleCtrlHandler(DWORD ctrlType)
{
    switch (ctrlType)
    {
    case CTRL_CLOSE_EVENT:
    case CTRL_C_EVENT:
    case CTRL_BREAK_EVENT:
    {
        const int result = MessageBoxA(NULL,
            "SOSOServer を終了しますか？\n実行中の対戦セッションはすべて切断されます。",
            "SOSOServer 終了確認", MB_YESNO | MB_ICONWARNING | MB_TOPMOST);
        return (result == IDYES) ? FALSE : TRUE;
    }
    default:
        return FALSE;
    }
}
#else
void SOSOServerEngine::PosixSignalHandler(int signum)
{
    std::cout << "\n[SOSOServer] シグナル (" << signum << ") を受信しました。安全に停止します..." << std::endl;
    if (g_engineInstance)
    {
        g_engineInstance->Shutdown();
    }
}
#endif

bool SOSOServerEngine::Initialize(const ServerNetworkConfig& config)
{
    m_config = config;
    g_engineInstance = this;

#ifdef _WIN32
    SetConsoleCtrlHandler(ConsoleCtrlHandler, TRUE);
#else
    std::signal(SIGINT, PosixSignalHandler);
    std::signal(SIGTERM, PosixSignalHandler);
#endif

    m_network.SetOnConnectCallback([this](uint32_t clientId) { OnClientConnected(clientId); });
    m_network.SetOnDisconnectCallback([this](uint32_t clientId) { OnClientDisconnected(clientId); });

    if (!m_network.Start(m_config.port))
    {
        std::cerr << "[FATAL] SOSOServer の通信開始に失敗しました。Port: " << m_config.port << std::endl;
        return false;
    }

    m_isInitialized = true;

    const std::string primaryIp = NetworkUtils::GetPrimaryLocalIP();
    std::cout << "===========================================" << std::endl;
    std::cout << "  SOSOServer Dedicated Game Server Ready  " << std::endl;
    std::cout << "  Local IP Address : " << primaryIp << std::endl;
    std::cout << "  Port             : " << m_config.port << std::endl;
    std::cout << "===========================================" << std::endl;

    return true;
}

void SOSOServerEngine::OnClientConnected(uint32_t clientId)
{
    std::cout << "[SOSOServer] クライアント " << clientId << " がロビーに接続しました。" << std::endl;
}

void SOSOServerEngine::OnClientDisconnected(uint32_t clientId)
{
    std::cout << "[SOSOServer] クライアント " << clientId << " が切断。" << std::endl;
    m_roomManager.RemovePlayerFromRoom(clientId);
}

void SOSOServerEngine::HandleCreateRoom(const PacketMessage& msg)
{
    const auto* pkt = reinterpret_cast<const MsgCreateRoom*>(msg.body.data());
    char safePw[PacketProtocolConstants::ROOM_PASSWORD_BUFFER_SIZE] = {};
    std::memcpy(safePw, pkt->password, PacketProtocolConstants::ROOM_PASSWORD_BUFFER_SIZE - 1);

    char safeName[PacketProtocolConstants::PLAYER_NAME_BUFFER_SIZE] = {};
    std::memcpy(safeName, pkt->hostName, PacketProtocolConstants::PLAYER_NAME_BUFFER_SIZE - 1);

    const auto room = m_roomManager.CreateRoom(msg.clientId, pkt->gameMode, (pkt->isPrivate != 0), safePw, safeName);

    std::cout << "[Room #" << room->GetRoomId() << "] ルーム作成 Host:" << safeName
        << " Mode:" << (pkt->gameMode == SOSOServerStyleConstants::GAME_MODE_ADVANCE ? "Advance" : "Original")
        << " Type:" << (pkt->isPrivate != 0 ? "Private" : "Free") << std::endl;

    MsgRoomCreated res = {};
    res.header.size = sizeof(MsgRoomCreated);
    res.header.packetType = static_cast<uint16_t>(PacketType::SC_RoomCreated);
    res.roomId = room->GetRoomId();
    m_network.SendPacket(msg.clientId, &res, sizeof(res));
}

void SOSOServerEngine::HandleRequestRoomList(uint32_t clientId)
{
    const auto waitingRooms = m_roomManager.GetWaitingRooms();
    MsgRoomList listPkt = {};
    listPkt.header.size = sizeof(MsgRoomList);
    listPkt.header.packetType = static_cast<uint16_t>(PacketType::SC_RoomList);

    uint8_t count = 0;
    for (const auto& r : waitingRooms)
    {
        if (count >= PacketProtocolConstants::MAX_LISTED_ROOMS)
        {
            break;
        }
        listPkt.rooms[count].roomId = r->GetRoomId();
        listPkt.rooms[count].gameMode = r->GetGameMode();
        listPkt.rooms[count].isPrivate = r->IsPrivate() ? 1 : 0;
        SafeCopyString(listPkt.rooms[count].hostName, sizeof(listPkt.rooms[count].hostName), r->GetHostName());
        count++;
    }
    listPkt.roomCount = count;
    m_network.SendPacket(clientId, &listPkt, sizeof(listPkt));
}

void SOSOServerEngine::HandleJoinRoom(const PacketMessage& msg)
{
    const auto* joinPkt = reinterpret_cast<const MsgJoinRoom*>(msg.body.data());
    char safePw[PacketProtocolConstants::ROOM_PASSWORD_BUFFER_SIZE] = {};
    std::memcpy(safePw, joinPkt->password, PacketProtocolConstants::ROOM_PASSWORD_BUFFER_SIZE - 1);

    char safeGuest[PacketProtocolConstants::PLAYER_NAME_BUFFER_SIZE] = {};
    std::memcpy(safeGuest, joinPkt->guestName, PacketProtocolConstants::PLAYER_NAME_BUFFER_SIZE - 1);

    std::shared_ptr<GameRoom> joinedRoom = nullptr;
    const uint8_t reason = m_roomManager.JoinRoom(msg.clientId, joinPkt->roomId, safePw, safeGuest, joinedRoom);

    MsgJoinRoomResult resPkt = {};
    resPkt.header.size = sizeof(MsgJoinRoomResult);
    resPkt.header.packetType = static_cast<uint16_t>(PacketType::SC_JoinRoomResult);
    resPkt.success = (reason == RoomManagerConstants::JOIN_RESULT_SUCCESS)
        ? SOSOServerStyleConstants::JOIN_SUCCESS_FLAG
        : SOSOServerStyleConstants::JOIN_FAILURE_FLAG;
    resPkt.reason = reason;
    m_network.SendPacket(msg.clientId, &resPkt, sizeof(resPkt));

    // 参加成功時は双方へ対戦開始通知（SC_MatchStart）を送信する
    if (reason == RoomManagerConstants::JOIN_RESULT_SUCCESS && joinedRoom)
    {
        std::cout << "-------------------------------------------" << std::endl;
        std::cout << "  [MATCH START] Room #" << joinedRoom->GetRoomId() << " 対戦開始！" << std::endl;
        std::cout << "  1P: " << joinedRoom->GetHostName() << " vs 2P: " << joinedRoom->GetGuestName() << std::endl;
        std::cout << "-------------------------------------------" << std::endl;

        MsgMatchStart msgP1 = {};
        msgP1.header.size = sizeof(MsgMatchStart);
        msgP1.header.packetType = static_cast<uint16_t>(PacketType::SC_MatchStart);
        msgP1.assignedPlayerType = SOSOServerStyleConstants::ASSIGNED_PLAYER1;
        msgP1.gameMode = joinedRoom->GetGameMode();
        SafeCopyString(msgP1.opponentName, sizeof(msgP1.opponentName), joinedRoom->GetGuestName());
        m_network.SendPacket(joinedRoom->GetPlayer1Id(), &msgP1, sizeof(msgP1));

        MsgMatchStart msgP2 = {};
        msgP2.header.size = sizeof(MsgMatchStart);
        msgP2.header.packetType = static_cast<uint16_t>(PacketType::SC_MatchStart);
        msgP2.assignedPlayerType = SOSOServerStyleConstants::ASSIGNED_PLAYER2;
        msgP2.gameMode = joinedRoom->GetGameMode();
        SafeCopyString(msgP2.opponentName, sizeof(msgP2.opponentName), joinedRoom->GetHostName());
        m_network.SendPacket(joinedRoom->GetPlayer2Id(), &msgP2, sizeof(msgP2));
    }
}

void SOSOServerEngine::HandleFirstTurnRoll(const std::shared_ptr<GameRoom>& room, const PacketMessage& msg)
{
    const auto* rollPkt = reinterpret_cast<const MsgFirstTurnRoll*>(msg.body.data());
    room->SetFirstTurnRoll(msg.clientId, rollPkt->rollValue);

    if (room->AreBothFirstRollsReady())
    {
        const int32_t p1Val = room->GetP1FirstRoll();
        const int32_t p2Val = room->GetP2FirstRoll();
        const uint8_t firstPlayer = (p1Val > p2Val) ? SOSOServerStyleConstants::FIRST_PLAYER_1P
            : (p2Val > p1Val) ? SOSOServerStyleConstants::FIRST_PLAYER_2P
            : SOSOServerStyleConstants::FIRST_PLAYER_DRAW;

        MsgFirstTurnResult resPkt = {};
        resPkt.header.size = sizeof(MsgFirstTurnResult);
        resPkt.header.packetType = static_cast<uint16_t>(PacketType::SC_FirstTurnResult);
        resPkt.p1Roll = p1Val;
        resPkt.p2Roll = p2Val;
        resPkt.firstPlayer = firstPlayer;

        m_network.SendPacket(room->GetPlayer1Id(), &resPkt, sizeof(resPkt));
        m_network.SendPacket(room->GetPlayer2Id(), &resPkt, sizeof(resPkt));

        // 引き分け時の再ロールにも対応できるよう結果を送信した直後にリセットする
        room->ResetFirstTurnRolls();
    }
}

void SOSOServerEngine::RelayGamePacketToOpponent(const std::shared_ptr<GameRoom>& room, const PacketMessage& msg)
{
    const uint32_t opponentId = room->GetOpponentId(msg.clientId);
    if (opponentId != GameRoomConstants::INVALID_CLIENT_ID && !msg.body.empty())
    {
        m_network.SendPacket(opponentId, msg.body.data(), msg.body.size());
    }
}

void SOSOServerEngine::ProcessIncomingPacket(const PacketMessage& msg)
{
    if (msg.packetType == static_cast<uint16_t>(PacketType::CS_CreateRoom) &&
        msg.body.size() >= sizeof(MsgCreateRoom))
    {
        HandleCreateRoom(msg);
        return;
    }

    if (msg.packetType == static_cast<uint16_t>(PacketType::CS_CancelRoom))
    {
        m_roomManager.RemovePlayerFromRoom(msg.clientId);
        std::cout << "[SOSOServer] Client " << msg.clientId << " がルームを解散しました。" << std::endl;
        return;
    }

    if (msg.packetType == static_cast<uint16_t>(PacketType::CS_RequestRoomList))
    {
        HandleRequestRoomList(msg.clientId);
        return;
    }

    if (msg.packetType == static_cast<uint16_t>(PacketType::CS_JoinRoom) &&
        msg.body.size() >= sizeof(MsgJoinRoom))
    {
        HandleJoinRoom(msg);
        return;
    }

    const auto room = m_roomManager.GetRoomByClientId(msg.clientId);
    if (!room)
    {
        return;
    }

    if (msg.packetType == static_cast<uint16_t>(PacketType::CS_FirstTurnRoll) &&
        msg.body.size() >= sizeof(MsgFirstTurnRoll))
    {
        HandleFirstTurnRoll(room, msg);
        return;
    }

    RelayGamePacketToOpponent(room, msg);
}

void SOSOServerEngine::Run()
{
    if (!m_isInitialized)
    {
        return;
    }

    const auto frameDuration =
        std::chrono::milliseconds(SOSOServerStyleConstants::MILLISECONDS_PER_SECOND / m_config.targetFps);

    while (m_isInitialized)
    {
        const auto startTime = std::chrono::steady_clock::now();

        m_network.Update();

        PacketMessage msg = {};
        while (m_network.PopPacket(msg))
        {
            ProcessIncomingPacket(msg);
        }

        const auto elapsedTime =
            std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - startTime);

        if (elapsedTime < frameDuration)
        {
            std::this_thread::sleep_for(frameDuration - elapsedTime);
        }
    }
}

void SOSOServerEngine::Shutdown()
{
    bool expected = true;
    if (!m_isInitialized.compare_exchange_strong(expected, false))
    {
        return;
    }

    m_network.Stop();
    std::cout << "[SOSOServer] サーバーを停止しました。" << std::endl;
}