//--------------------------------------------------------------------------------------
// File: LobbyScene.h
// 作成者: 福井爽太
// 概要: オンライン対戦ロビー（プレイヤー名登録・サーバー接続・ルーム作成・待機）を管理するシーンクラス
//--------------------------------------------------------------------------------------
#pragma once

#include <memory>
#include <vector>
#include <string>
#include <cstdint>
#include "ImaseLib/SceneManager.h"
#include "GameContext.h"
#include "../SceneId.h"
#include "Framework/SoundManager.h"

namespace LobbyConstants
{
    constexpr size_t PLAYER_NAME_BUFFER_SIZE = 32; // プレイヤー名入力バッファサイズ
    constexpr size_t PASSWORD_BUFFER_SIZE = 4;     // 3桁パスワード入力バッファサイズ（終端文字含む）
}

// オンライン対戦ロビー画面シーンクラス
class LobbyScene : public Imase::SceneBase<SceneId, GameContext>
{
public:
    LobbyScene() = default;
    ~LobbyScene() override = default;

    // シーン開始時の初期化処理を行う関数
    void OnEnter(GameContext& gameContext) override;

    // 毎フレームのシーン遷移・通信パケット・入力更新を行う関数
    void Update(Imase::ISceneController<SceneId>& sceneController, GameContext& gameContext) override;

    // 毎フレームのImGuiロビー画面描画を行う関数
    void Render(GameContext& gameContext) override;

private:
    enum class LobbyStep
    {
        NameAndConnect,  // 1. 名前登録 ＆ サーバー接続
        ChooseAction,    // 2. ルーム作成 or ルーム検索 選択
        CreateRoomSetup, // 3. ルーム作成設定（モード選択 ＆ フリー/3桁PW選択）
        WaitingForGuest  // 4. 対戦相手の入室待機中
    };

    // サーバーからの受信パケット（ルーム作成完了・マッチング成立）を処理するヘルパー関数
    bool ProcessNetworkPackets(Imase::ISceneController<SceneId>& sceneController, GameContext& gameContext);

    // Escキー押下時のキャンセル・タイトル帰還入力を処理するヘルパー関数
    void HandleEscapeInput(Imase::ISceneController<SceneId>& sceneController, GameContext& gameContext) const;

    // ロビー画面共通のImGuiスタイルおよびカラーテーマを設定するヘルパー関数
    static void ApplyLobbyImGuiStyle();

    // ステップ1（プレイヤー名入力・サーバー接続）のUIを描画するヘルパー関数
    void RenderNameAndConnectStep(GameContext& gameContext);

    // ステップ2（ルーム作成・検索の選択）のUIを描画するヘルパー関数
    void RenderChooseActionStep(GameContext& gameContext);

    // ステップ3（ゲームモード・公開設定のルーム作成）のUIを描画するヘルパー関数
    void RenderCreateRoomSetupStep(GameContext& gameContext);

    // ステップ4（対戦相手の入室待機画面）のUIを描画するヘルパー関数
    void RenderWaitingForGuestStep(GameContext& gameContext);

private:
    LobbyStep m_step = LobbyStep::NameAndConnect;

    char m_playerNameBuffer[LobbyConstants::PLAYER_NAME_BUFFER_SIZE] = "Player";
    std::string m_statusMsg = {};

    // ルーム作成用パラメータ
    int m_selectedGameMode = 0; // 0: オリジナルモード, 1: アドバンスモード
    int m_selectedPrivacy = 0;  // 0: フリー, 1: プライベート(3桁PW)
    char m_passwordBuffer[LobbyConstants::PASSWORD_BUFFER_SIZE] = "123";
    uint32_t m_createdRoomId = 0;
};