//--------------------------------------------------------------------------------------
// File: NetworkManager.h
// 作成者: 福井爽太
// 概要: WinSock2を用いた非同期TCP通信およびパケット自動フレーミングを行う基底クラス
//--------------------------------------------------------------------------------------
#pragma once

#include <vector>
#include <cstdint>
#include <string>
#include <winsock2.h>
#include <ws2tcpip.h>

namespace NetworkConstants
{
    constexpr uint16_t DEFAULT_GAME_PORT = 46860;
    constexpr int HOSTNAME_BUFFER_SIZE = 256;
    constexpr int RECV_BUFFER_SIZE = 1024;
    constexpr int LISTEN_BACKLOG = 1;
    constexpr const char* DEFAULT_LOOPBACK_IP = "127.0.0.1";
    constexpr size_t PACKET_SIZE_HEADER_BYTES = sizeof(uint16_t);
    constexpr WORD WSA_VERSION = MAKEWORD(2, 2);
}

// ローカルIPv4アドレス文字列を取得するユーティリティ関数
std::string GetLocalIPAddress();

// WinSock2を用いた汎用非同期TCP通信基底クラス
// パケット先頭2バイト(uint16_t)をパケット全体サイズとして自動フレーミングする
class NetworkManager
{
public:
    enum class Mode
    {
        None,
        Host,
        Client
    };

    NetworkManager();
    virtual ~NetworkManager();

    // WinSockライブラリの初期化を行う
    bool Initialize();

    // 通信を終了しリソースを解放する
    void Shutdown();

    // ソケットを強制切断し内部バッファをクリアする
    void ForceDisconnect();

    // ホスト（サーバー）として待機ソケットを開始する
    bool StartHost(uint16_t port = NetworkConstants::DEFAULT_GAME_PORT);

    // 指定IPアドレスのホストへクライアントとして接続する
    bool ConnectToHost(const char* ipAddress, uint16_t port = NetworkConstants::DEFAULT_GAME_PORT);

    // ソケットの受信・パケット切り出し更新（派生クラス側で毎フレーム呼び出す）
    void Update();

    // 指定バイト列の完全送信（部分送信ループ対応）
    bool SendPacket(const void* packetData, uint16_t size);

    // 受信済み完全パケットを1つ取り出す（キューが空の場合 false）
    bool PopPacket(std::vector<uint8_t>& outPacket);

    // 派生クラスでパケット解析・コールバック実行を実装する拡張ポイント
    virtual void DispatchPackets()
    {
        Update();
    }

    bool IsConnected() const
    {
        return m_isConnected;
    }

    Mode GetMode() const
    {
        return m_mode;
    }

private:
    // ソケットをノンブロッキングモードおよびNagle無効化に設定する
    void SetNonBlocking(SOCKET sock);

    // 指定ソケットを即時切断しINVALID_SOCKETへリセットする
    void CloseSocket(SOCKET& sock);

    // ホスト待機中にクライアントからの新規接続を受け付ける
    void AcceptPendingClient();

    // 接続中ソケットから受信バッファへデータを読み込む
    void ReceiveSocketData();

    // 受信バッファから先頭サイズヘッダに基づき完全パケットを切り出す
    void ExtractCompletePackets();

private:
    SOCKET m_listenSocket = INVALID_SOCKET;
    SOCKET m_peerSocket = INVALID_SOCKET;
    Mode m_mode = Mode::None;
    bool m_isConnected = false;

    std::vector<uint8_t> m_recvBuffer;
    std::vector<std::vector<uint8_t>> m_incomingPackets;
};