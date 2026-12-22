//--------------------------------------------------------------------------------------
// File: DiceBattleAI.h
// 作成者: 福井爽太
// 概要: 3Dサイコロ6面姿勢追跡・反復深化AlphaBeta/置換表/静止探索・TD-Leaf自己学習を行うCPU思考AIクラス
//--------------------------------------------------------------------------------------
#pragma once

#include <array>
#include <chrono>
#include <cstdint>
#include <memory>
#include <random>
#include <string>
#include <unordered_map>
#include <vector>
#include "BehaviorMLP.h"
#include "DiceBattleGame.h"

// ============================================================================
// CPU思考AI定数定義
// ============================================================================
namespace AIConstants
{
    constexpr float DEFAULT_THINK_DELAY = 0.45f;
    constexpr float FAST_BATTLE_THINK_DELAY = 0.0f;
    constexpr float FAST_BATTLE_RESTART_DELAY = 0.02f;
    constexpr int DEFAULT_SEARCH_DEPTH = 7;     // 反復深化の最大先読み深さ（2ターン先の反撃まで見通す）
    constexpr int FAST_BATTLE_SEARCH_DEPTH = 4; // 高速連戦時の先読み深さ
    constexpr int MAX_QUIESCENCE_DEPTH = 4;     // 駒の取り合い・王手延長の最大深さ
    constexpr int NORMAL_TIME_BUDGET_MS = 220;  // 通常対戦の1手あたり思考上限時間（ms）
    constexpr int FAST_TIME_BUDGET_MS = 10;     // 高速連戦の1手あたり思考上限時間（ms）
    constexpr float DEFAULT_SOFTMAX_TEMP = 0.05f;
    constexpr const char* EXPERIENCE_CSV_DIR = "Resources/Data/Matches";
}

enum class GameRuleMode
{
    Original, // 色塗りなし・王殺し特化ルール
    Advance   // 陣地色塗り＋総合スコア判定ルール
};

// ============================================================================
// CPU思考AIクラス
// ============================================================================
class DiceBattleAI
{
public:
    /// @brief 3Dサイコロの6面姿勢を保持し、転がり後の面を計算する構造体
    struct DiceOrientation
    {
        int top = 1;
        int bottom = 6;
        int north = 5;
        int south = 2;
        int east = 3;
        int west = 4;

        static DiceOrientation FromTopFace(int topFace);
        DiceOrientation Rolled(int dx, int dy) const;
    };

    struct MoveOption
    {
        int fromX = 0;
        int fromY = 0;
        int toX = 0;
        int toY = 0;
        int score = 0;
        ActionFeatures features = {};
    };

    struct SimPiece
    {
        int gridX = 0;
        int gridY = 0;
        PlayerType owner = PlayerType::Player1;
        PieceType type = PieceType::Pawn;
        int face = 1;
        DiceOrientation orientation = {};
        bool isActive = false;
        bool isFrozen = false;
    };

    struct SimBoard
    {
        std::array<SimPiece, 10> pieces = {};
        int pieceCount = 0;
        std::array<std::array<TileColor, DiceBattleConstants::DEFAULT_BOARD_WIDTH>,
                   DiceBattleConstants::DEFAULT_BOARD_HEIGHT>
            tiles = {};
        int remainingTurns = DiceBattleConstants::MAX_TURNS;

        bool isGameOver = false;
        bool isDraw = false;
        PlayerType winner = PlayerType::Player1;

        bool isAdvanceMode = false;
        PlayerType currentTurn = PlayerType::Player2;
        int remainingSteps = 1;
        PlayerType firstTurnPlayer = PlayerType::Player1;
    };

    struct FastBattleStats
    {
        int completedMatches = 0;
        int p2Wins = 0;
        int p1Wins = 0;
        int draws = 0;
    };

    struct MatchActionRecord
    {
        PlayerType actor = PlayerType::Player2;
        ActionFeatures features = {};
        float tdSearchValue = 0.5f;
    };

    enum class TTFlag : uint8_t
    {
        Exact = 0,
        LowerBound = 1,
        UpperBound = 2
    };

    struct TTEntry
    {
        uint64_t key = 0;
        int depth = -1;
        int score = 0;
        TTFlag flag = TTFlag::Exact;
        int bestMovePacked = 0;
    };

    /// @brief ルールモード別評価戦略インターフェース
    class IRuleStrategy
    {
    public:
        virtual ~IRuleStrategy() = default;
        virtual bool IsTilePaintingEnabled() const = 0;
        virtual int ScoreTileMoveOrdering(bool isKing, TileColor destColor, TileColor enemyColor) const = 0;
        virtual int EvaluateTerritoryAndScore(const SimBoard& board, float matchProgress) const = 0;
    };

    /// @brief 駒種別の合法手生成・戦闘判定インターフェース
    class IPieceBehavior
    {
    public:
        virtual ~IPieceBehavior() = default;
        virtual void GenerateMoves(const DiceBattleAI& ai, const SimBoard& board, const SimPiece& piece,
                                   PlayerType player, bool extractFeatures,
                                   std::vector<MoveOption>& outMoves) const = 0;
        virtual bool CanDefeat(const SimPiece& attacker, int attackerFutureFace, const SimPiece& defender) const = 0;
        virtual int GetPieceBaseValue(int face) const = 0;
    };

    DiceBattleAI();
    ~DiceBattleAI() = default;

    /// @brief 毎フレームのAI思考・行動実行・決着後学習を更新する
    void Update(DiceBattleGame& game, float dt);

    /// @brief 高速自己対戦（連続学習）モードの有効／無効を切り替える
    void SetAutoFastBattle(bool enable);

    void ToggleAutoFastBattle()
    {
        SetAutoFastBattle(!m_isAutoFastBattle);
    }

    bool IsAutoFastBattle() const
    {
        return m_isAutoFastBattle;
    }

    bool ShouldAutoRestartMatch() const
    {
        return m_isAutoFastBattle && m_readyToRestartMatch;
    }

    const FastBattleStats& GetFastBattleStats() const
    {
        return m_fastBattleStats;
    }

    void SetThinkDelay(float seconds)
    {
        m_thinkDelay = seconds;
    }

    /// @brief ルールモードを切り替え、置換表クリアおよび専用重みキャッシュを再ロードする
    void SetRuleMode(GameRuleMode mode);

    GameRuleMode GetRuleMode() const
    {
        return m_ruleMode;
    }

    void SetSearchDepth(int depth)
    {
        m_searchDepth = depth;
    }

    int GetSearchDepth() const
    {
        return m_searchDepth;
    }

    void SetSoftmaxTemperature(float temp)
    {
        m_softmaxTemp = temp;
    }

    void RegisterPieceBehavior(PieceType type, std::unique_ptr<IPieceBehavior> behavior);
    void RegisterRuleStrategy(GameRuleMode mode, std::unique_ptr<IRuleStrategy> strategy);

    /// @brief 盤面状態を視点プレイヤー基準の277次元特徴ベクトルへ符号化する
    std::array<float, MLPConstants::INPUT_DIM> EncodeBoardSpatialState(const SimBoard& board,
                                                                       PlayerType perspectivePlayer) const;

    /// @brief 指定した手の行動特徴量とイベントラベルを抽出する
    ActionFeatures ExtractActionFeatures(const SimBoard& board, const MoveOption& move, PlayerType player) const;

    const IRuleStrategy& GetActiveRuleStrategy() const;
    const IPieceBehavior& GetPieceBehavior(PieceType type) const;

    static int ComputeSimTotalScore(const SimBoard& board, PlayerType player);
    static int CountSimTiles(const SimBoard& board, PlayerType player);

private:
    void SyncTrackedDiceOrientations(const DiceBattleGame& game);
    void ObserveHumanOpponentMoves(const DiceBattleGame& game);

    SimBoard BuildSimBoard(const DiceBattleGame& game, PlayerType activeTurn) const;
    MoveOption SelectBestMoveForPlayer(const SimBoard& currentBoard, std::vector<MoveOption>& validMoves,
                                       PlayerType player, int depthLimit, float& outSearchWinProb);
    bool ExecuteMoveForPlayer(DiceBattleGame& game, PlayerType player);
    void OnMatchFinished(const DiceBattleGame& game);
    void RecordAndTrainFullMatch(const std::vector<MatchActionRecord>& fullHistory, bool isDraw, PlayerType winner);

    void InitZobrist();
    uint64_t ComputeBoardHash(const SimBoard& board) const;
    bool IsSearchTimedOut();
    int ScoreMoveForOrdering(const SimBoard& board, const MoveOption& move, PlayerType player,
                             int ttBestMovePacked) const;
    void OrderMoves(const SimBoard& board, std::vector<MoveOption>& moves, PlayerType player,
                    int ttBestMovePacked) const;

    int AlphaBeta(const SimBoard& board, int depth, int alpha, int beta, bool isMaximizing, int ply);
    int QuiescenceSearch(const SimBoard& board, int qDepth, int alpha, int beta, bool isMaximizing);
    int EvaluateBoard(const SimBoard& board) const;

    std::vector<MoveOption> GenerateValidMoves(const SimBoard& board, PlayerType player, bool extractFeatures) const;
    std::vector<MoveOption> GenerateTacticalMoves(const SimBoard& board, PlayerType player) const;
    void ResolveCombat(SimBoard& nextBoard, SimPiece& attacker, SimPiece& defender) const;
    void UpdateVictoryState(SimBoard& nextBoard) const;
    SimBoard ApplyMove(const SimBoard& board, const MoveOption& move, PlayerType player) const;

    static int MakeCoordKey(int x, int y)
    {
        return (y << 8) | (x & 0xFF);
    }

    static int PackMove(const MoveOption& m)
    {
        return (m.fromX & 0xF) | ((m.fromY & 0xF) << 4) | ((m.toX & 0xF) << 8) | ((m.toY & 0xF) << 12);
    }

private:
    GameRuleMode m_ruleMode = GameRuleMode::Original;
    float m_thinkTimer = 0.0f;
    float m_thinkDelay = AIConstants::DEFAULT_THINK_DELAY;
    int m_searchDepth = AIConstants::DEFAULT_SEARCH_DEPTH;
    float m_softmaxTemp = AIConstants::DEFAULT_SOFTMAX_TEMP;

    bool m_isAutoFastBattle = false;
    bool m_readyToRestartMatch = false;
    float m_restartTimer = 0.0f;
    FastBattleStats m_fastBattleStats = {};

    std::unordered_map<GameRuleMode, std::unique_ptr<IRuleStrategy>> m_ruleStrategies = {};
    std::unordered_map<PieceType, std::unique_ptr<IPieceBehavior>> m_pieceBehaviors = {};

    std::unordered_map<int, DiceOrientation> m_trackedOrientations = {};

    BehaviorMLP m_mlp = {};
    std::vector<MatchActionRecord> m_fullMatchHistory = {};
    bool m_hasLearnedThisMatch = false;

    SimBoard m_lastObservedBoard = {};
    bool m_hasObservedBoard = false;

    // ゾブリストハッシュ置換表＆反復深化タイマー
    static constexpr size_t TT_SIZE = 1 << 16; // 65536エントリ
    static constexpr size_t TT_MASK = TT_SIZE - 1;
    std::vector<TTEntry> m_tt = {};
    uint64_t m_zobristTile[8][9][3] = {};
    uint64_t m_zobristPiece[2][2][8][9][8] = {};
    uint64_t m_zobristTurn[2] = {};
    uint64_t m_zobristSteps[8] = {};

    std::chrono::steady_clock::time_point m_searchDeadline = {};
    int m_searchNodes = 0;
    bool m_searchAborted = false;

    std::mt19937 m_rng{std::random_device{}()};
};