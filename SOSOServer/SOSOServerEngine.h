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

#include "GameConfig.h"
#include "ServerNetworkManager.h"
#include "PacketDispatcher.h"
#include "RoomManager.h"
#include <memory>
#include <atomic>

// 専用ゲームサーバーのメインループ・ルームマッチング・対戦リレーを制御するクラス
class SOSOServerEngine
{
public:
    SOSOServerEngine() = default;
    ~SOSOServerEngine();

    // サーバーの初期化および待ち受けポートのオープンを行う関数
    bool Initialize(const ServerNetworkConfig& config = ServerNetworkConfig());

    // サーバーのメインフレームループを実行する関数
    void Run();

    // サーバーを安全に停止し通信リソースを解放する関数
    void Shutdown();

    PacketDispatcher& GetDispatcher() { return m_dispatcher; }

private:
#ifdef _WIN32
    static BOOL WINAPI ConsoleCtrlHandler(DWORD ctrlType);
#else
    static void PosixSignalHandler(int signum);
#endif

    // クライアント新規接続時のログ出力処理を行うヘルパー関数
    void OnClientConnected(uint32_t clientId);

    // クライアント切断時のログ出力およびルーム退出処理を行うヘルパー関数
    void OnClientDisconnected(uint32_t clientId);

    // 1パケット分の受信メッセージを種別に応じて振り分け処理するヘルパー関数
    void ProcessIncomingPacket(const PacketMessage& msg);

    // ルーム作成要求（CS_CreateRoom）を処理するヘルパー関数
    void HandleCreateRoom(const PacketMessage& msg);

    // 募集中ルーム一覧要求（CS_RequestRoomList）を処理するヘルパー関数
    void HandleRequestRoomList(uint32_t clientId);

    // ルーム参加要求（CS_JoinRoom）と対戦開始通知（SC_MatchStart）を処理するヘルパー関数
    void HandleJoinRoom(const PacketMessage& msg);

    // 先攻決めダイス出目報告（CS_FirstTurnRoll）と結果通知を処理するヘルパー関数
    void HandleFirstTurnRoll(const std::shared_ptr<GameRoom>& room, const PacketMessage& msg);

    // 対戦中の操作パケットを同室の対戦相手クライアントへそのままリレー転送するヘルパー関数
    void RelayGamePacketToOpponent(const std::shared_ptr<GameRoom>& room, const PacketMessage& msg);

private:
    ServerNetworkConfig m_config = {};         // サーバー通信設定
    ServerNetworkManager m_network = {};       // ネットワークソケット管理
    PacketDispatcher m_dispatcher = {};        // パケットディスパッチャー
    RoomManager m_roomManager = {};            // 対戦ルーム管理
    std::atomic<bool> m_isInitialized{ false };  // サーバー初期化完了・稼働中フラグ
};