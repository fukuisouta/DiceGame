//--------------------------------------------------------------------------------------
// File: MultiSearchScene.h
// 作成者: 福井爽太
// 概要: オンライン対戦の募集中ルーム一覧取得・検索・パスワード入室モーダルを制御するシーンクラス
//--------------------------------------------------------------------------------------
#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include "../SceneId.h"
#include "GameContext.h"
#include "ImaseLib/SceneManager.h"
#include "Network/NetworkPackets.h"

// ============================================================================
// マルチサーチシーン定数定義
// ============================================================================
namespace MultiSearchConstants
{
    constexpr size_t PASSWORD_INPUT_BUFFER_SIZE = 4; // 3桁パスワード入力バッファサイズ（終端文字含む）
}

// ============================================================================
// 募集中ルーム一覧の検索・参加画面シーンクラス
// ============================================================================
class MultiSearchScene : public Imase::SceneBase<SceneId, GameContext>
{
public:
    MultiSearchScene() = default;
    ~MultiSearchScene() override = default;

    /// @brief シーン開始時の初期化および初回ルーム一覧リクエストを行う
    void OnEnter(GameContext& gameContext) override;

    /// @brief 毎フレームの自動一覧更新・パケット受信・入力処理を行う
    void Update(Imase::ISceneController<SceneId>& sceneController, GameContext& gameContext) override;

    /// @brief 毎フレームのImGuiルーム一覧およびパスワードダイアログ描画を行う
    void Render(GameContext& gameContext) override;

private:
    /// @brief サーバーからの受信パケット（ルーム一覧・参加結果・マッチング成立）を処理する
    bool ProcessNetworkPackets(Imase::ISceneController<SceneId>& sceneController, GameContext& gameContext);

    /// @brief Escキー押下時のポップアップ閉鎖・ロビー帰還入力を処理する
    void HandleEscapeInput(Imase::ISceneController<SceneId>& sceneController);

    /// @brief 画面上部のタイトルおよび「一覧を更新」「ロビーへ戻る」ヘッダーボタンを描画する
    void RenderHeader(GameContext& gameContext);

    /// @brief ルーム一覧内の1件分のルーム情報カードおよび参加ボタンを描画する
    void RenderRoomRow(GameContext& gameContext, const RoomSummaryInfo& room);

    /// @brief プライベート部屋参加時の3桁パスワード入力モーダルダイアログを描画する
    void RenderPasswordModal(GameContext& gameContext);

private:
    std::vector<RoomSummaryInfo> m_roomList = {}; // 取得済みの募集中ルーム一覧
    float m_refreshTimer = 0.0f;                  // 一覧自動更新用タイマー（秒）
    std::string m_statusMsg = {};                 // 画面上部に表示するステータスメッセージ
    bool m_backToLobbyRequested = false;          // ロビー帰還要求フラグ

    // パスワード入力ダイアログ用
    bool m_showPasswordPopup = false;                                            // パスワード入力モーダル表示フラグ
    uint32_t m_targetPrivateRoomId = 0;                                          // 参加対象のプライベートルームID
    std::string m_targetHostName = {};                                           // 参加対象ルームのホスト名
    char m_inputPassword[MultiSearchConstants::PASSWORD_INPUT_BUFFER_SIZE] = ""; // 入力された3桁パスワード文字列
};