//--------------------------------------------------------------------------------------
// File: ServerGameLogic.h
// 作成者: 福井爽太
// 概要: サーバー権限でゲームの進行・盤面・コマ移動および勝敗判定を行うクラス
//--------------------------------------------------------------------------------------
#pragma once

#include <cstddef>
#include <cstdint>
#include <random>
#include <vector>
#include "GameConfig.h"

// ============================================================================
// サーバー側プレイヤー種別・コマデータ定義
// ============================================================================

/// @brief サーバー上で管理するプレイヤー種別列挙型
enum class ServerPlayerType : uint8_t
{
    None = 0, // 未割り当て
    Player1,  // 1P（ホスト役 / 盤面下側）
    Player2   // 2P（クライアント役 / 盤面上側）
};

/// @brief サーバー上で管理するコマのデータ構造体
struct ServerBoardPiece
{
    ServerPlayerType owner = ServerPlayerType::None; // コマの所有プレイヤー
    uint8_t type = 0;                                // コマの種類（0: King, 1: Pawn）
    int8_t gridX = 0;                                // 現在の格子X座標
    int8_t gridY = 0;                                // 現在の格子Y座標
    bool isActive = true;                            // 生存フラグ
    uint8_t topFace = 1;                             // 現在の上面の出目（1〜6）
};

// ============================================================================
// サーバー権限でゲームの進行・盤面・ルール判定を行うクラス
// ============================================================================
class ServerGameLogic
{
public:
    ServerGameLogic() = default;
    ~ServerGameLogic() = default;

    /// @brief 設定情報に基づき盤面とコマを初期配置する
    /// @param config 盤面設定構造体
    void Initialize(const BoardConfig& config = BoardConfig());

    /// @brief 歩数ダイスの出目をサーバー上で安全に生成する
    /// @return 決定した出目
    int RollStepDice();

    /// @brief 移動コマンドの妥当性を検証し実行する
    /// @param player 移動を行うプレイヤー
    /// @param fromX 移動元X座標
    /// @param fromY 移動元Y座標
    /// @param toX 移動先X座標
    /// @param toY 移動先Y座標
    /// @return 成功時 true
    bool ValidateAndExecuteMove(ServerPlayerType player, int fromX, int fromY, int toX, int toY);

    /// @brief ゲーム終了判定を行う
    /// @return 対局終了時 true
    bool CheckGameOver();

    ServerPlayerType GetCurrentTurn() const { return m_currentTurn; }
    ServerPlayerType GetWinner() const { return m_winner; }
    int GetRemainingSteps() const { return m_remainingSteps; }
    const std::vector<ServerBoardPiece>& GetPieces() const { return m_pieces; }

private:
    /// @brief 指定座標に生存しているコマのインデックスを検索する（未発見時は -1）
    int FindActivePieceIndex(int gx, int gy) const;

    /// @brief 移動先座標が盤面内かつマンハッタン距離1であるかを検証する
    bool IsValidMoveTarget(int fromX, int fromY, int toX, int toY) const;

    /// @brief 攻撃側と防御側のバトル勝敗と座標更新を行う
    void ResolveBattle(size_t attackerIdx, size_t defenderIdx);

    /// @brief 手番を相手プレイヤーへ切り替える
    void SwitchTurn();

private:
    BoardConfig m_config = {};                                  // 盤面・ダイスルール設定
    std::vector<ServerBoardPiece> m_pieces = {};                // 盤面上の全コマ配列
    ServerPlayerType m_currentTurn = ServerPlayerType::Player1; // 現在の手番プレイヤー
    int m_remainingSteps = 0;                                   // 残り移動歩数
    bool m_isGameOver = false;                                  // 対局終了フラグ
    ServerPlayerType m_winner = ServerPlayerType::None;         // 勝者プレイヤー
    std::mt19937 m_rng{ std::random_device{}() };                 // サーバー側乱数生成器
};