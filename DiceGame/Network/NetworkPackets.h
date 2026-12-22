//--------------------------------------------------------------------------------------
// File: NetworkPackets.h
// 作成者: 福井爽太
// 概要: オンライン対戦通信で使用するパケット種別および送受信データ構造体を定義するヘッダ
//--------------------------------------------------------------------------------------
#pragma once

#include <cstdint>

// ============================================================================
// 通信パケット構造体用定数定義
// ============================================================================
namespace PacketConstants
{
    constexpr size_t PLAYER_NAME_MAX_LENGTH = 32;   // プレイヤー名バッファ長（終端文字 '\0' を含む）
    constexpr size_t ROOM_PASSWORD_BUFFER_SIZE = 4; // ルームパスワードバッファ長（3桁 + 終端文字 '\0'）
    constexpr size_t MAX_SYNC_PIECES = 10;          // ワールド同期パケットに含める最大コマ数（王2体＋歩兵8体）
    constexpr size_t MAX_LISTED_ROOMS = 16;         // ルーム一覧パケットに含める最大ルーム数
}

// ============================================================================
// 通信パケット種別ID定義
// 接頭辞: CS_ = Client -> Server / SC_ = Server -> Client
// ============================================================================
enum class PacketType : uint16_t
{
    CS_PlayerInfo = 1,       // プレイヤー名の送信
    SC_MatchStart = 2,       // マッチング成立・対戦開始通知
    CS_DiceRoll = 3,         // 歩数ダイスのロール要求
    SC_DiceResult = 4,       // 歩数ダイスの出目結果通知
    CS_DiceResult = 4,       // クライアント発信時の互換用エイリアス
    CS_MovePiece = 5,        // コマ移動の送信（クライアント -> サーバー）
    SC_MovePiece = 6,        // コマ移動の通知（サーバー -> クライアント）
    CS_EndTurn = 9,          // ターン終了通知
    SC_TurnChange = 10,      // ターン切り替え通知
    SC_WorldSync = 11,       // 盤面全体の状態同期（ホスト -> ゲスト）
    CS_FirstTurnRoll = 12,   // 先攻・後攻決定ダイスの出目送信
    SC_FirstTurnResult = 13, // 先攻・後攻の決定結果通知
    CS_SelectMode = 14,      // ゲームモード選択通知

    // ロビー・ルーム管理用パケット
    CS_CreateRoom = 20,      // ルーム作成リクエスト
    SC_RoomCreated = 21,     // ルーム作成完了通知
    CS_RequestRoomList = 22, // ルーム一覧取得リクエスト
    SC_RoomList = 23,        // ルーム一覧の通知
    CS_JoinRoom = 24,        // ルーム参加リクエスト
    SC_JoinRoomResult = 25,  // ルーム参加結果通知
    CS_CancelRoom = 26       // 作成済みルームのキャンセル
};
// コンパイラの自動アライメント（パディング）を無効化し、
// 送信側・受信側・サーバー間でバイト列の配置を完全一致させる
#pragma pack(push, 1)

/// @brief 全パケットの先頭に付与される共通ヘッダ構造体
struct PacketHeader
{
    uint16_t size = 0;                           // パケット全体のバイト数（自動フレーミング基準）
    PacketType type = PacketType::CS_PlayerInfo; // パケット種別ID
};

/// @brief プレイヤー情報通知パケット
struct MsgPlayerInfo
{
    PacketHeader header = {};
    char playerName[PacketConstants::PLAYER_NAME_MAX_LENGTH] = {}; // プレイヤー表示名（UTF-8）
};

/// @brief マッチング成立・対戦開始通知パケット
struct MsgMatchStart
{
    PacketHeader header = {};
    uint8_t assignedPlayerType = 0;                                  // 1 = Player1（先攻候補/ホスト）, 2 = Player2
    uint8_t gameMode = 0;                                            // 0 = Original, 1 = Advance
    char opponentName[PacketConstants::PLAYER_NAME_MAX_LENGTH] = {}; // 対戦相手の表示名
};

/// @brief ゲームモード選択通知パケット
struct MsgSelectMode
{
    PacketHeader header = {};
    uint8_t mode = 0; // 0 = Original, 1 = Advance
};

/// @brief 歩数ダイス出目結果通知パケット
struct MsgDiceResult
{
    PacketHeader header = {};
    int32_t steps = 0; // 確定した移動歩数（1〜3）
};

/// @brief コマ移動通知パケット
struct MsgMovePiece
{
    PacketHeader header = {};
    int32_t fromX = 0; // 移動元グリッドX座標
    int32_t fromY = 0; // 移動元グリッドY座標
    int32_t toX = 0;   // 移動先グリッドX座標
    int32_t toY = 0;   // 移動先グリッドY座標
};

/// @brief 3D空間トランスフォーム同期用データ構造体
struct TransformData
{
    float posX = 0.0f;
    float posY = 0.0f;
    float posZ = 0.0f;
    float rotX = 0.0f;
    float rotY = 0.0f;
    float rotZ = 0.0f;
    float rotW = 1.0f; // 単位クォータニオンのW成分
};

/// @brief 単一コマ状態同期用データ構造体
struct PieceSyncData
{
    uint8_t owner = 0;            // 所有プレイヤー番号
    uint8_t type = 0;             // コマ種別（王 / 歩兵）
    int8_t gridX = 0;             // 盤面グリッドX座標
    int8_t gridY = 0;             // 盤面グリッドY座標
    bool isActive = false;        // 盤面上で生存しているかどうか
    TransformData transform = {}; // 見た目同期用の3D姿勢・座標
};

/// @brief ワールド全体状態同期パケット（ホスト正本 → ゲスト反映用）
struct MsgWorldSync
{
    PacketHeader header = {};
    TransformData stepDiceTransform = {};                        // 歩数ダイスの姿勢・座標
    uint8_t pieceCount = 0;                                      // 有効なコマデータ数
    PieceSyncData pieces[PacketConstants::MAX_SYNC_PIECES] = {}; // 全コマの同期データ配列
};

/// @brief 先攻・後攻決定ダイスロール送信パケット
struct MsgFirstTurnRoll
{
    PacketHeader header = {};
    int32_t rollValue = 0; // 自分が振った先攻決定ダイスの出目
};

/// @brief 先攻・後攻決定結果通知パケット
struct MsgFirstTurnResult
{
    PacketHeader header = {};
    int32_t p1Roll = 0;      // Player1 の出目
    int32_t p2Roll = 0;      // Player2 の出目
    uint8_t firstPlayer = 0; // 先攻プレイヤー番号（1 or 2）
};

/// @brief ルーム作成リクエストパケット
struct MsgCreateRoom
{
    PacketHeader header = {};
    uint8_t gameMode = 0;                                           // 0 = Original, 1 = Advance
    uint8_t isPrivate = 0;                                          // 0 = 公開ルーム, 1 = プライベート（3桁PW）
    char password[PacketConstants::ROOM_PASSWORD_BUFFER_SIZE] = {}; // 3桁パスワード
    char hostName[PacketConstants::PLAYER_NAME_MAX_LENGTH] = {};    // 部屋主の表示名
};

/// @brief ルーム作成完了通知パケット
struct MsgRoomCreated
{
    PacketHeader header = {};
    uint32_t roomId = 0; // 割り当てられたルームID
};

/// @brief ロビー一覧表示用のルーム概要構造体
struct RoomSummaryInfo
{
    uint32_t roomId = 0;
    uint8_t gameMode = 0;                                        // 0 = Original, 1 = Advance
    uint8_t isPrivate = 0;                                       // 0 = 公開ルーム, 1 = プライベート
    char hostName[PacketConstants::PLAYER_NAME_MAX_LENGTH] = {}; // 部屋主の表示名
};

/// @brief ルーム一覧通知パケット
struct MsgRoomList
{
    PacketHeader header = {};
    uint8_t roomCount = 0;                                         // 実際に格納されているルーム数
    RoomSummaryInfo rooms[PacketConstants::MAX_LISTED_ROOMS] = {}; // ルーム概要配列
};

/// @brief ルーム参加リクエストパケット
struct MsgJoinRoom
{
    PacketHeader header = {};
    uint32_t roomId = 0;                                            // 参加希望ルームID
    char password[PacketConstants::ROOM_PASSWORD_BUFFER_SIZE] = {}; // パスワード入力値
    char guestName[PacketConstants::PLAYER_NAME_MAX_LENGTH] = {};   // 参加者（ゲスト）の表示名
};

/// @brief ルーム参加結果通知パケット
struct MsgJoinRoomResult
{
    PacketHeader header = {};
    uint8_t success = 0; // 1 = 参加成功, 0 = 失敗
    uint8_t reason = 0;  // 失敗理由コード
};

#pragma pack(pop)