//--------------------------------------------------------------------------------------
// File: NetworkLobbyUI.cpp
// 作成者: 福井爽太
// 概要: オンライン対戦ロビー画面のImGui描画およびサーバー接続・プレイヤー名入力を制御するクラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "NetworkLobbyUI.h"
#include <algorithm>
#include "GameContext.h"
#include "imgui.h"

// ============================================================================
// ロビー画面のImGuiレイアウト・サイズ定数
// ============================================================================
namespace LobbyStyleConstants
{
    constexpr float ROUNDING_ZERO = 0.0f;
    constexpr float ROUNDING_FRAME = 6.0f;
    constexpr float BORDER_SIZE_NONE = 0.0f;
    constexpr float BORDER_SIZE_THIN = 1.0f;

    constexpr float PADDING_WINDOW_X = 20.0f;
    constexpr float PADDING_WINDOW_Y = 20.0f;
    constexpr float PADDING_FRAME_X = 12.0f;
    constexpr float PADDING_FRAME_Y = 8.0f;
    constexpr float SPACING_ITEM_X = 12.0f;
    constexpr float SPACING_ITEM_Y = 10.0f;

    constexpr float PANEL_MAX_WIDTH = 660.0f;
    constexpr float PANEL_MAX_HEIGHT = 440.0f;
    constexpr float PANEL_MARGIN = 40.0f;
    constexpr float HALF_CENTER_RATIO = 0.5f;
    constexpr float FULL_ITEM_WIDTH = -1.0f; // ImGui仕様：-1.0で親パネル幅いっぱいまで広げる

    constexpr float FONT_SCALE_HEADER = 1.15f;
    constexpr float FONT_SCALE_NORMAL = 1.0f;

    constexpr float BUTTON_EXIT_HEIGHT = 38.0f;
    constexpr float BUTTON_ACTION_HEIGHT = 44.0f;
}

//--------------------------------------------------------------------------------------
// 初期化処理
//--------------------------------------------------------------------------------------
void NetworkLobbyUI::Initialize()
{
    // セキュリティ上IPアドレスを画面へ露出しないため、ローカルIP取得・表示バッファ初期化は行わない
}

//--------------------------------------------------------------------------------------
// ロビー専用ImGuiカラー・レイアウトテーマの適用
//--------------------------------------------------------------------------------------
void NetworkLobbyUI::ApplyLobbyStyle() const
{
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = LobbyStyleConstants::ROUNDING_ZERO;
    style.FrameRounding = LobbyStyleConstants::ROUNDING_FRAME;
    style.PopupRounding = LobbyStyleConstants::ROUNDING_FRAME;
    style.WindowBorderSize = LobbyStyleConstants::BORDER_SIZE_NONE;
    style.FrameBorderSize = LobbyStyleConstants::BORDER_SIZE_THIN;

    style.WindowPadding = ImVec2(LobbyStyleConstants::PADDING_WINDOW_X, LobbyStyleConstants::PADDING_WINDOW_Y);
    style.FramePadding = ImVec2(LobbyStyleConstants::PADDING_FRAME_X, LobbyStyleConstants::PADDING_FRAME_Y);
    style.ItemSpacing = ImVec2(LobbyStyleConstants::SPACING_ITEM_X, LobbyStyleConstants::SPACING_ITEM_Y);

    ImVec4* colors = style.Colors;
    colors[ImGuiCol_Text] = ImVec4(0.95f, 0.96f, 0.98f, 1.00f);         // 基本テキスト（オフホワイト）
    colors[ImGuiCol_TextDisabled] = ImVec4(0.50f, 0.58f, 0.68f, 1.00f); // 補助テキスト（グレーブルー）
    colors[ImGuiCol_WindowBg] = ImVec4(0.05f, 0.08f, 0.14f, 0.85f);     // 全画面背景（半透明ダークネイビー）
    colors[ImGuiCol_ChildBg] = ImVec4(0.08f, 0.13f, 0.22f, 0.75f);      // 中央パネル背景
    colors[ImGuiCol_Border] = ImVec4(0.25f, 0.55f, 0.85f, 0.60f);       // パネル・入力欄の枠線

    colors[ImGuiCol_FrameBg] = ImVec4(0.12f, 0.18f, 0.28f, 0.90f);
    colors[ImGuiCol_FrameBgHovered] = ImVec4(0.18f, 0.28f, 0.42f, 1.00f);
    colors[ImGuiCol_FrameBgActive] = ImVec4(0.22f, 0.35f, 0.52f, 1.00f);

    colors[ImGuiCol_Button] = ImVec4(0.18f, 0.42f, 0.72f, 0.90f);
    colors[ImGuiCol_ButtonHovered] = ImVec4(0.28f, 0.62f, 0.95f, 1.00f);
    colors[ImGuiCol_ButtonActive] = ImVec4(0.12f, 0.32f, 0.58f, 1.00f);

    colors[ImGuiCol_CheckMark] = ImVec4(0.35f, 0.85f, 1.00f, 1.00f);
    colors[ImGuiCol_Separator] = ImVec4(0.25f, 0.45f, 0.70f, 0.50f);
}

//--------------------------------------------------------------------------------------
// プレイヤー名入力セクション描画
//--------------------------------------------------------------------------------------
void NetworkLobbyUI::RenderPlayerNameSection()
{
    ImGui::TextColored(ImVec4(0.80f, 0.88f, 0.98f, 1.00f), reinterpret_cast<const char*>(u8"プレイヤー名設定"));
    ImGui::SetNextItemWidth(LobbyStyleConstants::FULL_ITEM_WIDTH);

    if (ImGui::InputTextWithHint("##PlayerName", reinterpret_cast<const char*>(u8"名前を入力してください..."),
                                 m_playerNameBuffer, sizeof(m_playerNameBuffer)))
    {
        m_playerNameStr = m_playerNameBuffer;
    }
}

//--------------------------------------------------------------------------------------
// サーバー接続中の状態・切断ボタン描画
//--------------------------------------------------------------------------------------
void NetworkLobbyUI::RenderConnectedSection(GameContext& gameContext)
{
    ImGui::TextColored(ImVec4(0.20f, 1.00f, 0.40f, 1.00f),
                       reinterpret_cast<const char*>(u8"[ 状態：オンラインサーバーに接続中 ]"));
    ImGui::Spacing();

    const uint8_t playerRole = gameContext.networkManager.GetAssignedPlayerType();
    if (playerRole == LobbyUIConstants::PLAYER_ROLE_FIRST)
    {
        ImGui::TextColored(ImVec4(0.35f, 0.85f, 1.00f, 1.00f),
                           reinterpret_cast<const char*>(u8"マッチング成立！ あなたは【プレイヤー1 (先攻)】です！"));
    }
    else if (playerRole == LobbyUIConstants::PLAYER_ROLE_SECOND)
    {
        ImGui::TextColored(ImVec4(1.00f, 0.65f, 0.35f, 1.00f),
                           reinterpret_cast<const char*>(u8"マッチング成立！ あなたは【プレイヤー2 (後攻)】です！"));
    }
    else
    {
        ImGui::TextDisabled(
            reinterpret_cast<const char*>(u8"サーバーで対戦相手をマッチング中です... しばらくお待ちください。"));
    }

    ImGui::Spacing();

    if (ImGui::Button(reinterpret_cast<const char*>(u8"サーバーから切断する"),
                      ImVec2(LobbyStyleConstants::FULL_ITEM_WIDTH, LobbyStyleConstants::BUTTON_EXIT_HEIGHT)))
    {
        gameContext.networkManager.ForceDisconnect();
        m_statusMsg = reinterpret_cast<const char*>(u8"サーバーから切断しました。");
    }
}

//--------------------------------------------------------------------------------------
// サーバー未接続時の接続ボタン・ステータス描画
//--------------------------------------------------------------------------------------
void NetworkLobbyUI::RenderDisconnectedSection(GameContext& gameContext)
{
    ImGui::TextDisabled(reinterpret_cast<const char*>(
        u8"プレイヤー名を入力してボタンを押すと、オンライン対戦サーバーへ自動接続します。"));
    ImGui::Spacing();

    if (ImGui::Button(reinterpret_cast<const char*>(u8"サーバーに接続して対戦相手を探す"),
                      ImVec2(LobbyStyleConstants::FULL_ITEM_WIDTH, LobbyStyleConstants::BUTTON_ACTION_HEIGHT)))
    {
        const bool connected = gameContext.networkManager.ConnectToHost(LobbyUIConstants::DEFAULT_SERVER_IP,
                                                                        LobbyUIConstants::DEFAULT_PORT);
        if (connected)
        {
            m_statusMsg = reinterpret_cast<const char*>(u8"サーバーに接続しました！");
        }
        else
        {
            m_statusMsg = reinterpret_cast<const char*>(
                u8"接続に失敗しました。通信環境またはサーバー稼働状態を確認してください。");
        }
    }

    ImGui::Spacing();
    ImGui::TextDisabled(reinterpret_cast<const char*>(u8"状態: %s"), m_statusMsg.c_str());
}

//--------------------------------------------------------------------------------------
// ロビー画面全体の描画
//--------------------------------------------------------------------------------------
void NetworkLobbyUI::Render(GameContext& gameContext)
{
    if (!m_isVisible)
    {
        return;
    }

    ApplyLobbyStyle();

    const RECT outputSize = gameContext.deviceResources.GetOutputSize();
    const float screenWidth = static_cast<float>(outputSize.right - outputSize.left);
    const float screenHeight = static_cast<float>(outputSize.bottom - outputSize.top);

    ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f));
    ImGui::SetNextWindowSize(ImVec2(screenWidth, screenHeight));

    const ImGuiWindowFlags windowFlags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                                         ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
                                         ImGuiWindowFlags_NoBringToFrontOnFocus;

    ImGui::Begin("FullLobbyWindow", nullptr, windowFlags);

    const float panelWidth =
        (std::min)(LobbyStyleConstants::PANEL_MAX_WIDTH, screenWidth - LobbyStyleConstants::PANEL_MARGIN);
    const float panelHeight =
        (std::min)(LobbyStyleConstants::PANEL_MAX_HEIGHT, screenHeight - LobbyStyleConstants::PANEL_MARGIN);

    // 画面中央にメインパネルを配置する
    ImGui::SetCursorPos(ImVec2((screenWidth - panelWidth) * LobbyStyleConstants::HALF_CENTER_RATIO,
                               (screenHeight - panelHeight) * LobbyStyleConstants::HALF_CENTER_RATIO));

    ImGui::BeginChild("LobbyMainPanel", ImVec2(panelWidth, panelHeight), true, ImGuiWindowFlags_NoScrollbar);

    ImGui::SetWindowFontScale(LobbyStyleConstants::FONT_SCALE_HEADER);
    ImGui::TextColored(ImVec4(0.35f, 0.85f, 1.00f, 1.00f), reinterpret_cast<const char*>(u8"オンライン対戦ロビー"));
    ImGui::SetWindowFontScale(LobbyStyleConstants::FONT_SCALE_NORMAL);
    ImGui::Separator();
    ImGui::Spacing();

    RenderPlayerNameSection();

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    if (gameContext.networkManager.IsConnected())
    {
        RenderConnectedSection(gameContext);
    }
    else
    {
        RenderDisconnectedSection(gameContext);
    }

    ImGui::EndChild();
    ImGui::End();
}