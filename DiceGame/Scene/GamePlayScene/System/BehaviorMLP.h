//--------------------------------------------------------------------------------------
// File: BehaviorMLP.h
// 作成者: 福井爽太
// 概要: 盤面状況に対する行動評価を行う軽量多層パーセプトロン（MLP）とマスターCSV全経験リプレイ管理クラス
//--------------------------------------------------------------------------------------
#pragma once

#include <vector>
#include <array>
#include <string>
#include <random>
#include "DiceBattleGame.h"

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

struct TrainingSample
{
    std::array<float, MLPConstants::INPUT_DIM> input = {};
    float targetScore = 0.5f;

    std::string playerTag = "P2";
    std::string pieceName = "Pawn";
    std::string moveText = "(0:0)->(0:0)";
    std::string eventSummary = "NORMAL";
};

class BehaviorMLP
{
public:
    BehaviorMLP();
    ~BehaviorMLP() = default;

    float Evaluate(const ActionFeatures& features) const;
    float Forward(const std::array<float, MLPConstants::INPUT_DIM>& x) const;
    int SelectActionIndex(const std::vector<ActionFeatures>& candidates, float temperature = 0.25f);

    void Train(const std::vector<TrainingSample>& dataset, int epochs = 8,
               float learningRate = MLPConstants::INITIAL_LEARNING_RATE);

    // 最新試合データに過去の全経験からランダム抽出したサンプルを混ぜて学習
    void TrainWithExperienceReplay(const std::vector<TrainingSample>& newMatchSamples, int epochs = 8);

    // 1つのマスターCSVへ試合データを追記保存
    bool SaveMatchCSV(const std::string& directoryPath, const std::string& outcomeTag,
                      const std::vector<TrainingSample>& matchSamples) const;

    bool LoadFastOrTrainFromDirectory(const std::string& directoryPath, int epochs = 12,
                                      float learningRate = MLPConstants::INITIAL_LEARNING_RATE);

    bool LoadAndTrainFromDirectory(const std::string& directoryPath, int epochs = 12,
                                   float learningRate = MLPConstants::INITIAL_LEARNING_RATE);

    bool SaveWeightsCache(const std::string& directoryPath) const;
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

    void InitializeWeightsHe();
    void ConsolidateAndLoadMasterCSV(const std::string& directoryPath);
    static void AppendSamplesToCSVFile(const std::string& filePath, const std::string& outcomeTag,
                                       const std::vector<TrainingSample>& samples);
    static void ParseCSVFile(const std::string& filePath, std::vector<TrainingSample>& outSamples);

private:
    std::array<std::array<float, MLPConstants::INPUT_DIM>, MLPConstants::HIDDEN_DIM> m_w1 = {};
    std::array<float, MLPConstants::HIDDEN_DIM> m_b1 = {};
    std::array<float, MLPConstants::HIDDEN_DIM> m_w2 = {};
    float m_b2 = 0.0f;

    // 過去の全試合データを保持するマスター経験バッファ
    std::vector<TrainingSample> m_replayBuffer = {};
    int m_trainedMatchCount = 0;

    std::mt19937 m_rng{std::random_device{}()};
};