//--------------------------------------------------------------------------------------
// File: NetworkUI.h
// 作成者: 福井爽太
// 概要: デバッグ・テスト用の簡易ネットワーク接続設定ImGuiを描画・制御するクラス
//--------------------------------------------------------------------------------------
#pragma once

#include <string>
#include "Framework/NetworkManager.h"

// 簡易デバッグUI定数定義
namespace NetworkUIConstants
{
    constexpr size_t IP_BUFFER_SIZE = 64;  // IPアドレス入力バッファサイズ
    constexpr uint16_t DEBUG_PORT = 12345; // デバッグ接続テスト用ポート番号
}

// デバッグ・テスト用の簡易ネットワーク設定UIクラス
class NetworkUI
{
public:
    NetworkUI() = default;
    ~NetworkUI() = default;

    // 初期化：自身のローカルIPアドレスを取得する関数
    void Initialize();

    // ImGui によるテストUI描画を行う関数
    void RenderUI(NetworkManager& networkManager);

    // デバッグUIの表示状態を取得する関数
    bool IsVisible() const
    {
        return m_isVisible;
    }

    // デバッグUIの表示状態を設定する関数
    void SetVisible(bool visible)
    {
        m_isVisible = visible;
    }

private:
    // 現在の接続状態に応じてステータスメッセージを更新する関数
    void UpdateConnectionStatus(const NetworkManager& networkManager);

    // ホスト（部屋主）として待機するUIセクションを描画する関数
    void RenderHostSection(NetworkManager& networkManager);

    // クライアント（参加者）として接続するUIセクションを描画する関数
    void RenderClientSection(NetworkManager& networkManager);

private:
    bool m_isVisible = true;                                           // UI表示中フラグ
    char m_ipBuffer[NetworkUIConstants::IP_BUFFER_SIZE] = "127.0.0.1"; // IPアドレス入力バッファ
    std::string m_statusMsg = "Ready";                                 // 状態表示テキスト
};