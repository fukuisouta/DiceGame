//--------------------------------------------------------------------------------------
// File: PacketType.h
// 作成者: 福井爽太
// 概要: サーバー・クライアント間のTCP通信で使用するパケット種別およびバイナリ構造体定義
//--------------------------------------------------------------------------------------
#pragma once

#include <cstddef>
#include <cstdint>

// パケットプロトコル用定数定義
namespace PacketProtocolConstants
{
    constexpr size_t PLAYER_NAME_BUFFER_SIZE = 32; // プレイヤー名文字列バッファサイズ（終端文字含む）
    constexpr size_t ROOM_PASSWORD_BUFFER_SIZE = 4; // ルームパスワードバッファサイズ（数字3桁 + '\0'）
    constexpr size_t MAX_LISTED_ROOMS = 16;         // 一度に送信可能な募集中ルーム一覧の最大件数
}

constexpr size_t MAX_LISTED_ROOMS = PacketProtocolConstants::MAX_LISTED_ROOMS;

enum class PacketType : uint16_t
{
    CS_PlayerInfo = 1,
    SC_MatchStart = 2,
    CS_DiceRoll = 3,
    SC_DiceResult = 4,
    CS_MovePiece = 5,
    SC_MovePiece = 6,
    CS_SkillUse = 7,
    SC_SkillUse = 8,
    CS_EndTurn = 9,
    SC_TurnChange = 10,
    SC_WorldSync = 11,
    CS_FirstTurnRoll = 12,
    SC_FirstTurnResult = 13,

    // --- ロビー・ルーム管理用パケット ---
    CS_CreateRoom = 20,      // ルーム作成要求 (モード・公開区分・3桁PW・ホスト名)
    SC_RoomCreated = 21,     // ルーム作成完了通知 (RoomID)
    CS_RequestRoomList = 22, // 募集中ルーム一覧要求
    SC_RoomList = 23,        // 募集中ルーム一覧応答
    CS_JoinRoom = 24,        // ルーム参加要求 (RoomID・3桁PW・参加者名)
    SC_JoinRoomResult = 25,  // ルーム参加結果 (成功/PW不一致/満員)
    CS_CancelRoom = 26       // ホストによるルーム待機キャンセル
};

#pragma pack(push, 1)
struct PacketHeader
{
    uint16_t size = 0;       // パケット全体のバイトサイズ
    uint16_t packetType = 0; // パケット識別子
};

struct MsgMatchStart
{
    PacketHeader header = {};                                                  // パケットヘッダ
    uint8_t assignedPlayerType = 0;                                            // 1 = Player1(Host), 2 = Player2(Guest)
    uint8_t gameMode = 0;                                                      // 0 = Original, 1 = Advance
    char opponentName[PacketProtocolConstants::PLAYER_NAME_BUFFER_SIZE] = {};  // 対戦相手のプレイヤー名
};

struct MsgFirstTurnRoll
{
    PacketHeader header = {}; // パケットヘッダ
    int32_t rollValue = 0;    // 先攻決めダイスの出目
};

struct MsgFirstTurnResult
{
    PacketHeader header = {}; // パケットヘッダ
    int32_t p1Roll = 0;       // Player1の出目
    int32_t p2Roll = 0;       // Player2の出目
    uint8_t firstPlayer = 0;  // 先攻プレイヤー番号
};

struct MsgCreateRoom
{
    PacketHeader header = {};                                                  // パケットヘッダ
    uint8_t gameMode = 0;                                                      // 0 = Original, 1 = Advance
    uint8_t isPrivate = 0;                                                     // 0 = フリー, 1 = プライベート(3桁PW)
    char password[PacketProtocolConstants::ROOM_PASSWORD_BUFFER_SIZE] = {};    // 数字3桁 + '\0'
    char hostName[PacketProtocolConstants::PLAYER_NAME_BUFFER_SIZE] = {};      // ホストのプレイヤー名
};

struct MsgRoomCreated
{
    PacketHeader header = {}; // パケットヘッダ
    uint32_t roomId = 0;      // 発行されたルームID
};

struct RoomSummaryInfo
{
    uint32_t roomId = 0;                                                       // ルームID
    uint8_t gameMode = 0;                                                      // 0 = Original, 1 = Advance
    uint8_t isPrivate = 0;                                                     // 0 = フリー, 1 = プライベート
    char hostName[PacketProtocolConstants::PLAYER_NAME_BUFFER_SIZE] = {};      // ホストのプレイヤー名
};

struct MsgRoomList
{
    PacketHeader header = {};                                                  // パケットヘッダ
    uint8_t roomCount = 0;                                                     // 有効なルーム件数
    RoomSummaryInfo rooms[PacketProtocolConstants::MAX_LISTED_ROOMS] = {};     // 募集中ルーム一覧配列
};

struct MsgJoinRoom
{
    PacketHeader header = {};                                                  // パケットヘッダ
    uint32_t roomId = 0;                                                       // 参加希望ルームID
    char password[PacketProtocolConstants::ROOM_PASSWORD_BUFFER_SIZE] = {};    // 数字3桁 + '\0'
    char guestName[PacketProtocolConstants::PLAYER_NAME_BUFFER_SIZE] = {};     // 参加者のプレイヤー名
};

struct MsgJoinRoomResult
{
    PacketHeader header = {}; // パケットヘッダ
    uint8_t success = 0;      // 1 = 成功, 0 = 失敗
    uint8_t reason = 0;       // 0 = OK, 1 = ルームが存在しない/満員, 2 = パスワード不一致
};
#pragma pack(pop)