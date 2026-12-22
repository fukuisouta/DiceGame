//--------------------------------------------------------------------------------------
// File: GameRoom.h
// 作成者: 福井爽太
// 概要: 1対1のオンライン対戦セッションおよび先攻決定・プレイヤー情報を管理するルームクラス
//--------------------------------------------------------------------------------------
#pragma once

#include <cstdint>
#include <string>
#include "ServerGameLogic.h"

// ============================================================================
// 対戦ルーム定数定義
// ============================================================================
namespace GameRoomConstants
{
    constexpr uint32_t INVALID_CLIENT_ID = 0;           // 未割り当て・無効なクライアントID
    constexpr int32_t UNSET_ROLL_VALUE = 0;             // 未振り状態の先攻ダイス出目
    constexpr const char* DEFAULT_HOST_NAME = "Host";   // デフォルトのホスト名
    constexpr const char* DEFAULT_GUEST_NAME = "Guest"; // デフォルトのゲスト名
}

// ============================================================================
// 部屋の状態列挙型
// ============================================================================
enum class RoomState
{
    WaitingForPlayers, // 参加者待機中（1人のみ入室中）
    Playing,           // 対戦中（2人着席完了）
    Finished           // 対局終了
};

// ============================================================================
// 1対1の対戦セッションを管理するルームクラス
// ============================================================================
class GameRoom
{
public:
    explicit GameRoom(uint32_t roomId) : m_roomId(roomId) {}
    ~GameRoom() = default;

    /// @brief プレイヤーを空きスロット（Player1 -> Player2）へ入室させる
    /// @param clientId 入室させるクライアントID
    /// @return 入室成功時 true、満員時 false
    bool AddPlayer(uint32_t clientId);

    /// @brief 指定クライアントを退室させルーム状態を更新する
    /// @param clientId 退室させるクライアントID
    void RemovePlayer(uint32_t clientId);

    /// @brief クライアントIDに対応するプレイヤー種別を取得する
    /// @param clientId 判定対象のクライアントID
    /// @return 対応するプレイヤー種別（未所属時は None）
    ServerPlayerType GetPlayerType(uint32_t clientId) const;

    /// @brief 指定クライアントの対戦相手クライアントIDを取得する
    /// @param clientId 基準となるクライアントID
    /// @return 対戦相手のクライアントID（存在しない場合は INVALID_CLIENT_ID）
    uint32_t GetOpponentId(uint32_t clientId) const;

    /// @brief ルーム設定（モード・公開区分・3桁パスワード・ホスト名）を反映する
    /// @param gameMode ゲームモード（0: Original, 1: Advance）
    /// @param isPrivate プライベート設定（true: パスワード付き, false: フリー）
    /// @param password 3桁パスワード文字列
    /// @param hostName ホスト表示名（空文字の場合はデフォルト名へフォールバック）
    void ConfigureRoom(uint8_t gameMode, bool isPrivate, const std::string& password, const std::string& hostName)
    {
        m_gameMode = gameMode;
        m_isPrivate = isPrivate;
        m_password = password;
        m_hostName = hostName.empty() ? GameRoomConstants::DEFAULT_HOST_NAME : hostName;
    }

    /// @brief 参加プレイヤー（Guest）の表示名を設定する
    /// @param guestName ゲスト表示名（空文字の場合はデフォルト名へフォールバック）
    void SetGuestName(const std::string& guestName)
    {
        m_guestName = guestName.empty() ? GameRoomConstants::DEFAULT_GUEST_NAME : guestName;
    }

    // ------------------------------------------------------------------------
    // ルーム情報アクセサ
    // ------------------------------------------------------------------------
    uint8_t GetGameMode() const { return m_gameMode; }
    bool IsPrivate() const { return m_isPrivate; }
    const std::string& GetPassword() const { return m_password; }
    const std::string& GetHostName() const { return m_hostName; }
    const std::string& GetGuestName() const { return m_guestName; }

    // ------------------------------------------------------------------------
    // 先攻決めダイス管理
    // ------------------------------------------------------------------------

    /// @brief 先攻決めダイスの出目を記録する
    /// @param clientId 出目を送信したクライアントID
    /// @param value ダイスの出目
    void SetFirstTurnRoll(uint32_t clientId, int32_t value);

    /// @brief 両プレイヤーの先攻決めダイス出目を未振り状態へリセットする
    void ResetFirstTurnRolls()
    {
        m_p1FirstRoll = GameRoomConstants::UNSET_ROLL_VALUE;
        m_p2FirstRoll = GameRoomConstants::UNSET_ROLL_VALUE;
    }

    int32_t GetP1FirstRoll() const { return m_p1FirstRoll; }
    int32_t GetP2FirstRoll() const { return m_p2FirstRoll; }

    /// @brief 両プレイヤーの先攻決めダイス出目が揃っているか判定する
    /// @return 揃っていれば true
    bool AreBothFirstRollsReady() const
    {
        return (m_p1FirstRoll > GameRoomConstants::UNSET_ROLL_VALUE &&
            m_p2FirstRoll > GameRoomConstants::UNSET_ROLL_VALUE);
    }

    uint32_t GetRoomId() const { return m_roomId; }
    RoomState GetState() const { return m_state; }
    uint32_t GetPlayer1Id() const { return m_player1Id; }
    uint32_t GetPlayer2Id() const { return m_player2Id; }
    ServerGameLogic& GetGameLogic() { return m_gameLogic; }

private:
    uint32_t m_roomId = 0;                                       // ルーム識別ID
    uint32_t m_player1Id = GameRoomConstants::INVALID_CLIENT_ID; // Player1（ホスト）クライアントID
    uint32_t m_player2Id = GameRoomConstants::INVALID_CLIENT_ID; // Player2（ゲスト）クライアントID

    uint8_t m_gameMode = 0;                                          // 0: Original, 1: Advance
    bool m_isPrivate = false;                                        // true: 3桁パスワード付き, false: フリー
    std::string m_password = "";                                     // 3桁パスワード
    std::string m_hostName = GameRoomConstants::DEFAULT_HOST_NAME;   // ホスト表示名
    std::string m_guestName = GameRoomConstants::DEFAULT_GUEST_NAME; // ゲスト表示名

    int32_t m_p1FirstRoll = GameRoomConstants::UNSET_ROLL_VALUE; // Player1の先攻決めダイス出目
    int32_t m_p2FirstRoll = GameRoomConstants::UNSET_ROLL_VALUE; // Player2の先攻決めダイス出目
    RoomState m_state = RoomState::WaitingForPlayers;            // 現在のルーム状態
    ServerGameLogic m_gameLogic = {};                            // サーバー側ゲーム進行ロジック
};