//--------------------------------------------------------------------------------------
// File: BehaviorMLP.h
// 作成者: 福井爽太
// 概要: 盤面状況に対する行動評価を行う軽量多層パーセプトロン（MLP）と試合別CSV経験リプレイ管理クラス
//--------------------------------------------------------------------------------------
#pragma once

#include <array>
#include <random>
#include <string>
#include <vector>
#include "DiceBattleGame.h"

// ============================================================================
// MLPネットワーク・学習定数定義
// ============================================================================
namespace MLPConstants
{
    // 盤面全マス(9 * 8 * 3 = 216) + 駒情報(54) + グローバル情報(7) = 277次元
    constexpr int INPUT_DIM =
        (DiceBattleConstants::DEFAULT_BOARD_WIDTH * DiceBattleConstants::DEFAULT_BOARD_HEIGHT * 3) + 54 + 7;
    constexpr int HIDDEN_DIM = 24;
    constexpr int OUTPUT_DIM = 1;
    constexpr float INITIAL_LEARNING_RATE = 0.010f;
    constexpr float MIN_LEARNING_RATE = 0.005f;
    constexpr size_t REPLAY_BATCH_SIZE = 256; // 全履歴から1回の更新でサンプリングする過去経験数
}

// ============================================================================
// 行動特徴量構造体
// ============================================================================
struct ActionFeatures
{
    std::array<float, MLPConstants::INPUT_DIM> spatialState = {};

    float remainingTurnRatio = 1.0f;
    float territoryDiffNorm = 0.5f;
    float paintGain = 0.0f;
    float kingAttackChance = 0.0f;
    float captureValue = 0.0f;
    float kingSafety = 1.0f;
    float pieceSurvival = 1.0f;
    float pieceCountDiffNorm = 0.5f;

    std::string playerTag = "P2";
    std::string pieceName = "Pawn";
    std::string moveText = "(0:0)->(0:0)";
    std::string eventSummary = "NORMAL";

    const std::array<float, MLPConstants::INPUT_DIM>& ToVector() const
    {
        return spatialState;
    }
};

// ============================================================================
// 教師あり学習サンプル構造体
// ============================================================================
struct TrainingSample
{
    std::array<float, MLPConstants::INPUT_DIM> input = {};
    float targetScore = 0.5f;

    std::string playerTag = "P2";
    std::string pieceName = "Pawn";
    std::string moveText = "(0:0)->(0:0)";
    std::string eventSummary = "NORMAL";
};

// ============================================================================
// 軽量多層パーセプトロン（MLP）＆経験リプレイ管理クラス
// ============================================================================
class BehaviorMLP
{
public:
    BehaviorMLP();
    ~BehaviorMLP() = default;

    /// @brief 行動特徴量に対する評価値（勝率予測 0.0〜1.0）を算出する
    float Evaluate(const ActionFeatures& features) const;

    /// @brief 入力特徴ベクトルに対する順伝播計算を行う
    float Forward(const std::array<float, MLPConstants::INPUT_DIM>& x) const;

    /// @brief 候補手リストからソフトマックス分布に従って行動インデックスを選択する
    int SelectActionIndex(const std::vector<ActionFeatures>& candidates, float temperature = 0.25f);

    /// @brief 指定データセットで誤差逆伝播法による学習を実行する
    void Train(const std::vector<TrainingSample>& dataset, int epochs = 8,
               float learningRate = MLPConstants::INITIAL_LEARNING_RATE);

    /// @brief 最新試合データに過去の全経験からランダム抽出したサンプルを混ぜて学習する
    void TrainWithExperienceReplay(const std::vector<TrainingSample>& newMatchSamples, int epochs = 8);

    /// @brief 1試合ごとの個別CSVファイルを新規作成して保存する
    bool SaveMatchCSV(const std::string& directoryPath, const std::string& outcomeTag,
                      const std::vector<TrainingSample>& matchSamples) const;

    /// @brief 重みキャッシュを優先ロードし、存在しない場合は全試合CSVから学習してキャッシュを生成する
    bool LoadFastOrTrainFromDirectory(const std::string& directoryPath, int epochs = 12,
                                      float learningRate = MLPConstants::INITIAL_LEARNING_RATE);

    /// @brief ディレクトリ内の全試合CSVを読み込んで再学習し、重みキャッシュを保存する
    bool LoadAndTrainFromDirectory(const std::string& directoryPath, int epochs = 12,
                                   float learningRate = MLPConstants::INITIAL_LEARNING_RATE);

    /// @brief 現在のネットワーク重みと学習試合数をバイナリキャッシュへ保存する
    bool SaveWeightsCache(const std::string& directoryPath) const;

    /// @brief バイナリキャッシュからネットワーク重みと学習試合数を読み込む
    bool LoadWeightsCache(const std::string& directoryPath);

    size_t GetReplayBufferSize() const
    {
        return m_replayBuffer.size();
    }

private:
    static float LeakyReLU(float x)
    {
        return (x > 0.0f) ? x : (0.01f * x);
    }

    static float LeakyReLUDeriv(float x)
    {
        return (x > 0.0f) ? 1.0f : 0.01f;
    }

    static float Sigmoid(float x);

    /// @brief He初期化（出力層はXavier一様分布）でネットワーク重みを初期化する
    void InitializeWeightsHe();

    /// @brief ディレクトリ内の全試合CSVを昇順でメモリへ読み込む
    void LoadAllCSVsFromDirectory(const std::string& directoryPath);

    /// @brief 1試合ごとの一意なCSVファイル名を生成する（日時 + 連番 + 勝敗タグ）
    static std::string GenerateMatchCSVFilename(const std::string& outcomeTag);

    static void AppendSamplesToCSVFile(const std::string& filePath, const std::string& outcomeTag,
                                       const std::vector<TrainingSample>& samples);

    static void ParseCSVFile(const std::string& filePath, std::vector<TrainingSample>& outSamples);

private:
    std::array<std::array<float, MLPConstants::INPUT_DIM>, MLPConstants::HIDDEN_DIM> m_w1 = {};
    std::array<float, MLPConstants::HIDDEN_DIM> m_b1 = {};
    std::array<float, MLPConstants::HIDDEN_DIM> m_w2 = {};
    float m_b2 = 0.0f;

    std::vector<TrainingSample> m_replayBuffer = {}; // 過去の全試合データを保持するマスター経験バッファ
    int m_trainedMatchCount = 0;

    std::mt19937 m_rng{std::random_device{}()};
};