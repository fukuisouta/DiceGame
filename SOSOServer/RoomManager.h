//--------------------------------------------------------------------------------------
// File: RoomManager.h
// 作成者: 福井爽太
// 概要: オンライン対戦ルームの作成・検索・参加認証・退出管理を行うマネージャークラス
//--------------------------------------------------------------------------------------
#pragma once

#include "GameRoom.h"
#include <memory>
#include <vector>
#include <unordered_map>
#include <cstdint>
#include <string>

// ルーム管理・参加結果コード定数定義
namespace RoomManagerConstants
{
    constexpr uint32_t INITIAL_ROOM_ID = 1;           // 最初に発行するルームID
    constexpr uint8_t JOIN_RESULT_SUCCESS = 0;        // ルーム参加成功
    constexpr uint8_t JOIN_RESULT_UNAVAILABLE = 1;    // ルームが存在しない／満員／開始済み
    constexpr uint8_t JOIN_RESULT_WRONG_PASSWORD = 2; // パスワード不一致
}

// 複数の対戦ルームのライフサイクルとクライアント所属を管理するクラス
class RoomManager
{
public:
    RoomManager() = default;
    ~RoomManager() = default;

    // 指定条件で新規ルームを作成しホストを1Pとして入室させる関数
    std::shared_ptr<GameRoom> CreateRoom(uint32_t hostClientId, uint8_t gameMode, bool isPrivate,
        const std::string& password, const std::string& hostName);

    // 指定されたルームIDへ参加させる関数
    // 戻り値: RoomManagerConstants::JOIN_RESULT_*
    uint8_t JoinRoom(uint32_t guestClientId, uint32_t roomId, const std::string& password,
        const std::string& guestName, std::shared_ptr<GameRoom>& outRoom);

    // 待機中（参加者募集中）のルーム一覧を取得する関数
    std::vector<std::shared_ptr<GameRoom>> GetWaitingRooms() const;

    // クライアントを部屋から退出させ、空になった部屋を削除する関数
    void RemovePlayerFromRoom(uint32_t clientId);

    // クライアントが所属しているルームを取得する関数
    std::shared_ptr<GameRoom> GetRoomByClientId(uint32_t clientId) const;

private:
    uint32_t m_nextRoomId = RoomManagerConstants::INITIAL_ROOM_ID;   // 次に発行するルームID
    std::unordered_map<uint32_t, std::shared_ptr<GameRoom>> m_rooms = {}; // ルームID -> GameRoomマップ
    std::unordered_map<uint32_t, uint32_t> m_clientToRoomId = {};    // クライアントID -> 所属ルームIDマップ
};