//--------------------------------------------------------------------------------------
// File: NetworkUI.cpp
// 作成者: 福井爽太
// 概要: デバッグ・テスト用の簡易ネットワーク接続設定ImGuiを描画・制御するクラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "NetworkUI.h"
#include <cstring>
#include "imgui.h"

namespace NetworkUIStyleConstants
{
    constexpr float BUTTON_WIDTH = 280.0f; // テストUIボタン幅
    constexpr float BUTTON_HEIGHT = 40.0f; // テストUIボタン高さ
}

//--------------------------------------------------------------------------------------
// 初期化：ローカルIPアドレスを初期値として入力欄へ設定
//--------------------------------------------------------------------------------------
void NetworkUI::Initialize()
{
    const std::string localIpAddress = GetLocalIPAddress();
    if (!localIpAddress.empty())
    {
        strcpy_s(m_ipBuffer, sizeof(m_ipBuffer), localIpAddress.c_str());
    }
}

//--------------------------------------------------------------------------------------
// 現在の接続状態に応じたステータスメッセージ更新
//--------------------------------------------------------------------------------------
void NetworkUI::UpdateConnectionStatus(const NetworkManager& networkManager)
{
    if (!networkManager.IsConnected())
    {
        return;
    }

    switch (networkManager.GetMode())
    {
        case NetworkManager::Mode::Host:
            m_statusMsg = reinterpret_cast<const char*>(u8"部屋主（ホスト）として接続中");
            break;

        case NetworkManager::Mode::Client:
            m_statusMsg = reinterpret_cast<const char*>(u8"対戦相手の部屋に接続中");
            break;

        default:
            break;
    }
}

//--------------------------------------------------------------------------------------
// ホスト側UIセクションの描画
//--------------------------------------------------------------------------------------
void NetworkUI::RenderHostSection(NetworkManager& networkManager)
{
    ImGui::Text(reinterpret_cast<const char*>(u8"【自分で部屋を作る場合】"));
    if (ImGui::Button(reinterpret_cast<const char*>(u8"部屋を作って待機する"),
                      ImVec2(NetworkUIStyleConstants::BUTTON_WIDTH, NetworkUIStyleConstants::BUTTON_HEIGHT)))
    {
        if (networkManager.StartHost(NetworkUIConstants::DEBUG_PORT))
        {
            m_statusMsg = reinterpret_cast<const char*>(u8"対戦相手の接続を待っています...");
        }
        else
        {
            m_statusMsg = reinterpret_cast<const char*>(u8"部屋の作成に失敗しました");
        }
    }
}

//--------------------------------------------------------------------------------------
// クライアント側UIセクションの描画
//--------------------------------------------------------------------------------------
void NetworkUI::RenderClientSection(NetworkManager& networkManager)
{
    ImGui::Text(reinterpret_cast<const char*>(u8"【友達の部屋に入る場合】"));
    ImGui::InputText(reinterpret_cast<const char*>(u8"相手のIPアドレス"), m_ipBuffer, sizeof(m_ipBuffer));

    if (ImGui::Button(reinterpret_cast<const char*>(u8"相手の部屋に入る"),
                      ImVec2(NetworkUIStyleConstants::BUTTON_WIDTH, NetworkUIStyleConstants::BUTTON_HEIGHT)))
    {
        if (networkManager.ConnectToHost(m_ipBuffer, NetworkUIConstants::DEBUG_PORT))
        {
            m_statusMsg = reinterpret_cast<const char*>(u8"接続に成功しました！");
        }
        else
        {
            m_statusMsg = reinterpret_cast<const char*>(u8"接続に失敗しました（IPアドレスを確認してください）");
        }
    }
}

//--------------------------------------------------------------------------------------
// テストUI描画
//--------------------------------------------------------------------------------------
void NetworkUI::RenderUI(NetworkManager& networkManager)
{
    if (!m_isVisible)
    {
        return;
    }

    ImGui::Begin(reinterpret_cast<const char*>(u8"オンライン対戦設定"), &m_isVisible,
                 ImGuiWindowFlags_AlwaysAutoResize);

    UpdateConnectionStatus(networkManager);

    ImGui::Text(reinterpret_cast<const char*>(u8"現在の状態: %s"), m_statusMsg.c_str());
    ImGui::Separator();
    ImGui::Spacing();

    RenderHostSection(networkManager);

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    RenderClientSection(networkManager);

    ImGui::End();
}