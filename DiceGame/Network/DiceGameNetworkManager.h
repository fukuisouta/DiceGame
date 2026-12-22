//--------------------------------------------------------------------------------------
// File: DiceGameNetworkManager.h
// 作成者: 福井爽太
// 概要: DiceGame専用のルーム管理・ゲーム内パケット送受信・コールバック配信を行う通信クラス
//--------------------------------------------------------------------------------------
#pragma once

#include <functional>
#include <string>
#include <vector>
#include "Framework/NetworkManager.h"
#include "NetworkPackets.h"

// ============================================================================
// DiceGame通信用の定数定義
// ============================================================================
namespace DiceNetworkConstants
{
    constexpr uint8_t UNASSIGNED_PLAYER_TYPE = 0; // プレイヤーロール未割り当て状態
    constexpr uint8_t FLAG_PRIVATE_ROOM = 1;      // プライベートルーム（パスワード付き）
    constexpr uint8_t FLAG_PUBLIC_ROOM = 0;       // 公開ルーム
}

// ============================================================================
// DiceGame 専用のネットワーク制御クラス
// Base: NetworkManager（TCPの送受信・フレーミング処理を再利用し、
//       ゲーム固有パケットの組み立てと受信コールバック配信を担当する）
// ============================================================================
class DiceGameNetworkManager : public NetworkManager
{
public:
    using OnMatchStartCallback = std::function<void(uint8_t assignedPlayerType)>;
    using OnFirstTurnResultCallback = std::function<void(int p1Roll, int p2Roll, uint8_t firstPlayer)>;
    using OnDiceResultCallback = std::function<void(int steps)>;
    using OnMovePieceCallback = std::function<void(int fromX, int fromY, int toX, int toY)>;
    using OnEndTurnCallback = std::function<void()>;
    using OnWorldSyncCallback = std::function<void(const MsgWorldSync& syncPacket)>;

    DiceGameNetworkManager() = default;
    ~DiceGameNetworkManager() override = default;

    /// @brief 基底クラスのソケット切断に加え、プレイヤーロール・相手名などのゲーム固有状態もリセットする
    void ForceDisconnect();

    // ------------------------------------------------------------------------
    // プレイヤーロール・表示名アクセサ
    // ------------------------------------------------------------------------

    /// @brief サーバーから割り当てられた自プレイヤー番号（1=Player1, 2=Player2, 0=未割当）を返す
    uint8_t GetAssignedPlayerType() const
    {
        return m_assignedPlayerType;
    }

    /// @brief 自プレイヤー番号を設定する
    void SetAssignedPlayerType(uint8_t playerType)
    {
        m_assignedPlayerType = playerType;
    }

    /// @brief 自プレイヤーの表示名を設定する（空文字の場合は "Player" へフォールバック）
    void SetLocalPlayerName(const std::string& name);

    /// @brief 自プレイヤーの表示名を取得する
    const std::string& GetLocalPlayerName() const
    {
        return m_localPlayerName;
    }

    /// @brief 対戦相手の表示名を設定する
    void SetOpponentName(const std::string& name)
    {
        m_opponentName = name;
    }

    /// @brief 対戦相手の表示名を取得する
    const std::string& GetOpponentName() const
    {
        return m_opponentName;
    }

    // ------------------------------------------------------------------------
    // ルーム管理パケット送信ヘルパー
    // ------------------------------------------------------------------------

    /// @brief 新規ルームの作成要求をサーバーへ送信する
    void SendCreateRoom(uint8_t gameMode, bool isPrivate, const std::string& password);

    /// @brief 作成済みルームのキャンセル要求をサーバーへ送信する
    void SendCancelRoom();

    /// @brief 現在の公開・待機ルーム一覧の取得要求をサーバーへ送信する
    void SendRequestRoomList();

    /// @brief 指定ルームへの参加要求をサーバーへ送信する
    void SendJoinRoom(uint32_t roomId, const std::string& password);

    // ------------------------------------------------------------------------
    // ゲーム内パケット送信ヘルパー
    // ------------------------------------------------------------------------

    /// @brief 先攻・後攻決定ダイスの出目を送信する
    bool SendFirstTurnRoll(int rollValue);

    /// @brief 歩数ダイスの確定出目を送信する
    bool SendDiceResult(int steps);

    /// @brief コマの移動元・移動先グリッド座標を送信する
    bool SendMovePiece(int fromX, int fromY, int toX, int toY);

    /// @brief ターン終了通知を送信する
    bool SendEndTurn();

    // ------------------------------------------------------------------------
    // 受信コールバック登録
    // ------------------------------------------------------------------------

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

    /// @brief ソケット受信更新を行い、届いている全パケットを解析して登録済みコールバックを呼び出す
    void DispatchPackets() override;

private:
    /// @brief 受信した1パケット分のヘッダ種別を判定し、対応するハンドラへ振り分ける
    void DispatchSinglePacket(const std::vector<uint8_t>& packet);

    /// @brief マッチング成立通知（MsgMatchStart）を反映しコールバックを呼び出す
    void HandleMatchStartPacket(const std::vector<uint8_t>& packet);

    /// @brief 先攻・後攻決定結果（MsgFirstTurnResult）をコールバックへ通知する
    void HandleFirstTurnResultPacket(const std::vector<uint8_t>& packet) const;

    /// @brief 歩数ダイス結果（MsgDiceResult）をコールバックへ通知する
    void HandleDiceResultPacket(const std::vector<uint8_t>& packet) const;

    /// @brief コマ移動通知（MsgMovePiece）をコールバックへ通知する
    void HandleMovePiecePacket(const std::vector<uint8_t>& packet) const;

    /// @brief ホスト正本盤面同期（MsgWorldSync）をコールバックへ通知する
    void HandleWorldSyncPacket(const std::vector<uint8_t>& packet) const;

private:
    // --- 受信イベントコールバック ---
    OnMatchStartCallback m_onMatchStart = nullptr;
    OnFirstTurnResultCallback m_onFirstTurnResult = nullptr;
    OnDiceResultCallback m_onDiceResult = nullptr;
    OnMovePieceCallback m_onMovePiece = nullptr;
    OnEndTurnCallback m_onEndTurn = nullptr;
    OnWorldSyncCallback m_onWorldSync = nullptr;

    // --- ゲーム固有の接続状態 ---
    uint8_t m_assignedPlayerType = DiceNetworkConstants::UNASSIGNED_PLAYER_TYPE; // 割り当てられたプレイヤー番号
    std::string m_localPlayerName = "Player";                                    // 自プレイヤー表示名
    std::string m_opponentName = "Opponent";                                     // 対戦相手の表示名
};