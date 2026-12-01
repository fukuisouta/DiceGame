//--------------------------------------------------------------------------------------
// File: NetworkLobbyUI.h
// 作成者: 福井爽太
// 概要: オンライン対戦ロビー画面のImGui描画およびサーバー接続・プレイヤー名入力を制御するクラス
//--------------------------------------------------------------------------------------
#pragma once

#include <string>
#include <cstdint>

struct GameContext;

// オンラインロビーUI用定数定義
namespace LobbyUIConstants
{
    constexpr size_t BUFFER_SIZE = 64;                          // 入力バッファサイズ
    constexpr const char* DEFAULT_SERVER_IP = "129.225.179.35"; // 接続先専用サーバーIP（画面非表示）
    constexpr uint16_t DEFAULT_PORT = 46860;                    // ロビー接続ポート番号
    constexpr uint8_t PLAYER_ROLE_FIRST = 1;                    // プレイヤー1（先攻）ロール番号
    constexpr uint8_t PLAYER_ROLE_SECOND = 2;                   // プレイヤー2（後攻）ロール番号
}

// オンライン対戦ロビー画面のUI描画およびユーザー入力を制御するクラス
class NetworkLobbyUI
{
public:
    NetworkLobbyUI() = default;
    ~NetworkLobbyUI() = default;

    // 初期化処理
    void Initialize();

    // オンライン対戦ロビーUIの全画面描画を行う関数
    void Render(GameContext& gameContext);

    // 設定されたプレイヤーネーム文字列を取得する関数
    const std::string& GetPlayerName() const
    {
        return m_playerNameStr;
    }

    // UI表示の有効/非有効を切り替える関数
    void SetVisible(bool visible)
    {
        m_isVisible = visible;
    }

    // 現在UIが表示中かどうかを取得する関数
    bool IsVisible() const
    {
        return m_isVisible;
    }

private:
    // ロビー画面専用のImGuiスタイルおよびカラーテーマを適用する関数
    void ApplyLobbyStyle() const;

    // プレイヤー名入力セクションを描画する関数
    void RenderPlayerNameSection();

    // サーバー接続中のマッチング状態・切断ボタンを描画する関数
    void RenderConnectedSection(GameContext& gameContext);

    // サーバー未接続時の接続ボタン・ステータスを描画する関数
    void RenderDisconnectedSection(GameContext& gameContext);

private:
    bool m_isVisible = true; // UIを描画するかどうかのフラグ

    char m_playerNameBuffer[LobbyUIConstants::BUFFER_SIZE] = "Player"; // プレイヤー名入力用バッファ
    std::string m_playerNameStr = "Player";                            // 確定したプレイヤー表示名

    std::string m_statusMsg = "Ready"; // ロビー画面下部に表示する接続ステータスメッセージ
};