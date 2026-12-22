//--------------------------------------------------------------------------------------
// File: PacketDispatcher.h
// 作成者: 福井爽太
// 概要: 受信パケットのタイプIDに応じて適切なハンドラーを実行するディスパッチャークラス
//--------------------------------------------------------------------------------------
#pragma once

#include <cstdint>
#include <iostream>
#include <memory>
#include <unordered_map>
#include "IPacketHandler.h"

// ============================================================================
// 受信パケットのタイプIDに応じて適切なハンドラーを実行するディスパッチャークラス
// ============================================================================
class PacketDispatcher
{
public:
    PacketDispatcher() = default;
    ~PacketDispatcher() = default;

    /// @brief パケットタイプに対応する処理ハンドラーを登録する
    /// @param packetType パケット識別ID
    /// @param handler 登録するハンドラーインスタンス
    void RegisterHandler(uint16_t packetType, std::shared_ptr<IPacketHandler> handler)
    {
        m_handlers[packetType] = std::move(handler);
    }

    /// @brief 受信パケットに対応するハンドラーを実行する
    /// @param clientId 送信元クライアントID
    /// @param room 所属対戦部屋の参照
    /// @param packetType パケット識別ID
    /// @param body バイナリデータ
    void Dispatch(uint32_t clientId, std::shared_ptr<GameRoom> room, uint16_t packetType,
        const std::vector<uint8_t>& body) const
    {
        const auto it = m_handlers.find(packetType);
        if (it != m_handlers.end() && it->second)
        {
            it->second->Handle(clientId, std::move(room), body);
        }
        else
        {
            std::cout << "[WARN] 未登録のパケットタイプを受信しました。ID: " << packetType << std::endl;
        }
    }

private:
    std::unordered_map<uint16_t, std::shared_ptr<IPacketHandler>> m_handlers = {}; // ハンドラーマップ
};