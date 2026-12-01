//--------------------------------------------------------------------------------------
// File: ServerNetworkManager.h
// 作成者: 福井爽太
// 概要: ノンブロッキングTCPソケットによる複数クライアントの接続・送受信・パケット切り出し管理クラス
//--------------------------------------------------------------------------------------
#pragma once

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
using SocketHandle = SOCKET;
constexpr SocketHandle INVALID_SOCK_HANDLE = INVALID_SOCKET;
#else
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
#include <cerrno>
using SocketHandle = int;
constexpr SocketHandle INVALID_SOCK_HANDLE = -1;
#endif

#include <vector>
#include <unordered_map>
#include <queue>
#include <mutex>
#include <cstdint>
#include <cstddef>
#include <functional>

// 接続中クライアントのセッション情報構造体
struct ClientSession
{
    uint32_t id = 0;                          // クライアント識別ID
    SocketHandle socket = INVALID_SOCK_HANDLE; // クライアントソケットハンドル
    sockaddr_in address = {};                 // 接続元IPv4アドレス情報
    std::vector<uint8_t> recvBuffer = {};     // TCPストリーム受信蓄積バッファ
};

// 切り出し完了した1パケット分のメッセージ構造体
struct PacketMessage
{
    uint32_t clientId = 0;           // 送信元クライアントID
    uint16_t packetType = 0;         // パケット識別ID
    std::vector<uint8_t> body = {};  // パケット全体のバイナリデータ
};

// ノンブロッキングTCPソケットによるサーバー通信管理クラス
class ServerNetworkManager
{
public:
    ServerNetworkManager() = default;
    ~ServerNetworkManager();

    // 指定ポートでTCP待ち受けを開始する関数
    bool Start(uint16_t port);

    // 全クライアント接続を切断し待ち受けソケットを閉じる関数
    void Stop();

    // 毎フレームの新規接続受付・データ受信・切断検知を実行する関数
    void Update();

    // 指定クライアントへバイナリパケットを送信する関数
    bool SendPacket(uint32_t clientId, const void* data, size_t size);

    // 接続中の全クライアントへパケットを一斉送信する関数
    void BroadcastPacket(const void* data, size_t size);

    // 受信済みパケットキューから1件取り出す関数
    bool PopPacket(PacketMessage& outPacket);

    void SetOnConnectCallback(std::function<void(uint32_t)> cb) { m_onConnect = std::move(cb); }
    void SetOnDisconnectCallback(std::function<void(uint32_t)> cb) { m_onDisconnect = std::move(cb); }

private:
    // ソケットをノンブロッキングモードに設定するヘルパー関数
    void SetNonBlocking(SocketHandle sock);

    // ソケットハンドルを安全にクローズするヘルパー関数
    void CloseSocketHandle(SocketHandle sock);

    // 新規クライアントの接続要求を受け付けてセッション登録するヘルパー関数
    void AcceptNewConnections();

    // 接続中クライアントからデータを受信し切断されたクライアントID一覧を収集するヘルパー関数
    void ReceiveClientData(std::vector<uint32_t>& outDisconnectedIds);

    // 切断が検知されたクライアントのソケット解放とセッション削除を行うヘルパー関数
    void CleanupDisconnectedClients(const std::vector<uint32_t>& disconnectedIds);

    // 受信バッファからPacketHeader単位でパケットを切り出しキューへ積むヘルパー関数
    void ProcessRecvBuffer(ClientSession& session);

private:
    SocketHandle m_listenSocket = INVALID_SOCK_HANDLE;           // 待ち受け用リスニングソケット
    bool m_isRunning = false;                                    // サーバー稼働中フラグ
    uint32_t m_nextClientId = 1;                                 // 次に割り当てるクライアントID
    std::unordered_map<uint32_t, ClientSession> m_clients = {};  // クライアントID -> セッションマップ

    std::queue<PacketMessage> m_packetQueue = {};                // 受信済みパケットキュー
    std::mutex m_queueMutex = {};                                // キュー排他制御用ミューテックス

    std::function<void(uint32_t)> m_onConnect = nullptr;         // 接続時コールバック
    std::function<void(uint32_t)> m_onDisconnect = nullptr;      // 切断時コールバック
};