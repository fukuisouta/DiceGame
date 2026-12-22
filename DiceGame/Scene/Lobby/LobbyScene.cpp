//--------------------------------------------------------------------------------------
// File: LobbyScene.cpp
// 作成者: 福井爽太
// 概要: オンライン対戦ロビー（プレイヤー名登録・サーバー接続・ルーム作成・待機）を管理するシーンクラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#pragma execution_character_set("utf-8")

#include "LobbyScene.h"
#include <algorithm>
#include <cctype>
#include <cstring>
#include "Framework/NetworkManager.h"
#include "Network/NetworkPackets.h"
#include "imgui.h"

// ============================================================================
// ロビー画面定数・ImGuiスタイル定義
// ============================================================================
namespace
{
    constexpr const char* SERVER_IP = "129.225.179.35"; // 接続先マッチングサーバーIP
    constexpr uint16_t SERVER_PORT = 46860;             // 接続先マッチングサーバーポート番号
    constexpr size_t PASSWORD_DIGIT_LENGTH = 3;         // プライベート部屋のパスワード桁数

    constexpr int GAME_MODE_ORIGINAL = 0; // オリジナルモード識別値
    constexpr int GAME_MODE_ADVANCE = 1;  // アドバンスモード識別値
    constexpr int PRIVACY_PUBLIC = 0;     // フリー公開区分
    constexpr int PRIVACY_PRIVATE = 1;    // プライベート公開区分

    constexpr const char* CMD_GOTO_SEARCH = "GOTO_SEARCH"; // マルチサーチ遷移要求コマンド
    constexpr const char* CMD_GOTO_TITLE = "GOTO_TITLE";   // タイトル遷移要求コマンド

    // ImGuiスタイル・レイアウト定数
    constexpr float STYLE_FRAME_ROUNDING = 6.0f;   // ボタン・入力欄の角丸半径（px）
    constexpr float STYLE_WINDOW_PADDING = 24.0f;  // ウィンドウ内側余白（px）
    constexpr float STYLE_ITEM_SPACING = 12.0f;    // UI要素間隔（px）
    constexpr float PANEL_MAX_WIDTH = 680.0f;      // 中央カード最大幅（px）
    constexpr float PANEL_MAX_HEIGHT = 520.0f;     // 中央カード最大高さ（px）
    constexpr float PANEL_SCREEN_MARGIN = 60.0f;   // 画面端からの最小余白（px）
    constexpr float HALF_SCALE = 0.5f;             // 中央揃え算出係数
    constexpr float TITLE_FONT_SCALE = 1.25f;      // タイトル文字倍率
    constexpr float NORMAL_FONT_SCALE = 1.0f;      // 通常文字倍率
    constexpr float INDENT_WIDTH = 24.0f;          // インデント幅（px）
    constexpr float PASSWORD_INPUT_WIDTH = 160.0f; // パスワード入力欄幅（px）

    constexpr float BTN_HEIGHT_CONNECT = 48.0f;     // 接続ボタン高さ（px）
    constexpr float BTN_HEIGHT_TITLE = 40.0f;       // タイトルへ戻るボタン高さ（px）
    constexpr float BTN_HEIGHT_ACTION = 56.0f;      // 行動選択ボタン高さ（px）
    constexpr float BTN_HEIGHT_DISCONNECT = 38.0f;  // 切断ボタン高さ（px）
    constexpr float BTN_HEIGHT_CREATE = 48.0f;      // ルーム作成ボタン高さ（px）
    constexpr float BTN_WIDTH_BACK = 140.0f;        // 戻るボタン幅（px）
    constexpr float BTN_HEIGHT_BACK = 36.0f;        // 戻るボタン高さ（px）
    constexpr float BTN_HEIGHT_CANCEL_ROOM = 42.0f; // 解散ボタン高さ（px）

    // カラー定義
    const ImVec4 COL_WINDOW_BG(0.05f, 0.08f, 0.14f, 0.90f);
    const ImVec4 COL_CHILD_BG(0.08f, 0.13f, 0.22f, 0.85f);
    const ImVec4 COL_BUTTON(0.18f, 0.42f, 0.72f, 0.95f);
    const ImVec4 COL_BUTTON_HOVERED(0.28f, 0.62f, 0.95f, 1.00f);
    const ImVec4 COL_TITLE_TEXT(0.35f, 0.85f, 1.00f, 1.00f);
    const ImVec4 COL_SUCCESS_TEXT(0.35f, 1.00f, 0.55f, 1.00f);
    const ImVec4 COL_ERROR_TEXT(1.00f, 0.45f, 0.45f, 1.00f);
    const ImVec4 COL_SUBHEADER_TEXT(0.40f, 0.85f, 1.00f, 1.00f);
    const ImVec4 COL_PRIVATE_TEXT(1.00f, 0.85f, 0.30f, 1.00f);
    const ImVec4 COL_WAITING_TEXT(1.00f, 0.90f, 0.40f, 1.00f);

    // 入力文字列が半角数字3桁であるかを検証する
    bool IsValid3DigitPassword(const char* pw)
    {
        if (std::strlen(pw) != PASSWORD_DIGIT_LENGTH)
        {
            return false;
        }
        return std::isdigit(static_cast<unsigned char>(pw[0])) && std::isdigit(static_cast<unsigned char>(pw[1])) &&
               std::isdigit(static_cast<unsigned char>(pw[2]));
    }
}

void LobbyScene::OnEnter(GameContext& gameContext)
{
    SoundManager::GetInstance().PlayBGM(BGMType::Lobby, true);

    // すでにサーバー接続済み（マルチサーチから戻ってきた場合など）なら行動選択画面へ
    if (gameContext.networkManager.IsConnected())
    {
        m_step = LobbyStep::ChooseAction;
        strncpy_s(m_playerNameBuffer, sizeof(m_playerNameBuffer),
                  gameContext.networkManager.GetLocalPlayerName().c_str(), _TRUNCATE);
    }
    else
    {
        m_step = LobbyStep::NameAndConnect;
    }

    m_createdRoomId = 0;
    m_statusMsg.clear();
}

bool LobbyScene::ProcessNetworkPackets(Imase::ISceneController<SceneId>& sceneController, GameContext& gameContext)
{
    std::vector<uint8_t> packet = {};
    while (gameContext.networkManager.PopPacket(packet))
    {
        if (packet.size() < sizeof(PacketHeader))
        {
            continue;
        }

        const auto* header = reinterpret_cast<const PacketHeader*>(packet.data());

        // ルーム作成完了通知
        if (header->type == PacketType::SC_RoomCreated && packet.size() >= sizeof(MsgRoomCreated))
        {
            const auto* createdPkt = reinterpret_cast<const MsgRoomCreated*>(packet.data());
            m_createdRoomId = createdPkt->roomId;
            m_step = LobbyStep::WaitingForGuest;
        }
        // マッチング成立通知（相手が入室した瞬間に直接ゲームシーンへ移行）
        else if (header->type == PacketType::SC_MatchStart && packet.size() >= sizeof(MsgMatchStart))
        {
            const auto* matchPkt = reinterpret_cast<const MsgMatchStart*>(packet.data());
            gameContext.networkManager.SetAssignedPlayerType(matchPkt->assignedPlayerType);
            gameContext.networkManager.SetOpponentName(matchPkt->opponentName);

            if (matchPkt->gameMode == GAME_MODE_ADVANCE)
            {
                sceneController.RequestSwitch(SceneId::AdvanceGamePlayScene);
            }
            else
            {
                sceneController.RequestSwitch(SceneId::OriginalGamePlayScene);
            }
            return true;
        }
    }
    return false;
}

void LobbyScene::HandleEscapeInput(Imase::ISceneController<SceneId>& sceneController, GameContext& gameContext) const
{
    const auto kbState = DirectX::Keyboard::Get().GetState();
    if (!kbState.IsKeyDown(DirectX::Keyboard::Keys::Escape))
    {
        return;
    }

    if (m_step == LobbyStep::WaitingForGuest)
    {
        gameContext.networkManager.SendCancelRoom();
    }
    else
    {
        gameContext.networkManager.ForceDisconnect();
        sceneController.RequestSwitch(SceneId::TitleScene);
    }
}

void LobbyScene::Update(Imase::ISceneController<SceneId>& sceneController, GameContext& gameContext)
{
    if (m_statusMsg == CMD_GOTO_SEARCH)
    {
        m_statusMsg.clear();
        sceneController.RequestSwitch(SceneId::MultiSearchScene);
        return;
    }
    if (m_statusMsg == CMD_GOTO_TITLE)
    {
        m_statusMsg.clear();
        gameContext.networkManager.ForceDisconnect();
        sceneController.RequestSwitch(SceneId::TitleScene);
        return;
    }

    gameContext.networkManager.Update();

    if (gameContext.networkManager.IsConnected())
    {
        if (ProcessNetworkPackets(sceneController, gameContext))
        {
            return;
        }
    }
    else if (m_step != LobbyStep::NameAndConnect)
    {
        m_step = LobbyStep::NameAndConnect;
        m_statusMsg = reinterpret_cast<const char*>(u8"サーバーから切断されました。");
    }

    const auto kbState = DirectX::Keyboard::Get().GetState();
    if (kbState.IsKeyDown(DirectX::Keyboard::Keys::Escape))
    {
        HandleEscapeInput(sceneController, gameContext);
        if (m_step == LobbyStep::WaitingForGuest)
        {
            m_step = LobbyStep::ChooseAction;
        }
    }
}

void LobbyScene::ApplyLobbyImGuiStyle()
{
    ImGuiStyle& style = ImGui::GetStyle();
    style.FrameRounding = STYLE_FRAME_ROUNDING;
    style.WindowPadding = ImVec2(STYLE_WINDOW_PADDING, STYLE_WINDOW_PADDING);
    style.ItemSpacing = ImVec2(STYLE_ITEM_SPACING, STYLE_ITEM_SPACING);
    style.Colors[ImGuiCol_WindowBg] = COL_WINDOW_BG;
    style.Colors[ImGuiCol_ChildBg] = COL_CHILD_BG;
    style.Colors[ImGuiCol_Button] = COL_BUTTON;
    style.Colors[ImGuiCol_ButtonHovered] = COL_BUTTON_HOVERED;
}

void LobbyScene::RenderNameAndConnectStep(GameContext& gameContext)
{
    ImGui::Text(reinterpret_cast<const char*>(u8"プレイヤー名を登録してください"));
    ImGui::SetNextItemWidth(-1.0f);
    ImGui::InputTextWithHint("##NameInput", reinterpret_cast<const char*>(u8"プレイヤー名を入力..."),
                             m_playerNameBuffer, sizeof(m_playerNameBuffer));

    ImGui::Spacing();
    ImGui::Spacing();

    if (ImGui::Button(reinterpret_cast<const char*>(u8"名前を確定してサーバーに接続する"),
                      ImVec2(-1.0f, BTN_HEIGHT_CONNECT)))
    {
        if (std::strlen(m_playerNameBuffer) == 0)
        {
            m_statusMsg = reinterpret_cast<const char*>(u8"プレイヤー名を入力してください。");
        }
        else if (gameContext.networkManager.ConnectToHost(SERVER_IP, SERVER_PORT))
        {
            gameContext.networkManager.SetLocalPlayerName(m_playerNameBuffer);
            m_statusMsg.clear();
            m_step = LobbyStep::ChooseAction;
        }
        else
        {
            m_statusMsg = reinterpret_cast<const char*>(
                u8"サーバー接続に失敗しました。通信環境またはサーバー稼働状態を確認してください。");
        }
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    if (ImGui::Button(reinterpret_cast<const char*>(u8"タイトルへ戻る"), ImVec2(-1.0f, BTN_HEIGHT_TITLE)))
    {
        m_statusMsg = CMD_GOTO_TITLE;
    }

    if (!m_statusMsg.empty())
    {
        ImGui::Spacing();
        ImGui::TextColored(COL_ERROR_TEXT, "%s", m_statusMsg.c_str());
    }
}

void LobbyScene::RenderChooseActionStep(GameContext& gameContext)
{
    ImGui::TextColored(COL_SUCCESS_TEXT, reinterpret_cast<const char*>(u8"接続完了！ プレイヤー名: %s"),
                       gameContext.networkManager.GetLocalPlayerName().c_str());
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    ImGui::Text(reinterpret_cast<const char*>(u8"プレイスタイルを選択してください："));
    ImGui::Spacing();

    if (ImGui::Button(reinterpret_cast<const char*>(u8"ルームを作成する（ホストとして待機）"),
                      ImVec2(-1.0f, BTN_HEIGHT_ACTION)))
    {
        m_statusMsg.clear();
        m_step = LobbyStep::CreateRoomSetup;
    }

    ImGui::Spacing();

    if (ImGui::Button(reinterpret_cast<const char*>(u8"ルームを検索する（マルチサーチへ移動）"),
                      ImVec2(-1.0f, BTN_HEIGHT_ACTION)))
    {
        m_statusMsg = CMD_GOTO_SEARCH;
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    if (ImGui::Button(reinterpret_cast<const char*>(u8"サーバーから切断して戻る"),
                      ImVec2(-1.0f, BTN_HEIGHT_DISCONNECT)))
    {
        gameContext.networkManager.ForceDisconnect();
        m_step = LobbyStep::NameAndConnect;
    }
}

void LobbyScene::RenderCreateRoomSetupStep(GameContext& gameContext)
{
    ImGui::TextColored(COL_SUBHEADER_TEXT, reinterpret_cast<const char*>(u8"【ルーム作成設定】"));
    ImGui::Spacing();

    ImGui::Text(reinterpret_cast<const char*>(u8"◆ 遊ぶゲームモードを選択:"));
    ImGui::RadioButton(reinterpret_cast<const char*>(u8"オリジナルモード"), &m_selectedGameMode, GAME_MODE_ORIGINAL);
    ImGui::RadioButton(reinterpret_cast<const char*>(u8"アドバンスモード"), &m_selectedGameMode, GAME_MODE_ADVANCE);

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    ImGui::Text(reinterpret_cast<const char*>(u8"◆ 公開設定を選択:"));
    ImGui::RadioButton(reinterpret_cast<const char*>(u8"フリー（誰でも検索から参加可能）"), &m_selectedPrivacy,
                       PRIVACY_PUBLIC);
    ImGui::RadioButton(reinterpret_cast<const char*>(u8"プライベート（数字3桁のパスワードを設定）"), &m_selectedPrivacy,
                       PRIVACY_PRIVATE);

    if (m_selectedPrivacy == PRIVACY_PRIVATE)
    {
        ImGui::Indent(INDENT_WIDTH);
        ImGui::Text(reinterpret_cast<const char*>(u8"パスワード（半角数字3桁）:"));
        ImGui::SetNextItemWidth(PASSWORD_INPUT_WIDTH);
        ImGui::InputText("##RoomPw", m_passwordBuffer, sizeof(m_passwordBuffer), ImGuiInputTextFlags_CharsDecimal);
        ImGui::Unindent(INDENT_WIDTH);
    }

    ImGui::Spacing();
    ImGui::Spacing();

    if (ImGui::Button(reinterpret_cast<const char*>(u8"この設定でルームを作成する"), ImVec2(-1.0f, BTN_HEIGHT_CREATE)))
    {
        if (m_selectedPrivacy == PRIVACY_PRIVATE && !IsValid3DigitPassword(m_passwordBuffer))
        {
            m_statusMsg = reinterpret_cast<const char*>(u8"パスワードは半角数字3桁（例: 123）で入力してください。");
        }
        else
        {
            m_statusMsg.clear();
            const bool isPrivate = (m_selectedPrivacy == PRIVACY_PRIVATE);
            gameContext.networkManager.SendCreateRoom(static_cast<uint8_t>(m_selectedGameMode), isPrivate,
                                                      isPrivate ? m_passwordBuffer : "");
        }
    }

    ImGui::Spacing();
    if (ImGui::Button(reinterpret_cast<const char*>(u8"戻る"), ImVec2(BTN_WIDTH_BACK, BTN_HEIGHT_BACK)))
    {
        m_statusMsg.clear();
        m_step = LobbyStep::ChooseAction;
    }

    if (!m_statusMsg.empty() && m_statusMsg != CMD_GOTO_SEARCH)
    {
        ImGui::Spacing();
        ImGui::TextColored(COL_ERROR_TEXT, "%s", m_statusMsg.c_str());
    }
}

void LobbyScene::RenderWaitingForGuestStep(GameContext& gameContext)
{
    ImGui::TextColored(COL_SUCCESS_TEXT, reinterpret_cast<const char*>(u8"ルームを作成しました！（Room #%u）"),
                       m_createdRoomId);
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    ImGui::Text(reinterpret_cast<const char*>(u8"ホスト名: %s"),
                gameContext.networkManager.GetLocalPlayerName().c_str());
    ImGui::Text(reinterpret_cast<const char*>(u8"ゲームモード: %s"),
                (m_selectedGameMode == GAME_MODE_ADVANCE) ? reinterpret_cast<const char*>(u8"アドバンスモード")
                                                          : reinterpret_cast<const char*>(u8"オリジナルモード"));

    if (m_selectedPrivacy == PRIVACY_PRIVATE)
    {
        ImGui::TextColored(COL_PRIVATE_TEXT,
                           reinterpret_cast<const char*>(u8"公開区分: プライベート [ パスワード: %s ]"),
                           m_passwordBuffer);
    }
    else
    {
        ImGui::TextColored(COL_SUBHEADER_TEXT, reinterpret_cast<const char*>(u8"公開区分: フリー（誰でも参加可）"));
    }

    ImGui::Spacing();
    ImGui::Spacing();
    ImGui::TextColored(COL_WAITING_TEXT, reinterpret_cast<const char*>(
                                             u8"対戦相手の入室を待っています... 入室すると自動でゲームが始まります！"));

    ImGui::Spacing();
    ImGui::Spacing();
    if (ImGui::Button(reinterpret_cast<const char*>(u8"ルームを解散して戻る"), ImVec2(-1.0f, BTN_HEIGHT_CANCEL_ROOM)))
    {
        gameContext.networkManager.SendCancelRoom();
        m_step = LobbyStep::ChooseAction;
    }
}

void LobbyScene::Render(GameContext& gameContext)
{
    ID3D11DeviceContext* context = gameContext.deviceResources.GetD3DDeviceContext();
    context->OMSetBlendState(gameContext.commonStates.AlphaBlend(), nullptr, 0xFFFFFFFF);
    context->OMSetDepthStencilState(gameContext.commonStates.DepthNone(), 0);

    const RECT outputSize = gameContext.deviceResources.GetOutputSize();
    const float screenWidth = static_cast<float>(outputSize.right - outputSize.left);
    const float screenHeight = static_cast<float>(outputSize.bottom - outputSize.top);

    ApplyLobbyImGuiStyle();

    ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f));
    ImGui::SetNextWindowSize(ImVec2(screenWidth, screenHeight));
    ImGui::Begin("FullLobbyScreen", nullptr,
                 ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove);

    const float panelW = (std::min)(PANEL_MAX_WIDTH, screenWidth - PANEL_SCREEN_MARGIN);
    const float panelH = (std::min)(PANEL_MAX_HEIGHT, screenHeight - PANEL_SCREEN_MARGIN);
    ImGui::SetCursorPos(ImVec2((screenWidth - panelW) * HALF_SCALE, (screenHeight - panelH) * HALF_SCALE));

    ImGui::BeginChild("LobbyCard", ImVec2(panelW, panelH), true);

    ImGui::SetWindowFontScale(TITLE_FONT_SCALE);
    ImGui::TextColored(COL_TITLE_TEXT, reinterpret_cast<const char*>(u8"オンライン対戦ロビー"));
    ImGui::SetWindowFontScale(NORMAL_FONT_SCALE);
    ImGui::Separator();
    ImGui::Spacing();

    if (m_step == LobbyStep::NameAndConnect)
    {
        RenderNameAndConnectStep(gameContext);
    }
    else if (m_step == LobbyStep::ChooseAction)
    {
        RenderChooseActionStep(gameContext);
    }
    else if (m_step == LobbyStep::CreateRoomSetup)
    {
        RenderCreateRoomSetupStep(gameContext);
    }
    else if (m_step == LobbyStep::WaitingForGuest)
    {
        RenderWaitingForGuestStep(gameContext);
    }

    ImGui::EndChild();
    ImGui::End();

    gameContext.debugRenderer.Render(context, &gameContext.commonStates);
}