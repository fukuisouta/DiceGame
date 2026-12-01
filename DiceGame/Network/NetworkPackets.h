//--------------------------------------------------------------------------------------
// File: NetworkPackets.h
// 作成者: 福井爽太
// 概要: オンライン対戦通信で使用するパケット種別および送受信データ構造体を定義するヘッダ
//--------------------------------------------------------------------------------------
#pragma once

#include <cstdint>

// 通信パケット構造体用定数定義
namespace PacketConstants
{
    constexpr size_t PLAYER_NAME_MAX_LENGTH = 32;   // プレイヤー名バッファ長（終端文字含む）
    constexpr size_t ROOM_PASSWORD_BUFFER_SIZE = 4; // ルームパスワードバッファ長（3桁 + '\0'）
    constexpr size_t MAX_SYNC_PIECES = 10;          // ワールド同期パケット内の最大コマ数
    constexpr size_t MAX_LISTED_ROOMS = 16;         // ルーム一覧パケット内の最大ルーム数
}

// 通信パケット種別ID定義
enum class PacketType : uint16_t
{
    CS_PlayerInfo = 1,
    SC_MatchStart = 2,
    CS_DiceRoll = 3,
    SC_DiceResult = 4,
    CS_DiceResult = 4, // 互換用エイリアス
    CS_MovePiece = 5,
    SC_MovePiece = 6,
    CS_SkillUse = 7,
    SC_SkillUse = 8,
    CS_EndTurn = 9,
    SC_TurnChange = 10,
    SC_WorldSync = 11,
    CS_FirstTurnRoll = 12,
    SC_FirstTurnResult = 13,
    CS_SelectMode = 14,

    // ロビー・ルーム管理用パケット
    CS_CreateRoom = 20,
    SC_RoomCreated = 21,
    CS_RequestRoomList = 22,
    SC_RoomList = 23,
    CS_JoinRoom = 24,
    SC_JoinRoomResult = 25,
    CS_CancelRoom = 26
};

#pragma pack(push, 1)

// 全パケット共通ヘッダ構造体
struct PacketHeader
{
    uint16_t size = 0;
    PacketType type = PacketType::CS_PlayerInfo;
};

// プレイヤー情報通知パケット
struct MsgPlayerInfo
{
    PacketHeader header = {};
    char playerName[PacketConstants::PLAYER_NAME_MAX_LENGTH] = {};
};

// マッチング成立・対戦開始通知パケット
struct MsgMatchStart
{
    PacketHeader header = {};
    uint8_t assignedPlayerType = 0; // 1 = Player1, 2 = Player2
    uint8_t gameMode = 0;           // 0 = Original, 1 = Advance
    char opponentName[PacketConstants::PLAYER_NAME_MAX_LENGTH] = {};
};

// ゲームモード選択通知パケット
struct MsgSelectMode
{
    PacketHeader header = {};
    uint8_t mode = 0; // 0 = Original, 1 = Advance
};

// ダイス出目結果通知パケット
struct MsgDiceResult
{
    PacketHeader header = {};
    int32_t steps = 0;
};

// コマ移動通知パケット
struct MsgMovePiece
{
    PacketHeader header = {};
    int32_t fromX = 0;
    int32_t fromY = 0;
    int32_t toX = 0;
    int32_t toY = 0;
};

// スキル使用通知パケット
struct MsgSkillUse
{
    PacketHeader header = {};
    uint8_t skillType = 0;
    int32_t targetX = 0;
    int32_t targetY = 0;
};

// 3D空間トランスフォーム同期用データ構造体
struct TransformData
{
    float posX = 0.0f;
    float posY = 0.0f;
    float posZ = 0.0f;
    float rotX = 0.0f;
    float rotY = 0.0f;
    float rotZ = 0.0f;
    float rotW = 1.0f;
};

// 単一コマ状態同期用データ構造体
struct PieceSyncData
{
    uint8_t owner = 0;
    uint8_t type = 0;
    int8_t gridX = 0;
    int8_t gridY = 0;
    bool isActive = false;
    TransformData transform = {};
};

// ワールド全体状態同期パケット
struct MsgWorldSync
{
    PacketHeader header = {};
    TransformData stepDiceTransform = {};
    uint8_t pieceCount = 0;
    PieceSyncData pieces[PacketConstants::MAX_SYNC_PIECES] = {};
};

// 先攻・後攻決定ダイスロール送信パケット
struct MsgFirstTurnRoll
{
    PacketHeader header = {};
    int32_t rollValue = 0;
};

// 先攻・後攻決定結果通知パケット
struct MsgFirstTurnResult
{
    PacketHeader header = {};
    int32_t p1Roll = 0;
    int32_t p2Roll = 0;
    uint8_t firstPlayer = 0;
};

// ルーム作成リクエストパケット
struct MsgCreateRoom
{
    PacketHeader header = {};
    uint8_t gameMode = 0;  // 0 = Original, 1 = Advance
    uint8_t isPrivate = 0; // 0 = フリー, 1 = プライベート(3桁PW)
    char password[PacketConstants::ROOM_PASSWORD_BUFFER_SIZE] = {};
    char hostName[PacketConstants::PLAYER_NAME_MAX_LENGTH] = {};
};

// ルーム作成完了通知パケット
struct MsgRoomCreated
{
    PacketHeader header = {};
    uint32_t roomId = 0;
};

// ロビー一覧表示用ルーム概要構造体
struct RoomSummaryInfo
{
    uint32_t roomId = 0;
    uint8_t gameMode = 0;  // 0 = Original, 1 = Advance
    uint8_t isPrivate = 0; // 0 = フリー, 1 = プライベート
    char hostName[PacketConstants::PLAYER_NAME_MAX_LENGTH] = {};
};

// ルーム一覧通知パケット
struct MsgRoomList
{
    PacketHeader header = {};
    uint8_t roomCount = 0;
    RoomSummaryInfo rooms[PacketConstants::MAX_LISTED_ROOMS] = {};
};

// ルーム参加リクエストパケット
struct MsgJoinRoom
{
    PacketHeader header = {};
    uint32_t roomId = 0;
    char password[PacketConstants::ROOM_PASSWORD_BUFFER_SIZE] = {};
    char guestName[PacketConstants::PLAYER_NAME_MAX_LENGTH] = {};
};

// ルーム参加結果通知パケット
struct MsgJoinRoomResult
{
    PacketHeader header = {};
    uint8_t success = 0;
    uint8_t reason = 0;
};

#pragma pack(pop)