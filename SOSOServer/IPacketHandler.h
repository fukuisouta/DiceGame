//--------------------------------------------------------------------------------------
// File: IPacketHandler.h
// 作成者: 福井爽太
// 概要: 受信パケット種別ごとの処理を行うハンドラーの抽象基底インターフェース
//--------------------------------------------------------------------------------------
#pragma once

#include <cstdint>
#include <memory>
#include <vector>

class GameRoom;

// ============================================================================
// パケット処理の抽象基底クラス（コマンドパターン）
// ============================================================================
class IPacketHandler
{
public:
    virtual ~IPacketHandler() = default;

    /// @brief パケット受信時に実行される処理を行う
    /// @param clientId 送信元クライアントID
    /// @param room 所属対戦部屋の参照
    /// @param body パケットのバイナリデータ
    virtual void Handle(uint32_t clientId, std::shared_ptr<GameRoom> room, const std::vector<uint8_t>& body) = 0;
};