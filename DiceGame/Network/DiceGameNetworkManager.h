//--------------------------------------------------------------------------------------
// File: DiceGameNetworkManager.h
// 作成者: 福井爽太
// 概要: DiceGame専用のルーム管理・ゲーム内パケット送受信・コールバック配信を行う通信クラス
//--------------------------------------------------------------------------------------
#pragma once

#include "Framework/NetworkManager.h"
#include "NetworkPackets.h"
#include <functional>
#include <string>
#include <vector>

// DiceGame通信用の定数定義
namespace DiceNetworkConstants
{
    constexpr int INVALID_TARGET_COORD = -1;      // ターゲット座標未指定時のデフォルト値
    constexpr uint8_t UNASSIGNED_PLAYER_TYPE = 0; // プレイヤーロール未割り当て時の値
    constexpr uint8_t FLAG_PRIVATE_ROOM = 1;      // プライベートルームフラグ値
    constexpr uint8_t FLAG_PUBLIC_ROOM = 0;       // 公開ルームフラグ値
}

// DiceGame 専用のネットワーク制御派生クラス
class DiceGameNetworkManager : public NetworkManager
{
public:
    using OnMatchStartCallback = std::function<void(uint8_t assignedPlayerType)>;
    using OnFirstTurnResultCallback = std::function<void(int p1Roll, int p2Roll, uint8_t firstPlayer)>;
    using OnDiceResultCallback = std::function<void(int steps)>;
    using OnMovePieceCallback = std::function<void(int fromX, int fromY, int toX, int toY)>;
    using OnEndTurnCallback = std::function<void()>;
    using OnWorldSyncCallback = std::function<void(const MsgWorldSync& syncPkt)>;
    using OnSkillUseCallback = std::function<void(uint8_t skillType, int targetX, int targetY)>;

    DiceGameNetworkManager() = default;
    ~DiceGameNetworkManager() override = default;

    // 切断処理（基底クラスのソケット破棄に加え、ゲーム固有状態もリセット）
    void ForceDisconnect();

    // --- プレイヤーロール・情報・ルーム管理用アクセサ ---

    uint8_t GetAssignedPlayerType() const
    {
        return m_assignedPlayerType;
    }

    void SetAssignedPlayerType(uint8_t playerType)
    {
        m_assignedPlayerType = playerType;
    }

    void SetLocalPlayerName(const std::string& name);

    const std::string& GetLocalPlayerName() const
    {
        return m_localPlayerName;
    }

    void SetOpponentName(const std::string& name)
    {
        m_opponentName = name;
    }

    const std::string& GetOpponentName() const
    {
        return m_opponentName;
    }

    // --- ルーム管理パケット送信ヘルパー ---

    void SendCreateRoom(uint8_t gameMode, bool isPrivate, const std::string& password);
    void SendCancelRoom();
    void SendRequestRoomList();
    void SendJoinRoom(uint32_t roomId, const std::string& password);

    // --- ゲーム内パケット送信ヘルパー ---

    bool SendFirstTurnRoll(int rollValue);
    bool SendDiceResult(int steps);
    bool SendMovePiece(int fromX, int fromY, int toX, int toY);
    bool SendSkillUse(uint8_t skillType, int targetX = DiceNetworkConstants::INVALID_TARGET_COORD,
                      int targetY = DiceNetworkConstants::INVALID_TARGET_COORD);
    bool SendEndTurn();

    // --- 受信コールバック登録 ---

    void SetOnMatchStart(OnMatchStartCallback callback)
    {
        m_onMatchStart = std::move(callback);
    }
    void SetOnFirstTurnResult(OnFirstTurnResultCallback callback)
    {
        m_onFirstTurnResult = std::move(callback);
    }
    void SetOnDiceResult(OnDiceResultCallback callback)
    {
        m_onDiceResult = std::move(callback);
    }
    void SetOnMovePiece(OnMovePieceCallback callback)
    {
        m_onMovePiece = std::move(callback);
    }
    void SetOnEndTurn(OnEndTurnCallback callback)
    {
        m_onEndTurn = std::move(callback);
    }
    void SetOnWorldSync(OnWorldSyncCallback callback)
    {
        m_onWorldSync = std::move(callback);
    }
    void SetOnSkillUse(OnSkillUseCallback callback)
    {
        m_onSkillUse = std::move(callback);
    }

    // 受信パケットの安全な一括解析およびコールバック実行を行う関数
    void DispatchPackets() override;

private:
    // 個別パケットのデシリアライズおよびコールバック実行ヘルパー
    void DispatchSinglePacket(const std::vector<uint8_t>& packet);
    void HandleMatchStartPacket(const std::vector<uint8_t>& packet);
    void HandleFirstTurnResultPacket(const std::vector<uint8_t>& packet) const;
    void HandleDiceResultPacket(const std::vector<uint8_t>& packet) const;
    void HandleMovePiecePacket(const std::vector<uint8_t>& packet) const;
    void HandleSkillUsePacket(const std::vector<uint8_t>& packet) const;
    void HandleWorldSyncPacket(const std::vector<uint8_t>& packet) const;

private:
    OnMatchStartCallback m_onMatchStart = nullptr;
    OnFirstTurnResultCallback m_onFirstTurnResult = nullptr;
    OnDiceResultCallback m_onDiceResult = nullptr;
    OnMovePieceCallback m_onMovePiece = nullptr;
    OnEndTurnCallback m_onEndTurn = nullptr;
    OnWorldSyncCallback m_onWorldSync = nullptr;
    OnSkillUseCallback m_onSkillUse = nullptr;

    uint8_t m_assignedPlayerType = DiceNetworkConstants::UNASSIGNED_PLAYER_TYPE;
    std::string m_localPlayerName = "Player";
    std::string m_opponentName = "Opponent";
};