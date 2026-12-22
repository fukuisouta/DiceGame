//--------------------------------------------------------------------------------------
// File: ServerNetworkManager.cpp
// 作成者: 福井爽太
// 概要: ノンブロッキングTCPソケットによる複数クライアントの接続・送受信・パケット切り出し管理クラスの実装
//--------------------------------------------------------------------------------------
#include "ServerNetworkManager.h"
#include <cstring>
#include <iostream>

#ifndef _WIN32
#include <csignal>
#endif

// ============================================================================
// 内部定数定義
// ============================================================================
namespace ServerNetworkStyleConstants
{
    constexpr size_t PACKET_HEADER_SIZE = 4;       // PacketHeaderのサイズ（size:2B + packetType:2B）
    constexpr size_t PACKET_TYPE_OFFSET = 2;       // PacketHeader内のpacketTypeオフセット
    constexpr size_t RECV_TEMP_BUFFER_SIZE = 1024; // 1回のrecv呼び出しで読み出す一時バッファサイズ
    constexpr int WINSOCK_VERSION_MAJOR = 2;       // Winsockメジャーバージョン
    constexpr int WINSOCK_VERSION_MINOR = 2;       // Winsockマイナーバージョン
}

ServerNetworkManager::~ServerNetworkManager()
{
    Stop();
}

void ServerNetworkManager::SetNonBlocking(SocketHandle sock)
{
#ifdef _WIN32
    u_long mode = 1;
    ioctlsocket(sock, FIONBIO, &mode);
#else
    const int flags = fcntl(sock, F_GETFL, 0);
    if (flags != -1)
    {
        fcntl(sock, F_SETFL, flags | O_NONBLOCK);
    }
#endif
}

void ServerNetworkManager::CloseSocketHandle(SocketHandle sock)
{
    if (sock == INVALID_SOCK_HANDLE)
    {
        return;
    }
#ifdef _WIN32
    closesocket(sock);
#else
    close(sock);
#endif
}

bool ServerNetworkManager::Start(uint16_t port)
{
#ifdef _WIN32
    WSADATA wsaData = {};
    if (WSAStartup(MAKEWORD(ServerNetworkStyleConstants::WINSOCK_VERSION_MAJOR,
        ServerNetworkStyleConstants::WINSOCK_VERSION_MINOR),
        &wsaData) != 0)
    {
        return false;
    }
#else
    std::signal(SIGPIPE, SIG_IGN);
#endif

    m_listenSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (m_listenSocket == INVALID_SOCK_HANDLE)
    {
#ifdef _WIN32
        WSACleanup();
#endif
        return false;
    }

    const int opt = 1;
    setsockopt(m_listenSocket, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&opt), sizeof(opt));

    SetNonBlocking(m_listenSocket);

    sockaddr_in serverAddr = {};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_addr.s_addr = INADDR_ANY;
    serverAddr.sin_port = htons(port);

    if (bind(m_listenSocket, reinterpret_cast<sockaddr*>(&serverAddr), sizeof(serverAddr)) < 0 ||
        listen(m_listenSocket, SOMAXCONN) < 0)
    {
        CloseSocketHandle(m_listenSocket);
        m_listenSocket = INVALID_SOCK_HANDLE;
#ifdef _WIN32
        WSACleanup();
#endif
        return false;
    }

    m_isRunning = true;
    return true;
}

void ServerNetworkManager::Stop()
{
    if (!m_isRunning)
    {
        return;
    }
    m_isRunning = false;

    for (auto& [id, session] : m_clients)
    {
        CloseSocketHandle(session.socket);
    }
    m_clients.clear();

    CloseSocketHandle(m_listenSocket);
    m_listenSocket = INVALID_SOCK_HANDLE;

#ifdef _WIN32
    WSACleanup();
#endif
}

void ServerNetworkManager::AcceptNewConnections()
{
    sockaddr_in clientAddr = {};
#ifdef _WIN32
    int addrLen = sizeof(clientAddr);
#else
    socklen_t addrLen = sizeof(clientAddr);
#endif
    const SocketHandle clientSocket = accept(m_listenSocket, reinterpret_cast<sockaddr*>(&clientAddr), &addrLen);

    if (clientSocket != INVALID_SOCK_HANDLE)
    {
        SetNonBlocking(clientSocket);
        const uint32_t newId = m_nextClientId++;
        m_clients[newId] = ClientSession{ newId, clientSocket, clientAddr,{} };

        if (m_onConnect)
        {
            m_onConnect(newId);
        }
    }
}

void ServerNetworkManager::ReceiveClientData(std::vector<uint32_t>& outDisconnectedIds)
{
    char tempBuffer[ServerNetworkStyleConstants::RECV_TEMP_BUFFER_SIZE] = { 0 };

    for (auto& [id, session] : m_clients)
    {
        const int bytesRecv = static_cast<int>(recv(session.socket, tempBuffer, sizeof(tempBuffer), 0));

        if (bytesRecv > 0)
        {
            session.recvBuffer.insert(session.recvBuffer.end(), tempBuffer, tempBuffer + bytesRecv);
            ProcessRecvBuffer(session);
        }
        else if (bytesRecv == 0)
        {
            outDisconnectedIds.push_back(id);
        }
        else
        {
#ifdef _WIN32
            if (WSAGetLastError() != WSAEWOULDBLOCK)
            {
                outDisconnectedIds.push_back(id);
            }
#else
            if (errno != EWOULDBLOCK && errno != EAGAIN)
            {
                outDisconnectedIds.push_back(id);
            }
#endif
        }
    }
}

void ServerNetworkManager::CleanupDisconnectedClients(const std::vector<uint32_t>& disconnectedIds)
{
    for (const uint32_t id : disconnectedIds)
    {
        const auto it = m_clients.find(id);
        if (it != m_clients.end())
        {
            CloseSocketHandle(it->second.socket);
            m_clients.erase(it);
            if (m_onDisconnect)
            {
                m_onDisconnect(id);
            }
        }
    }
}

void ServerNetworkManager::Update()
{
    if (!m_isRunning)
    {
        return;
    }

    AcceptNewConnections();

    std::vector<uint32_t> disconnectedIds = {};
    ReceiveClientData(disconnectedIds);
    CleanupDisconnectedClients(disconnectedIds);
}

void ServerNetworkManager::ProcessRecvBuffer(ClientSession& session)
{
    while (session.recvBuffer.size() >= ServerNetworkStyleConstants::PACKET_HEADER_SIZE)
    {
        uint16_t packetSize = 0;
        uint16_t packetType = 0;
        std::memcpy(&packetSize, &session.recvBuffer[0], sizeof(uint16_t));
        std::memcpy(&packetType, &session.recvBuffer[ServerNetworkStyleConstants::PACKET_TYPE_OFFSET],
            sizeof(uint16_t));

        if (packetSize < ServerNetworkStyleConstants::PACKET_HEADER_SIZE || session.recvBuffer.size() < packetSize)
        {
            break;
        }

        PacketMessage msg = {};
        msg.clientId = session.id;
        msg.packetType = packetType;
        msg.body.assign(session.recvBuffer.begin(), session.recvBuffer.begin() + packetSize);

        {
            std::lock_guard<std::mutex> lock(m_queueMutex);
            m_packetQueue.push(std::move(msg));
        }

        session.recvBuffer.erase(session.recvBuffer.begin(), session.recvBuffer.begin() + packetSize);
    }
}

bool ServerNetworkManager::SendPacket(uint32_t clientId, const void* data, size_t size)
{
    const auto it = m_clients.find(clientId);
    if (it == m_clients.end() || it->second.socket == INVALID_SOCK_HANDLE)
    {
        return false;
    }
#ifdef _WIN32
    return (send(it->second.socket, reinterpret_cast<const char*>(data), static_cast<int>(size), 0) != SOCKET_ERROR);
#else
    return (send(it->second.socket, data, size, MSG_NOSIGNAL) >= 0);
#endif
}

void ServerNetworkManager::BroadcastPacket(const void* data, size_t size)
{
    for (const auto& [id, session] : m_clients)
    {
        if (session.socket != INVALID_SOCK_HANDLE)
        {
#ifdef _WIN32
            send(session.socket, reinterpret_cast<const char*>(data), static_cast<int>(size), 0);
#else
            send(session.socket, data, size, MSG_NOSIGNAL);
#endif
        }
    }
}

bool ServerNetworkManager::PopPacket(PacketMessage& outPacket)
{
    std::lock_guard<std::mutex> lock(m_queueMutex);
    if (m_packetQueue.empty())
    {
        return false;
    }
    outPacket = std::move(m_packetQueue.front());
    m_packetQueue.pop();
    return true;
}