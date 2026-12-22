//--------------------------------------------------------------------------------------
// File: NetworkUI.h
// 作成者: 福井爽太
// 概要: デバッグ・テスト用の簡易ネットワーク接続設定ImGuiを描画・制御するクラス
//--------------------------------------------------------------------------------------
#pragma once

#include <string>
#include "Framework/NetworkManager.h"

// ============================================================================
// 簡易デバッグUI定数定義
// ============================================================================
namespace NetworkUIConstants
{
    constexpr size_t IP_BUFFER_SIZE = 64;  // IPアドレス入力バッファ長
    constexpr uint16_t DEBUG_PORT = 12345; // ローカルデバッグ接続テスト用ポート番号
}

// ============================================================================
// デバッグ・テスト用の簡易ネットワーク設定UIクラス
// 本番のマッチングサーバーを使わず、LAN内・ローカルPC間で直接P2P接続確認を行う際に使用する
// ============================================================================
class NetworkUI
{
public:
    NetworkUI() = default;
    ~NetworkUI() = default;

    /// @brief 自身のローカルIPアドレスを取得して入力欄の初期値へ反映する
    void Initialize();

    /// @brief ImGuiによる接続テストUIを描画する
    /// @param networkManager ホスト待機・クライアント接続操作を行うネットワークマネージャー
    void RenderUI(NetworkManager& networkManager);

    /// @brief デバッグUIが現在表示中かどうかを返す
    bool IsVisible() const
    {
        return m_isVisible;
    }

    /// @brief デバッグUIの表示・非表示を切り替える
    void SetVisible(bool visible)
    {
        m_isVisible = visible;
    }

private:
    /// @brief 現在の接続状態に応じてステータスメッセージを更新する
    void UpdateConnectionStatus(const NetworkManager& networkManager);

    /// @brief ホスト（部屋主）として接続待機するUIセクションを描画する
    void RenderHostSection(NetworkManager& networkManager);

    /// @brief クライアント（参加者）として指定IPへ接続するUIセクションを描画する
    void RenderClientSection(NetworkManager& networkManager);

private:
    bool m_isVisible = true;                                           // UI表示中フラグ
    char m_ipBuffer[NetworkUIConstants::IP_BUFFER_SIZE] = "127.0.0.1"; // 接続先IPアドレス入力バッファ
    std::string m_statusMsg = "Ready";                                 // 現在の接続状態テキスト
};