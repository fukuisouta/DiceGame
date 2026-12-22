//--------------------------------------------------------------------------------------
// File: PacketType.h
// 作成者: 福井爽太
// 概要: サーバー・クライアント間のTCP通信で使用するパケット種別およびバイナリ構造体定義
//--------------------------------------------------------------------------------------
#pragma once

#include <cstddef>
#include <cstdint>

// ============================================================================
// パケットプロトコル用定数定義
// ============================================================================
namespace PacketProtocolConstants
{
    constexpr size_t PLAYER_NAME_BUFFER_SIZE = 32;  // プレイヤー名文字列バッファサイズ（終端文字含む）
    constexpr size_t ROOM_PASSWORD_BUFFER_SIZE = 4; // ルームパスワードバッファサイズ（数字3桁 + '\0'）
    constexpr size_t MAX_LISTED_ROOMS = 16;         // 一度に送信可能な募集中ルーム一覧の最大件数
}

constexpr size_t MAX_LISTED_ROOMS = PacketProtocolConstants::MAX_LISTED_ROOMS;

// ============================================================================
// 通信パケット種別ID定義
// 接頭辞: CS_ = Client -> Server / SC_ = Server -> Client
// ============================================================================
enum class PacketType : uint16_t
{
    CS_PlayerInfo = 1,       // プレイヤー名送信
    SC_MatchStart = 2,       // マッチング成立・対戦開始通知
    CS_DiceRoll = 3,         // 歩数ダイスロール要求
    SC_DiceResult = 4,       // 歩数ダイス出目結果通知
    CS_MovePiece = 5,        // コマ移動送信（クライアント -> サーバー）
    SC_MovePiece = 6,        // コマ移動通知（サーバー -> クライアント）
    CS_SkillUse = 7,         // 【廃止予定】スキル使用送信（ID互換維持のため予約）
    SC_SkillUse = 8,         // 【廃止予定】スキル使用通知（ID互換維持のため予約）
    CS_EndTurn = 9,          // ターン終了通知
    SC_TurnChange = 10,      // ターン切り替え通知
    SC_WorldSync = 11,       // 盤面全体の状態同期
    CS_FirstTurnRoll = 12,   // 先攻・後攻決定ダイス出目送信
    SC_FirstTurnResult = 13, // 先攻・後攻決定結果通知

    // --- ロビー・ルーム管理用パケット ---
    CS_CreateRoom = 20,      // ルーム作成要求（モード・公開区分・3桁PW・ホスト名）
    SC_RoomCreated = 21,     // ルーム作成完了通知（RoomID）
    CS_RequestRoomList = 22, // 募集中ルーム一覧要求
    SC_RoomList = 23,        // 募集中ルーム一覧応答
    CS_JoinRoom = 24,        // ルーム参加要求（RoomID・3桁PW・参加者名）
    SC_JoinRoomResult = 25,  // ルーム参加結果（成功/PW不一致/満員）
    CS_CancelRoom = 26       // ホストによるルーム待機キャンセル
};

// コンパイラの自動アライメント（パディング）を無効化し、
// サーバー・クライアント間でバイナリ列の配置を完全一致させる
#pragma pack(push, 1)

/// @brief 全パケットの先頭に付与される共通ヘッダ構造体
struct PacketHeader
{
    uint16_t size = 0;       // パケット全体のバイトサイズ
    uint16_t packetType = 0; // パケット識別子
};

/// @brief マッチング成立・対戦開始通知パケット
struct MsgMatchStart
{
    PacketHeader header = {};                                                 // パケットヘッダ
    uint8_t assignedPlayerType = 0;                                           // 1 = Player1(Host), 2 = Player2(Guest)
    uint8_t gameMode = 0;                                                     // 0 = Original, 1 = Advance
    char opponentName[PacketProtocolConstants::PLAYER_NAME_BUFFER_SIZE] = {}; // 対戦相手のプレイヤー名
};

/// @brief 先攻・後攻決定ダイスロール送信パケット
struct MsgFirstTurnRoll
{
    PacketHeader header = {}; // パケットヘッダ
    int32_t rollValue = 0;    // 先攻決めダイスの出目
};

/// @brief 先攻・後攻決定結果通知パケット
struct MsgFirstTurnResult
{
    PacketHeader header = {}; // パケットヘッダ
    int32_t p1Roll = 0;       // Player1の出目
    int32_t p2Roll = 0;       // Player2の出目
    uint8_t firstPlayer = 0;  // 先攻プレイヤー番号
};

/// @brief ルーム作成要求パケット
struct MsgCreateRoom
{
    PacketHeader header = {};                                               // パケットヘッダ
    uint8_t gameMode = 0;                                                   // 0 = Original, 1 = Advance
    uint8_t isPrivate = 0;                                                  // 0 = フリー, 1 = プライベート(3桁PW)
    char password[PacketProtocolConstants::ROOM_PASSWORD_BUFFER_SIZE] = {}; // 数字3桁 + '\0'
    char hostName[PacketProtocolConstants::PLAYER_NAME_BUFFER_SIZE] = {};   // ホストのプレイヤー名
};

/// @brief ルーム作成完了通知パケット
struct MsgRoomCreated
{
    PacketHeader header = {}; // パケットヘッダ
    uint32_t roomId = 0;      // 発行されたルームID
};

/// @brief ロビー一覧表示用のルーム概要構造体
struct RoomSummaryInfo
{
    uint32_t roomId = 0;                                                  // ルームID
    uint8_t gameMode = 0;                                                 // 0 = Original, 1 = Advance
    uint8_t isPrivate = 0;                                                // 0 = フリー, 1 = プライベート
    char hostName[PacketProtocolConstants::PLAYER_NAME_BUFFER_SIZE] = {}; // ホストのプレイヤー名
};

/// @brief 募集中ルーム一覧応答パケット
struct MsgRoomList
{
    PacketHeader header = {};                                              // パケットヘッダ
    uint8_t roomCount = 0;                                                 // 有効なルーム件数
    RoomSummaryInfo rooms[PacketProtocolConstants::MAX_LISTED_ROOMS] = {}; // 募集中ルーム一覧配列
};

/// @brief ルーム参加要求パケット
struct MsgJoinRoom
{
    PacketHeader header = {};                                               // パケットヘッダ
    uint32_t roomId = 0;                                                    // 参加希望ルームID
    char password[PacketProtocolConstants::ROOM_PASSWORD_BUFFER_SIZE] = {}; // 数字3桁 + '\0'
    char guestName[PacketProtocolConstants::PLAYER_NAME_BUFFER_SIZE] = {};  // 参加者のプレイヤー名
};

/// @brief ルーム参加結果通知パケット
struct MsgJoinRoomResult
{
    PacketHeader header = {}; // パケットヘッダ
    uint8_t success = 0;      // 1 = 成功, 0 = 失敗
    uint8_t reason = 0;       // 0 = OK, 1 = ルームが存在しない/満員, 2 = パスワード不一致
};

#pragma pack(pop)