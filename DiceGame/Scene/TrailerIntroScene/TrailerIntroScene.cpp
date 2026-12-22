//--------------------------------------------------------------------------------------
// File: TrailerIntroScene.cpp
// 作成者: 福井爽太
// 概要: 冒頭の「暗転スポットライト演出」から、各駒が自然なバラバラの初期面で降臨し、
//       全戦闘で必ず出目勝ちして自軍無敗のまま逆王手ピンチから「1」で大逆転するPV自動対戦実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "TrailerIntroScene.h"
#include <algorithm>
#include <cmath>
#include <queue>
#include <set>
#include <utility>

namespace
{
    constexpr int MAX_STEPS_PER_TURN = 3; // 1ターン最大3マス厳守

    // 冒頭プロローグ演出のタイムライン定数（秒）
    constexpr float INTRO_SPOTLIGHT_FADE_END = 0.70f; // スポットライト点灯完了時刻
    constexpr float INTRO_THROW_END = 2.20f;          // ダイス投擲・バウンド着地完了時刻
    constexpr float INTRO_HOLD_END = 3.00f;           // 静止タメ演出終了時刻
    constexpr float INTRO_RUSH_END = 4.65f;           // カメラ突進・ホワイトアウト完了時刻

    // 任意回転を90度単位にスナップ補正（DiceBattleGame と完全一致）
    // 引数 q: 補正対象のクォータニオン
    // 戻り値: 90度単位に丸められたクォータニオン
    DirectX::SimpleMath::Quaternion SnapTo90Degrees(const DirectX::SimpleMath::Quaternion& q)
    {
        const DirectX::SimpleMath::Vector3 angles = q.ToEuler();
        constexpr float HALF_PI = DirectX::XM_PIDIV2;
        const float rx = std::round(angles.x / HALF_PI) * HALF_PI;
        const float ry = std::round(angles.y / HALF_PI) * HALF_PI;
        const float rz = std::round(angles.z / HALF_PI) * HALF_PI;
        return DirectX::SimpleMath::Quaternion::CreateFromYawPitchRoll(ry, rx, rz);
    }

    // DiceBattleGame::StartPieceRollAnimation と完全に同じ回転仕様
    // 引数 rot: 移動前の回転姿勢, dx: グリッドX方向移動量 (-1, 0, 1), dy: グリッドY方向移動量 (-1, 0, 1)
    // 戻り値: 1マス転がり移動後の90度スナップ済み回転姿勢
    DirectX::SimpleMath::Quaternion SimulateGameRollRotation(const DirectX::SimpleMath::Quaternion& rot, int dx, int dy)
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
        return SnapTo90Degrees(rot * deltaRot);
    }

    // 指定した上面出目（1〜6）になる自然な90度回転クォータニオンを取得するヘルパー
    // 引数 desiredTopFace: 目標とする上面の出目 (1〜6), yawSteps: Y軸90度単位の向きステップ数
    // 戻り値: 条件を満たす90度スナップ済み初期回転姿勢
    DirectX::SimpleMath::Quaternion FindRotationForTopFace(int desiredTopFace, int yawSteps = 0)
    {
        const DirectX::SimpleMath::Quaternion baseFaces[6] = {
            DirectX::SimpleMath::Quaternion::Identity,
            DirectX::SimpleMath::Quaternion::CreateFromAxisAngle(DirectX::SimpleMath::Vector3::UnitX,
                                                                 DirectX::XM_PIDIV2),
            DirectX::SimpleMath::Quaternion::CreateFromAxisAngle(DirectX::SimpleMath::Vector3::UnitX,
                                                                 -DirectX::XM_PIDIV2),
            DirectX::SimpleMath::Quaternion::CreateFromAxisAngle(DirectX::SimpleMath::Vector3::UnitX, DirectX::XM_PI),
            DirectX::SimpleMath::Quaternion::CreateFromAxisAngle(DirectX::SimpleMath::Vector3::UnitZ,
                                                                 DirectX::XM_PIDIV2),
            DirectX::SimpleMath::Quaternion::CreateFromAxisAngle(DirectX::SimpleMath::Vector3::UnitZ,
                                                                 -DirectX::XM_PIDIV2),
        };

        const DirectX::SimpleMath::Quaternion yawRot = DirectX::SimpleMath::Quaternion::CreateFromAxisAngle(
            DirectX::SimpleMath::Vector3::UnitY, yawSteps * DirectX::XM_PIDIV2);

        for (const auto& base : baseFaces)
        {
            const DirectX::SimpleMath::Quaternion candidate = SnapTo90Degrees(base * yawRot);
            if (GetFaceFromRotation(candidate) == desiredTopFace)
            {
                return candidate;
            }
        }
        return DirectX::SimpleMath::Quaternion::Identity;
    }

    // 経路を辿ったあとの最終上面出目が targetEndFace になる初期回転を逆算して探す
    // 引数 steps: 辿る移動ベクトル (dx, dy) の列, targetEndFace: 到達時に上面にしたい出目,
    //      preferredStartFace: 優先する開始時上面出目（0指定時は任意）
    // 戻り値: 条件を満たす開始時クォータニオン
    DirectX::SimpleMath::Quaternion FindInitialRotationForEndFace(const std::vector<std::pair<int, int>>& steps,
                                                                  int targetEndFace, int preferredStartFace = 0)
    {
        const DirectX::SimpleMath::Quaternion baseFaces[6] = {
            DirectX::SimpleMath::Quaternion::Identity,
            DirectX::SimpleMath::Quaternion::CreateFromAxisAngle(DirectX::SimpleMath::Vector3::UnitX,
                                                                 DirectX::XM_PIDIV2),
            DirectX::SimpleMath::Quaternion::CreateFromAxisAngle(DirectX::SimpleMath::Vector3::UnitX,
                                                                 -DirectX::XM_PIDIV2),
            DirectX::SimpleMath::Quaternion::CreateFromAxisAngle(DirectX::SimpleMath::Vector3::UnitX, DirectX::XM_PI),
            DirectX::SimpleMath::Quaternion::CreateFromAxisAngle(DirectX::SimpleMath::Vector3::UnitZ,
                                                                 DirectX::XM_PIDIV2),
            DirectX::SimpleMath::Quaternion::CreateFromAxisAngle(DirectX::SimpleMath::Vector3::UnitZ,
                                                                 -DirectX::XM_PIDIV2),
        };

        DirectX::SimpleMath::Quaternion fallback = DirectX::SimpleMath::Quaternion::Identity;
        for (int yaw = 0; yaw < 4; ++yaw)
        {
            const DirectX::SimpleMath::Quaternion yawRot = DirectX::SimpleMath::Quaternion::CreateFromAxisAngle(
                DirectX::SimpleMath::Vector3::UnitY, yaw * DirectX::XM_PIDIV2);
            for (const auto& base : baseFaces)
            {
                const DirectX::SimpleMath::Quaternion initRot = SnapTo90Degrees(base * yawRot);
                DirectX::SimpleMath::Quaternion sim = initRot;
                for (const auto& s : steps)
                {
                    sim = SimulateGameRollRotation(sim, s.first, s.second);
                }
                if (GetFaceFromRotation(sim) == targetEndFace)
                {
                    if (preferredStartFace == 0 || GetFaceFromRotation(initRot) == preferredStartFace)
                    {
                        return initRot;
                    }
                    fallback = initRot;
                }
            }
        }
        return fallback;
    }
}

// 事前計算した自然なバラバラ初期面を全駒に確定ロックする
void TrailerIntroScene::LockAllPiecesToInitialOrientation()
{
    for (int x = 0; x < DiceBattleGame::BOARD_WIDTH; ++x)
    {
        for (int y = 0; y < DiceBattleGame::BOARD_HEIGHT; ++y)
        {
            BoardPiece* p = m_gameLogic.GetPieceAt(x, y);
            if (!p || !p->diceInstance)
            {
                continue;
            }
            const DirectX::SimpleMath::Quaternion initRot = m_plannedInitialRots[x][y];
            p->startRot = initRot;
            p->targetRot = initRot;
            p->rotProgress = 1.0f;
            p->diceInstance->SetRotation(initRot);
            p->diceInstance->SetPosition(p->targetPos);
        }
    }
}

// すべての戦闘で「攻撃側の青 > 防御側の赤」になることをシミュレーションで逆算保証し、
// 青無敗のまま逆王手ピンチを経てエース駒が「1」で王(4,0)を倒す棋譜を構築する
void TrailerIntroScene::BuildDynamicScriptedMatch()
{
    m_scriptedTurns.clear();

    for (int x = 0; x < DiceBattleGame::BOARD_WIDTH; ++x)
    {
        for (int y = 0; y < DiceBattleGame::BOARD_HEIGHT; ++y)
        {
            m_plannedInitialRots[x][y] = DirectX::SimpleMath::Quaternion::Identity;
        }
    }

    // 1. 全駒の経路から、衝突瞬間の出目が「青(5または6) > 赤(1または2)」になる初期回転を逆算設定！
    // ・青エース (2,7): 初期出目 5
    const DirectX::SimpleMath::Quaternion aceStartRot = FindRotationForTopFace(5, 1);
    m_plannedInitialRots[2][7] = aceStartRot;
    m_plannedInitialRots[4][7] = DirectX::SimpleMath::Quaternion::Identity; // 1P王
    m_plannedInitialRots[8][7] = FindRotationForTopFace(2, 1);

    // ・青右翼 (6,7): (6,7)->(6,6)->(6,5)->(5,5)->(6,5)->(6,4)->(6,3) の6歩後に上面「6」になる初期回転を逆算！
    m_plannedInitialRots[6][7] =
        FindInitialRotationForEndFace({{0, -1}, {0, -1}, {-1, 0}, {1, 0}, {0, -1}, {0, -1}}, 6);

    // ・赤右前衛 (6,0): (6,0)->(6,1)->(6,2)->(6,3) の3歩後に上面「1」になる初期回転を逆算！
    //   → 結果: 衝突時に必ず 青(6) vs 赤(1) になり 100% 青が撃破！
    m_plannedInitialRots[6][0] = FindInitialRotationForEndFace({{0, 1}, {0, 1}, {0, 1}}, 1);

    // ・青左翼 (0,7): (0,7)->(0,6)->(0,5)->(0,4)->(0,3) の4歩後に上面「5」になる初期回転を逆算！
    m_plannedInitialRots[0][7] = FindInitialRotationForEndFace({{0, -1}, {0, -1}, {0, -1}, {0, -1}}, 5);

    // ・赤左翼 (0,0): (0,0)->(0,1)->(0,2)->(0,3) の3歩後に上面「1」になる初期回転を逆算！
    //   → 結果: 衝突時に必ず 青(5) vs 赤(1) になり 100% 青が撃破！
    m_plannedInitialRots[0][0] = FindInitialRotationForEndFace({{0, 1}, {0, 1}, {0, 1}}, 1);

    // その他 2P 駒
    m_plannedInitialRots[2][0] = FindRotationForTopFace(2, 2);
    m_plannedInitialRots[4][0] = DirectX::SimpleMath::Quaternion::Identity; // 2P王
    m_plannedInitialRots[8][0] = FindRotationForTopFace(6, 0);

    LockAllPiecesToInitialOrientation();

    m_heroPos = m_gameLogic.GridToWorldPosition(2, 7);
    m_enemyKingPos = m_gameLogic.GridToWorldPosition(4, 0);

    // 2. エース駒 (2,7) が同じマスを二度と踏まない軌道で中央エリア (x=1..4, y=0..6) を進軍し、
    //    王 (4,0) 到達時に上面が「1」になるルートをBFS探索
    struct SearchNode
    {
        int x = 0;
        int y = 0;
        int horizontalMoves = 0;
        DirectX::SimpleMath::Quaternion rot = DirectX::SimpleMath::Quaternion::Identity;
        std::vector<ScriptedMove> moves = {};
        std::set<int> visitedCells = {};
    };

    std::queue<SearchNode> q;
    SearchNode startNode;
    startNode.x = 2;
    startNode.y = 7;
    startNode.rot = aceStartRot;
    startNode.visitedCells.insert(2 + 7 * 10);
    q.push(std::move(startNode));

    std::vector<ScriptedMove> winningAceRoute;
    const int dirs[4][2] = {{1, 0}, {0, -1}, {-1, 0}, {0, 1}};

    while (!q.empty())
    {
        SearchNode cur = std::move(q.front());
        q.pop();

        if (cur.moves.size() >= 12)
        {
            continue;
        }

        for (const auto& d : dirs)
        {
            const int nx = cur.x + d[0];
            const int ny = cur.y + d[1];
            if (nx < 1 || nx > 4 || ny < 0 || ny > 6)
            {
                continue;
            }
            if (nx == 2 && ny == 0)
            {
                continue;
            }

            const int cellKey = nx + ny * 10;
            if (cur.visitedCells.count(cellKey) > 0)
            {
                continue;
            }

            const DirectX::SimpleMath::Quaternion nextRot = SimulateGameRollRotation(cur.rot, d[0], d[1]);
            std::vector<ScriptedMove> nextMoves = cur.moves;
            nextMoves.push_back({cur.x, cur.y, nx, ny});
            const int nextHoriz = cur.horizontalMoves + ((d[0] != 0) ? 1 : 0);

            if (nx == 4 && ny == 0)
            {
                if (GetFaceFromRotation(nextRot) == 1 && nextMoves.size() >= 11 && nextHoriz >= 3)
                {
                    winningAceRoute = std::move(nextMoves);
                    break;
                }
                continue;
            }

            SearchNode nxt;
            nxt.x = nx;
            nxt.y = ny;
            nxt.horizontalMoves = nextHoriz;
            nxt.rot = nextRot;
            nxt.moves = std::move(nextMoves);
            nxt.visitedCells = cur.visitedCells;
            nxt.visitedCells.insert(cellKey);
            q.push(std::move(nxt));
        }

        if (!winningAceRoute.empty())
        {
            break;
        }
    }

    // エース駒のルートを1ターン最大3歩の4チャンクに分割
    std::vector<std::vector<ScriptedMove>> p1AceChunks;
    for (size_t i = 0; i < winningAceRoute.size(); i += MAX_STEPS_PER_TURN)
    {
        std::vector<ScriptedMove> chunk;
        for (size_t k = i; k < winningAceRoute.size() && chunk.size() < MAX_STEPS_PER_TURN; ++k)
        {
            chunk.push_back(winningAceRoute[k]);
        }
        p1AceChunks.push_back(std::move(chunk));
    }

    // =========================================================================
    // 【全17ターン 青無敗・出目勝ち完全保証・逆王手大逆転棋譜】
    // =========================================================================

    // Turn 0 (1P): エース駒 (2,7) が横移動を交えて前線へ進軍（チャンク0）
    if (p1AceChunks.size() >= 1)
    {
        m_scriptedTurns.push_back(p1AceChunks[0]);
    }

    // Turn 1 (2P): 赤左翼 (0,0) -> (0,3)（着地時上面「1」確定）
    m_scriptedTurns.push_back({{0, 0, 0, 1}, {0, 1, 0, 2}, {0, 2, 0, 3}});

    // Turn 2 (1P): 青右翼 (6,7) -> (6,6) -> (6,5) -> (5,5)
    m_scriptedTurns.push_back({{6, 7, 6, 6}, {6, 6, 6, 5}, {6, 5, 5, 5}});

    // Turn 3 (2P): 赤右前衛 (6,0) -> (6,3)（着地時上面「1」確定）
    m_scriptedTurns.push_back({{6, 0, 6, 1}, {6, 1, 6, 2}, {6, 2, 6, 3}});

    // Turn 4 (1P): 青右翼 (5,5) -> (6,5) -> (6,4)
    m_scriptedTurns.push_back({{5, 5, 6, 5}, {6, 5, 6, 4}});

    // Turn 5 (2P): 赤精鋭 (8,0) が右端を南下し (8,3) へ
    m_scriptedTurns.push_back({{8, 0, 8, 1}, {8, 1, 8, 2}, {8, 2, 8, 3}});

    // Turn 6 (1P): 青右翼 (6,4) -> (6,3) へ突撃！【青(6) vs 赤(1)】で100%確実に撃破！
    m_scriptedTurns.push_back({{6, 4, 6, 3}});

    // Turn 7 (2P): 赤精鋭 (8,3) が右端を突破して (8,6) へ侵入
    m_scriptedTurns.push_back({{8, 3, 8, 4}, {8, 4, 8, 5}, {8, 5, 8, 6}});

    // Turn 8 (1P): エース駒が中盤の横移動を交えて敵陣へ切り込む（チャンク1）
    if (p1AceChunks.size() >= 2)
    {
        m_scriptedTurns.push_back(p1AceChunks[1]);
    }

    // Turn 9 (2P): 赤奥兵 (2,0) が (1,0) -> (1,1) -> (1,2) へ展開
    m_scriptedTurns.push_back({{2, 0, 1, 0}, {1, 0, 1, 1}, {1, 1, 1, 2}});

    // Turn 10 (1P): 青左翼 (0,7) -> (0,6) -> (0,5) -> (0,4)
    m_scriptedTurns.push_back({{0, 7, 0, 6}, {0, 6, 0, 5}, {0, 5, 0, 4}});

    // Turn 11 (2P): 赤精鋭 (8,6) が横移動で (7,6) -> (6,6) へ滑り込み自軍王へ肉薄
    m_scriptedTurns.push_back({{8, 6, 7, 6}, {7, 6, 6, 6}});

    // Turn 12 (1P): 青左翼 (0,4) -> (0,3) へ突撃！【青(5) vs 赤(1)】で100%確実に撃破！
    m_scriptedTurns.push_back({{0, 4, 0, 3}});

    // Turn 13 (2P): 赤精鋭 (6,6) が (5,6) -> (5,7) へ滑り込み、自軍王 (4,7) に絶体絶命の逆王手！！
    m_scriptedTurns.push_back({{6, 6, 5, 6}, {5, 6, 5, 7}});

    // Turn 14 (1P): エース駒が王 (4,0) の目前まで肉薄して王手をかける！（チャンク2）
    if (p1AceChunks.size() >= 3)
    {
        m_scriptedTurns.push_back(p1AceChunks[2]);
    }

    // Turn 15 (2P): 赤左援軍 (1,2) が (1,3) -> (1,4) -> (2,4) へ迫り盤面が最高潮の緊張感に！
    m_scriptedTurns.push_back({{1, 2, 1, 3}, {1, 3, 1, 4}, {1, 4, 2, 4}});

    // Turn 16 (1P): 逆王手を受けた状態でのラストターン！
    //               エース駒が敵王 (4,0) へ飛び込み、上面「1」で劇的大逆転勝利！！（チャンク3）
    for (size_t idx = 3; idx < p1AceChunks.size(); ++idx)
    {
        m_scriptedTurns.push_back(p1AceChunks[idx]);
    }
}

// PVシーン進入時に盤面・ロジック・逆算棋譜・降臨アニメーター・フェード描画リソース・MP4録画を初期化する
void TrailerIntroScene::OnEnter(GameContext& gameContext)
{
    ID3D11Device* device = gameContext.deviceResources.GetD3DDevice();
    ID3D11DeviceContext* context = gameContext.deviceResources.GetD3DDeviceContext();

    m_elapsedTime = 0.0f;
    m_fadeAlpha = 0.0f;
    m_isWhiteFlash = false;
    m_initialFacesLocked = false;

    m_isIntroPrologue = true;
    m_introTimer = 0.0f;
    m_introLandedSEPlayed = false;
    m_introRollSEPlayed = false;
    m_introDicePos = DirectX::SimpleMath::Vector3(-14.0f, 10.0f, 0.0f);
    m_introDiceRot = DirectX::SimpleMath::Quaternion::Identity;
    m_introDiceScale = 1.6f;
    m_spotlightAlpha = 0.0f;

    m_turnCount = 0;
    m_stepInTurnIndex = 0;
    m_stepIntervalTimer = 0.0f;
    m_hasRolledCurrentTurn = false;

    m_enemyBlownOccurred = false;
    m_kingDefeatedOccurred = false;
    m_postDefeatTimer = 0.0f;
    m_spawnedKingParticles = false;

    m_field.Initialize(device, context, DiceBattleGame::BOARD_WIDTH, DiceBattleGame::BOARD_HEIGHT,
                       TrailerConstants::GRID_CELL_SIZE);
    m_field.SetFloorColor(gameContext.floorColor);

    m_uiController.Initialize(device, context);
    m_particleManager.Initialize(device, context);
    m_particleManager.Clear();
    m_knockbackManager.Clear();

    m_gameLogic.Initialize(device, context);
    m_gameLogic.SetRemainingSteps(0);
    m_gameLogic.SetFirstTurnPlayer(PlayerType::Player1);

    // 衝突時の出目勝ちを逆算保証した棋譜を構築
    BuildDynamicScriptedMatch();

    m_introDice = std::make_unique<Dice>();
    m_introDice->Initialize(device, context, "Resources/Models/Dice.cmo");
    m_introDice->SetPosition(m_introDicePos);
    m_introDice->SetScale(DirectX::SimpleMath::Vector3(m_introDiceScale));
    m_introDice->SetSettled(true);

    m_environmentRenderer.LoadFromJson(gameContext, "Resources/Data/scene_layout.json", m_uiController);
    m_cameraManager.Initialize();
    m_cameraManager.LoadFromJson("Resources/Data/camera_config.json");

    m_gameLogic.SetOnPieceDefeatedCallback(
        [this, device, context](const DirectX::SimpleMath::Vector3& attackerPos,
                                const DirectX::SimpleMath::Vector3& victimPos, const std::string& modelPath)
        {
            m_knockbackManager.Spawn(device, context, attackerPos, victimPos, modelPath);
            SoundManager::GetInstance().PlaySE(SEType::DiceRoll, 6.0f);

            if (!m_enemyBlownOccurred)
            {
                m_enemyBlownOccurred = true;
            }
            if (m_gameLogic.IsGameOver())
            {
                m_kingDefeatedOccurred = true;
                m_isWhiteFlash = true;
                m_fadeAlpha = 1.0f;
            }
        });

    m_dropAnimator.Clear();
    for (const auto& piece : m_gameLogic.GetPieces())
    {
        if (piece.isActive)
        {
            m_dropAnimator.AddPiece(piece.diceInstance, piece.targetPos);
        }
    }

    m_cameraManager.SetPitch(46.0f);
    m_cameraManager.SetDistance(31.0f);
    m_cameraManager.SetTarget(DirectX::SimpleMath::Vector3::Zero);

    m_fadeEffect = std::make_unique<DirectX::BasicEffect>(device);
    m_fadeEffect->SetVertexColorEnabled(true);

    void const* shaderByteCode = nullptr;
    size_t byteCodeLength = 0;
    m_fadeEffect->GetVertexShaderBytecode(&shaderByteCode, &byteCodeLength);
    device->CreateInputLayout(DirectX::VertexPositionColor::InputElements,
                              DirectX::VertexPositionColor::InputElementCount, shaderByteCode, byteCodeLength,
                              m_inputLayout.ReleaseAndGetAddressOf());

    m_fadeBatch = std::make_unique<DirectX::PrimitiveBatch<DirectX::VertexPositionColor>>(context);

    m_videoRecorder.StartRecording(device, gameContext.deviceResources.GetRenderTarget(), L"TrailerIntro.mp4", 60);
}

// PVシーン離脱時に画面キャプチャ録画を安全に停止してファイルを確定させる
void TrailerIntroScene::OnExit(GameContext& gameContext)
{
    (void)gameContext;
    m_videoRecorder.StopRecording();
}

// 冒頭プロローグ演出（スポットライト点灯 → ダイス落下バウンド → 静止タメ → カメラへ突進・白フラッシュ）を更新する
void TrailerIntroScene::UpdateIntroPrologue(float dt, float screenWidth, float screenHeight)
{
    m_introTimer += dt;

    if (m_introTimer < INTRO_SPOTLIGHT_FADE_END)
    {
        const float t = std::clamp(m_introTimer / INTRO_SPOTLIGHT_FADE_END, 0.0f, 1.0f);
        m_spotlightAlpha = t;
        m_introDicePos = DirectX::SimpleMath::Vector3(-14.0f, 10.0f, 0.0f);
        m_introDiceScale = 1.6f;
        m_fadeAlpha = 0.0f;
    }
    else if (m_introTimer < INTRO_THROW_END)
    {
        m_spotlightAlpha = 1.0f;
        const float t = std::clamp(
            (m_introTimer - INTRO_SPOTLIGHT_FADE_END) / (INTRO_THROW_END - INTRO_SPOTLIGHT_FADE_END), 0.0f, 1.0f);

        const DirectX::SimpleMath::Vector3 startPos(-14.0f, 9.5f, 0.0f);
        const DirectX::SimpleMath::Vector3 landPos(0.0f, 1.0f, 0.0f);

        const float easeOut = 1.0f - std::pow(1.0f - t, 2.1f);
        m_introDicePos.x = startPos.x + (landPos.x - startPos.x) * easeOut;
        m_introDicePos.z = 0.0f;

        if (t < 0.65f)
        {
            const float fallT = t / 0.65f;
            m_introDicePos.y = startPos.y * (1.0f - fallT * fallT) + landPos.y * (fallT * fallT);
        }
        else
        {
            if (!m_introLandedSEPlayed)
            {
                m_introLandedSEPlayed = true;
                SoundManager::GetInstance().PlaySE(SEType::DiceRoll, 5.0f);
                m_particleManager.SpawnClickParticles(screenWidth * 0.5f, screenHeight * 0.54f, 25);
            }
            const float bounceT = (t - 0.65f) / 0.35f;
            m_introDicePos.y = landPos.y + std::sin(bounceT * DirectX::XM_PI) * 1.15f * (1.0f - bounceT);
        }

        const DirectX::SimpleMath::Quaternion targetOneRot = DirectX::SimpleMath::Quaternion::CreateFromAxisAngle(
            DirectX::SimpleMath::Vector3(0.0f, 0.0f, 1.0f), DirectX::XM_PIDIV2);
        const float throwSpin = (1.0f - easeOut) * DirectX::XM_2PI * 1.5f;
        const DirectX::SimpleMath::Quaternion spinRot = DirectX::SimpleMath::Quaternion::CreateFromAxisAngle(
            DirectX::SimpleMath::Vector3(0.0f, 0.0f, 1.0f), throwSpin);
        m_introDiceRot = targetOneRot * spinRot;
        m_introDiceScale = 1.6f;
    }
    else if (m_introTimer < INTRO_HOLD_END)
    {
        m_spotlightAlpha = 1.0f;
        m_introDicePos = DirectX::SimpleMath::Vector3(0.0f, 1.0f, 0.0f);
        m_introDiceRot = DirectX::SimpleMath::Quaternion::CreateFromAxisAngle(
            DirectX::SimpleMath::Vector3(0.0f, 0.0f, 1.0f), DirectX::XM_PIDIV2);
        m_introDiceScale = 1.6f;
    }
    else if (m_introTimer < INTRO_RUSH_END)
    {
        if (!m_introRollSEPlayed)
        {
            m_introRollSEPlayed = true;
            SoundManager::GetInstance().PlaySE(SEType::DiceRoll, 6.0f);
        }

        const float t = std::clamp((m_introTimer - INTRO_HOLD_END) / (INTRO_RUSH_END - INTRO_HOLD_END), 0.0f, 1.0f);

        constexpr int TOTAL_ROLL_STEPS = 4;
        const float totalStepProgress = t * TOTAL_ROLL_STEPS;
        const int stepIndex = (std::min)(static_cast<int>(totalStepProgress), TOTAL_ROLL_STEPS - 1);
        const float stepFrac = totalStepProgress - static_cast<float>(stepIndex);

        const float smoothStep = stepFrac * stepFrac * (3.0f - 2.0f * stepFrac);
        const float accumulatedSteps = static_cast<float>(stepIndex) + smoothStep;

        const DirectX::SimpleMath::Vector3 startPos(0.0f, 1.0f, 0.0f);
        const DirectX::SimpleMath::Vector3 rollEndFloorPos(14.0f, 1.0f, 0.0f);
        const DirectX::SimpleMath::Vector3 cameraLensPos(22.5f, 3.0f, 0.0f);

        if (accumulatedSteps <= 3.0f)
        {
            const float floorRatio = accumulatedSteps / 3.0f;
            m_introDicePos = DirectX::SimpleMath::Vector3::Lerp(startPos, rollEndFloorPos, floorRatio);
            const float currentScale = 1.6f + floorRatio * 1.3f;
            m_introDiceScale = currentScale;
            m_introDicePos.y = 1.0f + std::sin(smoothStep * DirectX::XM_PI) * (0.42f * currentScale);
        }
        else
        {
            const float finalRatio = accumulatedSteps - 3.0f;
            m_introDicePos = DirectX::SimpleMath::Vector3::Lerp(rollEndFloorPos, cameraLensPos, finalRatio);
            m_introDiceScale = 2.9f + std::pow(finalRatio, 1.8f) * 18.0f;
            m_introDicePos.y += std::sin(finalRatio * DirectX::XM_PI) * 0.8f;
        }

        const DirectX::SimpleMath::Quaternion baseOneRot = DirectX::SimpleMath::Quaternion::CreateFromAxisAngle(
            DirectX::SimpleMath::Vector3(0.0f, 0.0f, 1.0f), DirectX::XM_PIDIV2);
        const float rollAngle = -accumulatedSteps * DirectX::XM_PIDIV2;
        const DirectX::SimpleMath::Quaternion towardCameraRoll = DirectX::SimpleMath::Quaternion::CreateFromAxisAngle(
            DirectX::SimpleMath::Vector3(0.0f, 0.0f, 1.0f), rollAngle);
        m_introDiceRot = baseOneRot * towardCameraRoll;

        if (t > 0.78f)
        {
            m_isWhiteFlash = true;
            m_fadeAlpha = std::clamp((t - 0.78f) / 0.22f, 0.0f, 1.0f);
        }
    }
    else
    {
        m_isIntroPrologue = false;
        m_elapsedTime = 0.0f;
        m_isWhiteFlash = true;
        m_fadeAlpha = 1.0f;
        return;
    }

    if (m_introDice)
    {
        m_introDice->SetPosition(m_introDicePos);
        m_introDice->SetRotation(m_introDiceRot);
        m_introDice->SetScale(DirectX::SimpleMath::Vector3(m_introDiceScale));
    }
}

// 冒頭プロローグの漆黒背景・加算ブレンドスポットライト・主役ダイス3Dモデル・パーティクル・白フラッシュを描画する
void TrailerIntroScene::RenderIntroPrologue(ID3D11DeviceContext* context, DirectX::CommonStates& states,
                                            float screenWidth, float screenHeight)
{
    if (!m_fadeEffect || !m_fadeBatch || !m_inputLayout)
    {
        return;
    }

    context->OMSetBlendState(states.NonPremultiplied(), nullptr, 0xFFFFFFFF);
    context->OMSetDepthStencilState(states.DepthNone(), 0);
    context->RSSetState(states.CullNone());

    m_fadeEffect->SetWorld(DirectX::SimpleMath::Matrix::Identity);
    m_fadeEffect->SetView(DirectX::SimpleMath::Matrix::Identity);
    m_fadeEffect->SetProjection(DirectX::SimpleMath::Matrix::Identity);
    m_fadeEffect->Apply(context);
    context->IASetInputLayout(m_inputLayout.Get());

    const DirectX::XMVECTORF32 blackColor = {{{0.02f, 0.02f, 0.04f, 1.0f}}};
    m_fadeBatch->Begin();
    m_fadeBatch->DrawQuad(DirectX::VertexPositionColor(DirectX::SimpleMath::Vector3(-1.0f, 1.0f, 0.0f), blackColor),
                          DirectX::VertexPositionColor(DirectX::SimpleMath::Vector3(1.0f, 1.0f, 0.0f), blackColor),
                          DirectX::VertexPositionColor(DirectX::SimpleMath::Vector3(1.0f, -1.0f, 0.0f), blackColor),
                          DirectX::VertexPositionColor(DirectX::SimpleMath::Vector3(-1.0f, -1.0f, 0.0f), blackColor));
    m_fadeBatch->End();

    if (m_spotlightAlpha > 0.001f)
    {
        context->OMSetBlendState(states.Additive(), nullptr, 0xFFFFFFFF);
        m_fadeEffect->Apply(context);
        context->IASetInputLayout(m_inputLayout.Get());

        const float aspect = (screenHeight > 0.0f) ? (screenWidth / screenHeight) : 1.777f;
        const float centerX = 0.0f;
        const float centerY = -0.14f;
        const float radiusY = 0.20f;
        const float radiusX = (radiusY * 2.2f) / aspect;

        const DirectX::XMVECTORF32 centerColor = {
            {{0.48f * m_spotlightAlpha, 0.54f * m_spotlightAlpha, 0.70f * m_spotlightAlpha, 1.0f}}};
        const DirectX::XMVECTORF32 edgeColor = {{{0.0f, 0.0f, 0.0f, 0.0f}}};

        constexpr int SEGMENTS = 48;
        m_fadeBatch->Begin();
        for (int i = 0; i < SEGMENTS; ++i)
        {
            const float a0 = (static_cast<float>(i) / SEGMENTS) * DirectX::XM_2PI;
            const float a1 = (static_cast<float>(i + 1) / SEGMENTS) * DirectX::XM_2PI;

            const DirectX::SimpleMath::Vector3 p0(centerX, centerY, 0.0f);
            const DirectX::SimpleMath::Vector3 p1(centerX + std::cos(a0) * radiusX, centerY + std::sin(a0) * radiusY,
                                                  0.0f);
            const DirectX::SimpleMath::Vector3 p2(centerX + std::cos(a1) * radiusX, centerY + std::sin(a1) * radiusY,
                                                  0.0f);

            m_fadeBatch->DrawTriangle(DirectX::VertexPositionColor(p0, centerColor),
                                      DirectX::VertexPositionColor(p1, edgeColor),
                                      DirectX::VertexPositionColor(p2, edgeColor));
        }
        m_fadeBatch->End();
    }

    if (m_introDice && m_introTimer >= INTRO_SPOTLIGHT_FADE_END)
    {
        context->OMSetBlendState(states.Opaque(), nullptr, 0xFFFFFFFF);
        context->OMSetDepthStencilState(states.DepthDefault(), 0);
        context->RSSetState(states.CullCounterClockwise());

        const DirectX::SimpleMath::Matrix view = DirectX::SimpleMath::Matrix::CreateLookAt(
            DirectX::SimpleMath::Vector3(24.0f, 3.2f, 0.0f), DirectX::SimpleMath::Vector3(0.0f, 1.5f, 0.0f),
            DirectX::SimpleMath::Vector3::Up);
        const DirectX::SimpleMath::Matrix proj = m_cameraManager.GetProjectionMatrix(screenWidth, screenHeight);

        const DirectX::SimpleMath::Vector3 prevEmissive = m_introDice->GetEmissiveColor();
        m_introDice->SetEmissiveColor(DirectX::SimpleMath::Vector3(0.25f, 0.28f, 0.35f));
        m_introDice->Render(context, states, view, proj);
        m_introDice->SetEmissiveColor(prevEmissive);
    }

    m_particleManager.Render(context, screenWidth, screenHeight, states);
    if (m_fadeAlpha > 0.001f)
    {
        RenderScreenFade(context, states);
    }

    context->OMSetBlendState(states.Opaque(), nullptr, 0xFFFFFFFF);
    context->OMSetDepthStencilState(states.DepthDefault(), 0);
    context->RSSetState(states.CullCounterClockwise());
}

// 毎フレームのスキップ入力監視・プロローグ進行・全駒降臨アニメ・棋譜再生・クライマックス演出・カメラ更新を行う
void TrailerIntroScene::Update(Imase::ISceneController<SceneId>& sceneController, GameContext& gameContext)
{
    const float dt = static_cast<float>(gameContext.timer.GetElapsedSeconds());

    const auto kbState = DirectX::Keyboard::Get().GetState();
    m_keyboardTracker.Update(kbState);

    if (m_keyboardTracker.IsKeyPressed(DirectX::Keyboard::Keys::Enter) ||
        m_keyboardTracker.IsKeyPressed(DirectX::Keyboard::Keys::Space))
    {
        m_videoRecorder.StopRecording();
        sceneController.RequestSwitch(SceneId::TitleScene);
        return;
    }

    const RECT outputSize = gameContext.deviceResources.GetOutputSize();
    const float screenWidth = static_cast<float>(outputSize.right - outputSize.left);
    const float screenHeight = static_cast<float>(outputSize.bottom - outputSize.top);

    if (m_isIntroPrologue)
    {
        UpdateIntroPrologue(dt, screenWidth, screenHeight);
        m_particleManager.Update(dt);
        return;
    }

    m_elapsedTime += dt;

    // 1. 先にゲームロジックとアニメーターを更新
    m_gameLogic.Update(dt);
    m_field.Update(dt);
    m_knockbackManager.Update(dt);
    m_particleManager.Update(dt);

    // フェーズ1：全サイコロ降臨演出
    if (!m_dropAnimator.IsFinished())
    {
        m_isWhiteFlash = true;
        m_fadeAlpha = (std::max)(0.0f, 1.0f - (m_elapsedTime * 1.4f));
        m_dropAnimator.Update(dt);
    }
    // フェーズ2〜5：青無敗・出目勝ち完全保証・交互進行で逆転勝利棋譜を再生
    else if (!m_gameLogic.IsGameOver())
    {
        if (!m_initialFacesLocked)
        {
            LockAllPiecesToInitialOrientation();
            m_initialFacesLocked = true;
            m_stepIntervalTimer = 0.25f;
        }

        m_fadeAlpha = 0.0f;

        if (!m_hasRolledCurrentTurn)
        {
            if (!m_gameLogic.IsWaitingForRoll() && !m_gameLogic.IsAnyPieceMoving() &&
                m_turnCount < static_cast<int>(m_scriptedTurns.size()))
            {
                const PlayerType expectedPlayer = (m_turnCount % 2 == 0) ? PlayerType::Player1 : PlayerType::Player2;
                if (m_gameLogic.GetCurrentTurn() == expectedPlayer)
                {
                    const int steps =
                        (std::min)(static_cast<int>(m_scriptedTurns[m_turnCount].size()), MAX_STEPS_PER_TURN);
                    m_gameLogic.StartTurnWithSteps(steps);
                    m_hasRolledCurrentTurn = true;
                    m_stepInTurnIndex = 0;
                    m_stepIntervalTimer = (m_turnCount >= 13) ? 0.35f : 0.22f;
                }
            }
        }
        else if (!m_gameLogic.IsWaitingForRoll() && !m_gameLogic.IsAnyPieceMoving())
        {
            m_stepIntervalTimer -= dt;
            if (m_stepIntervalTimer <= 0.0f)
            {
                const auto& turnPlan = m_scriptedTurns[m_turnCount];
                if (m_stepInTurnIndex < static_cast<int>(turnPlan.size()) && m_gameLogic.GetRemainingSteps() > 0)
                {
                    const ScriptedMove& mv = turnPlan[m_stepInTurnIndex];
                    if (m_gameLogic.MovePiece(mv.fromX, mv.fromY, mv.toX, mv.toY))
                    {
                        m_gameLogic.SetCursorPosition(mv.toX, mv.toY);
                        m_heroPos = m_gameLogic.GridToWorldPosition(mv.toX, mv.toY);
                        m_stepIntervalTimer = (m_turnCount >= 13) ? 0.42f : 0.28f;
                        m_stepInTurnIndex++;

                        if (m_gameLogic.GetRemainingSteps() <= 0 ||
                            m_stepInTurnIndex >= static_cast<int>(turnPlan.size()))
                        {
                            m_turnCount++;
                            m_hasRolledCurrentTurn = false;
                        }
                    }
                    else
                    {
                        m_gameLogic.ForceEndTurn();
                        m_turnCount++;
                        m_hasRolledCurrentTurn = false;
                    }
                }
                else
                {
                    if (m_gameLogic.GetRemainingSteps() > 0)
                    {
                        m_gameLogic.ForceEndTurn();
                    }
                    m_turnCount++;
                    m_hasRolledCurrentTurn = false;
                }
            }
        }
    }
    // フェーズ5後半：王撃破が決まった後のクライマックス演出
    else
    {
        if (!m_kingDefeatedOccurred)
        {
            m_kingDefeatedOccurred = true;
            m_isWhiteFlash = true;
            m_fadeAlpha = 1.0f;
        }

        m_postDefeatTimer += dt;
        if (!m_spawnedKingParticles)
        {
            m_spawnedKingParticles = true;
            m_particleManager.SpawnClickParticles(screenWidth * 0.5f, screenHeight * 0.42f, 80);
        }

        if (m_postDefeatTimer < 1.1f)
        {
            m_isWhiteFlash = true;
            m_fadeAlpha = (std::max)(0.0f, 1.0f - (m_postDefeatTimer / 1.1f));
        }
        else if (m_postDefeatTimer < 2.4f)
        {
            m_isWhiteFlash = false;
            m_fadeAlpha = std::clamp((m_postDefeatTimer - 1.1f) / 1.15f, 0.0f, 1.0f);
        }
        else
        {
            m_videoRecorder.StopRecording();
            sceneController.RequestSwitch(SceneId::TitleScene);
            return;
        }
    }

    UpdateTrailerCamera(dt, m_elapsedTime);
    m_cameraManager.Update(dt, kbState, m_keyboardTracker, false);
}

// 試合展開（青無敗の攻防 → 逆王手ピンチ → ラスト逆転）に連動したシネマティックカメラ制御
void TrailerIntroScene::UpdateTrailerCamera(float dt, float elapsedTime)
{
    DirectX::SimpleMath::Vector3 desiredTarget = DirectX::SimpleMath::Vector3::Zero;
    float desiredPitch = 45.0f;
    float desiredDistance = 30.0f;

    if (!m_dropAnimator.IsFinished())
    {
        desiredPitch = 46.0f;
        desiredDistance = 31.0f;
        desiredTarget = DirectX::SimpleMath::Vector3::Zero;
    }
    else if (m_kingDefeatedOccurred)
    {
        desiredPitch = 34.0f;
        desiredDistance = 22.0f;
        desiredTarget = DirectX::SimpleMath::Vector3::Lerp(DirectX::SimpleMath::Vector3::Zero, m_enemyKingPos, 0.50f);

        if (m_postDefeatTimer < 0.85f)
        {
            const float power = (1.0f - (m_postDefeatTimer / 0.85f)) * 0.45f;
            desiredTarget.x += std::sin(elapsedTime * 75.0f) * power;
            desiredTarget.y += std::cos(elapsedTime * 62.0f) * power * 0.5f;
        }
    }
    else if (m_turnCount == 13)
    {
        desiredPitch = 41.0f;
        desiredDistance = 26.5f;
        desiredTarget = DirectX::SimpleMath::Vector3::Lerp(DirectX::SimpleMath::Vector3::Zero, m_heroPos, 0.35f);
    }
    else if (m_turnCount >= 14)
    {
        desiredPitch = 37.0f;
        desiredDistance = 24.0f;
        desiredTarget = DirectX::SimpleMath::Vector3::Lerp(DirectX::SimpleMath::Vector3::Zero, m_enemyKingPos, 0.40f);
    }
    else if (!m_enemyBlownOccurred)
    {
        desiredPitch = 42.0f;
        desiredDistance = 28.0f;
        desiredTarget = DirectX::SimpleMath::Vector3::Lerp(DirectX::SimpleMath::Vector3::Zero, m_heroPos, 0.20f);
    }
    else
    {
        desiredPitch = 39.0f;
        desiredDistance = 26.5f;
        desiredTarget = DirectX::SimpleMath::Vector3::Lerp(DirectX::SimpleMath::Vector3::Zero, m_heroPos, 0.22f);
    }

    m_cameraManager.SetPitch(desiredPitch);
    m_cameraManager.SetDistance(desiredDistance);

    const DirectX::SimpleMath::Vector3 currentTarget = m_cameraManager.GetTarget();
    const float followSpeed = std::clamp(dt * 3.8f, 0.0f, 1.0f);
    m_cameraManager.SetTarget(DirectX::SimpleMath::Vector3::Lerp(currentTarget, desiredTarget, followSpeed));
}

// プロローグまたは本編盤面・駒・吹き飛ばし・背景・パーティクル・フェードを描画し、録画フレームをキャプチャする
void TrailerIntroScene::Render(GameContext& gameContext)
{
    ID3D11DeviceContext* context = gameContext.deviceResources.GetD3DDeviceContext();
    DirectX::CommonStates& states = gameContext.commonStates;

    const RECT outputSize = gameContext.deviceResources.GetOutputSize();
    const float screenWidth = static_cast<float>(outputSize.right - outputSize.left);
    const float screenHeight = static_cast<float>(outputSize.bottom - outputSize.top);

    if (m_isIntroPrologue)
    {
        RenderIntroPrologue(context, states, screenWidth, screenHeight);

        if (m_videoRecorder.IsRecording())
        {
            m_videoRecorder.CaptureFrame(context, gameContext.deviceResources.GetRenderTarget());
        }
        return;
    }

    const DirectX::SimpleMath::Matrix view = m_cameraManager.GetViewMatrix();
    const DirectX::SimpleMath::Matrix proj = m_cameraManager.GetProjectionMatrix(screenWidth, screenHeight);

    constexpr int INVALID = -1;
    m_field.Render(context, states, view, proj, INVALID, INVALID, INVALID, INVALID, false, {}, INVALID, INVALID,
                   m_gameLogic.GetTileColors());
    m_gameLogic.Render(context, states, view, proj);
    m_knockbackManager.Render(context, states, view, proj);
    m_environmentRenderer.Render(context, states, view, proj);

    m_particleManager.Render(context, screenWidth, screenHeight, states);

    if (m_fadeAlpha > 0.001f)
    {
        RenderScreenFade(context, states);
    }

    if (m_videoRecorder.IsRecording())
    {
        m_videoRecorder.CaptureFrame(context, gameContext.deviceResources.GetRenderTarget());
    }
}

// 画面全体を覆うフルスクリーン矩形をPrimitiveBatchで描画し、暗転フェードまたは白フラッシュ演出を行う
void TrailerIntroScene::RenderScreenFade(ID3D11DeviceContext* context, DirectX::CommonStates& states)
{
    if (!m_fadeEffect || !m_fadeBatch || !m_inputLayout)
    {
        return;
    }

    context->OMSetBlendState(states.NonPremultiplied(), nullptr, 0xFFFFFFFF);
    context->OMSetDepthStencilState(states.DepthNone(), 0);
    context->RSSetState(states.CullNone());

    m_fadeEffect->SetWorld(DirectX::SimpleMath::Matrix::Identity);
    m_fadeEffect->SetView(DirectX::SimpleMath::Matrix::Identity);
    m_fadeEffect->SetProjection(DirectX::SimpleMath::Matrix::Identity);
    m_fadeEffect->Apply(context);
    context->IASetInputLayout(m_inputLayout.Get());

    const DirectX::XMVECTORF32 color = m_isWhiteFlash ? DirectX::XMVECTORF32{{{1.0f, 1.0f, 1.0f, m_fadeAlpha}}}
                                                      : DirectX::XMVECTORF32{{{0.0f, 0.0f, 0.0f, m_fadeAlpha}}};

    m_fadeBatch->Begin();
    m_fadeBatch->DrawQuad(DirectX::VertexPositionColor(DirectX::SimpleMath::Vector3(-1.0f, 1.0f, 0.0f), color),
                          DirectX::VertexPositionColor(DirectX::SimpleMath::Vector3(1.0f, 1.0f, 0.0f), color),
                          DirectX::VertexPositionColor(DirectX::SimpleMath::Vector3(1.0f, -1.0f, 0.0f), color),
                          DirectX::VertexPositionColor(DirectX::SimpleMath::Vector3(-1.0f, -1.0f, 0.0f), color));
    m_fadeBatch->End();

    context->OMSetBlendState(states.Opaque(), nullptr, 0xFFFFFFFF);
    context->OMSetDepthStencilState(states.DepthDefault(), 0);
    context->RSSetState(states.CullCounterClockwise());
}