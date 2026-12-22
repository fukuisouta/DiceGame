//--------------------------------------------------------------------------------------
// File: NetworkManager.cpp
// 作成者: 福井爽太
// 概要: WinSock2を用いた非同期TCP通信およびパケット自動フレーミングを行う基底クラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "NetworkManager.h"
#include <cstring>

#pragma comment(lib, "ws2_32.lib")

//--------------------------------------------------------------------------------------
// ローカルIPv4アドレス文字列の取得
//--------------------------------------------------------------------------------------
std::string GetLocalIPAddress()
{
    char hostName[NetworkConstants::HOSTNAME_BUFFER_SIZE] = {};
    if (gethostname(hostName, sizeof(hostName)) == SOCKET_ERROR)
    {
        return NetworkConstants::DEFAULT_LOOPBACK_IP;
    }

    addrinfo hints = {};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;

    addrinfo* addressInfoList = nullptr;
    if (getaddrinfo(hostName, nullptr, &hints, &addressInfoList) != 0 || !addressInfoList)
    {
        return NetworkConstants::DEFAULT_LOOPBACK_IP;
    }

    char ipAddressText[INET_ADDRSTRLEN] = {};
    const sockaddr_in* ipv4Address = reinterpret_cast<const sockaddr_in*>(addressInfoList->ai_addr);
    inet_ntop(AF_INET, &(ipv4Address->sin_addr), ipAddressText, sizeof(ipAddressText));

    freeaddrinfo(addressInfoList);
    return std::string(ipAddressText);
}

NetworkManager::NetworkManager() = default;

NetworkManager::~NetworkManager()
{
    ForceDisconnect();
}

//--------------------------------------------------------------------------------------
// WinSock2の初期化
//--------------------------------------------------------------------------------------
bool NetworkManager::Initialize()
{
    WSADATA wsaData = {};
    const int result = WSAStartup(NetworkConstants::WSA_VERSION, &wsaData);
    return (result == 0);
}

//--------------------------------------------------------------------------------------
// ソケットの即時切断とリセット
//--------------------------------------------------------------------------------------
void NetworkManager::CloseSocket(SOCKET& socketHandle)
{
    if (socketHandle != INVALID_SOCKET)
    {
        // 終了処理でタイムアウト待ちにならないよう、RST（即時切断）を送るlinger設定を適用する
        linger lingerOption = {1, 0};
        setsockopt(socketHandle, SOL_SOCKET, SO_LINGER, reinterpret_cast<const char*>(&lingerOption),
                   sizeof(lingerOption));
        shutdown(socketHandle, SD_BOTH);
        closesocket(socketHandle);
        socketHandle = INVALID_SOCKET;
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

//--------------------------------------------------------------------------------------
// ノンブロッキングモードおよび低遅延設定の適用
//--------------------------------------------------------------------------------------
void NetworkManager::SetNonBlocking(SOCKET socketHandle)
{
    u_long nonBlockingMode = 1;
    ioctlsocket(socketHandle, FIONBIO, &nonBlockingMode);

    // 小さいゲーム操作パケットをまとめ送りさせないため、Nagleアルゴリズムを無効化する
    BOOL disableNagle = TRUE;
    setsockopt(socketHandle, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&disableNagle),
               sizeof(disableNagle));
}

//--------------------------------------------------------------------------------------
// ホスト（サーバー）待機開始
//--------------------------------------------------------------------------------------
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

    sockaddr_in hostAddress = {};
    hostAddress.sin_family = AF_INET;
    hostAddress.sin_port = htons(port);
    hostAddress.sin_addr.s_addr = INADDR_ANY;

    const bool bindFailed =
        (bind(m_listenSocket, reinterpret_cast<sockaddr*>(&hostAddress), sizeof(hostAddress)) == SOCKET_ERROR);
    const bool listenFailed = (listen(m_listenSocket, NetworkConstants::LISTEN_BACKLOG) == SOCKET_ERROR);
    if (bindFailed || listenFailed)
    {
        closesocket(m_listenSocket);
        m_listenSocket = INVALID_SOCKET;
        return false;
    }

    m_mode = Mode::Host;
    m_isConnected = false;
    return true;
}

//--------------------------------------------------------------------------------------
// クライアントとして指定ホストへ接続
//--------------------------------------------------------------------------------------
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

    sockaddr_in targetAddress = {};
    targetAddress.sin_family = AF_INET;
    targetAddress.sin_port = htons(port);
    inet_pton(AF_INET, ipAddress, &targetAddress.sin_addr);

    if (connect(m_peerSocket, reinterpret_cast<sockaddr*>(&targetAddress), sizeof(targetAddress)) == SOCKET_ERROR)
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

//--------------------------------------------------------------------------------------
// ホスト待機中のクライアント接続受け入れ
//--------------------------------------------------------------------------------------
void NetworkManager::AcceptPendingClient()
{
    if (m_mode != Mode::Host || m_isConnected)
    {
        return;
    }

    SOCKET clientSocket = accept(m_listenSocket, nullptr, nullptr);
    if (clientSocket != INVALID_SOCKET)
    {
        m_peerSocket = clientSocket;
        SetNonBlocking(m_peerSocket);
        m_isConnected = true;
    }
}

//--------------------------------------------------------------------------------------
// ソケットから受信バッファへの一括読み込み
//--------------------------------------------------------------------------------------
void NetworkManager::ReceiveSocketData()
{
    char receiveChunk[NetworkConstants::RECV_BUFFER_SIZE] = {};

    // ノンブロッキングのため、受信バッファが空（WSAEWOULDBLOCK）になるまで一気に読み切る
    while (true)
    {
        const int bytesReceived = recv(m_peerSocket, receiveChunk, sizeof(receiveChunk), 0);
        if (bytesReceived > 0)
        {
            m_recvBuffer.insert(m_recvBuffer.end(), receiveChunk, receiveChunk + bytesReceived);
            continue;
        }

        if (bytesReceived == 0)
        {
            // 相手側が正常に切断した
            m_isConnected = false;
            break;
        }

        const int errorCode = WSAGetLastError();
        if (errorCode != WSAEWOULDBLOCK)
        {
            // 単純な「まだデータが届いていない」以外のエラーは切断として扱う
            m_isConnected = false;
        }
        break;
    }
}

//--------------------------------------------------------------------------------------
// 先頭2バイトのサイズヘッダに基づく完全パケット切り出し
//--------------------------------------------------------------------------------------
void NetworkManager::ExtractCompletePackets()
{
    while (m_recvBuffer.size() >= NetworkConstants::PACKET_SIZE_HEADER_BYTES)
    {
        uint16_t packetSize = 0;
        std::memcpy(&packetSize, m_recvBuffer.data(), sizeof(uint16_t));

        // まだ1パケット分のデータが届き切っていない場合は次フレームの受信を待つ
        if (packetSize < NetworkConstants::PACKET_SIZE_HEADER_BYTES || m_recvBuffer.size() < packetSize)
        {
            break;
        }

        std::vector<uint8_t> completePacket(m_recvBuffer.begin(), m_recvBuffer.begin() + packetSize);
        m_incomingPackets.push_back(std::move(completePacket));
        m_recvBuffer.erase(m_recvBuffer.begin(), m_recvBuffer.begin() + packetSize);
    }
}

//--------------------------------------------------------------------------------------
// 毎フレーム更新
//--------------------------------------------------------------------------------------
void NetworkManager::Update()
{
    AcceptPendingClient();

    if (m_isConnected && m_peerSocket != INVALID_SOCKET)
    {
        ReceiveSocketData();
        ExtractCompletePackets();
    }
}

//--------------------------------------------------------------------------------------
// 指定バイト列の完全送信
//--------------------------------------------------------------------------------------
bool NetworkManager::SendPacket(const void* packetData, uint16_t size)
{
    if (!m_isConnected || m_peerSocket == INVALID_SOCKET || size == 0)
    {
        return false;
    }

    const char* bytePointer = reinterpret_cast<const char*>(packetData);
    uint16_t totalBytesSent = 0;

    // 1回の send() で全量送れないことがあるため、指定サイズに達するまでループする
    while (totalBytesSent < size)
    {
        const int bytesSent = send(m_peerSocket, bytePointer + totalBytesSent, size - totalBytesSent, 0);
        if (bytesSent == SOCKET_ERROR)
        {
            const int errorCode = WSAGetLastError();
            if (errorCode == WSAEWOULDBLOCK)
            {
                // 送信バッファが一時的に満杯のだけなので再試行する
                continue;
            }
            return false;
        }

        if (bytesSent == 0)
        {
            return false;
        }

        totalBytesSent += static_cast<uint16_t>(bytesSent);
    }

    return true;
}

//--------------------------------------------------------------------------------------
// 受信済みパケットの取り出し（FIFO）
//--------------------------------------------------------------------------------------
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