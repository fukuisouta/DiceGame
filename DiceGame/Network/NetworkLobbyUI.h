//--------------------------------------------------------------------------------------
// File: NetworkLobbyUI.h
// 作成者: 福井爽太
// 概要: オンライン対戦ロビー画面のImGui描画およびサーバー接続・プレイヤー名入力を制御するクラス
//--------------------------------------------------------------------------------------
#pragma once

#include <cstdint>
#include <string>

struct GameContext;

// ============================================================================
// オンラインロビーUI定数定義
// ============================================================================
namespace LobbyUIConstants
{
    constexpr size_t BUFFER_SIZE = 64;                          // プレイヤー名入力用バッファ長
    constexpr const char* DEFAULT_SERVER_IP = "129.225.179.35"; // 接続先専用サーバーIP（画面には表示しない）
    constexpr uint16_t DEFAULT_PORT = 46860;                    // ロビーサーバー接続ポート番号
    constexpr uint8_t PLAYER_ROLE_FIRST = 1;                    // プレイヤー1（先攻）ロール番号
    constexpr uint8_t PLAYER_ROLE_SECOND = 2;                   // プレイヤー2（後攻）ロール番号
}

// ============================================================================
// オンライン対戦ロビー画面のUI描画・入力制御クラス
// ============================================================================
class NetworkLobbyUI
{
public:
    NetworkLobbyUI() = default;
    ~NetworkLobbyUI() = default;

    /// @brief ロビーUIの初期化処理を行う
    void Initialize();

    /// @brief オンライン対戦ロビーUIを画面全体へ描画する
    /// @param gameContext 画面サイズおよびネットワークマネージャーを保持するゲームコンテキスト
    void Render(GameContext& gameContext);

    /// @brief 確定したプレイヤー表示名を取得する
    const std::string& GetPlayerName() const
    {
        return m_playerNameStr;
    }

    /// @brief ロビーUIの表示・非表示を切り替える
    void SetVisible(bool visible)
    {
        m_isVisible = visible;
    }

    /// @brief 現在ロビーUIが表示中かどうかを返す
    bool IsVisible() const
    {
        return m_isVisible;
    }

private:
    /// @brief ロビー画面専用のImGuiスタイルおよびカラーテーマを適用する
    void ApplyLobbyStyle() const;

    /// @brief プレイヤー名入力欄のセクションを描画する
    void RenderPlayerNameSection();

    /// @brief サーバー接続中のマッチング状況・切断ボタンを描画する
    void RenderConnectedSection(GameContext& gameContext);

    /// @brief サーバー未接続時の接続ボタン・ステータスメッセージを描画する
    void RenderDisconnectedSection(GameContext& gameContext);

private:
    bool m_isVisible = true; // UIを描画するかどうかのフラグ

    char m_playerNameBuffer[LobbyUIConstants::BUFFER_SIZE] = "Player"; // ImGui InputText 用の固定長バッファ
    std::string m_playerNameStr = "Player";                            // 確定済みのプレイヤー表示名
    std::string m_statusMsg = "Ready";                                 // 画面下部に表示する接続ステータス
};