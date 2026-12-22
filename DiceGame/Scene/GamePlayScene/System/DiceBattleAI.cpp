//--------------------------------------------------------------------------------------
// File: DiceBattleAI.cpp
// 作成者: 福井爽太
// 概要: 3Dサイコロ6面姿勢追跡・反復深化AlphaBeta/置換表/静止探索・モード別TD-Leaf自己学習を行うCPU思考AI実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "DiceBattleAI.h"
#include <algorithm>
#include <cmath>
#include <numeric>
#include "DiceBattleGame.h"

namespace
{
    constexpr int SCORE_INF = 1000000;
    constexpr int SCORE_WIN = 200000;
    constexpr int SCORE_LOSE = -200000;
    constexpr int MIN_DICE_FACE = 1;
    constexpr int MAX_DICE_FACE = 6;
    constexpr int KING_FACE_VALUE = 7;
    constexpr int BASE_KING_ALLOWED_ROWS = 2;
    constexpr int INITIAL_PIECES_PER_PLAYER = 5;
    constexpr int DEFAULT_TURN_STEPS = 2;
    constexpr int CARDINAL_DIR_COUNT = 4;

    constexpr int BOARD_W = DiceBattleConstants::DEFAULT_BOARD_WIDTH;  // 9
    constexpr int BOARD_H = DiceBattleConstants::DEFAULT_BOARD_HEIGHT; // 8

    constexpr std::array<int, CARDINAL_DIR_COUNT> DIR_X = {0, 0, -1, 1};
    constexpr std::array<int, CARDINAL_DIR_COUNT> DIR_Y = {1, -1, 0, 0};

    PlayerType GetOpponent(PlayerType player)
    {
        return (player == PlayerType::Player1) ? PlayerType::Player2 : PlayerType::Player1;
    }

    int PlayerIndex(PlayerType player)
    {
        return (player == PlayerType::Player1) ? 0 : 1;
    }

    TileColor PlayerToTileColor(PlayerType player)
    {
        return (player == PlayerType::Player1) ? TileColor::Player1 : TileColor::Player2;
    }

    // ルールモードに応じた経験データ・重みキャッシュ保存ディレクトリを返す
    std::string GetModeExperienceDir(GameRuleMode mode)
    {
        return (mode == GameRuleMode::Advance) ? (std::string(AIConstants::EXPERIENCE_CSV_DIR) + "/Advance")
                                               : (std::string(AIConstants::EXPERIENCE_CSV_DIR) + "/Original");
    }

    // 歩兵が指定座標へ最短マンハッタン距離で進んだ際、最終到達時に出目「1」を作れる軌道か判定
    bool CanAlignOneToTarget(const DiceBattleAI::DiceOrientation& orient, int fromX, int fromY, int targetX,
                             int targetY)
    {
        const int dx = targetX - fromX;
        const int dy = targetY - fromY;
        const int dist = std::abs(dx) + std::abs(dy);
        if (dist <= 0)
        {
            return false;
        }

        if (dist == 1)
        {
            return orient.Rolled(dx, dy).top == MIN_DICE_FACE;
        }

        auto testRoute = [&](bool xFirst) -> bool
        {
            DiceBattleAI::DiceOrientation cur = orient;
            int cx = fromX;
            int cy = fromY;
            if (xFirst)
            {
                const int stepX = (dx > 0) ? 1 : -1;
                while (cx != targetX)
                {
                    cur = cur.Rolled(stepX, 0);
                    cx += stepX;
                }
                const int stepY = (dy > 0) ? 1 : -1;
                while (cy != targetY)
                {
                    cur = cur.Rolled(0, stepY);
                    cy += stepY;
                }
            }
            else
            {
                const int stepY = (dy > 0) ? 1 : -1;
                while (cy != targetY)
                {
                    cur = cur.Rolled(0, stepY);
                    cy += stepY;
                }
                const int stepX = (dx > 0) ? 1 : -1;
                while (cx != targetX)
                {
                    cur = cur.Rolled(stepX, 0);
                    cx += stepX;
                }
            }
            return cur.top == MIN_DICE_FACE;
        };

        return testRoute(true) || testRoute(false);
    }

    float SearchScoreToWinProb(int playerOrientedScore)
    {
        const float clamped = static_cast<float>(std::clamp(playerOrientedScore, -35000, 35000));
        return 1.0f / (1.0f + std::exp(-clamped / 6500.0f));
    }

    // =========================================================================
    // オリジナルモード戦略：色塗り完全ゼロ・100%王殺し＆歩兵殲滅特化
    // =========================================================================
    class OriginalRuleStrategy final : public DiceBattleAI::IRuleStrategy
    {
    public:
        bool IsTilePaintingEnabled() const override
        {
            return false;
        }

        int ScoreTileMoveOrdering(bool, TileColor, TileColor) const override
        {
            return 0;
        }

        int EvaluateTerritoryAndScore(const DiceBattleAI::SimBoard&, float) const override
        {
            return 0;
        }
    };

    // =========================================================================
    // アドバンスモード戦略：王殺し ＋ 陣地色塗り＆キル総合スコア判定
    // =========================================================================
    class AdvanceRuleStrategy final : public DiceBattleAI::IRuleStrategy
    {
    public:
        bool IsTilePaintingEnabled() const override
        {
            return true;
        }

        int ScoreTileMoveOrdering(bool isKing, TileColor destColor, TileColor enemyColor) const override
        {
            if (destColor == enemyColor)
            {
                return isKing ? 3000 : 8500;
            }
            if (destColor == TileColor::None)
            {
                return isKing ? 1500 : 4000;
            }
            return 0;
        }

        int EvaluateTerritoryAndScore(const DiceBattleAI::SimBoard& board, float matchProgress) const override
        {
            const int p2TotalScore = DiceBattleAI::ComputeSimTotalScore(board, PlayerType::Player2);
            const int p1TotalScore = DiceBattleAI::ComputeSimTotalScore(board, PlayerType::Player1);
            const int scoreDiff = p2TotalScore - p1TotalScore;

            // 序盤は王攻めを優先し、30ターン終盤に近づくほど確定スコア差の重みを引き上げる
            const float scoreWeight = 110.0f + 560.0f * (matchProgress * matchProgress * matchProgress);
            return static_cast<int>(scoreDiff * scoreWeight);
        }
    };

    class KingBehavior final : public DiceBattleAI::IPieceBehavior
    {
    public:
        void GenerateMoves(const DiceBattleAI& ai, const DiceBattleAI::SimBoard& board,
                           const DiceBattleAI::SimPiece& kingPiece, PlayerType player, bool extractFeatures,
                           std::vector<DiceBattleAI::MoveOption>& outMoves) const override
        {
            int inactiveCount = 0;
            for (int i = 0; i < board.pieceCount; ++i)
            {
                inactiveCount += (!board.pieces[i].isActive) ? 1 : 0;
            }
            const int allowedRows = (std::min)(BOARD_H, BASE_KING_ALLOWED_ROWS + inactiveCount);

            const int minY = (player == PlayerType::Player1) ? (std::max)(0, BOARD_H - allowedRows) : 0;
            const int maxY = (player == PlayerType::Player1) ? (BOARD_H - 1) : (std::min)(BOARD_H - 1, allowedRows - 1);

            for (int i = 0; i < CARDINAL_DIR_COUNT; ++i)
            {
                const int nx = kingPiece.gridX + DIR_X[i];
                const int ny = kingPiece.gridY + DIR_Y[i];

                if (nx < 0 || nx >= BOARD_W || ny < minY || ny > maxY)
                {
                    continue;
                }

                bool occupiedByAlly = false;
                for (int p = 0; p < board.pieceCount; ++p)
                {
                    if (board.pieces[p].isActive && board.pieces[p].gridX == nx && board.pieces[p].gridY == ny &&
                        board.pieces[p].owner == player)
                    {
                        occupiedByAlly = true;
                        break;
                    }
                }
                if (occupiedByAlly)
                {
                    continue;
                }

                DiceBattleAI::MoveOption opt = {kingPiece.gridX, kingPiece.gridY, nx, ny, 0, {}};
                if (extractFeatures)
                {
                    opt.features = ai.ExtractActionFeatures(board, opt, player);
                }
                outMoves.push_back(std::move(opt));
            }
        }

        bool CanDefeat(const DiceBattleAI::SimPiece&, int, const DiceBattleAI::SimPiece& defender) const override
        {
            return (defender.type == PieceType::King) || (defender.face != MIN_DICE_FACE);
        }

        int GetPieceBaseValue(int) const override
        {
            return 0;
        }
    };

    class PawnBehavior final : public DiceBattleAI::IPieceBehavior
    {
    public:
        void GenerateMoves(const DiceBattleAI& ai, const DiceBattleAI::SimBoard& board,
                           const DiceBattleAI::SimPiece& pawnPiece, PlayerType player, bool extractFeatures,
                           std::vector<DiceBattleAI::MoveOption>& outMoves) const override
        {
            for (int i = 0; i < CARDINAL_DIR_COUNT; ++i)
            {
                const int targetX = pawnPiece.gridX + DIR_X[i];
                const int targetY = pawnPiece.gridY + DIR_Y[i];

                if (targetX < 0 || targetX >= BOARD_W || targetY < 0 || targetY >= BOARD_H)
                {
                    continue;
                }

                bool occupiedByAlly = false;
                for (int p = 0; p < board.pieceCount; ++p)
                {
                    if (board.pieces[p].isActive && board.pieces[p].gridX == targetX &&
                        board.pieces[p].gridY == targetY && board.pieces[p].owner == player)
                    {
                        occupiedByAlly = true;
                        break;
                    }
                }
                if (occupiedByAlly)
                {
                    continue;
                }

                DiceBattleAI::MoveOption opt = {pawnPiece.gridX, pawnPiece.gridY, targetX, targetY, 0, {}};
                if (extractFeatures)
                {
                    opt.features = ai.ExtractActionFeatures(board, opt, player);
                }
                outMoves.push_back(std::move(opt));
            }
        }

        bool CanDefeat(const DiceBattleAI::SimPiece&, int attackerFutureFace,
                       const DiceBattleAI::SimPiece& defender) const override
        {
            return (defender.type == PieceType::King) ? (attackerFutureFace == MIN_DICE_FACE)
                                                      : (attackerFutureFace >= defender.face);
        }

        int GetPieceBaseValue(int) const override
        {
            return 0;
        }
    };
}

// =============================================================================
// 3Dサイコロ6面姿勢計算
// =============================================================================
DiceBattleAI::DiceOrientation DiceBattleAI::DiceOrientation::FromTopFace(int topFace)
{
    switch (std::clamp(topFace, MIN_DICE_FACE, MAX_DICE_FACE))
    {
        case 1:
            return {1, 6, 5, 2, 3, 4};
        case 2:
            return {2, 5, 1, 6, 3, 4};
        case 3:
            return {3, 4, 5, 2, 6, 1};
        case 4:
            return {4, 3, 5, 2, 1, 6};
        case 5:
            return {5, 2, 6, 1, 3, 4};
        case 6:
            return {6, 1, 2, 5, 3, 4};
        default:
            return {1, 6, 5, 2, 3, 4};
    }
}

DiceBattleAI::DiceOrientation DiceBattleAI::DiceOrientation::Rolled(int dx, int dy) const
{
    DiceOrientation next = *this;
    if (dx > 0)
    {
        next.top = east;
        next.west = top;
        next.bottom = west;
        next.east = bottom;
    }
    else if (dx < 0)
    {
        next.top = west;
        next.east = top;
        next.bottom = east;
        next.west = bottom;
    }
    else if (dy > 0)
    {
        next.top = north;
        next.south = top;
        next.bottom = south;
        next.north = bottom;
    }
    else if (dy < 0)
    {
        next.top = south;
        next.north = top;
        next.bottom = north;
        next.south = bottom;
    }
    return next;
}

// =============================================================================
// 共通盤面集計ヘルパー
// =============================================================================
int DiceBattleAI::CountSimTiles(const SimBoard& board, PlayerType player)
{
    if (!board.isAdvanceMode)
    {
        return 0;
    }
    const TileColor target = PlayerToTileColor(player);
    int count = 0;
    for (int y = 0; y < BOARD_H; ++y)
    {
        for (int x = 0; x < BOARD_W; ++x)
        {
            if (board.tiles[y][x] == target)
            {
                count++;
            }
        }
    }
    return count;
}

int DiceBattleAI::ComputeSimTotalScore(const SimBoard& board, PlayerType player)
{
    const int tiles = CountSimTiles(board, player);
    const PlayerType enemy = GetOpponent(player);
    int enemyActiveCount = 0;
    for (int i = 0; i < board.pieceCount; ++i)
    {
        if (board.pieces[i].isActive && board.pieces[i].owner == enemy)
        {
            enemyActiveCount++;
        }
    }
    const int kills = (std::max)(0, INITIAL_PIECES_PER_PLAYER - enemyActiveCount);
    return tiles * DiceBattleConstants::POINTS_PER_TILE + kills * DiceBattleConstants::POINTS_PER_KILL;
}

// =============================================================================
// DiceBattleAI 本体実装
// =============================================================================
DiceBattleAI::DiceBattleAI()
{
    RegisterRuleStrategy(GameRuleMode::Original, std::make_unique<OriginalRuleStrategy>());
    RegisterRuleStrategy(GameRuleMode::Advance, std::make_unique<AdvanceRuleStrategy>());

    RegisterPieceBehavior(PieceType::King, std::make_unique<KingBehavior>());
    RegisterPieceBehavior(PieceType::Pawn, std::make_unique<PawnBehavior>());

    InitZobrist();
    m_tt.resize(TT_SIZE);

    // 初期モード（Original）専用の経験データ・重みキャッシュをロード
    m_mlp.LoadFastOrTrainFromDirectory(GetModeExperienceDir(m_ruleMode), 10, 0.015f);
}

void DiceBattleAI::InitZobrist()
{
    std::mt19937_64 rng64(0x5A1B2C3D4E5F6789ULL);
    for (int y = 0; y < BOARD_H; ++y)
    {
        for (int x = 0; x < BOARD_W; ++x)
        {
            for (int c = 0; c < 3; ++c)
            {
                m_zobristTile[y][x][c] = rng64();
            }
        }
    }
    for (int owner = 0; owner < 2; ++owner)
    {
        for (int type = 0; type < 2; ++type)
        {
            for (int y = 0; y < BOARD_H; ++y)
            {
                for (int x = 0; x < BOARD_W; ++x)
                {
                    for (int face = 0; face < 8; ++face)
                    {
                        m_zobristPiece[owner][type][y][x][face] = rng64();
                    }
                }
            }
        }
    }
    m_zobristTurn[0] = rng64();
    m_zobristTurn[1] = rng64();
    for (int s = 0; s < 8; ++s)
    {
        m_zobristSteps[s] = rng64();
    }
}

uint64_t DiceBattleAI::ComputeBoardHash(const SimBoard& board) const
{
    uint64_t h = m_zobristTurn[PlayerIndex(board.currentTurn)];
    h ^= m_zobristSteps[std::clamp(board.remainingSteps, 0, 7)];

    if (board.isAdvanceMode)
    {
        for (int y = 0; y < BOARD_H; ++y)
        {
            for (int x = 0; x < BOARD_W; ++x)
            {
                const int c =
                    (board.tiles[y][x] == TileColor::Player1) ? 1 : ((board.tiles[y][x] == TileColor::Player2) ? 2 : 0);
                h ^= m_zobristTile[y][x][c];
            }
        }
    }

    for (int i = 0; i < board.pieceCount; ++i)
    {
        const auto& p = board.pieces[i];
        if (!p.isActive)
        {
            continue;
        }
        const int o = PlayerIndex(p.owner);
        const int t = (p.type == PieceType::King) ? 1 : 0;
        const int f = std::clamp(p.face, 0, 7);
        h ^= m_zobristPiece[o][t][p.gridY][p.gridX][f];
    }
    return h;
}

bool DiceBattleAI::IsSearchTimedOut()
{
    if (m_searchAborted)
    {
        return true;
    }
    if ((++m_searchNodes & 63) == 0)
    {
        if (std::chrono::steady_clock::now() >= m_searchDeadline)
        {
            m_searchAborted = true;
            return true;
        }
    }
    return false;
}

void DiceBattleAI::RegisterPieceBehavior(PieceType type, std::unique_ptr<IPieceBehavior> behavior)
{
    m_pieceBehaviors[type] = std::move(behavior);
}

void DiceBattleAI::RegisterRuleStrategy(GameRuleMode mode, std::unique_ptr<IRuleStrategy> strategy)
{
    m_ruleStrategies[mode] = std::move(strategy);
}

void DiceBattleAI::SetRuleMode(GameRuleMode mode)
{
    if (m_ruleMode != mode)
    {
        m_ruleMode = mode;
        std::fill(m_tt.begin(), m_tt.end(), TTEntry{});
        m_mlp.LoadFastOrTrainFromDirectory(GetModeExperienceDir(m_ruleMode), 10, 0.015f);
    }
}

void DiceBattleAI::SetAutoFastBattle(bool enable)
{
    m_isAutoFastBattle = enable;
    m_readyToRestartMatch = false;
    m_thinkTimer = 0.0f;
    m_restartTimer = 0.0f;
}

const DiceBattleAI::IRuleStrategy& DiceBattleAI::GetActiveRuleStrategy() const
{
    return *m_ruleStrategies.at(m_ruleMode);
}

const DiceBattleAI::IPieceBehavior& DiceBattleAI::GetPieceBehavior(PieceType type) const
{
    return *m_pieceBehaviors.at(type);
}

void DiceBattleAI::SyncTrackedDiceOrientations(const DiceBattleGame& game)
{
    if (game.IsAnyPieceMoving())
    {
        return;
    }

    std::unordered_map<int, DiceOrientation> updated;
    for (const auto& piece : game.GetPieces())
    {
        if (!piece.isActive || piece.type != PieceType::Pawn)
        {
            continue;
        }

        const int actualTop = game.GetPieceTopFace(&piece);
        const int key = MakeCoordKey(piece.gridX, piece.gridY);

        auto it = m_trackedOrientations.find(key);
        if (it != m_trackedOrientations.end() && it->second.top == actualTop)
        {
            updated[key] = it->second;
        }
        else
        {
            bool foundRolled = false;
            for (int d = 0; d < CARDINAL_DIR_COUNT; ++d)
            {
                const int prevX = piece.gridX - DIR_X[d];
                const int prevY = piece.gridY - DIR_Y[d];
                const int prevKey = MakeCoordKey(prevX, prevY);
                auto prevIt = m_trackedOrientations.find(prevKey);
                if (prevIt != m_trackedOrientations.end())
                {
                    const DiceOrientation rolled = prevIt->second.Rolled(DIR_X[d], DIR_Y[d]);
                    if (rolled.top == actualTop)
                    {
                        updated[key] = rolled;
                        foundRolled = true;
                        break;
                    }
                }
            }

            if (!foundRolled)
            {
                updated[key] = DiceOrientation::FromTopFace(actualTop);
            }
        }
    }

    m_trackedOrientations = std::move(updated);
}

// =============================================================================
// 277次元盤面状態エンコーダ（全72マス・全10駒6面姿勢・30ターン進行度・スコア・モードフラグ）
// =============================================================================
std::array<float, MLPConstants::INPUT_DIM> DiceBattleAI::EncodeBoardSpatialState(const SimBoard& board,
                                                                                 PlayerType perspectivePlayer) const
{
    std::array<float, MLPConstants::INPUT_DIM> vec = {};
    int idx = 0;

    const PlayerType enemy = GetOpponent(perspectivePlayer);
    const TileColor myTile = PlayerToTileColor(perspectivePlayer);
    const TileColor enemyTile = PlayerToTileColor(enemy);
    const bool flipY = (perspectivePlayer == PlayerType::Player1);

    constexpr float maxX = static_cast<float>(BOARD_W - 1);
    constexpr float maxY = static_cast<float>(BOARD_H - 1);
    constexpr float totalTiles = static_cast<float>(BOARD_W * BOARD_H);

    for (int y = 0; y < BOARD_H; ++y)
    {
        const int normY = flipY ? (BOARD_H - 1 - y) : y;
        for (int x = 0; x < BOARD_W; ++x)
        {
            const TileColor c = board.isAdvanceMode ? board.tiles[normY][x] : TileColor::None;
            vec[idx++] = (c == myTile) ? 1.0f : 0.0f;
            vec[idx++] = (c == enemyTile) ? 1.0f : 0.0f;
            vec[idx++] = (c == TileColor::None) ? 1.0f : 0.0f;
        }
    }

    auto encodeSidePieces = [&](PlayerType side)
    {
        const SimPiece* king = nullptr;
        const SimPiece* pawns[4] = {nullptr, nullptr, nullptr, nullptr};
        int pawnIdx = 0;

        for (int i = 0; i < board.pieceCount; ++i)
        {
            const auto& p = board.pieces[i];
            if (p.owner != side)
            {
                continue;
            }
            if (p.type == PieceType::King)
            {
                king = &p;
            }
            else if (pawnIdx < 4)
            {
                pawns[pawnIdx++] = &p;
            }
        }

        if (king && king->isActive)
        {
            const int normY = flipY ? (BOARD_H - 1 - king->gridY) : king->gridY;
            vec[idx++] = 1.0f;
            vec[idx++] = static_cast<float>(king->gridX) / maxX;
            vec[idx++] = static_cast<float>(normY) / maxY;
        }
        else
        {
            idx += 3;
        }

        for (int i = 0; i < 4; ++i)
        {
            const SimPiece* p = pawns[i];
            if (p && p->isActive)
            {
                const int normY = flipY ? (BOARD_H - 1 - p->gridY) : p->gridY;

                bool canRollOne = false;
                int bestNextFace = 1;
                for (int d = 0; d < CARDINAL_DIR_COUNT; ++d)
                {
                    const int nextFace = p->orientation.Rolled(DIR_X[d], DIR_Y[d]).top;
                    if (nextFace == MIN_DICE_FACE)
                    {
                        canRollOne = true;
                    }
                    bestNextFace = (std::max)(bestNextFace, nextFace);
                }

                vec[idx++] = 1.0f;
                vec[idx++] = static_cast<float>(p->gridX) / maxX;
                vec[idx++] = static_cast<float>(normY) / maxY;
                vec[idx++] = static_cast<float>(p->face) / 6.0f;
                vec[idx++] = canRollOne ? 1.0f : 0.0f;
                vec[idx++] = static_cast<float>(bestNextFace) / 6.0f;
            }
            else
            {
                idx += 6;
            }
        }
    };

    encodeSidePieces(perspectivePlayer);
    encodeSidePieces(enemy);

    const int myScore = ComputeSimTotalScore(board, perspectivePlayer);
    const int enemyScore = ComputeSimTotalScore(board, enemy);
    const int myTiles = CountSimTiles(board, perspectivePlayer);
    const int enemyTiles = CountSimTiles(board, enemy);

    vec[idx++] = std::clamp(
        static_cast<float>(board.remainingTurns) / static_cast<float>(DiceBattleConstants::MAX_TURNS), 0.0f, 1.0f);
    vec[idx++] = std::clamp(0.5f + static_cast<float>(myScore - enemyScore) / 50.0f, 0.0f, 1.0f);
    vec[idx++] = static_cast<float>(myTiles) / totalTiles;
    vec[idx++] = static_cast<float>(enemyTiles) / totalTiles;
    vec[idx++] = static_cast<float>(board.remainingSteps) / static_cast<float>(DiceBattleConstants::MAX_STEP_VALUE);
    vec[idx++] = (board.currentTurn == perspectivePlayer) ? 1.0f : 0.0f;
    vec[idx++] = board.isAdvanceMode ? 1.0f : 0.0f;

    return vec;
}

void DiceBattleAI::RecordAndTrainFullMatch(const std::vector<MatchActionRecord>& fullHistory, bool isDraw,
                                           PlayerType winner)
{
    if (fullHistory.empty())
    {
        return;
    }

    const std::string outcomeTag = isDraw ? "DRAW" : ((winner == PlayerType::Player2) ? "P2_WIN" : "P1_WIN");
    const bool endedByKingKill = (!isDraw && fullHistory.back().features.eventSummary == "KILL_KING");

    std::vector<TrainingSample> samples;
    samples.reserve(fullHistory.size());

    const size_t totalSteps = fullHistory.size();
    for (size_t i = 0; i < totalSteps; ++i)
    {
        const auto& rec = fullHistory[i];
        const auto& feat = rec.features;

        const bool actorWon = (!isDraw && rec.actor == winner);
        const float winReward = endedByKingKill ? 0.99f : 0.78f;
        const float loseReward = endedByKingKill ? 0.01f : 0.22f;
        const float finalOutcome = isDraw ? 0.50f : (actorWon ? winReward : loseReward);

        const float progress = static_cast<float>(i + 1) / static_cast<float>(totalSteps);
        const float outcomeWeight = 0.35f + 0.55f * progress;
        const float target =
            std::clamp(rec.tdSearchValue * (1.0f - outcomeWeight) + finalOutcome * outcomeWeight, 0.01f, 0.99f);

        TrainingSample sample;
        sample.input = feat.ToVector();
        sample.targetScore = target;
        sample.playerTag = (rec.actor == PlayerType::Player1) ? "P1" : "P2";
        sample.pieceName = feat.pieceName;
        sample.moveText = feat.moveText;
        sample.eventSummary = feat.eventSummary;
        samples.push_back(std::move(sample));
    }

    const std::string modeDir = GetModeExperienceDir(m_ruleMode);
    m_mlp.SaveMatchCSV(modeDir, outcomeTag, samples);
    m_mlp.TrainWithExperienceReplay(samples, 8);
}

void DiceBattleAI::ObserveHumanOpponentMoves(const DiceBattleGame& game)
{
    if (game.IsAnyPieceMoving() || game.IsWaitingForRoll())
    {
        return;
    }

    const SimBoard currentBoard = BuildSimBoard(game, game.GetCurrentTurn());

    if (!m_hasObservedBoard)
    {
        m_lastObservedBoard = currentBoard;
        m_hasObservedBoard = true;
        return;
    }

    int fromX = -1, fromY = -1, toX = -1, toY = -1;
    PieceType movedType = PieceType::Pawn;

    for (int i = 0; i < m_lastObservedBoard.pieceCount; ++i)
    {
        const auto& prevP = m_lastObservedBoard.pieces[i];
        if (!prevP.isActive || prevP.owner != PlayerType::Player1)
        {
            continue;
        }
        bool stillAtSamePos = false;
        for (int j = 0; j < currentBoard.pieceCount; ++j)
        {
            const auto& curP = currentBoard.pieces[j];
            if (curP.isActive && curP.owner == PlayerType::Player1 && curP.type == prevP.type &&
                curP.gridX == prevP.gridX && curP.gridY == prevP.gridY)
            {
                stillAtSamePos = true;
                break;
            }
        }
        if (!stillAtSamePos)
        {
            fromX = prevP.gridX;
            fromY = prevP.gridY;
            movedType = prevP.type;
            break;
        }
    }

    if (fromX >= 0)
    {
        for (int j = 0; j < currentBoard.pieceCount; ++j)
        {
            const auto& curP = currentBoard.pieces[j];
            if (!curP.isActive || curP.owner != PlayerType::Player1 || curP.type != movedType)
            {
                continue;
            }
            bool existedBefore = false;
            for (int i = 0; i < m_lastObservedBoard.pieceCount; ++i)
            {
                const auto& prevP = m_lastObservedBoard.pieces[i];
                if (prevP.isActive && prevP.owner == PlayerType::Player1 && prevP.type == curP.type &&
                    prevP.gridX == curP.gridX && prevP.gridY == curP.gridY)
                {
                    existedBefore = true;
                    break;
                }
            }
            if (!existedBefore)
            {
                toX = curP.gridX;
                toY = curP.gridY;
                break;
            }
        }

        if (toX < 0)
        {
            for (int i = 0; i < m_lastObservedBoard.pieceCount; ++i)
            {
                const auto& prevEnemy = m_lastObservedBoard.pieces[i];
                if (prevEnemy.isActive && prevEnemy.owner == PlayerType::Player2 &&
                    std::abs(prevEnemy.gridX - fromX) + std::abs(prevEnemy.gridY - fromY) == 1)
                {
                    bool stillExists = false;
                    for (int j = 0; j < currentBoard.pieceCount; ++j)
                    {
                        const auto& curP = currentBoard.pieces[j];
                        if (curP.isActive && curP.owner == PlayerType::Player2 && curP.gridX == prevEnemy.gridX &&
                            curP.gridY == prevEnemy.gridY)
                        {
                            stillExists = true;
                            break;
                        }
                    }
                    if (!stillExists)
                    {
                        toX = prevEnemy.gridX;
                        toY = prevEnemy.gridY;
                        break;
                    }
                }
            }
        }

        if (toX >= 0)
        {
            MoveOption p1Move = {fromX, fromY, toX, toY, 0, {}};
            const ActionFeatures p1Feat = ExtractActionFeatures(m_lastObservedBoard, p1Move, PlayerType::Player1);
            const SimBoard afterP1 = ApplyMove(m_lastObservedBoard, p1Move, PlayerType::Player1);
            const int evalAfter = -EvaluateBoard(afterP1);
            m_fullMatchHistory.push_back({PlayerType::Player1, p1Feat, SearchScoreToWinProb(evalAfter)});
        }
    }

    m_lastObservedBoard = currentBoard;
}

void DiceBattleAI::Update(DiceBattleGame& game, float dt)
{
    // ゲーム本体のモード状態（Original / Advance）とAI戦略・重みキャッシュを自動同期
    const GameRuleMode gameMode = game.IsAdvanceMode() ? GameRuleMode::Advance : GameRuleMode::Original;
    if (m_ruleMode != gameMode)
    {
        SetRuleMode(gameMode);
    }

    SyncTrackedDiceOrientations(game);

    if (game.IsGameOver())
    {
        if (!m_hasLearnedThisMatch && !m_fullMatchHistory.empty())
        {
            OnMatchFinished(game);
            m_hasLearnedThisMatch = true;

            if (m_isAutoFastBattle)
            {
                m_fastBattleStats.completedMatches++;
                if (game.IsDraw())
                {
                    m_fastBattleStats.draws++;
                }
                else if (game.GetWinner() == PlayerType::Player2)
                {
                    m_fastBattleStats.p2Wins++;
                }
                else
                {
                    m_fastBattleStats.p1Wins++;
                }
            }
        }

        m_thinkTimer = 0.0f;
        m_hasObservedBoard = false;

        if (m_isAutoFastBattle)
        {
            m_restartTimer += dt;
            if (m_restartTimer >= AIConstants::FAST_BATTLE_RESTART_DELAY)
            {
                m_readyToRestartMatch = true;
            }
        }
        return;
    }

    if (m_hasLearnedThisMatch || m_readyToRestartMatch)
    {
        m_fullMatchHistory.clear();
        m_trackedOrientations.clear();
        m_hasLearnedThisMatch = false;
        m_readyToRestartMatch = false;
        m_restartTimer = 0.0f;
        m_hasObservedBoard = false;
        SyncTrackedDiceOrientations(game);
    }

    const PlayerType currentTurn = game.GetCurrentTurn();

    if (!m_isAutoFastBattle)
    {
        ObserveHumanOpponentMoves(game);

        if (currentTurn != PlayerType::Player2 || game.IsWaitingForRoll() || game.IsAnyPieceMoving())
        {
            m_thinkTimer = (currentTurn != PlayerType::Player2) ? 0.0f : m_thinkTimer;
            return;
        }
    }
    else
    {
        if (game.IsAnyPieceMoving())
        {
            return;
        }
        if (game.IsWaitingForRoll())
        {
            game.StartTurn();
            return;
        }
    }

    const float activeDelay = m_isAutoFastBattle ? AIConstants::FAST_BATTLE_THINK_DELAY : m_thinkDelay;
    m_thinkTimer += dt;
    if (m_thinkTimer < activeDelay)
    {
        return;
    }
    m_thinkTimer = 0.0f;

    if (game.GetRemainingSteps() <= 0)
    {
        game.StartTurn();
        return;
    }

    if (ExecuteMoveForPlayer(game, currentTurn))
    {
        SyncTrackedDiceOrientations(game);
        m_lastObservedBoard = BuildSimBoard(game, game.GetCurrentTurn());
        m_hasObservedBoard = true;
    }
    else
    {
        game.ForceEndTurn();
    }
}

void DiceBattleAI::OnMatchFinished(const DiceBattleGame& game)
{
    RecordAndTrainFullMatch(m_fullMatchHistory, game.IsDraw(), game.GetWinner());
    m_mlp.SaveWeightsCache(GetModeExperienceDir(m_ruleMode));
}

ActionFeatures DiceBattleAI::ExtractActionFeatures(const SimBoard& board, const MoveOption& move,
                                                   PlayerType player) const
{
    ActionFeatures f;
    const PlayerType enemy = GetOpponent(player);

    const SimBoard afterBoard = ApplyMove(board, move, player);
    f.spatialState = EncodeBoardSpatialState(afterBoard, player);

    const SimPiece* mover = nullptr;
    const SimPiece* defender = nullptr;
    for (int i = 0; i < board.pieceCount; ++i)
    {
        const auto& p = board.pieces[i];
        if (!p.isActive)
        {
            continue;
        }
        if (p.owner == player && p.gridX == move.fromX && p.gridY == move.fromY)
        {
            mover = &p;
        }
        else if (p.owner == enemy && p.gridX == move.toX && p.gridY == move.toY)
        {
            defender = &p;
        }
    }

    const int futureFace = (mover && mover->type == PieceType::Pawn)
                               ? mover->orientation.Rolled(move.toX - move.fromX, move.toY - move.fromY).top
                               : (mover ? mover->face : MIN_DICE_FACE);

    f.playerTag = (player == PlayerType::Player1) ? "P1" : "P2";
    f.pieceName = (mover && mover->type == PieceType::King) ? "King" : "Pawn";
    f.moveText = "(" + std::to_string(move.fromX) + ":" + std::to_string(move.fromY) + ")->(" +
                 std::to_string(move.toX) + ":" + std::to_string(move.toY) + ")";

    if (defender && mover)
    {
        const bool enemyDefeated = GetPieceBehavior(mover->type).CanDefeat(*mover, futureFace, *defender);
        if (enemyDefeated)
        {
            f.captureValue = (defender->type == PieceType::King) ? 1.0f : 0.85f;
            f.pieceSurvival = (mover->type == PieceType::King && defender->type == PieceType::King) ? 0.0f : 0.95f;
            f.eventSummary = (defender->type == PieceType::King) ? "KILL_KING" : "KILL_PAWN";
        }
        else
        {
            f.captureValue = 0.0f;
            f.pieceSurvival = 0.0f;
            f.eventSummary = "SUICIDE_ATTACK";
        }
    }
    else if (board.isAdvanceMode)
    {
        const TileColor destColor = board.tiles[move.toY][move.toX];
        if (destColor == PlayerToTileColor(enemy))
        {
            f.paintGain = 1.0f;
            f.eventSummary = "STEAL_TILE";
        }
        else if (destColor == TileColor::None)
        {
            f.paintGain = 0.5f;
            f.eventSummary = "PAINT_TILE";
        }
        else
        {
            f.paintGain = 0.0f;
            f.eventSummary = "REPOSITION";
        }
    }
    else
    {
        f.paintGain = 0.0f;
        f.eventSummary = "REPOSITION";
    }

    return f;
}

// =============================================================================
// 指し手オーダリング（モード別 Strategy に応じて色塗りの有無を自動切り替え）
// =============================================================================
int DiceBattleAI::ScoreMoveForOrdering(const SimBoard& board, const MoveOption& move, PlayerType player,
                                       int ttBestMovePacked) const
{
    if (ttBestMovePacked != 0 && PackMove(move) == ttBestMovePacked)
    {
        return 1000000;
    }

    const PlayerType enemy = GetOpponent(player);
    const SimPiece* mover = nullptr;
    const SimPiece* defender = nullptr;
    const SimPiece* enemyKing = nullptr;

    for (int i = 0; i < board.pieceCount; ++i)
    {
        const auto& p = board.pieces[i];
        if (!p.isActive)
        {
            continue;
        }
        if (p.owner == player && p.gridX == move.fromX && p.gridY == move.fromY)
        {
            mover = &p;
        }
        else if (p.owner == enemy && p.gridX == move.toX && p.gridY == move.toY)
        {
            defender = &p;
        }
        if (p.owner == enemy && p.type == PieceType::King)
        {
            enemyKing = &p;
        }
    }

    if (!mover)
    {
        return -100000;
    }

    const int futureFace = (mover->type == PieceType::Pawn)
                               ? mover->orientation.Rolled(move.toX - move.fromX, move.toY - move.fromY).top
                               : mover->face;

    int orderScore = 0;

    if (defender)
    {
        const bool canKill = GetPieceBehavior(mover->type).CanDefeat(*mover, futureFace, *defender);
        if (canKill)
        {
            orderScore += (defender->type == PieceType::King) ? 950000 : (48000 + defender->face * 500);
        }
        else
        {
            return -500000;
        }
    }
    else
    {
        orderScore += GetActiveRuleStrategy().ScoreTileMoveOrdering(
            (mover->type == PieceType::King), board.tiles[move.toY][move.toX], PlayerToTileColor(enemy));
    }

    if (enemyKing && mover->type == PieceType::Pawn)
    {
        const int distBefore = std::abs(mover->gridX - enemyKing->gridX) + std::abs(mover->gridY - enemyKing->gridY);
        const int distAfter = std::abs(move.toX - enemyKing->gridX) + std::abs(move.toY - enemyKing->gridY);
        const auto nextOrient = mover->orientation.Rolled(move.toX - move.fromX, move.toY - move.fromY);
        const bool alignedAfter =
            CanAlignOneToTarget(nextOrient, move.toX, move.toY, enemyKing->gridX, enemyKing->gridY);

        if (distAfter < distBefore)
        {
            orderScore += alignedAfter ? 18000 : 9500;
        }
        else if (alignedAfter)
        {
            orderScore += 6500;
        }

        if (distAfter == 1)
        {
            const int killFace = nextOrient.Rolled(enemyKing->gridX - move.toX, enemyKing->gridY - move.toY).top;
            if (killFace == MIN_DICE_FACE)
            {
                orderScore += 90000;
            }
        }
    }

    return orderScore;
}

void DiceBattleAI::OrderMoves(const SimBoard& board, std::vector<MoveOption>& moves, PlayerType player,
                              int ttBestMovePacked) const
{
    for (auto& m : moves)
    {
        m.score = ScoreMoveForOrdering(board, m, player, ttBestMovePacked);
    }
    std::sort(moves.begin(), moves.end(), [](const MoveOption& a, const MoveOption& b) { return a.score > b.score; });
}

// =============================================================================
// 盤面評価関数（Original＝100%王殺し特化 / Advance＝王殺し＋陣地塗りスコア）
// =============================================================================
int DiceBattleAI::EvaluateBoard(const SimBoard& board) const
{
    if (board.isGameOver)
    {
        return board.isDraw ? 0 : ((board.winner == PlayerType::Player2) ? SCORE_WIN : SCORE_LOSE);
    }

    const auto spatialP2 = EncodeBoardSpatialState(board, PlayerType::Player2);
    const float mlpWinProbP2 = m_mlp.Forward(spatialP2);
    const int mlpScore = static_cast<int>((mlpWinProbP2 - 0.5f) * 32000.0f);

    const float matchProgress = std::clamp(
        1.0f - (static_cast<float>(board.remainingTurns) / static_cast<float>(DiceBattleConstants::MAX_TURNS)), 0.0f,
        1.0f);

    const int territoryAndScore = GetActiveRuleStrategy().EvaluateTerritoryAndScore(board, matchProgress);

    const SimPiece* kings[2] = {nullptr, nullptr};
    int pawnCount[2] = {0, 0};
    for (int i = 0; i < board.pieceCount; ++i)
    {
        const auto& p = board.pieces[i];
        if (!p.isActive)
        {
            continue;
        }
        const int idx = PlayerIndex(p.owner);
        if (p.type == PieceType::King)
        {
            kings[idx] = &p;
        }
        else
        {
            pawnCount[idx]++;
        }
    }

    const int pawnDiffWeight = board.isAdvanceMode ? 3800 : 4800;
    int tacticalScore = (pawnCount[1] - pawnCount[0]) * pawnDiffWeight;
    if (pawnCount[0] == 1)
    {
        tacticalScore += 7000;
    }
    if (pawnCount[1] == 1)
    {
        tacticalScore -= 7000;
    }

    auto evaluateKingHunt = [&](PlayerType attackerSide) -> int
    {
        const int atkIdx = PlayerIndex(attackerSide);
        const int defIdx = 1 - atkIdx;
        const SimPiece* defKing = kings[defIdx];
        if (!defKing)
        {
            return 0;
        }

        int huntScore = 0;

        int inactiveCount = 0;
        for (int i = 0; i < board.pieceCount; ++i)
        {
            inactiveCount += (!board.pieces[i].isActive) ? 1 : 0;
        }
        const int allowedRows = (std::min)(BOARD_H, BASE_KING_ALLOWED_ROWS + inactiveCount);
        const int minY = (defKing->owner == PlayerType::Player1) ? (std::max)(0, BOARD_H - allowedRows) : 0;
        const int maxY =
            (defKing->owner == PlayerType::Player1) ? (BOARD_H - 1) : (std::min)(BOARD_H - 1, allowedRows - 1);

        int escapeSquares = 0;
        for (int d = 0; d < CARDINAL_DIR_COUNT; ++d)
        {
            const int nx = defKing->gridX + DIR_X[d];
            const int ny = defKing->gridY + DIR_Y[d];
            if (nx < 0 || nx >= BOARD_W || ny < minY || ny > maxY)
            {
                continue;
            }
            bool blockedByAlly = false;
            for (int p = 0; p < board.pieceCount; ++p)
            {
                if (board.pieces[p].isActive && board.pieces[p].owner == defKing->owner &&
                    board.pieces[p].gridX == nx && board.pieces[p].gridY == ny)
                {
                    blockedByAlly = true;
                    break;
                }
            }
            if (!blockedByAlly)
            {
                escapeSquares++;
            }
        }
        huntScore += (4 - escapeSquares) * 950;

        int closeAttackers = 0;
        int tightAttackers = 0;
        int checkCount = 0;

        for (int i = 0; i < board.pieceCount; ++i)
        {
            const auto& p = board.pieces[i];
            if (!p.isActive || p.owner != attackerSide || p.type != PieceType::Pawn)
            {
                continue;
            }

            const int dist = std::abs(p.gridX - defKing->gridX) + std::abs(p.gridY - defKing->gridY);
            const bool alignedOne =
                CanAlignOneToTarget(p.orientation, p.gridX, p.gridY, defKing->gridX, defKing->gridY);

            huntScore += (std::max)(0, 11 - dist) * 480;
            if (alignedOne)
            {
                huntScore += (std::max)(0, 12 - dist) * 400;
            }

            if (dist <= 4)
            {
                closeAttackers++;
            }
            if (dist <= 2)
            {
                tightAttackers++;
            }

            if (dist == 1)
            {
                const int nextFaceToKing = p.orientation.Rolled(defKing->gridX - p.gridX, defKing->gridY - p.gridY).top;
                if (nextFaceToKing == MIN_DICE_FACE)
                {
                    huntScore += 14500;
                    checkCount++;
                }
            }
            else if (dist == 2 && alignedOne)
            {
                huntScore += 5500;
            }
        }

        if (closeAttackers >= 2)
        {
            huntScore += (closeAttackers - 1) * 4800;
        }
        if (tightAttackers >= 2)
        {
            huntScore += (tightAttackers - 1) * 5800;
        }
        if (checkCount >= 2)
        {
            huntScore += 23000;
        }

        return huntScore;
    };

    tacticalScore += evaluateKingHunt(PlayerType::Player2);
    tacticalScore -= evaluateKingHunt(PlayerType::Player1);

    auto evaluateKingTacticalStatus = [&](PlayerType side) -> int
    {
        const int myIdx = PlayerIndex(side);
        const SimPiece* myKing = kings[myIdx];
        if (!myKing)
        {
            return 0;
        }

        int netSafety = 0;
        const PlayerType enemySide = GetOpponent(side);

        for (int i = 0; i < board.pieceCount; ++i)
        {
            const auto& p = board.pieces[i];
            if (!p.isActive || p.owner != enemySide || p.type != PieceType::Pawn)
            {
                continue;
            }

            const int dist = std::abs(p.gridX - myKing->gridX) + std::abs(p.gridY - myKing->gridY);
            const bool alignedOne = CanAlignOneToTarget(p.orientation, p.gridX, p.gridY, myKing->gridX, myKing->gridY);

            if (dist == 1)
            {
                const int faceOnKing = p.orientation.Rolled(myKing->gridX - p.gridX, myKing->gridY - p.gridY).top;
                if (faceOnKing == MIN_DICE_FACE)
                {
                    netSafety -= 15000;
                }
                else
                {
                    netSafety += 3400;
                }
            }
            else if (dist == 2 && alignedOne)
            {
                netSafety -= 5500;
            }
            else if (dist == 3 && alignedOne)
            {
                netSafety -= 1800;
            }
        }
        return netSafety;
    };

    tacticalScore += evaluateKingTacticalStatus(PlayerType::Player2);
    tacticalScore -= evaluateKingTacticalStatus(PlayerType::Player1);

    return mlpScore + territoryAndScore + tacticalScore;
}

std::vector<DiceBattleAI::MoveOption> DiceBattleAI::GenerateValidMoves(const SimBoard& board, PlayerType player,
                                                                       bool extractFeatures) const
{
    std::vector<MoveOption> moves;
    moves.reserve(20);
    for (int i = 0; i < board.pieceCount; ++i)
    {
        const auto& piece = board.pieces[i];
        if (!piece.isActive || piece.owner != player || piece.isFrozen)
        {
            continue;
        }
        GetPieceBehavior(piece.type).GenerateMoves(*this, board, piece, player, extractFeatures, moves);
    }
    return moves;
}

std::vector<DiceBattleAI::MoveOption> DiceBattleAI::GenerateTacticalMoves(const SimBoard& board,
                                                                          PlayerType player) const
{
    auto allMoves = GenerateValidMoves(board, player, false);
    std::vector<MoveOption> tactical;
    tactical.reserve(8);

    const PlayerType enemy = GetOpponent(player);
    const SimPiece* enemyKing = nullptr;
    for (int i = 0; i < board.pieceCount; ++i)
    {
        if (board.pieces[i].isActive && board.pieces[i].owner == enemy && board.pieces[i].type == PieceType::King)
        {
            enemyKing = &board.pieces[i];
            break;
        }
    }

    for (const auto& m : allMoves)
    {
        const SimPiece* mover = nullptr;
        const SimPiece* defender = nullptr;
        for (int i = 0; i < board.pieceCount; ++i)
        {
            const auto& p = board.pieces[i];
            if (!p.isActive)
            {
                continue;
            }
            if (p.owner == player && p.gridX == m.fromX && p.gridY == m.fromY)
            {
                mover = &p;
            }
            else if (p.owner == enemy && p.gridX == m.toX && p.gridY == m.toY)
            {
                defender = &p;
            }
        }
        if (!mover)
        {
            continue;
        }

        const int futureFace = (mover->type == PieceType::Pawn)
                                   ? mover->orientation.Rolled(m.toX - m.fromX, m.toY - m.fromY).top
                                   : mover->face;

        if (defender)
        {
            if (GetPieceBehavior(mover->type).CanDefeat(*mover, futureFace, *defender))
            {
                tactical.push_back(m);
            }
            continue;
        }

        if (enemyKing && mover->type == PieceType::Pawn)
        {
            const int distAfter = std::abs(m.toX - enemyKing->gridX) + std::abs(m.toY - enemyKing->gridY);
            if (distAfter == 1)
            {
                const auto nextOrient = mover->orientation.Rolled(m.toX - m.fromX, m.toY - m.fromY);
                if (nextOrient.Rolled(enemyKing->gridX - m.toX, enemyKing->gridY - m.toY).top == MIN_DICE_FACE)
                {
                    tactical.push_back(m);
                }
            }
        }
    }
    return tactical;
}

void DiceBattleAI::ResolveCombat(SimBoard& nextBoard, SimPiece& attacker, SimPiece& defender) const
{
    if (attacker.type == PieceType::King && defender.type == PieceType::King)
    {
        attacker.isActive = false;
        defender.isActive = false;
        nextBoard.isGameOver = true;
        nextBoard.isDraw = true;
        return;
    }

    const bool defenderDefeated = GetPieceBehavior(attacker.type).CanDefeat(attacker, attacker.face, defender);
    defender.isActive = !defenderDefeated;
    attacker.isActive = defenderDefeated;
}

void DiceBattleAI::UpdateVictoryState(SimBoard& nextBoard) const
{
    if (nextBoard.isGameOver)
    {
        return;
    }

    int kingAlive[2] = {0, 0};
    int pawnAlive[2] = {0, 0};

    for (int i = 0; i < nextBoard.pieceCount; ++i)
    {
        const auto& p = nextBoard.pieces[i];
        if (!p.isActive)
        {
            continue;
        }
        const int idx = PlayerIndex(p.owner);
        kingAlive[idx] += (p.type == PieceType::King) ? 1 : 0;
        pawnAlive[idx] += (p.type == PieceType::Pawn) ? 1 : 0;
    }

    const bool p1Lost = (kingAlive[0] == 0) || (pawnAlive[0] == 0);
    const bool p2Lost = (kingAlive[1] == 0) || (pawnAlive[1] == 0);

    if (p1Lost || p2Lost)
    {
        nextBoard.isGameOver = true;
        nextBoard.isDraw = (p1Lost && p2Lost);
        nextBoard.winner = p1Lost ? PlayerType::Player2 : PlayerType::Player1;
        return;
    }

    if (nextBoard.remainingTurns <= 0)
    {
        nextBoard.isGameOver = true;
        if (nextBoard.isAdvanceMode)
        {
            const int diff = ComputeSimTotalScore(nextBoard, PlayerType::Player1) -
                             ComputeSimTotalScore(nextBoard, PlayerType::Player2);
            nextBoard.isDraw = (diff == 0);
            nextBoard.winner = (diff > 0) ? PlayerType::Player1 : PlayerType::Player2;
        }
        else
        {
            const int pawnDiff = pawnAlive[0] - pawnAlive[1];
            nextBoard.isDraw = (pawnDiff == 0);
            nextBoard.winner = (pawnDiff > 0) ? PlayerType::Player1 : PlayerType::Player2;
        }
    }
}

DiceBattleAI::SimBoard DiceBattleAI::ApplyMove(const SimBoard& board, const MoveOption& move, PlayerType player) const
{
    SimBoard nextBoard = board;

    SimPiece* myPiece = nullptr;
    SimPiece* enemyPiece = nullptr;
    for (int i = 0; i < nextBoard.pieceCount; ++i)
    {
        auto& p = nextBoard.pieces[i];
        if (!p.isActive)
        {
            continue;
        }
        if (p.gridX == move.fromX && p.gridY == move.fromY)
        {
            myPiece = &p;
        }
        else if (p.gridX == move.toX && p.gridY == move.toY)
        {
            enemyPiece = &p;
        }
    }

    if (!myPiece)
    {
        return nextBoard;
    }

    if (myPiece->type == PieceType::Pawn)
    {
        myPiece->orientation = myPiece->orientation.Rolled(move.toX - move.fromX, move.toY - move.fromY);
        myPiece->face = myPiece->orientation.top;
    }

    if (enemyPiece)
    {
        ResolveCombat(nextBoard, *myPiece, *enemyPiece);
    }

    if (myPiece->isActive)
    {
        myPiece->gridX = move.toX;
        myPiece->gridY = move.toY;
        if (nextBoard.isAdvanceMode)
        {
            nextBoard.tiles[move.toY][move.toX] = PlayerToTileColor(player);
        }
    }

    nextBoard.remainingSteps--;
    if (nextBoard.remainingSteps <= 0)
    {
        if (nextBoard.currentTurn != nextBoard.firstTurnPlayer)
        {
            nextBoard.remainingTurns--;
        }
        nextBoard.currentTurn = GetOpponent(nextBoard.currentTurn);
        nextBoard.remainingSteps = DEFAULT_TURN_STEPS;
    }

    UpdateVictoryState(nextBoard);
    return nextBoard;
}

int DiceBattleAI::QuiescenceSearch(const SimBoard& board, int qDepth, int alpha, int beta, bool isMaximizing)
{
    if (board.isGameOver)
    {
        return EvaluateBoard(board);
    }

    const int standPat = EvaluateBoard(board);
    if (qDepth <= 0 || IsSearchTimedOut())
    {
        return standPat;
    }

    if (isMaximizing)
    {
        if (standPat >= beta)
        {
            return beta;
        }
        alpha = (std::max)(alpha, standPat);
    }
    else
    {
        if (standPat <= alpha)
        {
            return alpha;
        }
        beta = (std::min)(beta, standPat);
    }

    const PlayerType currentPlayer = board.currentTurn;
    auto tacticalMoves = GenerateTacticalMoves(board, currentPlayer);
    if (tacticalMoves.empty())
    {
        return standPat;
    }

    OrderMoves(board, tacticalMoves, currentPlayer, 0);

    int bestEval = standPat;
    for (const auto& move : tacticalMoves)
    {
        const SimBoard nextBoard = ApplyMove(board, move, currentPlayer);
        const bool nextIsMax = (nextBoard.currentTurn == PlayerType::Player2);
        const int eval = QuiescenceSearch(nextBoard, qDepth - 1, alpha, beta, nextIsMax);

        if (isMaximizing)
        {
            bestEval = (std::max)(bestEval, eval);
            alpha = (std::max)(alpha, eval);
        }
        else
        {
            bestEval = (std::min)(bestEval, eval);
            beta = (std::min)(beta, eval);
        }

        if (beta <= alpha)
        {
            break;
        }
    }
    return bestEval;
}

int DiceBattleAI::AlphaBeta(const SimBoard& board, int depth, int alpha, int beta, bool isMaximizing, int ply)
{
    if (board.isGameOver)
    {
        if (board.isDraw)
        {
            return 0;
        }
        return (board.winner == PlayerType::Player2) ? (SCORE_WIN - ply * 800) : (SCORE_LOSE + ply * 800);
    }

    if (depth <= 0)
    {
        return QuiescenceSearch(board, AIConstants::MAX_QUIESCENCE_DEPTH, alpha, beta, isMaximizing);
    }

    if (IsSearchTimedOut())
    {
        return EvaluateBoard(board);
    }

    const int alphaOrig = alpha;
    const int betaOrig = beta;
    const uint64_t boardHash = ComputeBoardHash(board);
    const TTEntry& ttEntry = m_tt[boardHash & TT_MASK];
    int ttBestMovePacked = 0;

    if (ttEntry.key == boardHash)
    {
        ttBestMovePacked = ttEntry.bestMovePacked;
        if (ttEntry.depth >= depth)
        {
            if (ttEntry.flag == TTFlag::Exact)
            {
                return ttEntry.score;
            }
            if (ttEntry.flag == TTFlag::LowerBound)
            {
                alpha = (std::max)(alpha, ttEntry.score);
            }
            else if (ttEntry.flag == TTFlag::UpperBound)
            {
                beta = (std::min)(beta, ttEntry.score);
            }

            if (alpha >= beta)
            {
                return ttEntry.score;
            }
        }
    }

    const PlayerType currentPlayer = board.currentTurn;
    auto validMoves = GenerateValidMoves(board, currentPlayer, false);
    if (validMoves.empty())
    {
        return EvaluateBoard(board);
    }

    OrderMoves(board, validMoves, currentPlayer, ttBestMovePacked);

    int bestEval = isMaximizing ? -SCORE_INF : SCORE_INF;
    int bestMovePacked = PackMove(validMoves[0]);

    for (const auto& move : validMoves)
    {
        const SimBoard nextBoard = ApplyMove(board, move, currentPlayer);
        const bool nextIsMax = (nextBoard.currentTurn == PlayerType::Player2);
        const int eval = AlphaBeta(nextBoard, depth - 1, alpha, beta, nextIsMax, ply + 1);

        if (m_searchAborted)
        {
            break;
        }

        if (isMaximizing)
        {
            if (eval > bestEval)
            {
                bestEval = eval;
                bestMovePacked = PackMove(move);
            }
            alpha = (std::max)(alpha, eval);
        }
        else
        {
            if (eval < bestEval)
            {
                bestEval = eval;
                bestMovePacked = PackMove(move);
            }
            beta = (std::min)(beta, eval);
        }

        if (beta <= alpha)
        {
            break;
        }
    }

    if (!m_searchAborted)
    {
        TTEntry newEntry;
        newEntry.key = boardHash;
        newEntry.depth = depth;
        newEntry.score = bestEval;
        newEntry.bestMovePacked = bestMovePacked;
        if (bestEval <= alphaOrig)
        {
            newEntry.flag = TTFlag::UpperBound;
        }
        else if (bestEval >= betaOrig)
        {
            newEntry.flag = TTFlag::LowerBound;
        }
        else
        {
            newEntry.flag = TTFlag::Exact;
        }
        m_tt[boardHash & TT_MASK] = newEntry;
    }

    return bestEval;
}

DiceBattleAI::SimBoard DiceBattleAI::BuildSimBoard(const DiceBattleGame& game, PlayerType activeTurn) const
{
    SimBoard currentBoard = {};
    currentBoard.pieceCount = 0;
    currentBoard.isAdvanceMode = game.IsAdvanceMode();

    for (const auto& piece : game.GetPieces())
    {
        if (!piece.isActive || currentBoard.pieceCount >= 10)
        {
            continue;
        }
        const int face = (piece.type == PieceType::King) ? KING_FACE_VALUE : game.GetPieceTopFace(&piece);
        DiceOrientation orient = {};
        if (piece.type == PieceType::Pawn)
        {
            const int key = MakeCoordKey(piece.gridX, piece.gridY);
            auto it = m_trackedOrientations.find(key);
            orient = (it != m_trackedOrientations.end() && it->second.top == face) ? it->second
                                                                                   : DiceOrientation::FromTopFace(face);
        }
        currentBoard.pieces[currentBoard.pieceCount++] = {piece.gridX, piece.gridY, piece.owner, piece.type,
                                                          face,        orient,      true,        false};
    }

    if (currentBoard.isAdvanceMode)
    {
        const auto& srcTiles = game.GetTileColors();
        for (int y = 0; y < BOARD_H && y < static_cast<int>(srcTiles.size()); ++y)
        {
            for (int x = 0; x < BOARD_W && x < static_cast<int>(srcTiles[y].size()); ++x)
            {
                currentBoard.tiles[y][x] = srcTiles[y][x];
            }
        }
    }

    currentBoard.remainingTurns = game.GetRemainingTurns();
    currentBoard.firstTurnPlayer = PlayerType::Player1;
    currentBoard.currentTurn = activeTurn;
    currentBoard.remainingSteps = game.GetRemainingSteps();

    return currentBoard;
}

DiceBattleAI::MoveOption DiceBattleAI::SelectBestMoveForPlayer(const SimBoard& currentBoard,
                                                               std::vector<MoveOption>& validMoves, PlayerType player,
                                                               int depthLimit, float& outSearchWinProb)
{
    for (const auto& move : validMoves)
    {
        const SimBoard nextBoard = ApplyMove(currentBoard, move, player);
        if (nextBoard.isGameOver && !nextBoard.isDraw && nextBoard.winner == player)
        {
            outSearchWinProb = 0.99f;
            return move;
        }
    }

    std::sort(validMoves.begin(), validMoves.end(),
              [this, &currentBoard, player](const MoveOption& a, const MoveOption& b)
              {
                  const float aOrder = static_cast<float>(ScoreMoveForOrdering(currentBoard, a, player, 0));
                  const float bOrder = static_cast<float>(ScoreMoveForOrdering(currentBoard, b, player, 0));
                  return (aOrder + m_mlp.Evaluate(a.features) * 8000.0f) >
                         (bOrder + m_mlp.Evaluate(b.features) * 8000.0f);
              });

    const size_t numMoves = validMoves.size();
    std::vector<int> bestSearchScores(numMoves, -SCORE_INF);

    const int budgetMs = m_isAutoFastBattle ? AIConstants::FAST_TIME_BUDGET_MS : AIConstants::NORMAL_TIME_BUDGET_MS;
    m_searchDeadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(budgetMs);
    m_searchNodes = 0;
    m_searchAborted = false;

    const int maxDepth = (std::max)(1, depthLimit);

    for (int currentDepth = 1; currentDepth <= maxDepth; ++currentDepth)
    {
        std::vector<int> iterScores(numMoves, -SCORE_INF);
        int alpha = -SCORE_INF;
        const int beta = SCORE_INF;
        bool completedFullIter = true;

        for (size_t i = 0; i < numMoves; ++i)
        {
            const SimBoard nextBoard = ApplyMove(currentBoard, validMoves[i], player);
            const bool nextIsMax = (nextBoard.currentTurn == PlayerType::Player2);
            const int abScore = AlphaBeta(nextBoard, currentDepth - 1, alpha, beta, nextIsMax, 1);

            if (m_searchAborted && currentDepth > 1)
            {
                completedFullIter = false;
                break;
            }

            const int playerOrientedScore = (player == PlayerType::Player2) ? abScore : -abScore;
            iterScores[i] = playerOrientedScore;
            alpha = (std::max)(alpha, playerOrientedScore);
        }

        if (completedFullIter)
        {
            bestSearchScores = std::move(iterScores);

            std::vector<size_t> order(numMoves);
            std::iota(order.begin(), order.end(), 0);
            std::sort(order.begin(), order.end(),
                      [&bestSearchScores](size_t a, size_t b) { return bestSearchScores[a] > bestSearchScores[b]; });

            std::vector<MoveOption> sortedMoves;
            std::vector<int> sortedScores;
            sortedMoves.reserve(numMoves);
            sortedScores.reserve(numMoves);
            for (size_t idx : order)
            {
                sortedMoves.push_back(std::move(validMoves[idx]));
                sortedScores.push_back(bestSearchScores[idx]);
            }
            validMoves = std::move(sortedMoves);
            bestSearchScores = std::move(sortedScores);

            if (bestSearchScores[0] >= SCORE_WIN - 10000)
            {
                break;
            }
        }
        else
        {
            break;
        }
    }

    int maxScore = bestSearchScores[0];
    int minScore = bestSearchScores[0];
    for (size_t i = 1; i < numMoves; ++i)
    {
        maxScore = (std::max)(maxScore, bestSearchScores[i]);
        minScore = (std::min)(minScore, bestSearchScores[i]);
    }

    if (!m_isAutoFastBattle)
    {
        size_t chosenIdx = 0;
        float bestTieBreak = -1e9f;
        for (size_t i = 0; i < numMoves; ++i)
        {
            if (maxScore - bestSearchScores[i] <= 150)
            {
                const auto& feat = validMoves[i].features;
                const float suicidePenalty = (feat.eventSummary == "SUICIDE_ATTACK") ? -100.0f : 0.0f;
                const float idleKingPenalty =
                    (feat.pieceName == "King" && feat.eventSummary == "REPOSITION") ? -0.35f : 0.0f;

                const float tieScore = static_cast<float>(bestSearchScores[i]) * 0.01f + m_mlp.Evaluate(feat) * 1.5f +
                                       suicidePenalty + idleKingPenalty;
                if (tieScore > bestTieBreak)
                {
                    bestTieBreak = tieScore;
                    chosenIdx = i;
                }
            }
        }
        outSearchWinProb = SearchScoreToWinProb(bestSearchScores[chosenIdx]);
        return validMoves[chosenIdx];
    }

    const float scoreRange = static_cast<float>((std::max)(1, maxScore - minScore));
    std::vector<float> finalScores(numMoves, 0.0f);
    for (size_t i = 0; i < numMoves; ++i)
    {
        const float normSearch = static_cast<float>(bestSearchScores[i] - minScore) / scoreRange;
        const float mlpWinProb = m_mlp.Evaluate(validMoves[i].features);
        const float suicideGuard = (validMoves[i].features.eventSummary == "SUICIDE_ATTACK") ? -3.0f : 0.0f;
        finalScores[i] = normSearch * 0.70f + mlpWinProb * 0.30f + suicideGuard;
    }

    const float maxVal = *std::max_element(finalScores.begin(), finalScores.end());
    std::vector<float> probs(numMoves, 0.0f);
    float sumExp = 0.0f;
    for (size_t i = 0; i < numMoves; ++i)
    {
        probs[i] = std::exp((finalScores[i] - maxVal) / 0.12f);
        sumExp += probs[i];
    }

    std::uniform_real_distribution<float> dist(0.0f, sumExp);
    const float r = dist(m_rng);
    float accum = 0.0f;
    for (size_t i = 0; i < numMoves; ++i)
    {
        accum += probs[i];
        if (r <= accum)
        {
            outSearchWinProb = SearchScoreToWinProb(bestSearchScores[i]);
            return validMoves[i];
        }
    }

    outSearchWinProb = SearchScoreToWinProb(bestSearchScores[0]);
    return validMoves[0];
}

bool DiceBattleAI::ExecuteMoveForPlayer(DiceBattleGame& game, PlayerType player)
{
    const SimBoard currentBoard = BuildSimBoard(game, player);
    auto validMoves = GenerateValidMoves(currentBoard, player, true);
    if (validMoves.empty())
    {
        return false;
    }

    const int activeDepth = m_isAutoFastBattle ? AIConstants::FAST_BATTLE_SEARCH_DEPTH : m_searchDepth;
    float searchWinProb = 0.5f;
    const MoveOption chosen = SelectBestMoveForPlayer(currentBoard, validMoves, player, activeDepth, searchWinProb);

    const BoardPiece* targetBefore = game.GetPieceAt(chosen.toX, chosen.toY);
    const bool hadEnemyAtTarget = (targetBefore && targetBefore->isActive && targetBefore->owner != player);
    const PieceType targetEnemyType = hadEnemyAtTarget ? targetBefore->type : PieceType::Pawn;

    if (game.MovePiece(chosen.fromX, chosen.fromY, chosen.toX, chosen.toY))
    {
        const int fromKey = MakeCoordKey(chosen.fromX, chosen.fromY);
        auto it = m_trackedOrientations.find(fromKey);
        if (it != m_trackedOrientations.end())
        {
            const DiceOrientation nextOrient = it->second.Rolled(chosen.toX - chosen.fromX, chosen.toY - chosen.fromY);
            m_trackedOrientations.erase(fromKey);
            m_trackedOrientations[MakeCoordKey(chosen.toX, chosen.toY)] = nextOrient;
        }

        ActionFeatures verifiedFeat = chosen.features;
        if (hadEnemyAtTarget)
        {
            const BoardPiece* pieceAfterAtTarget = game.GetPieceAt(chosen.toX, chosen.toY);
            const bool attackerWon =
                (pieceAfterAtTarget && pieceAfterAtTarget->isActive && pieceAfterAtTarget->owner == player);
            if (attackerWon)
            {
                verifiedFeat.captureValue = (targetEnemyType == PieceType::King) ? 1.0f : 0.85f;
                verifiedFeat.pieceSurvival = 0.95f;
                verifiedFeat.eventSummary = (targetEnemyType == PieceType::King) ? "KILL_KING" : "KILL_PAWN";
            }
            else
            {
                verifiedFeat.captureValue = 0.0f;
                verifiedFeat.pieceSurvival = 0.0f;
                verifiedFeat.eventSummary = "SUICIDE_ATTACK";
            }
        }

        m_fullMatchHistory.push_back({player, verifiedFeat, searchWinProb});
        return true;
    }

    for (const auto& fallbackMove : validMoves)
    {
        if (game.MovePiece(fallbackMove.fromX, fallbackMove.fromY, fallbackMove.toX, fallbackMove.toY))
        {
            m_fullMatchHistory.push_back({player, fallbackMove.features, 0.5f});
            return true;
        }
    }
    return false;
}