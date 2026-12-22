//--------------------------------------------------------------------------------------
// File: NetworkManager.h
// 作成者: 福井爽太
// 概要: WinSock2を用いた非同期TCP通信およびパケット自動フレーミングを行う基底クラス
//--------------------------------------------------------------------------------------
#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <winsock2.h>
#include <ws2tcpip.h>

// ============================================================================
// ネットワーク通信の共通定数定義
// ============================================================================
namespace NetworkConstants
{
    constexpr uint16_t DEFAULT_GAME_PORT = 46860;                 // 対戦通信の標準ポート番号
    constexpr int HOSTNAME_BUFFER_SIZE = 256;                     // ローカルホスト名取得用バッファサイズ
    constexpr int RECV_BUFFER_SIZE = 1024;                        // 1回の recv() で読み込む一時バッファサイズ（バイト）
    constexpr int LISTEN_BACKLOG = 1;                             // 1対1対戦のため接続待ちキューは1で十分
    constexpr const char* DEFAULT_LOOPBACK_IP = "127.0.0.1";      // IP取得失敗時に返すフォールバック先
    constexpr size_t PACKET_SIZE_HEADER_BYTES = sizeof(uint16_t); // 先頭のパケット全体サイズヘッダ（2バイト）
    constexpr WORD WSA_VERSION = MAKEWORD(2, 2);                  // 使用する WinSock のバージョン（2.2）
}

/// @brief 実行中PCのローカルIPv4アドレス文字列を取得する（失敗時は "127.0.0.1" を返す）
std::string GetLocalIPAddress();

// ============================================================================
// WinSock2を用いた汎用非同期TCP通信の基底クラス
// TCPのストリーム分割・結合を吸収するため、パケット先頭2バイト（uint16_t）を
// パケット全体サイズとみなして自動フレーミングする
// ============================================================================
class NetworkManager
{
public:
    /// @brief 現在の通信ロール
    enum class Mode
    {
        None,  // 未開始・切断済み
        Host,  // サーバー役（接続待ち受け側）
        Client // クライアント役（ホストへ接続する側）
    };

    NetworkManager();
    virtual ~NetworkManager();

    // ------------------------------------------------------------------------
    // ライフサイクル・接続管理
    // ------------------------------------------------------------------------

    /// @brief WinSockライブラリ（WSAStartup）を初期化する
    /// @return 初期化成功時 true
    bool Initialize();

    /// @brief 通信を終了し、ソケットと受信バッファをすべて解放する
    void Shutdown();

    /// @brief ソケットを即時強制切断し、内部状態・受信キュー・WinSockを初期化する
    void ForceDisconnect();

    /// @brief ホスト（サーバー）として待機ソケットを作成し、接続受け付けを開始する
    /// @param port 待ち受けポート番号
    /// @return 待ち受け開始に成功した場合 true
    bool StartHost(uint16_t port = NetworkConstants::DEFAULT_GAME_PORT);

    /// @brief 指定したIPアドレスのホストへクライアントとして接続する
    /// @param ipAddress 接続先ホストのIPv4アドレス文字列
    /// @param port 接続先ポート番号
    /// @return 接続成功時 true
    bool ConnectToHost(const char* ipAddress, uint16_t port = NetworkConstants::DEFAULT_GAME_PORT);

    // ------------------------------------------------------------------------
    // フレーム更新・パケット送受信
    // ------------------------------------------------------------------------

    /// @brief 接続受け付け・データ受信・完全パケットの切り出しを行う（毎フレーム呼び出す）
    void Update();

    /// @brief 指定したバイト列をすべて送信する（分割送信が起きた場合はループで最後まで送る）
    /// @param packetData 送信するパケット先頭ポインタ（先頭2バイトに全体サイズを含む想定）
    /// @param size 送信する合計バイト数
    /// @return 全バイト送信成功時 true
    bool SendPacket(const void* packetData, uint16_t size);

    /// @brief 受信済みの完全なパケットを先頭から1つ取り出す
    /// @param outPacket 取り出したパケットデータの格納先
    /// @return 取り出し成功時 true（受信キューが空の場合は false）
    bool PopPacket(std::vector<uint8_t>& outPacket);

    /// @brief 派生クラスでパケット解析・コールバック実行を行うための拡張ポイント
    virtual void DispatchPackets()
    {
        Update();
    }

    // ------------------------------------------------------------------------
    // 状態取得
    // ------------------------------------------------------------------------

    /// @brief 現在相手と接続中かどうかを返す
    bool IsConnected() const
    {
        return m_isConnected;
    }

    /// @brief 現在の通信ロール（None / Host / Client）を返す
    Mode GetMode() const
    {
        return m_mode;
    }

private:
    /// @brief ソケットをノンブロッキング化し、低遅延通信のためNagleアルゴリズムを無効化する
    void SetNonBlocking(SOCKET socketHandle);

    /// @brief 指定ソケットを即時リセット切断（RST）して INVALID_SOCKET へリセットする
    void CloseSocket(SOCKET& socketHandle);

    /// @brief ホスト待機中にクライアントからの新規接続要求があれば受け入れる
    void AcceptPendingClient();

    /// @brief 接続中ソケットに溜まっている受信データを m_recvBuffer へ一括で読み込む
    void ReceiveSocketData();

    /// @brief m_recvBuffer の先頭サイズヘッダを元に、完全なパケットだけをキューへ切り出す
    void ExtractCompletePackets();

private:
    SOCKET m_listenSocket = INVALID_SOCKET; // ホスト時の接続待ち受け用ソケット
    SOCKET m_peerSocket = INVALID_SOCKET;   // 通信相手との送受信用ソケット
    Mode m_mode = Mode::None;               // 現在の通信ロール
    bool m_isConnected = false;             // 相手との接続が確立しているか

    std::vector<uint8_t> m_recvBuffer;                   // 未処理の受信バイトストリーム一時保管バッファ
    std::vector<std::vector<uint8_t>> m_incomingPackets; // 切り出し済みの完全パケットFIFOキュー
};