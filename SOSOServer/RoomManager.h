//--------------------------------------------------------------------------------------
// File: RoomManager.h
// 作成者: 福井爽太
// 概要: オンライン対戦ルームの作成・検索・参加認証・退出管理を行うマネージャークラス
//--------------------------------------------------------------------------------------
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>
#include "GameRoom.h"

// ============================================================================
// ルーム管理・参加結果コード定数定義
// ============================================================================
namespace RoomManagerConstants
{
    constexpr uint32_t INITIAL_ROOM_ID = 1;           // 最初に発行するルームID
    constexpr uint8_t JOIN_RESULT_SUCCESS = 0;        // ルーム参加成功
    constexpr uint8_t JOIN_RESULT_UNAVAILABLE = 1;    // ルームが存在しない／満員／開始済み
    constexpr uint8_t JOIN_RESULT_WRONG_PASSWORD = 2; // パスワード不一致
}

// ============================================================================
// 複数の対戦ルームのライフサイクルとクライアント所属を管理するクラス
// ============================================================================
class RoomManager
{
public:
    RoomManager() = default;
    ~RoomManager() = default;

    /// @brief 指定条件で新規ルームを作成しホストを1Pとして入室させる
    /// @param hostClientId ホストのクライアントID
    /// @param gameMode ゲームモード（0: Original, 1: Advance）
    /// @param isPrivate プライベート設定フラグ
    /// @param password 3桁パスワード文字列
    /// @param hostName ホスト表示名
    /// @return 作成した GameRoom の共有ポインタ
    std::shared_ptr<GameRoom> CreateRoom(uint32_t hostClientId, uint8_t gameMode, bool isPrivate,
        const std::string& password, const std::string& hostName);

    /// @brief 指定されたルームIDへ参加させる
    /// @param guestClientId 参加者のクライアントID
    /// @param roomId 参加対象ルームID
    /// @param password 入力されたパスワード文字列
    /// @param guestName 参加者表示名
    /// @param outRoom 参加成功時に該当ルームを受け取る出力参照
    /// @return RoomManagerConstants::JOIN_RESULT_*
    uint8_t JoinRoom(uint32_t guestClientId, uint32_t roomId, const std::string& password,
        const std::string& guestName, std::shared_ptr<GameRoom>& outRoom);

    /// @brief 待機中（参加者募集中）のルーム一覧を取得する
    /// @return 待機中ルームの配列
    std::vector<std::shared_ptr<GameRoom>> GetWaitingRooms() const;

    /// @brief クライアントを部屋から退出させ、空になった部屋を削除する
    /// @param clientId 退出させるクライアントID
    void RemovePlayerFromRoom(uint32_t clientId);

    /// @brief クライアントが所属しているルームを取得する
    /// @param clientId 検索対象のクライアントID
    /// @return 所属ルームの共有ポインタ（未所属時は nullptr）
    std::shared_ptr<GameRoom> GetRoomByClientId(uint32_t clientId) const;

private:
    uint32_t m_nextRoomId = RoomManagerConstants::INITIAL_ROOM_ID;       // 次に発行するルームID
    std::unordered_map<uint32_t, std::shared_ptr<GameRoom>> m_rooms = {}; // ルームID -> GameRoomマップ
    std::unordered_map<uint32_t, uint32_t> m_clientToRoomId = {};         // クライアントID -> 所属ルームIDマップ
};