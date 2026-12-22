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
#include <arpa/inet.h>
#include <cerrno>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
using SocketHandle = int;
constexpr SocketHandle INVALID_SOCK_HANDLE = -1;
#endif

#include <cstddef>
#include <cstdint>
#include <functional>
#include <mutex>
#include <queue>
#include <unordered_map>
#include <vector>

// ============================================================================
// セッション・受信メッセージ構造体定義
// ============================================================================

/// @brief 接続中クライアントのセッション情報構造体
struct ClientSession
{
    uint32_t id = 0;                           // クライアント識別ID
    SocketHandle socket = INVALID_SOCK_HANDLE; // クライアントソケットハンドル
    sockaddr_in address = {};                  // 接続元IPv4アドレス情報
    std::vector<uint8_t> recvBuffer = {};      // TCPストリーム受信蓄積バッファ
};

/// @brief 切り出し完了した1パケット分のメッセージ構造体
struct PacketMessage
{
    uint32_t clientId = 0;          // 送信元クライアントID
    uint16_t packetType = 0;        // パケット識別ID
    std::vector<uint8_t> body = {}; // パケット全体のバイナリデータ
};

// ============================================================================
// ノンブロッキングTCPソケットによるサーバー通信管理クラス
// ============================================================================
class ServerNetworkManager
{
public:
    ServerNetworkManager() = default;
    ~ServerNetworkManager();

    /// @brief 指定ポートでTCP待ち受けを開始する
    /// @param port 待ち受けポート番号
    /// @return 開始成功時 true
    bool Start(uint16_t port);

    /// @brief 全クライアント接続を切断し待ち受けソケットを閉じる
    void Stop();

    /// @brief 毎フレームの新規接続受付・データ受信・切断検知を実行する
    void Update();

    /// @brief 指定クライアントへバイナリパケットを送信する
    /// @param clientId 送信先クライアントID
    /// @param data 送信データ先頭ポインタ
    /// @param size 送信バイト数
    /// @return 送信成功時 true
    bool SendPacket(uint32_t clientId, const void* data, size_t size);

    /// @brief 接続中の全クライアントへパケットを一斉送信する
    /// @param data 送信データ先頭ポインタ
    /// @param size 送信バイト数
    void BroadcastPacket(const void* data, size_t size);

    /// @brief 受信済みパケットキューから1件取り出す
    /// @param outPacket 取り出したパケットの格納先
    /// @return 取り出し成功時 true、キュー空時 false
    bool PopPacket(PacketMessage& outPacket);

    void SetOnConnectCallback(std::function<void(uint32_t)> cb) { m_onConnect = std::move(cb); }
    void SetOnDisconnectCallback(std::function<void(uint32_t)> cb) { m_onDisconnect = std::move(cb); }

private:
    /// @brief ソケットをノンブロッキングモードに設定する
    void SetNonBlocking(SocketHandle sock);

    /// @brief ソケットハンドルを安全にクローズする
    void CloseSocketHandle(SocketHandle sock);

    /// @brief 新規クライアントの接続要求を受け付けてセッション登録する
    void AcceptNewConnections();

    /// @brief 接続中クライアントからデータを受信し切断されたクライアントID一覧を収集する
    void ReceiveClientData(std::vector<uint32_t>& outDisconnectedIds);

    /// @brief 切断が検知されたクライアントのソケット解放とセッション削除を行う
    void CleanupDisconnectedClients(const std::vector<uint32_t>& disconnectedIds);

    /// @brief 受信バッファから PacketHeader 単位でパケットを切り出しキューへ積む
    void ProcessRecvBuffer(ClientSession& session);

private:
    SocketHandle m_listenSocket = INVALID_SOCK_HANDLE;          // 待ち受け用リスニングソケット
    bool m_isRunning = false;                                   // サーバー稼働中フラグ
    uint32_t m_nextClientId = 1;                                // 次に割り当てるクライアントID
    std::unordered_map<uint32_t, ClientSession> m_clients = {}; // クライアントID -> セッションマップ

    std::queue<PacketMessage> m_packetQueue = {}; // 受信済みパケットキュー
    std::mutex m_queueMutex = {};                 // キュー排他制御用ミューテックス

    std::function<void(uint32_t)> m_onConnect = nullptr;    // 接続時コールバック
    std::function<void(uint32_t)> m_onDisconnect = nullptr; // 切断時コールバック
};