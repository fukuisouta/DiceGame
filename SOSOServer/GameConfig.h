//--------------------------------------------------------------------------------------
// File: GameConfig.h
// 作成者: 福井爽太
// 概要: サーバー通信およびボードゲームルールに関する設定パラメータ構造体定義
//--------------------------------------------------------------------------------------
#pragma once

#include <cstddef>
#include <cstdint>

// ============================================================================
// サーバー設定デフォルト定数定義
// ============================================================================
namespace ServerConfigConstants
{
    constexpr uint16_t DEFAULT_PORT = 46860;         // サーバー待ち受けポート番号
    constexpr uint32_t DEFAULT_TARGET_FPS = 60;      // サーバーの目標FPS（1秒間の更新回数）
    constexpr size_t DEFAULT_BUFFER_CAPACITY = 8192; // 受信バッファの最大保持サイズ（バイト）

    constexpr int DEFAULT_BOARD_WIDTH = 9;    // 盤面の横幅マス数
    constexpr int DEFAULT_BOARD_HEIGHT = 8;   // 盤面の縦幅マス数
    constexpr int DEFAULT_MIN_DICE_VALUE = 1; // 歩数ダイスの最小値
    constexpr int DEFAULT_MAX_DICE_VALUE = 3; // 歩数ダイスの最大値
}

// ============================================================================
// サーバー通信・ボード設定パラメータ構造体
// ============================================================================

/// @brief サーバー通信に関する設定パラメータ構造体
struct ServerNetworkConfig
{
    uint16_t port = ServerConfigConstants::DEFAULT_PORT;                       // サーバー待ち受けポート番号
    uint32_t targetFps = ServerConfigConstants::DEFAULT_TARGET_FPS;            // サーバーの目標FPS（1秒間の更新回数）
    size_t maxBufferCapacity = ServerConfigConstants::DEFAULT_BUFFER_CAPACITY; // 受信バッファの最大保持サイズ（バイト）
};

/// @brief ゲームのルールおよび盤面に関する設定パラメータ構造体
struct BoardConfig
{
    int width = ServerConfigConstants::DEFAULT_BOARD_WIDTH;           // 盤面の横幅マス数
    int height = ServerConfigConstants::DEFAULT_BOARD_HEIGHT;         // 盤面の縦幅マス数
    int minDiceValue = ServerConfigConstants::DEFAULT_MIN_DICE_VALUE; // 歩数ダイスの最小値
    int maxDiceValue = ServerConfigConstants::DEFAULT_MAX_DICE_VALUE; // 歩数ダイスの最大値
};