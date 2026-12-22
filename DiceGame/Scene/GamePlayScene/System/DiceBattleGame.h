//--------------------------------------------------------------------------------------
// File: DiceBattleGame.h
// 作成者: 福井爽太
// 概要: ダイスバトルのゲームルール・状態遷移・戦闘解決・勝敗判定・全コマ管理を行うメインモデルクラス
//--------------------------------------------------------------------------------------
#pragma once

#include <algorithm>
#include <functional>
#include <memory>
#include <random>
#include <string>
#include <unordered_map>
#include <vector>
#include <d3d11.h>
#include <CommonStates.h>
#include <SimpleMath.h>
#include "Dice/Dice.h"
#include "Dice/StepDice.h"
#include "Network/NetworkPackets.h"

// ============================================================================
// ゲーム設定定数定義
// ============================================================================
namespace DiceBattleConstants
{
    constexpr int DEFAULT_BOARD_WIDTH = 9;             // 盤面の横幅マス数
    constexpr int DEFAULT_BOARD_HEIGHT = 8;            // 盤面の縦幅マス数
    constexpr int MAX_TURNS = 30;                      // 1ゲームの最大手数（先手・後手の両方が動かしきって1手）
    constexpr int POINTS_PER_TILE = 1;                 // 塗りマス1つあたりの得点（アドバンスモード用）
    constexpr int POINTS_PER_KILL = 10;                // 1キルあたりの加算得点（アドバンスモード用）
    constexpr size_t MAX_SYNC_PIECES = 10;             // 同期パケットに格納する最大コマ数
    constexpr int MIN_STEP_VALUE = 1;                  // 歩数ダイス最小出目
    constexpr int MAX_STEP_VALUE = 3;                  // 歩数ダイス最大出目
    constexpr int DEFAULT_DICE_FACE = 1;               // フォールバック用標準出目
    constexpr float ROTATION_SPEED = 5.0f;             // サイコロ転がり回転補間スピード
    constexpr float ROLL_ANIM_DURATION = 1.0f;         // 出目決定ダイス投入アニメーション時間（秒）
    constexpr float CELL_SIZE = 2.0f;                  // 1マスのワールドサイズ
    constexpr float HALF_SCALE = 0.5f;                 // 中心基準座標算出用の半分係数
    constexpr float PIECE_WORLD_Y = 1.0f;              // 盤面上のコマ基準Y座標
    constexpr float STEP_DICE_EDGE_OFFSET_X = 3.0f;    // 盤面端からの歩数ダイス配置Xオフセット
    constexpr float STEP_DICE_THROW_OFFSET_Z = 8.0f;   // 歩数ダイス投擲開始時のZオフセット
    constexpr float STEP_DICE_HIDDEN_Y = -10.0f;       // 初期待機時の歩数ダイス隠蔽Y座標
    constexpr float STEP_DICE_THROW_ARC_HEIGHT = 3.5f; // ダイス投入時の放物線高さ
    constexpr float DICE_SE_VOLUME_NORMAL = 2.0f;      // 通常ダイス音量
    constexpr float DICE_SE_VOLUME_LAND = 5.0f;        // 着地ダイス音量
    constexpr float SELECT_PULSE_SPEED = 6.0f;         // 選択中コマ発光明滅速度
}

/// @brief クォータニオン回転姿勢から上面の出目（1〜6）を判別する
int GetFaceFromRotation(const DirectX::SimpleMath::Quaternion& rot);

enum class PlayerType
{
    Player1, // 1P（青側プレイヤー）
    Player2  // 2P（赤側プレイヤー / AI）
};

enum class TileColor
{
    None = 0, // 未塗装
    Player1,  // 1Pカラー（青）
    Player2   // 2Pカラー（赤）
};

enum class PieceType
{
    King, // 王（勝利条件ターゲット）
    Pawn  // 兵（サイコロ）
};

// ============================================================================
// 盤面上のコマ構造体
// ============================================================================
struct BoardPiece
{
    PlayerType owner = PlayerType::Player1;       // 所有プレイヤー
    PieceType type = PieceType::Pawn;             // コマ種別
    int gridX = 0;                                // 格子X座標
    int gridY = 0;                                // 格子Y座標
    std::shared_ptr<Dice> diceInstance = nullptr; // 3Dダイスモデルインスタンス参照

    bool isActive = true; // 生存フラグ
    int initialX = 0;     // 初期配置X座標
    int initialY = 0;     // 初期配置Y座標

    DirectX::SimpleMath::Vector3 startPos = DirectX::SimpleMath::Vector3::Zero;  // 移動アニメーション開始位置
    DirectX::SimpleMath::Vector3 targetPos = DirectX::SimpleMath::Vector3::Zero; // 移動アニメーション目標位置

    DirectX::SimpleMath::Quaternion startRot = DirectX::SimpleMath::Quaternion::Identity;  // 回転アニメーション開始姿態
    DirectX::SimpleMath::Quaternion targetRot = DirectX::SimpleMath::Quaternion::Identity; // 回転アニメーション目標姿態
    float rotProgress = 1.0f;                                                              // 補間進行度 (0.0～1.0)

    float dropProgress = 1.0f;                                                        // 落下アニメーション進行度
    float dropHeight = 15.0f;                                                         // 落下アニメーション開始高さ
    DirectX::SimpleMath::Vector3 randomRotAxis = DirectX::SimpleMath::Vector3::UnitY; // 落下時ランダム回転軸
    float dropDuration = 1.2f;                                                        // 落下アニメーション時間
};

// ============================================================================
// ダイスバトルのゲームルール・状態遷移・勝敗判定・全コマ管理メインモデル
// ============================================================================
class DiceBattleGame
{
public:
    static constexpr int BOARD_WIDTH = DiceBattleConstants::DEFAULT_BOARD_WIDTH;
    static constexpr int BOARD_HEIGHT = DiceBattleConstants::DEFAULT_BOARD_HEIGHT;

    using DefeatedCallback =
        std::function<void(const DirectX::SimpleMath::Vector3& attackerPos,
                           const DirectX::SimpleMath::Vector3& victimPos, const std::string& modelPath)>;

    DiceBattleGame() = default;
    ~DiceBattleGame() = default;

    /// @brief コマ撃破時の演出コールバックを設定する
    void SetOnPieceDefeatedCallback(DefeatedCallback cb)
    {
        m_onPieceDefeated = cb;
    }

    /// @brief 盤面・歩数ダイス・双方の初期配置コマを初期化する
    void Initialize(ID3D11Device* device, ID3D11DeviceContext* context);

    /// @brief 毎フレームの歩数ダイス投擲および盤面コマ移動アニメーションを更新する
    void Update(float dt);

    /// @brief 歩数ダイスおよび盤面上の全生存コマを3D描画する
    void Render(ID3D11DeviceContext* context, DirectX::CommonStates& states, const DirectX::SimpleMath::Matrix& view,
                const DirectX::SimpleMath::Matrix& proj);

    /// @brief 歩数ダイスの振出アニメーションを開始する
    void StartTurn();

    /// @brief 指定した固定歩数で歩数ダイス振出を開始する
    void StartTurnWithSteps(int fixedSteps);

    /// @brief アニメーションを省略して即座にダイス出目と歩数を確定させる
    void SetDiceResultImmediately(int steps);

    int GetTargetFixedSteps() const
    {
        return m_targetFixedSteps;
    }

    /// @brief ダイスの振出フラグおよび残り歩数を初期化し、同一ターン内での再ロールを可能にする
    void ResetDiceRollState()
    {
        m_isWaitingForRoll = false;
        m_hasRolledThisTurn = false;
        m_remainingSteps = 0;
    }

    /// @brief 通信で連続パケットが届いた際に移動中アニメーションを即座に完了位置へ確定させる
    void FinishAllPieceAnimations()
    {
        for (auto& piece : m_pieces)
        {
            if (!piece.isActive)
            {
                continue;
            }
            if (piece.rotProgress < 1.0f)
            {
                piece.rotProgress = 1.0f;
                if (piece.diceInstance)
                {
                    piece.diceInstance->SetRotation(piece.targetRot);
                    piece.diceInstance->SetPosition(piece.targetPos);
                }
            }
        }
    }

    /// @brief 現在の盤面状態からネットワーク同期用パケットを構築する
    void BuildWorldSyncPacket(MsgWorldSync& outPacket) const;

    /// @brief ホストから受信した同期パケットの盤面状態をローカルへ反映する
    void ApplyWorldSyncFromHost(const MsgWorldSync& syncData);

    /// @brief 指定マスのコマを隣接マスへ移動し、戦闘・塗り・ターン進行を処理する
    bool MovePiece(int fromX, int fromY, int toX, int toY);

    /// @brief 残り歩数を破棄して強制的に手番を終了させる
    void ForceEndTurn()
    {
        m_remainingSteps = 0;
        AdvanceTurnAndCheckLimit();
    }

    /// @brief 先攻決定ダイスで決まったプレイヤーからゲームを開始する
    void SetFirstTurnPlayer(PlayerType firstPlayer)
    {
        m_firstTurnPlayer = firstPlayer;
        m_currentTurn = firstPlayer;
        m_turnCount = 0;
        m_remainingSteps = 0;
        m_hasRolledThisTurn = false;
        m_isWaitingForRoll = false;
    }

    void SetRemainingSteps(int steps)
    {
        m_remainingSteps = steps;
    }

    /// @brief 互換維持用（スキルカード撤廃に伴い常に false）
    bool IsPlayerShielded(PlayerType) const
    {
        return false;
    }

    bool IsAdvanceMode() const
    {
        return m_isAdvanceMode;
    }

    /// @brief アドバンスモード（陣地色塗りあり）とオリジナルモード（色塗りなし）を切り替える
    void SetAdvanceMode(bool isAdvance);

    const StepDice* GetStepDiceInstance() const
    {
        return &m_stepDice;
    }

    /// @brief 移動または落下アニメーション中のコマが存在するかを返す
    bool IsAnyPieceMoving() const
    {
        for (const auto& piece : m_pieces)
        {
            if (!piece.isActive)
            {
                continue;
            }
            if (piece.rotProgress < 1.0f || piece.dropProgress < 1.0f)
            {
                return true;
            }
        }
        return false;
    }

    PlayerType GetCurrentTurn() const
    {
        return m_currentTurn;
    }

    int GetRemainingSteps() const
    {
        return m_remainingSteps;
    }

    bool IsWaitingForRoll() const
    {
        return m_isWaitingForRoll;
    }

    bool IsGameOver() const
    {
        return m_isGameOver;
    }

    bool IsDraw() const
    {
        return m_isDraw;
    }

    PlayerType GetWinner() const
    {
        return m_winner;
    }

    const std::vector<BoardPiece>& GetPieces() const
    {
        return m_pieces;
    }

    const BoardPiece* GetPieceAt(int x, int y) const;
    BoardPiece* GetPieceAt(int x, int y);

    /// @brief 選択座標・カーソル座標・生存コマの優先順で表示対象ダイスインスタンスを取得する
    Dice* FindTargetDiceInstance(int selectedX, int selectedY, int cursorX, int cursorY) const;

    int GetPieceTopFace(const BoardPiece* piece) const
    {
        if (!piece || !piece->diceInstance)
        {
            return DiceBattleConstants::DEFAULT_DICE_FACE;
        }
        return GetFaceFromRotation(piece->targetRot);
    }

    int GetJustLandedSteps() const
    {
        return m_justLandedSteps;
    }

    void ClearJustLandedSteps()
    {
        m_justLandedSteps = 0;
    }

    /// @brief 格子座標(gridX, gridY)からワールド空間座標へ変換する
    DirectX::SimpleMath::Vector3 GridToWorldPosition(int gridX, int gridY) const;

    void SetCursorPosition(int x, int y)
    {
        m_cursorX = x;
        m_cursorY = y;
    }

    int GetBoardWidth() const
    {
        return m_boardWidth;
    }

    int GetBoardHeight() const
    {
        return m_boardHeight;
    }

    void ResizeBoard(int newWidth, int newHeight)
    {
        m_boardWidth = newWidth;
        m_boardHeight = newHeight;
        if (m_device && m_context)
        {
            Initialize(m_device, m_context);
        }
    }

    void RemovePieceAt(int x, int y, int impactFromX = -1, int impactFromY = -1);
    void AddPieceAt(int x, int y, PlayerType owner, PieceType type, int topValue);

    // --- 陣地塗り（アドバンス専用）・キルポイント・ターン制ルール用アクセサ ---
    TileColor GetTileColor(int x, int y) const
    {
        if (!m_isAdvanceMode)
        {
            return TileColor::None;
        }
        if (y < 0 || y >= static_cast<int>(m_tileColors.size()))
        {
            return TileColor::None;
        }
        if (x < 0 || x >= static_cast<int>(m_tileColors[y].size()))
        {
            return TileColor::None;
        }
        return m_tileColors[y][x];
    }

    int GetPaintedTileCount(PlayerType player) const
    {
        if (!m_isAdvanceMode)
        {
            return 0;
        }
        const TileColor target = (player == PlayerType::Player1) ? TileColor::Player1 : TileColor::Player2;
        int count = 0;
        for (const auto& row : m_tileColors)
        {
            for (const TileColor cell : row)
            {
                if (cell == target)
                {
                    count++;
                }
            }
        }
        return count;
    }

    int GetKillCount(PlayerType player) const
    {
        const auto it = m_killCounts.find(player);
        return (it != m_killCounts.end()) ? it->second : 0;
    }

    int GetKillScore(PlayerType player) const
    {
        return GetKillCount(player) * DiceBattleConstants::POINTS_PER_KILL;
    }

    int GetTotalScore(PlayerType player) const
    {
        return GetPaintedTileCount(player) * DiceBattleConstants::POINTS_PER_TILE + GetKillScore(player);
    }

    int GetCurrentTurnCount() const
    {
        return m_turnCount;
    }

    int GetRemainingTurns() const
    {
        return (std::max)(0, DiceBattleConstants::MAX_TURNS - m_turnCount);
    }

    const std::vector<std::vector<TileColor>>& GetTileColors() const
    {
        return m_tileColors;
    }

private:
    static std::string GetPieceModelPath(PlayerType owner, PieceType type);

    void UpdateStepDiceRoll(float dt);
    void UpdatePiecesAnimation(float dt);
    void StartPieceRollAnimation(BoardPiece& piece, int fromX, int fromY, int toX, int toY) const;
    void ResolveBattle(BoardPiece& attacker, BoardPiece& defender, int targetX, int targetY);
    void CheckGameEndConditions();

    /// @brief 指定マスをプレイヤーのカラーで塗る（アドバンスモード時のみ有効）
    void PaintTile(int x, int y, PlayerType owner);

    /// @brief ターン交代とMAX_TURNS到達時の勝敗判定を行う
    void AdvanceTurnAndCheckLimit();

private:
    ID3D11Device* m_device = nullptr;
    ID3D11DeviceContext* m_context = nullptr;

    int m_boardWidth = DiceBattleConstants::DEFAULT_BOARD_WIDTH;
    int m_boardHeight = DiceBattleConstants::DEFAULT_BOARD_HEIGHT;

    std::vector<BoardPiece> m_pieces = {};
    std::vector<std::vector<TileColor>> m_tileColors = {};
    std::unordered_map<PlayerType, int> m_killCounts = {};
    StepDice m_stepDice = {};

    PlayerType m_firstTurnPlayer = PlayerType::Player1;
    PlayerType m_currentTurn = PlayerType::Player1;
    int m_turnCount = 0;
    int m_remainingSteps = 0;
    bool m_isWaitingForRoll = false;
    bool m_hasRolledThisTurn = false;

    float m_rollAnimTimer = 0.0f;

    int m_targetFixedSteps = 0;
    int m_justLandedSteps = 0;

    DirectX::SimpleMath::Vector3 m_throwStartPos = DirectX::SimpleMath::Vector3::Zero;
    DirectX::SimpleMath::Vector3 m_throwTargetPos = DirectX::SimpleMath::Vector3::Zero;

    bool m_isGameOver = false;
    bool m_isDraw = false;
    PlayerType m_winner = PlayerType::Player1;

    bool m_isAdvanceMode = false; // false = Original(色塗りなし), true = Advance(色塗りあり)

    int m_cursorX = 0;
    int m_cursorY = 0;

    DefeatedCallback m_onPieceDefeated = nullptr;
};