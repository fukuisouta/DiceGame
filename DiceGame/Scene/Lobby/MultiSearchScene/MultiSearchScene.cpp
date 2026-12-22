//--------------------------------------------------------------------------------------
// File: MultiSearchScene.cpp
// 作成者: 福井爽太
// 概要: オンライン対戦の募集中ルーム一覧取得・検索・パスワード入室モーダルを制御するシーンクラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#pragma execution_character_set("utf-8")

#include "MultiSearchScene.h"
#include <algorithm>
#include <cstring>
#include "Network/NetworkPackets.h"
#include "imgui.h"

// ============================================================================
// マルチサーチ画面定数・ImGuiスタイル定義
// ============================================================================
namespace
{
    constexpr float ROOM_LIST_REFRESH_INTERVAL = 3.0f; // ルーム一覧の自動更新間隔（秒）
    constexpr uint8_t JOIN_RESULT_FAILED = 0;          // 参加失敗フラグ
    constexpr uint8_t JOIN_FAIL_WRONG_PASSWORD = 2;    // パスワード不一致エラーコード
    constexpr uint8_t GAME_MODE_ADVANCE = 1;           // アドバンスモード識別値

    // ImGuiレイアウト・スタイル定数
    constexpr float PANEL_MAX_WIDTH = 860.0f;    // メインパネル最大幅（px）
    constexpr float PANEL_MAX_HEIGHT = 600.0f;   // メインパネル最大高さ（px）
    constexpr float PANEL_SCREEN_MARGIN = 60.0f; // 画面端からの最小余白（px）
    constexpr float PANEL_PADDING_X = 20.0f;     // メインパネル横パディング（px）
    constexpr float PANEL_PADDING_Y = 18.0f;     // メインパネル縦パディング（px）
    constexpr float LIST_PADDING_X = 14.0f;      // リスト領域横パディング（px）
    constexpr float LIST_PADDING_Y = 12.0f;      // リスト領域縦パディング（px）
    constexpr float ROW_PADDING_X = 16.0f;       // ルーム行カード横パディング（px）
    constexpr float ROW_PADDING_Y = 12.0f;       // ルーム行カード縦パディング（px）
    constexpr float ROW_HEIGHT = 84.0f;          // ルーム行カード高さ（px）
    constexpr float HALF_SCALE = 0.5f;           // 中央揃え算出係数

    constexpr float TITLE_FONT_SCALE = 1.25f;   // タイトル文字倍率
    constexpr float NORMAL_FONT_SCALE = 1.0f;   // 通常文字倍率
    constexpr float BTN_REFRESH_WIDTH = 120.0f; // 「一覧を更新」ボタン幅（px）
    constexpr float BTN_BACK_WIDTH = 125.0f;    // 「ロビーへ戻る」ボタン幅（px）
    constexpr float HEADER_BTN_HEIGHT = 34.0f;  // ヘッダーボタン高さ（px）
    constexpr float HEADER_BTN_GAP = 10.0f;     // ヘッダーボタン同士の間隔（px）

    constexpr float HOST_NAME_OFFSET_X = 120.0f;   // ホスト名テキストX位置（px）
    constexpr float PRIVACY_TAG_OFFSET_X = 230.0f; // 公開区分タグX位置（px）
    constexpr float JOIN_BTN_WIDTH = 160.0f;       // 参加ボタン幅（px）
    constexpr float JOIN_BTN_HEIGHT = 44.0f;       // 参加ボタン高さ（px）

    constexpr float POPUP_INPUT_WIDTH = 180.0f; // モーダル内入力欄幅（px）
    constexpr float POPUP_BTN_WIDTH = 110.0f;   // モーダル内ボタン幅（px）
    constexpr float POPUP_BTN_HEIGHT = 36.0f;   // モーダル内ボタン高さ（px）

    // カラー定義
    const ImVec4 COL_TITLE_TEXT(0.35f, 0.85f, 1.00f, 1.00f);
    const ImVec4 COL_STATUS_TEXT(1.00f, 0.85f, 0.35f, 1.00f);
    const ImVec4 COL_ROOM_ID_TEXT(0.40f, 0.85f, 1.00f, 1.00f);
    const ImVec4 COL_PRIVATE_TAG(1.00f, 0.60f, 0.25f, 1.00f);
    const ImVec4 COL_PUBLIC_TAG(0.35f, 1.00f, 0.55f, 1.00f);
}

void MultiSearchScene::OnEnter(GameContext& gameContext)
{
    m_roomList.clear();
    m_refreshTimer = 0.0f;
    m_statusMsg = reinterpret_cast<const char*>(u8"ルーム一覧を取得中...");
    m_backToLobbyRequested = false;
    m_showPasswordPopup = false;
    m_targetPrivateRoomId = 0;
    m_inputPassword[0] = '\0';

    if (gameContext.networkManager.IsConnected())
    {
        gameContext.networkManager.SendRequestRoomList();
    }
}

bool MultiSearchScene::ProcessNetworkPackets(Imase::ISceneController<SceneId>& sceneController,
                                             GameContext& gameContext)
{
    std::vector<uint8_t> packet = {};
    while (gameContext.networkManager.PopPacket(packet))
    {
        if (packet.size() < sizeof(PacketHeader))
        {
            continue;
        }

        const auto* header = reinterpret_cast<const PacketHeader*>(packet.data());

        // ルーム一覧の受信
        if (header->type == PacketType::SC_RoomList && packet.size() >= sizeof(MsgRoomList))
        {
            const auto* listPkt = reinterpret_cast<const MsgRoomList*>(packet.data());
            m_roomList.clear();
            const size_t maxRooms = _countof(listPkt->rooms);
            for (size_t i = 0; i < listPkt->roomCount && i < maxRooms; ++i)
            {
                m_roomList.push_back(listPkt->rooms[i]);
            }
            m_statusMsg = m_roomList.empty() ? reinterpret_cast<const char*>(u8"現在募集中のルームはありません。")
                                             : reinterpret_cast<const char*>(u8"参加したいルームを選択してください。");
        }
        // 参加結果の受信
        else if (header->type == PacketType::SC_JoinRoomResult && packet.size() >= sizeof(MsgJoinRoomResult))
        {
            const auto* resPkt = reinterpret_cast<const MsgJoinRoomResult*>(packet.data());
            if (resPkt->success == JOIN_RESULT_FAILED)
            {
                if (resPkt->reason == JOIN_FAIL_WRONG_PASSWORD)
                {
                    m_statusMsg = reinterpret_cast<const char*>(u8"【エラー】パスワードが一致しません！");
                }
                else
                {
                    m_statusMsg = reinterpret_cast<const char*>(u8"【エラー】ルームが満員か既に解散されました。");
                }
                gameContext.networkManager.SendRequestRoomList();
            }
        }
        // マッチング成立通知（ホストが設定したモードのゲームシーンへ直接移行）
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

void MultiSearchScene::HandleEscapeInput(Imase::ISceneController<SceneId>& sceneController)
{
    const auto kbState = DirectX::Keyboard::Get().GetState();
    if (!kbState.IsKeyDown(DirectX::Keyboard::Keys::Escape))
    {
        return;
    }

    if (m_showPasswordPopup)
    {
        m_showPasswordPopup = false;
    }
    else
    {
        sceneController.RequestSwitch(SceneId::LobbyScene);
    }
}

void MultiSearchScene::Update(Imase::ISceneController<SceneId>& sceneController, GameContext& gameContext)
{
    gameContext.networkManager.Update();

    if (!gameContext.networkManager.IsConnected() || m_backToLobbyRequested)
    {
        sceneController.RequestSwitch(SceneId::LobbyScene);
        return;
    }

    const float dt = static_cast<float>(gameContext.timer.GetElapsedSeconds());
    m_refreshTimer += dt;
    if (m_refreshTimer >= ROOM_LIST_REFRESH_INTERVAL)
    {
        m_refreshTimer = 0.0f;
        gameContext.networkManager.SendRequestRoomList();
    }

    if (ProcessNetworkPackets(sceneController, gameContext))
    {
        return;
    }

    HandleEscapeInput(sceneController);
}

void MultiSearchScene::RenderHeader(GameContext& gameContext)
{
    ImGui::SetWindowFontScale(TITLE_FONT_SCALE);
    ImGui::TextColored(COL_TITLE_TEXT, reinterpret_cast<const char*>(u8"マルチサーチ（募集中ルーム一覧）"));
    ImGui::SetWindowFontScale(NORMAL_FONT_SCALE);

    const float headerAvailW = ImGui::GetContentRegionAvail().x;
    ImGui::SameLine(headerAvailW - (BTN_REFRESH_WIDTH + BTN_BACK_WIDTH + HEADER_BTN_GAP));
    if (ImGui::Button(reinterpret_cast<const char*>(u8"一覧を更新"), ImVec2(BTN_REFRESH_WIDTH, HEADER_BTN_HEIGHT)))
    {
        gameContext.networkManager.SendRequestRoomList();
    }
    ImGui::SameLine(0.0f, HEADER_BTN_GAP);
    if (ImGui::Button(reinterpret_cast<const char*>(u8"ロビーへ戻る"), ImVec2(BTN_BACK_WIDTH, HEADER_BTN_HEIGHT)))
    {
        m_backToLobbyRequested = true;
    }

    ImGui::Separator();
    ImGui::TextColored(COL_STATUS_TEXT, "%s", m_statusMsg.c_str());
    ImGui::Spacing();
}

void MultiSearchScene::RenderRoomRow(GameContext& gameContext, const RoomSummaryInfo& room)
{
    ImGui::PushID(static_cast<int>(room.roomId));

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(ROW_PADDING_X, ROW_PADDING_Y));
    ImGui::BeginChild("RoomRow", ImVec2(0.0f, ROW_HEIGHT), true,
                      ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);

    const float rowAvailW = ImGui::GetContentRegionAvail().x;

    // 左側：ルーム情報（2行）
    ImGui::BeginGroup();
    ImGui::TextColored(COL_ROOM_ID_TEXT, "Room #%u", room.roomId);
    ImGui::SameLine(HOST_NAME_OFFSET_X);
    ImGui::Text(reinterpret_cast<const char*>(u8"ホスト: %s"), room.hostName);

    ImGui::Spacing();

    ImGui::Text(reinterpret_cast<const char*>(u8"モード: %s"), (room.gameMode == GAME_MODE_ADVANCE)
                                                                   ? reinterpret_cast<const char*>(u8"アドバンス")
                                                                   : reinterpret_cast<const char*>(u8"オリジナル"));
    ImGui::SameLine(PRIVACY_TAG_OFFSET_X);
    if (room.isPrivate)
    {
        ImGui::TextColored(COL_PRIVATE_TAG, reinterpret_cast<const char*>(u8"[プライベート：PWあり]"));
    }
    else
    {
        ImGui::TextColored(COL_PUBLIC_TAG, reinterpret_cast<const char*>(u8"[フリー]"));
    }
    ImGui::EndGroup();

    // 右側：参加ボタン（カード内の右端に配置）
    ImGui::SameLine(rowAvailW - JOIN_BTN_WIDTH);
    ImGui::SetCursorPosY((ROW_HEIGHT - JOIN_BTN_HEIGHT) * HALF_SCALE);
    if (ImGui::Button(reinterpret_cast<const char*>(u8"このルームに参加"), ImVec2(JOIN_BTN_WIDTH, JOIN_BTN_HEIGHT)))
    {
        if (room.isPrivate)
        {
            m_targetPrivateRoomId = room.roomId;
            m_targetHostName = room.hostName;
            m_inputPassword[0] = '\0';
            m_showPasswordPopup = true;
        }
        else
        {
            gameContext.networkManager.SendJoinRoom(room.roomId, "");
        }
    }

    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::Spacing();
    ImGui::PopID();
}

void MultiSearchScene::RenderPasswordModal(GameContext& gameContext)
{
    if (m_showPasswordPopup)
    {
        ImGui::OpenPopup("PrivatePasswordPopup");
    }

    if (ImGui::BeginPopupModal("PrivatePasswordPopup", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::Text(reinterpret_cast<const char*>(u8"Room #%u（ホスト: %s）"), m_targetPrivateRoomId,
                    m_targetHostName.c_str());
        ImGui::Text(reinterpret_cast<const char*>(u8"3桁の数字パスワードを入力してください:"));
        ImGui::Spacing();

        ImGui::SetNextItemWidth(POPUP_INPUT_WIDTH);
        ImGui::InputText("##JoinPwInput", m_inputPassword, sizeof(m_inputPassword), ImGuiInputTextFlags_CharsDecimal);

        ImGui::Spacing();
        if (ImGui::Button(reinterpret_cast<const char*>(u8"参加する"), ImVec2(POPUP_BTN_WIDTH, POPUP_BTN_HEIGHT)))
        {
            gameContext.networkManager.SendJoinRoom(m_targetPrivateRoomId, m_inputPassword);
            m_showPasswordPopup = false;
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button(reinterpret_cast<const char*>(u8"キャンセル"), ImVec2(POPUP_BTN_WIDTH, POPUP_BTN_HEIGHT)))
        {
            m_showPasswordPopup = false;
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}

void MultiSearchScene::Render(GameContext& gameContext)
{
    ID3D11DeviceContext* context = gameContext.deviceResources.GetD3DDeviceContext();
    context->OMSetBlendState(gameContext.commonStates.AlphaBlend(), nullptr, 0xFFFFFFFF);
    context->OMSetDepthStencilState(gameContext.commonStates.DepthNone(), 0);

    const RECT outputSize = gameContext.deviceResources.GetOutputSize();
    const float screenWidth = static_cast<float>(outputSize.right - outputSize.left);
    const float screenHeight = static_cast<float>(outputSize.bottom - outputSize.top);

    ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f));
    ImGui::SetNextWindowSize(ImVec2(screenWidth, screenHeight));
    ImGui::Begin("FullMultiSearchWindow", nullptr,
                 ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);

    const float panelW = (std::min)(PANEL_MAX_WIDTH, screenWidth - PANEL_SCREEN_MARGIN);
    const float panelH = (std::min)(PANEL_MAX_HEIGHT, screenHeight - PANEL_SCREEN_MARGIN);
    ImGui::SetCursorPos(ImVec2((screenWidth - panelW) * HALF_SCALE, (screenHeight - panelH) * HALF_SCALE));

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(PANEL_PADDING_X, PANEL_PADDING_Y));
    ImGui::BeginChild("MultiSearchPanel", ImVec2(panelW, panelH), true,
                      ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);

    RenderHeader(gameContext);

    const float listHeight = ImGui::GetContentRegionAvail().y;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(LIST_PADDING_X, LIST_PADDING_Y));
    ImGui::BeginChild("RoomListScroll", ImVec2(0.0f, listHeight), true);

    for (size_t i = 0; i < m_roomList.size(); ++i)
    {
        RenderRoomRow(gameContext, m_roomList[i]);
    }

    ImGui::EndChild();
    ImGui::PopStyleVar();

    RenderPasswordModal(gameContext);

    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::End();

    gameContext.debugRenderer.Render(context, &gameContext.commonStates);
}