//--------------------------------------------------------------------------------------
// File: NetworkManager.cpp
// 作成者: 福井爽太
// 概要: WinSock2を用いた非同期TCP通信およびパケット自動フレーミングを行う基底クラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "NetworkManager.h"
#include <cstring>

#pragma comment(lib, "ws2_32.lib")

std::string GetLocalIPAddress()
{
    char hostName[NetworkConstants::HOSTNAME_BUFFER_SIZE] = {0};
    if (gethostname(hostName, sizeof(hostName)) == SOCKET_ERROR)
    {
        return NetworkConstants::DEFAULT_LOOPBACK_IP;
    }

    addrinfo hints = {};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;

    addrinfo* res = nullptr;
    if (getaddrinfo(hostName, nullptr, &hints, &res) != 0 || !res)
    {
        return NetworkConstants::DEFAULT_LOOPBACK_IP;
    }

    char ipStr[INET_ADDRSTRLEN] = {0};
    const sockaddr_in* sockaddrIpv4 = reinterpret_cast<const sockaddr_in*>(res->ai_addr);
    inet_ntop(AF_INET, &(sockaddrIpv4->sin_addr), ipStr, sizeof(ipStr));

    freeaddrinfo(res);
    return std::string(ipStr);
}

NetworkManager::NetworkManager() = default;

NetworkManager::~NetworkManager()
{
    ForceDisconnect();
}

bool NetworkManager::Initialize()
{
    WSADATA wsaData = {};
    int result = WSAStartup(NetworkConstants::WSA_VERSION, &wsaData);
    return (result == 0);
}

void NetworkManager::CloseSocket(SOCKET& sock)
{
    if (sock != INVALID_SOCKET)
    {
        // 即時リセット切断(RST)を行うためのlinger設定
        linger ling = {1, 0};
        setsockopt(sock, SOL_SOCKET, SO_LINGER, reinterpret_cast<const char*>(&ling), sizeof(ling));
        shutdown(sock, SD_BOTH);
        closesocket(sock);
        sock = INVALID_SOCKET;
    }
}

void NetworkManager::ForceDisconnect()
{
    CloseSocket(m_peerSocket);
    CloseSocket(m_listenSocket);

    m_recvBuffer.clear();
    m_incomingPackets.clear();
    m_isConnected = false;
    m_mode = Mode::None;

    WSACleanup();
}

void NetworkManager::Shutdown()
{
    ForceDisconnect();
}

void NetworkManager::SetNonBlocking(SOCKET sock)
{
    u_long nonBlockingMode = 1;
    ioctlsocket(sock, FIONBIO, &nonBlockingMode);

    // Nagleアルゴリズムを無効化してリアルタイム通信の遅延・引っかかりを解消
    BOOL noDelay = TRUE;
    setsockopt(sock, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&noDelay), sizeof(noDelay));
}

bool NetworkManager::StartHost(uint16_t port)
{
    ForceDisconnect();
    if (!Initialize())
    {
        return false;
    }

    m_listenSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (m_listenSocket == INVALID_SOCKET)
    {
        return false;
    }

    SetNonBlocking(m_listenSocket);

    sockaddr_in addr = {};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    addr.sin_addr.s_addr = INADDR_ANY;

    if (bind(m_listenSocket, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR ||
        listen(m_listenSocket, NetworkConstants::LISTEN_BACKLOG) == SOCKET_ERROR)
    {
        closesocket(m_listenSocket);
        m_listenSocket = INVALID_SOCKET;
        return false;
    }

    m_mode = Mode::Host;
    m_isConnected = false;
    return true;
}

bool NetworkManager::ConnectToHost(const char* ipAddress, uint16_t port)
{
    ForceDisconnect();
    if (!Initialize())
    {
        return false;
    }

    m_peerSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (m_peerSocket == INVALID_SOCKET)
    {
        return false;
    }

    sockaddr_in addr = {};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    inet_pton(AF_INET, ipAddress, &addr.sin_addr);

    if (connect(m_peerSocket, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR)
    {
        closesocket(m_peerSocket);
        m_peerSocket = INVALID_SOCKET;
        return false;
    }

    SetNonBlocking(m_peerSocket);
    m_mode = Mode::Client;
    m_isConnected = true;
    return true;
}

void NetworkManager::AcceptPendingClient()
{
    if (m_mode != Mode::Host || m_isConnected)
    {
        return;
    }

    SOCKET clientSock = accept(m_listenSocket, nullptr, nullptr);
    if (clientSock != INVALID_SOCKET)
    {
        m_peerSocket = clientSock;
        SetNonBlocking(m_peerSocket);
        m_isConnected = true;
    }
}

void NetworkManager::ReceiveSocketData()
{
    char buffer[NetworkConstants::RECV_BUFFER_SIZE] = {0};

    // ソケットに溜まっている受信データを空になるまで一気に読み切る
    while (true)
    {
        int bytesRecv = recv(m_peerSocket, buffer, sizeof(buffer), 0);
        if (bytesRecv > 0)
        {
            m_recvBuffer.insert(m_recvBuffer.end(), buffer, buffer + bytesRecv);
        }
        else if (bytesRecv == 0)
        {
            m_isConnected = false;
            break;
        }
        else
        {
            int err = WSAGetLastError();
            if (err != WSAEWOULDBLOCK)
            {
                m_isConnected = false;
            }
            break;
        }
    }
}

void NetworkManager::ExtractCompletePackets()
{
    // 受信バッファ先頭2バイト(uint16_t size)を基準に完全なパケットを切り出す
    while (m_recvBuffer.size() >= NetworkConstants::PACKET_SIZE_HEADER_BYTES)
    {
        uint16_t packetSize = 0;
        std::memcpy(&packetSize, m_recvBuffer.data(), sizeof(uint16_t));

        if (packetSize < NetworkConstants::PACKET_SIZE_HEADER_BYTES || m_recvBuffer.size() < packetSize)
        {
            break;
        }

        std::vector<uint8_t> packet(m_recvBuffer.begin(), m_recvBuffer.begin() + packetSize);
        m_incomingPackets.push_back(std::move(packet));
        m_recvBuffer.erase(m_recvBuffer.begin(), m_recvBuffer.begin() + packetSize);
    }
}

void NetworkManager::Update()
{
    AcceptPendingClient();

    if (m_isConnected && m_peerSocket != INVALID_SOCKET)
    {
        ReceiveSocketData();
        ExtractCompletePackets();
    }
}

bool NetworkManager::SendPacket(const void* packetData, uint16_t size)
{
    if (!m_isConnected || m_peerSocket == INVALID_SOCKET || size == 0)
    {
        return false;
    }

    const char* ptr = reinterpret_cast<const char*>(packetData);
    uint16_t totalSent = 0;
    while (totalSent < size)
    {
        int sent = send(m_peerSocket, ptr + totalSent, size - totalSent, 0);
        if (sent == SOCKET_ERROR)
        {
            int err = WSAGetLastError();
            if (err == WSAEWOULDBLOCK)
            {
                continue;
            }
            return false;
        }
        if (sent == 0)
        {
            return false;
        }
        totalSent += static_cast<uint16_t>(sent);
    }
    return true;
}

bool NetworkManager::PopPacket(std::vector<uint8_t>& outPacket)
{
    if (m_incomingPackets.empty())
    {
        return false;
    }
    outPacket = std::move(m_incomingPackets.front());
    m_incomingPackets.erase(m_incomingPackets.begin());
    return true;
}