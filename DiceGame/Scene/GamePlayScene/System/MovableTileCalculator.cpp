//--------------------------------------------------------------------------------------
// File: MovableTileCalculator.cpp
// 作成者: 福井爽太
// 概要: 選択中のコマ種別および残り歩数に応じた移動可能マスと予測上面出目を算出する計算クラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "MovableTileCalculator.h"
#include <algorithm>
#include <map>
#include <queue>
#include <utility>
#include "Dice/Dice.h"
#include "DiceBattleGame.h"

// ============================================================================
// 移動範囲計算定数・探索ヘルパー
// ============================================================================
namespace
{
    constexpr int BASE_KING_ALLOWED_ROWS = 2; // 王の初期移動可能行数
    constexpr int CARDINAL_DIR_COUNT = 4;     // 上下左右の移動方向数
    constexpr int NO_FACE_DISPLAY = 0;        // 予測出目を非表示にする場合の値

    // 幅優先探索（BFS）用の探索ノード構造体
    struct SearchNode
    {
        int x = 0;                                                                       // 現在格子X座標
        int y = 0;                                                                       // 現在格子Y座標
        DirectX::SimpleMath::Quaternion rot = DirectX::SimpleMath::Quaternion::Identity; // 累積回転姿勢
        int stepsLeft = 0;                                                               // 残り移動歩数
        int distance = 0;                                                                // 開始マスからの歩数距離
    };

    // 1マス移動方向（dx, dy）に応じたサイコロの90度回転クォータニオンを適用する
    DirectX::SimpleMath::Quaternion ApplyRollRotation(const DirectX::SimpleMath::Quaternion& currentRot, int dx, int dy)
    {
        DirectX::SimpleMath::Quaternion deltaRot = DirectX::SimpleMath::Quaternion::Identity;

        if (dx == 1)
        {
            deltaRot = DirectX::SimpleMath::Quaternion::CreateFromAxisAngle(DirectX::SimpleMath::Vector3::UnitZ,
                                                                            -DirectX::XM_PIDIV2);
        }
        else if (dx == -1)
        {
            deltaRot = DirectX::SimpleMath::Quaternion::CreateFromAxisAngle(DirectX::SimpleMath::Vector3::UnitZ,
                                                                            DirectX::XM_PIDIV2);
        }
        else if (dy == 1)
        {
            deltaRot = DirectX::SimpleMath::Quaternion::CreateFromAxisAngle(DirectX::SimpleMath::Vector3::UnitX,
                                                                            -DirectX::XM_PIDIV2);
        }
        else if (dy == -1)
        {
            deltaRot = DirectX::SimpleMath::Quaternion::CreateFromAxisAngle(DirectX::SimpleMath::Vector3::UnitX,
                                                                            DirectX::XM_PIDIV2);
        }

        DirectX::SimpleMath::Quaternion nextRot = currentRot * deltaRot;
        nextRot.Normalize();
        return nextRot;
    }

    // 回転姿勢から上面の出目（1〜6）を取得する
    int GetPredictedTopFace(const BoardPiece& piece, const DirectX::SimpleMath::Quaternion& rot,
                            const DiceBattleGame& gameLogic)
    {
        if (piece.diceInstance)
        {
            return piece.diceInstance->GetTopFaceFromRotation(rot);
        }
        return gameLogic.GetPieceTopFace(&piece);
    }
}

std::vector<MovableTileInfo> MovableTileCalculator::CalculateKingMovableTiles(int selectedX, int selectedY,
                                                                              const BoardPiece& kingPiece,
                                                                              const DiceBattleGame& gameLogic)
{
    std::vector<MovableTileInfo> movableTiles = {};

    // 撃破された駒数に応じて王の前進可能行数が1行ずつ解放される
    int destroyedCount = 0;
    for (const auto& p : gameLogic.GetPieces())
    {
        if (!p.isActive)
        {
            destroyedCount++;
        }
    }

    const int allowedRows = (std::min)(DiceBattleGame::BOARD_HEIGHT, BASE_KING_ALLOWED_ROWS + destroyedCount);

    int minY = 0;
    int maxY = DiceBattleGame::BOARD_HEIGHT - 1;

    if (kingPiece.owner == PlayerType::Player1)
    {
        minY = (std::max)(0, DiceBattleGame::BOARD_HEIGHT - allowedRows);
        maxY = DiceBattleGame::BOARD_HEIGHT - 1;
    }
    else
    {
        minY = 0;
        maxY = (std::min)(DiceBattleGame::BOARD_HEIGHT - 1, allowedRows - 1);
    }

    for (int ny = minY; ny <= maxY; ++ny)
    {
        for (int nx = 0; nx < DiceBattleGame::BOARD_WIDTH; ++nx)
        {
            if (nx == selectedX && ny == selectedY)
            {
                continue;
            }

            const BoardPiece* targetPiece = gameLogic.GetPieceAt(nx, ny);
            if (!targetPiece || targetPiece->owner != kingPiece.owner)
            {
                MovableTileInfo info = {};
                info.gridX = nx;
                info.gridY = ny;
                info.expectedFace = NO_FACE_DISPLAY;
                movableTiles.push_back(info);
            }
        }
    }

    return movableTiles;
}

std::vector<MovableTileInfo> MovableTileCalculator::CalculatePawnMovableTiles(int selectedX, int selectedY,
                                                                              int remainingSteps,
                                                                              const BoardPiece& pawnPiece,
                                                                              const DiceBattleGame& gameLogic)
{
    std::vector<MovableTileInfo> movableTiles = {};
    if (remainingSteps <= 0)
    {
        return movableTiles;
    }

    constexpr int DIR_X[CARDINAL_DIR_COUNT] = {0, 0, -1, 1};
    constexpr int DIR_Y[CARDINAL_DIR_COUNT] = {-1, 1, 0, 0};

    std::map<std::pair<int, int>, MovableTileInfo> reachedTiles = {};
    std::map<std::pair<int, int>, int> minStepsLeftMap = {};
    std::queue<SearchNode> searchQueue = {};

    const DirectX::SimpleMath::Quaternion initRot =
        pawnPiece.diceInstance ? pawnPiece.diceInstance->GetRotation() : DirectX::SimpleMath::Quaternion::Identity;
    searchQueue.push({selectedX, selectedY, initRot, remainingSteps, 0});
    minStepsLeftMap[{selectedX, selectedY}] = remainingSteps;

    while (!searchQueue.empty())
    {
        const SearchNode curr = searchQueue.front();
        searchQueue.pop();

        if (curr.distance > 0)
        {
            const std::pair<int, int> key = {curr.x, curr.y};
            if (reachedTiles.find(key) == reachedTiles.end())
            {
                // 2歩以上先は経路によって出目が変わり得るため、1歩目の隣接マスのみ確定予測出目を表示する
                const int faceToDisplay =
                    (curr.distance == 1) ? GetPredictedTopFace(pawnPiece, curr.rot, gameLogic) : NO_FACE_DISPLAY;
                reachedTiles[key] = {curr.x, curr.y, faceToDisplay};
            }
        }

        if (curr.stepsLeft == 0)
        {
            continue;
        }

        for (int i = 0; i < CARDINAL_DIR_COUNT; ++i)
        {
            const int nx = curr.x + DIR_X[i];
            const int ny = curr.y + DIR_Y[i];

            if (nx < 0 || nx >= DiceBattleGame::BOARD_WIDTH || ny < 0 || ny >= DiceBattleGame::BOARD_HEIGHT)
            {
                continue;
            }

            const BoardPiece* targetPiece = gameLogic.GetPieceAt(nx, ny);
            if (targetPiece && targetPiece->owner == pawnPiece.owner)
            {
                continue;
            }

            const std::pair<int, int> nextKey = {nx, ny};
            const int nextStepsLeft = curr.stepsLeft - 1;
            if (minStepsLeftMap.count(nextKey) && minStepsLeftMap[nextKey] >= nextStepsLeft)
            {
                continue;
            }
            minStepsLeftMap[nextKey] = nextStepsLeft;

            const DirectX::SimpleMath::Quaternion nextRot = ApplyRollRotation(curr.rot, DIR_X[i], DIR_Y[i]);

            // 敵駒マスには進入できるが、その奥へは通り抜けられないため探索キューには積まない
            if (targetPiece && targetPiece->owner != pawnPiece.owner)
            {
                const int faceToDisplay =
                    (curr.distance + 1 == 1) ? GetPredictedTopFace(pawnPiece, nextRot, gameLogic) : NO_FACE_DISPLAY;

                if (reachedTiles.find(nextKey) == reachedTiles.end())
                {
                    reachedTiles[nextKey] = {nx, ny, faceToDisplay};
                }
            }
            else
            {
                searchQueue.push({nx, ny, nextRot, nextStepsLeft, curr.distance + 1});
            }
        }
    }

    for (const auto& pair : reachedTiles)
    {
        movableTiles.push_back(pair.second);
    }

    return movableTiles;
}

std::vector<MovableTileInfo> MovableTileCalculator::Calculate(int selectedX, int selectedY, int remainingSteps,
                                                              bool isWaitingForRoll, const DiceBattleGame& gameLogic)
{
    if (selectedX < 0 || selectedY < 0 || isWaitingForRoll)
    {
        return {};
    }

    const BoardPiece* piece = gameLogic.GetPieceAt(selectedX, selectedY);
    if (!piece || !piece->isActive || piece->owner != gameLogic.GetCurrentTurn())
    {
        return {};
    }

    if (piece->type == PieceType::King)
    {
        return CalculateKingMovableTiles(selectedX, selectedY, *piece, gameLogic);
    }

    return CalculatePawnMovableTiles(selectedX, selectedY, remainingSteps, *piece, gameLogic);
}