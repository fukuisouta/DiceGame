//--------------------------------------------------------------------------------------
// File: MultiSearchScene.h
// 作成者: 福井爽太
// 概要: オンライン対戦の募集中ルーム一覧取得・検索・パスワード入室モーダルを制御するシーンクラス
//--------------------------------------------------------------------------------------
#pragma once

#include <vector>
#include <string>
#include <cstdint>
#include "ImaseLib/SceneManager.h"
#include "GameContext.h"
#include "../SceneId.h"
#include "Network/NetworkPackets.h"

namespace MultiSearchConstants
{
    constexpr size_t PASSWORD_INPUT_BUFFER_SIZE = 4; // 3桁パスワード入力バッファサイズ（終端文字含む）
}

// 募集中ルーム一覧の検索・参加画面シーンクラス
class MultiSearchScene : public Imase::SceneBase<SceneId, GameContext>
{
public:
    MultiSearchScene() = default;
    ~MultiSearchScene() override = default;

    // シーン開始時の初期化および初回ルーム一覧リクエストを行う関数
    void OnEnter(GameContext& gameContext) override;

    // 毎フレームの自動一覧更新・パケット受信・入力処理を行う関数
    void Update(Imase::ISceneController<SceneId>& sceneController, GameContext& gameContext) override;

    // 毎フレームのImGuiルーム一覧およびパスワードダイアログ描画を行う関数
    void Render(GameContext& gameContext) override;

private:
    // サーバーからの受信パケット（ルーム一覧・参加結果・マッチング成立）を処理するヘルパー関数
    bool ProcessNetworkPackets(Imase::ISceneController<SceneId>& sceneController, GameContext& gameContext);

    // Escキー押下時のポップアップ閉鎖・ロビー帰還入力を処理するヘルパー関数
    void HandleEscapeInput(Imase::ISceneController<SceneId>& sceneController);

    // 画面上部のタイトルおよび「一覧を更新」「ロビーへ戻る」ヘッダーボタンを描画するヘルパー関数
    void RenderHeader(GameContext& gameContext);

    // ルーム一覧内の1件分のルーム情報カードおよび参加ボタンを描画するヘルパー関数
    void RenderRoomRow(GameContext& gameContext, const RoomSummaryInfo& room);

    // プライベート部屋参加時の3桁パスワード入力モーダルダイアログを描画するヘルパー関数
    void RenderPasswordModal(GameContext& gameContext);

private:
    std::vector<RoomSummaryInfo> m_roomList = {};
    float m_refreshTimer = 0.0f;
    std::string m_statusMsg = {};
    bool m_backToLobbyRequested = false;

    // パスワード入力ダイアログ用
    bool m_showPasswordPopup = false;
    uint32_t m_targetPrivateRoomId = 0;
    std::string m_targetHostName = {};
    char m_inputPassword[MultiSearchConstants::PASSWORD_INPUT_BUFFER_SIZE] = "";
};