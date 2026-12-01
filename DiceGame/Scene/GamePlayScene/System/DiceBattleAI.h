//--------------------------------------------------------------------------------------
// File: DiceBattleAI.h
// 作成者: 福井爽太
// 概要: Alpha-Beta探索（ミニマックス法）に基づくCPU思考AIの探索・盤面評価・指し手生成を行うクラス
//--------------------------------------------------------------------------------------
#pragma once

#include <vector>
#include <random>
#include "DiceBattleGame.h"

// AI定数定義
namespace AIConstants
{
    constexpr float DEFAULT_THINK_DELAY = 1.0f; // デフォルトの思考ディレイ（秒）
    constexpr int DEFAULT_SEARCH_DEPTH = 5;     // デフォルトのAlpha-Beta探索深さ
}

// ゲームルールモード（クラシック / スキルありアドバンス）
enum class GameRuleMode
{
    Original,
    Advance
};

// Alpha-Beta探索（ミニマックス法）に基づくCPU思考AIクラス
class DiceBattleAI
{
public:
    // 指し手候補の構造体
    struct MoveOption
    {
        int fromX = 0; // 移動元格子X座標
        int fromY = 0; // 移動元格子Y座標
        int toX = 0;   // 移動先格子X座標
        int toY = 0;   // 移動先格子Y座標
        int score = 0; // 移動評価値
    };

    DiceBattleAI() = default;
    ~DiceBattleAI() = default;

    // AIの思考および手番実行（タイマー制御付き）を行う関数
    void Update(DiceBattleGame& game, float dt);

    // 思考ウェイト時間（秒）を設定する関数
    void SetThinkDelay(float seconds)
    {
        m_thinkDelay = seconds;
    }

    // ルールモードを設定する関数
    void SetRuleMode(GameRuleMode mode)
    {
        m_ruleMode = mode;
    }

    // 現在のルールモードを取得する関数
    GameRuleMode GetRuleMode() const
    {
        return m_ruleMode;
    }

    // Alpha-Beta探索の深さを設定する関数
    void SetSearchDepth(int depth)
    {
        m_searchDepth = depth;
    }

    // 探索深さを取得する関数
    int GetSearchDepth() const
    {
        return m_searchDepth;
    }

private:
    // シミュレーション用のコマ情報構造体
    struct SimPiece
    {
        int gridX = 0;                          // 格子X座標
        int gridY = 0;                          // 格子Y座標
        PlayerType owner = PlayerType::Player1; // 所有プレイヤー
        PieceType type = PieceType::Pawn;       // コマ種別
        int face = 1;                           // 現在の出目
        bool isActive = false;                  // 生存フラグ
        bool isFrozen = false;                  // 凍結スキルの影響フラグ
    };

    // シミュレーション用の仮想盤面状態構造体
    struct SimBoard
    {
        std::vector<SimPiece> pieces = {};       // 配置コマ配列
        bool isGameOver = false;                 // 対局終了フラグ
        bool isDraw = false;                     // 引き分けフラグ
        PlayerType winner = PlayerType::Player1; // 勝者プレイヤー

        bool p1Shielded = false; // 1P守護状態
        bool p2Shielded = false; // 2P守護状態

        PlayerType currentTurn = PlayerType::Player2; // 現在の手番
        int remainingSteps = 1;                       // 残り歩数
    };

    // 実際のゲーム盤面からシミュレーション用の仮想盤面を構築する関数
    SimBoard BuildSimBoard(const DiceBattleGame& game) const;

    // 候補手の中からAlpha-Beta探索によって最良の指し手を選出する関数
    MoveOption SelectBestMove(const SimBoard& currentBoard, const std::vector<MoveOption>& validMoves);

    // 最適手を決定して実際のゲームロジックへ反映する内部関数
    bool ExecuteMove(DiceBattleGame& game);

    // Alpha-Beta法による盤面探索の再帰関数
    int AlphaBeta(SimBoard board, int depth, int alpha, int beta, bool isMaximizing);

    // 盤面全体の総合評価値を算出する内部関数
    int EvaluateBoard(const SimBoard& board);

    // オリジナルルールの評価関数
    int EvaluateOriginal(const SimBoard& board);

    // アドバンスルールの評価関数
    int EvaluateAdvance(const SimBoard& board);

    // 王（King）の合法手候補を生成するヘルパー関数
    void GenerateKingMoves(const SimBoard& board, const SimPiece& kingPiece, PlayerType player, bool isTargetShielded,
                           int kingMinY, int kingMaxY, std::vector<MoveOption>& outMoves) const;

    // 一般コマ（Pawn）の合法手候補を生成するヘルパー関数
    void GeneratePawnMoves(const SimBoard& board, const SimPiece& pawnPiece, PlayerType player, bool isTargetShielded,
                           std::vector<MoveOption>& outMoves) const;

    // 候補となる合法手を生成する内部関数
    std::vector<MoveOption> GenerateValidMoves(const SimBoard& board, PlayerType player);

    // 移動先に敵コマが存在する場合の戦闘結果を解決するヘルパー関数
    void ResolveCombat(SimBoard& nextBoard, SimPiece& attacker, SimPiece& defender, PlayerType player) const;

    // 双方の王の生存状況から勝敗・引き分け状態を更新するヘルパー関数
    void UpdateVictoryState(SimBoard& nextBoard) const;

    // 仮想盤面に指し手を適用した後の新状態を返す内部関数
    SimBoard ApplyMove(const SimBoard& board, const MoveOption& move, PlayerType player);

private:
    GameRuleMode m_ruleMode = GameRuleMode::Original;      // 現在のゲームモード
    float m_thinkTimer = 0.0f;                             // 思考ディレイ用経過タイマー
    float m_thinkDelay = AIConstants::DEFAULT_THINK_DELAY; // 思考ウェイト設定値（秒）
    int m_searchDepth = AIConstants::DEFAULT_SEARCH_DEPTH; // アルファベータ探索深さ
    std::mt19937 m_rng{std::random_device{}()};            // 同点候補のランダム選出用乱数生成器
};