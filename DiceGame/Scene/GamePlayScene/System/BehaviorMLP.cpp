//--------------------------------------------------------------------------------------
// File: BehaviorMLP.cpp
// 作成者: 福井爽太
// 概要: 盤面状況に対する行動評価を行う軽量多層パーセプトロン（MLP）と試合別CSV経験リプレイ管理クラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "BehaviorMLP.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <numeric>
#include <sstream>

namespace
{
    constexpr const char* WEIGHT_CACHE_FILENAME = "mlp_weights_cache.bin";
    constexpr const char* MATCH_CSV_PREFIX = "match_";
    constexpr const char* MATCH_CSV_EXT = ".csv";
    constexpr uint32_t WEIGHT_CACHE_MAGIC = 0x4D4C5035; // "MLP5"
    constexpr float WEIGHT_DECAY = 1e-5f;
}

BehaviorMLP::BehaviorMLP()
{
    InitializeWeightsHe();
}

void BehaviorMLP::InitializeWeightsHe()
{
    const float std1 = std::sqrt(2.0f / static_cast<float>(MLPConstants::INPUT_DIM));
    const float limit2 = std::sqrt(6.0f / static_cast<float>(MLPConstants::HIDDEN_DIM + MLPConstants::OUTPUT_DIM));

    std::normal_distribution<float> dist1(0.0f, std1);
    std::uniform_real_distribution<float> dist2(-limit2, limit2);

    for (int h = 0; h < MLPConstants::HIDDEN_DIM; ++h)
    {
        for (int i = 0; i < MLPConstants::INPUT_DIM; ++i)
        {
            m_w1[h][i] = dist1(m_rng);
        }
        m_b1[h] = 0.0f;
        m_w2[h] = dist2(m_rng);
    }
    m_b2 = 0.0f;
}

float BehaviorMLP::Sigmoid(float x)
{
    // expオーバーフロー／アンダーフローを避けるため入力をクランプする
    const float clamped = std::clamp(x, -15.0f, 15.0f);
    return 1.0f / (1.0f + std::exp(-clamped));
}

float BehaviorMLP::Evaluate(const ActionFeatures& features) const
{
    return Forward(features.ToVector());
}

float BehaviorMLP::Forward(const std::array<float, MLPConstants::INPUT_DIM>& x) const
{
    float z2 = m_b2;
    for (int h = 0; h < MLPConstants::HIDDEN_DIM; ++h)
    {
        float z1 = m_b1[h];
        for (int i = 0; i < MLPConstants::INPUT_DIM; ++i)
        {
            z1 += m_w1[h][i] * x[i];
        }
        z2 += m_w2[h] * LeakyReLU(z1);
    }
    return Sigmoid(z2);
}

int BehaviorMLP::SelectActionIndex(const std::vector<ActionFeatures>& candidates, float temperature)
{
    if (candidates.empty())
    {
        return -1;
    }
    if (candidates.size() == 1)
    {
        return 0;
    }

    const float temp = (std::max)(0.05f, temperature);
    std::vector<float> scores(candidates.size(), 0.0f);
    float maxScore = -1e9f;

    for (size_t i = 0; i < candidates.size(); ++i)
    {
        scores[i] = Evaluate(candidates[i]);
        maxScore = (std::max)(maxScore, scores[i]);
    }

    std::vector<float> probs(candidates.size(), 0.0f);
    float sumExp = 0.0f;
    for (size_t i = 0; i < candidates.size(); ++i)
    {
        probs[i] = std::exp((scores[i] - maxScore) / temp);
        sumExp += probs[i];
    }

    std::uniform_real_distribution<float> dist(0.0f, sumExp);
    const float r = dist(m_rng);
    float accum = 0.0f;
    for (size_t i = 0; i < probs.size(); ++i)
    {
        accum += probs[i];
        if (r <= accum)
        {
            return static_cast<int>(i);
        }
    }
    return static_cast<int>(candidates.size() - 1);
}

void BehaviorMLP::Train(const std::vector<TrainingSample>& dataset, int epochs, float learningRate)
{
    if (dataset.empty())
    {
        return;
    }

    std::vector<size_t> indices(dataset.size());
    std::iota(indices.begin(), indices.end(), 0);

    std::array<float, MLPConstants::HIDDEN_DIM> z1 = {};
    std::array<float, MLPConstants::HIDDEN_DIM> a1 = {};

    for (int epoch = 0; epoch < epochs; ++epoch)
    {
        std::shuffle(indices.begin(), indices.end(), m_rng);

        for (size_t idx : indices)
        {
            const auto& sample = dataset[idx];

            float z2 = m_b2;
            for (int h = 0; h < MLPConstants::HIDDEN_DIM; ++h)
            {
                float sum = m_b1[h];
                for (int i = 0; i < MLPConstants::INPUT_DIM; ++i)
                {
                    sum += m_w1[h][i] * sample.input[i];
                }
                z1[h] = sum;
                a1[h] = LeakyReLU(sum);
                z2 += m_w2[h] * a1[h];
            }
            const float yPred = Sigmoid(z2);
            const float delta2 = (yPred - sample.targetScore);

            for (int h = 0; h < MLPConstants::HIDDEN_DIM; ++h)
            {
                const float gradW2 = delta2 * a1[h] + WEIGHT_DECAY * m_w2[h];
                const float delta1 = delta2 * m_w2[h] * LeakyReLUDeriv(z1[h]);

                m_w2[h] -= learningRate * gradW2;
                m_b1[h] -= learningRate * delta1;

                for (int i = 0; i < MLPConstants::INPUT_DIM; ++i)
                {
                    const float xVal = sample.input[i];
                    if (xVal != 0.0f)
                    {
                        m_w1[h][i] -= learningRate * (delta1 * xVal + WEIGHT_DECAY * m_w1[h][i]);
                    }
                }
            }
            m_b2 -= learningRate * delta2;
        }
    }
}

void BehaviorMLP::TrainWithExperienceReplay(const std::vector<TrainingSample>& newMatchSamples, int epochs)
{
    if (newMatchSamples.empty())
    {
        return;
    }

    // 1. 今回の試合データ + 過去の全履歴からランダム抽出したデータを混合
    std::vector<TrainingSample> mixedBatch = newMatchSamples;

    if (!m_replayBuffer.empty())
    {
        const size_t replayCount = (std::min)(m_replayBuffer.size(), MLPConstants::REPLAY_BATCH_SIZE);
        mixedBatch.reserve(newMatchSamples.size() + replayCount);

        std::uniform_int_distribution<size_t> dist(0, m_replayBuffer.size() - 1);
        for (size_t i = 0; i < replayCount; ++i)
        {
            mixedBatch.push_back(m_replayBuffer[dist(m_rng)]);
        }
    }

    // 2. 累計試合数に応じた学習率の自動減衰
    const float decayFactor = 1.0f / (1.0f + 0.008f * static_cast<float>(m_trainedMatchCount));
    const float adaptiveLr =
        (std::max)(MLPConstants::MIN_LEARNING_RATE, MLPConstants::INITIAL_LEARNING_RATE * decayFactor);

    Train(mixedBatch, epochs, adaptiveLr);
    m_trainedMatchCount++;

    // 3. 今回の試合データを一切捨てずに全履歴バッファへ追加
    m_replayBuffer.insert(m_replayBuffer.end(), newMatchSamples.begin(), newMatchSamples.end());
}

//--------------------------------------------------------------------------------------
// 重みキャッシュ・試合別CSVの保存／読み込み
//--------------------------------------------------------------------------------------
bool BehaviorMLP::SaveWeightsCache(const std::string& directoryPath) const
{
    namespace fs = std::filesystem;
    std::error_code ec;
    fs::create_directories(directoryPath, ec);

    const fs::path cachePath = fs::path(directoryPath) / WEIGHT_CACHE_FILENAME;
    std::ofstream ofs(cachePath, std::ios::binary | std::ios::trunc);
    if (!ofs.is_open())
    {
        return false;
    }

    const uint32_t magic = WEIGHT_CACHE_MAGIC;
    ofs.write(reinterpret_cast<const char*>(&magic), sizeof(magic));
    ofs.write(reinterpret_cast<const char*>(&m_trainedMatchCount), sizeof(m_trainedMatchCount));
    ofs.write(reinterpret_cast<const char*>(m_w1.data()), sizeof(m_w1));
    ofs.write(reinterpret_cast<const char*>(m_b1.data()), sizeof(m_b1));
    ofs.write(reinterpret_cast<const char*>(m_w2.data()), sizeof(m_w2));
    ofs.write(reinterpret_cast<const char*>(&m_b2), sizeof(m_b2));
    return ofs.good();
}

bool BehaviorMLP::LoadWeightsCache(const std::string& directoryPath)
{
    namespace fs = std::filesystem;
    const fs::path cachePath = fs::path(directoryPath) / WEIGHT_CACHE_FILENAME;
    std::ifstream ifs(cachePath, std::ios::binary);
    if (!ifs.is_open())
    {
        return false;
    }

    uint32_t magic = 0;
    ifs.read(reinterpret_cast<char*>(&magic), sizeof(magic));
    if (magic != WEIGHT_CACHE_MAGIC)
    {
        return false;
    }

    ifs.read(reinterpret_cast<char*>(&m_trainedMatchCount), sizeof(m_trainedMatchCount));
    ifs.read(reinterpret_cast<char*>(m_w1.data()), sizeof(m_w1));
    ifs.read(reinterpret_cast<char*>(m_b1.data()), sizeof(m_b1));
    ifs.read(reinterpret_cast<char*>(m_w2.data()), sizeof(m_w2));
    ifs.read(reinterpret_cast<char*>(&m_b2), sizeof(m_b2));
    return ifs.good();
}

std::string BehaviorMLP::GenerateMatchCSVFilename(const std::string& outcomeTag)
{
    using namespace std::chrono;
    const auto now = system_clock::now();
    const std::time_t nowTime = system_clock::to_time_t(now);
    const auto ms = duration_cast<milliseconds>(now.time_since_epoch()) % 1000;

    std::tm localTm = {};
    localtime_s(&localTm, &nowTime);

    static uint32_t matchSequence = 0;
    ++matchSequence;

    std::ostringstream oss;
    oss << MATCH_CSV_PREFIX << std::put_time(&localTm, "%Y%m%d_%H%M%S") << "_" << std::setw(3) << std::setfill('0')
        << ms.count() << "_" << std::setw(4) << std::setfill('0') << matchSequence << "_" << outcomeTag
        << MATCH_CSV_EXT;
    return oss.str();
}

void BehaviorMLP::AppendSamplesToCSVFile(const std::string& filePath, const std::string& outcomeTag,
                                         const std::vector<TrainingSample>& samples)
{
    if (samples.empty())
    {
        return;
    }

    namespace fs = std::filesystem;
    const bool fileExists = fs::exists(filePath) && fs::file_size(filePath) > 0;

    std::ofstream ofs(filePath, std::ios::out | std::ios::app | std::ios::binary);
    if (!ofs.is_open())
    {
        return;
    }

    if (!fileExists)
    {
        const unsigned char bom[3] = {0xEF, 0xBB, 0xBF};
        ofs.write(reinterpret_cast<const char*>(bom), 3);

        ofs << "outcome,step,player,piece,move,event,";
        for (int i = 0; i < MLPConstants::INPUT_DIM; ++i)
        {
            ofs << "f" << i << ",";
        }
        ofs << "target_value\n";
    }

    ofs << std::fixed << std::setprecision(4);

    for (size_t idx = 0; idx < samples.size(); ++idx)
    {
        const auto& sample = samples[idx];
        ofs << outcomeTag << "," << (idx + 1) << "," << sample.playerTag << "," << sample.pieceName << ","
            << sample.moveText << "," << sample.eventSummary << ",";

        for (int i = 0; i < MLPConstants::INPUT_DIM; ++i)
        {
            ofs << sample.input[i] << ",";
        }
        ofs << sample.targetScore << "\n";
    }
}

void BehaviorMLP::LoadAllCSVsFromDirectory(const std::string& directoryPath)
{
    namespace fs = std::filesystem;
    std::error_code ec;
    fs::create_directories(directoryPath, ec);

    std::vector<fs::path> csvFiles;
    for (const auto& entry : fs::directory_iterator(directoryPath, ec))
    {
        if (entry.is_regular_file() && entry.path().extension() == MATCH_CSV_EXT)
        {
            csvFiles.push_back(entry.path());
        }
    }

    std::sort(csvFiles.begin(), csvFiles.end());

    m_replayBuffer.clear();
    for (const auto& path : csvFiles)
    {
        ParseCSVFile(path.string(), m_replayBuffer);
    }
}

bool BehaviorMLP::LoadFastOrTrainFromDirectory(const std::string& directoryPath, int epochs, float learningRate)
{
    m_replayBuffer.clear();

    if (LoadWeightsCache(directoryPath))
    {
        return true;
    }

    LoadAllCSVsFromDirectory(directoryPath);
    return LoadAndTrainFromDirectory(directoryPath, epochs, learningRate);
}

void BehaviorMLP::ParseCSVFile(const std::string& filePath, std::vector<TrainingSample>& outSamples)
{
    std::ifstream ifs(filePath, std::ios::binary);
    if (!ifs.is_open())
    {
        return;
    }

    // バイナリ重みファイルの誤読込みを先頭マジック文字列で除外する
    char headerCheck[4] = {};
    ifs.read(headerCheck, 4);
    if (ifs.gcount() >= 4 && headerCheck[1] == 'P' && headerCheck[2] == 'L' && headerCheck[3] == 'M')
    {
        return;
    }
    ifs.clear();
    ifs.seekg(0, std::ios::beg);

    std::string line;
    bool isFirstLine = true;

    while (std::getline(ifs, line))
    {
        if (line.empty())
        {
            continue;
        }
        if (!line.empty() && line.back() == '\r')
        {
            line.pop_back();
        }
        if (line.size() >= 3 && static_cast<unsigned char>(line[0]) == 0xEF &&
            static_cast<unsigned char>(line[1]) == 0xBB && static_cast<unsigned char>(line[2]) == 0xBF)
        {
            line.erase(0, 3);
        }

        if (isFirstLine)
        {
            isFirstLine = false;
            if (line.find("step,") != std::string::npos || line.find("remaining_turn_ratio") != std::string::npos)
            {
                continue;
            }
        }

        std::vector<std::string> tokens;
        std::stringstream ss(line);
        std::string token;
        while (std::getline(ss, token, ','))
        {
            tokens.push_back(token);
        }

        constexpr size_t NEEDED_NUM_COLS = MLPConstants::INPUT_DIM + 1;
        if (tokens.size() < NEEDED_NUM_COLS)
        {
            continue;
        }

        const size_t startOffset = tokens.size() - NEEDED_NUM_COLS;
        TrainingSample sample;
        try
        {
            for (int i = 0; i < MLPConstants::INPUT_DIM; ++i)
            {
                sample.input[i] = std::stof(tokens[startOffset + i]);
            }
            sample.targetScore = std::stof(tokens[startOffset + MLPConstants::INPUT_DIM]);
            outSamples.push_back(std::move(sample));
        }
        catch (...)
        {
            // 破損行・数値変換失敗行はスキップして読み込みを継続する
        }
    }
}

bool BehaviorMLP::SaveMatchCSV(const std::string& directoryPath, const std::string& outcomeTag,
                               const std::vector<TrainingSample>& matchSamples) const
{
    if (matchSamples.empty())
    {
        return true;
    }

    namespace fs = std::filesystem;
    std::error_code ec;
    fs::create_directories(directoryPath, ec);

    const fs::path matchPath = fs::path(directoryPath) / GenerateMatchCSVFilename(outcomeTag);
    AppendSamplesToCSVFile(matchPath.string(), outcomeTag, matchSamples);
    return true;
}

bool BehaviorMLP::LoadAndTrainFromDirectory(const std::string& directoryPath, int epochs, float learningRate)
{
    if (m_replayBuffer.empty())
    {
        LoadAllCSVsFromDirectory(directoryPath);
    }
    if (m_replayBuffer.empty())
    {
        return false;
    }

    Train(m_replayBuffer, epochs, learningRate);
    m_trainedMatchCount = (std::max)(m_trainedMatchCount, static_cast<int>(m_replayBuffer.size() / 30));
    SaveWeightsCache(directoryPath);
    return true;
}