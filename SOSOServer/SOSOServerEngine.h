//--------------------------------------------------------------------------------------
// File: SOSOServerEngine.h
// 作成者: 福井爽太
// 概要: 専用ゲームサーバーのメインループ・ロビー管理・対戦パケット中継を制御するエンジンクラス
//--------------------------------------------------------------------------------------
#pragma once

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

#include <atomic>
#include <memory>
#include "GameConfig.h"
#include "PacketDispatcher.h"
#include "RoomManager.h"
#include "ServerNetworkManager.h"

// ============================================================================
// 専用ゲームサーバーのメインループ・ルームマッチング・対戦リレーを制御するクラス
// ============================================================================
class SOSOServerEngine
{
public:
    SOSOServerEngine() = default;
    ~SOSOServerEngine();

    /// @brief サーバーの初期化および待ち受けポートのオープンを行う
    /// @param config サーバー通信設定
    /// @return 初期化成功時 true
    bool Initialize(const ServerNetworkConfig& config = ServerNetworkConfig());

    /// @brief サーバーのメインフレームループを実行する
    void Run();

    /// @brief サーバーを安全に停止し通信リソースを解放する
    void Shutdown();

    PacketDispatcher& GetDispatcher() { return m_dispatcher; }

private:
#ifdef _WIN32
    static BOOL WINAPI ConsoleCtrlHandler(DWORD ctrlType);
#else
    static void PosixSignalHandler(int signum);
#endif

    /// @brief クライアント新規接続時のログ出力処理を行う
    void OnClientConnected(uint32_t clientId);

    /// @brief クライアント切断時のログ出力およびルーム退出処理を行う
    void OnClientDisconnected(uint32_t clientId);

    /// @brief 1パケット分の受信メッセージを種別に応じて振り分け処理する
    void ProcessIncomingPacket(const PacketMessage& msg);

    /// @brief ルーム作成要求（CS_CreateRoom）を処理する
    void HandleCreateRoom(const PacketMessage& msg);

    /// @brief 募集中ルーム一覧要求（CS_RequestRoomList）を処理する
    void HandleRequestRoomList(uint32_t clientId);

    /// @brief ルーム参加要求（CS_JoinRoom）と対戦開始通知（SC_MatchStart）を処理する
    void HandleJoinRoom(const PacketMessage& msg);

    /// @brief 先攻決めダイス出目報告（CS_FirstTurnRoll）と結果通知を処理する
    void HandleFirstTurnRoll(const std::shared_ptr<GameRoom>& room, const PacketMessage& msg);

    /// @brief 対戦中の操作パケットを同室の対戦相手クライアントへそのままリレー転送する
    void RelayGamePacketToOpponent(const std::shared_ptr<GameRoom>& room, const PacketMessage& msg);

private:
    ServerNetworkConfig m_config = {};        // サーバー通信設定
    ServerNetworkManager m_network = {};      // ネットワークソケット管理
    PacketDispatcher m_dispatcher = {};       // パケットディスパッチャー
    RoomManager m_roomManager = {};           // 対戦ルーム管理
    std::atomic<bool> m_isInitialized{ false }; // サーバー初期化完了・稼働中フラグ
};