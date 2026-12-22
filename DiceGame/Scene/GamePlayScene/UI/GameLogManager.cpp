//--------------------------------------------------------------------------------------
// File: GameLogManager.cpp
// 作成者: 福井爽太
// 概要: 対戦行動ログの蓄積・チャット吹き出し表示およびUIボタン管理クラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "GameLogManager.h"
#include <algorithm>
#include <WICTextureLoader.h>
#include "ImaseLib/DebugRenderer.h"

// ============================================================================
// チャット形式ログ描画スタイル定数定義
// ============================================================================
namespace ChatLogStyle
{
    constexpr const wchar_t* BUTTON_TEXTURE_PATH = L"Resources/Textures/LOG.png"; // 開閉ボタンテクスチャパス

    constexpr size_t MAX_CHARS_PER_LINE = 28;  // 吹き出し内1行あたりの最大文字数
    constexpr float NORMAL_SCALE = 1.0f;       // 通常時ボタン倍率
    constexpr float HOVER_SCALE = 1.05f;       // ボタンホバー時の拡大倍率
    constexpr float HALF_SCALE = 0.5f;         // 中心位置算出係数
    constexpr float SCROLL_SPEED = 48.0f;      // ホイール1ノッチあたりのスクロール量（px）
    constexpr wchar_t ASCII_MAX_CODE = 0x007F; // 半角ASCII文字の上限コード

    // パネル・領域サイズ
    constexpr float PANEL_MARGIN_X = 40.0f;        // 画面左右の余白（px）
    constexpr float PANEL_MARGIN_TOP = 90.0f;      // 上部余白（LOGボタンを避ける高さ）
    constexpr float PANEL_MARGIN_BOTTOM = 30.0f;   // 下部余白（px）
    constexpr float PANEL_MIN_WIDTH = 300.0f;      // パネル最小幅（px）
    constexpr float PANEL_MIN_HEIGHT = 200.0f;     // パネル最小高さ（px）
    constexpr float PANEL_BORDER_THICKNESS = 2.0f; // パネル外枠の太さ（px）
    constexpr float HEADER_HEIGHT = 44.0f;         // ヘッダーバー高さ（px）
    constexpr float STATUS_BAR_HEIGHT = 36.0f;     // 手数・陣地状況ステータスバー高さ（px）
    constexpr float CONTENT_PADDING_Y = 12.0f;     // コンテンツ上下余白（px）
    constexpr float CONTENT_MIN_HEIGHT = 50.0f;    // コンテンツ最小高さ（px）
    constexpr float STATUS_DIVIDER_H = 1.0f;       // ステータスバー下線太さ（px）

    // 吹き出し・テキストレイアウト
    constexpr float CHAT_SIDE_PADDING = 36.0f;       // パネル内側の左右余白（px）
    constexpr float BUBBLE_PAD_X = 20.0f;            // 吹き出し内の左右パディング（px）
    constexpr float BUBBLE_PAD_Y = 12.0f;            // 吹き出し内の上下パディング（px）
    constexpr float BUBBLE_TEXT_MARGIN = 16.0f;      // 吹き出し幅の余裕マージン（px）
    constexpr float LINE_HEIGHT = 26.0f;             // 1行あたりのテキスト高さ（px）
    constexpr float FULLWIDTH_CHAR_W = 22.5f;        // 全角1文字あたりの推定描画幅（px）
    constexpr float HALFWIDTH_CHAR_W = 12.5f;        // 半角1文字あたりの推定描画幅（px）
    constexpr float BUBBLE_MIN_WIDTH = 160.0f;       // 吹き出し最小幅（px）
    constexpr float BUBBLE_MAX_WIDTH_RATIO = 0.68f;  // パネル幅に対する吹き出し最大幅割合
    constexpr float ENTRY_GAP_Y = 20.0f;             // 吹き出し同士の縦間隔（px）
    constexpr float SPEAKER_LABEL_H = 24.0f;         // 「YOU / OPPONENT」ラベル高さ（px）
    constexpr float SPEAKER_LABEL_OFFSET_Y = -2.0f;  // ラベルY微調整（px）
    constexpr float SELF_LABEL_RIGHT_OFFSET = 52.0f; // 「YOU」ラベルの右端オフセット（px）

    // 吹き出し枠線・しっぽ形状
    constexpr float BUBBLE_BORDER_PLAYER = 2.0f; // プレイヤー吹き出しの枠線太さ（px）
    constexpr float BUBBLE_BORDER_SYSTEM = 1.5f; // システム通知枠線の太さ（px）
    constexpr float TAIL_SIZE = 12.0f;           // 吹き出ししっぽの突出幅（px）
    constexpr float TAIL_OFFSET_Y = 14.0f;       // 吹き出し上端からのしっぽ開始Y（px）
    constexpr float TAIL_HEIGHT = 14.0f;         // しっぽ底辺の高さ（px）

    // テキスト配置オフセット
    constexpr float HEADER_TEXT_OFFSET_X = 20.0f; // ヘッダーテキストX余白（px）
    constexpr float HEADER_TEXT_OFFSET_Y = 10.0f; // ヘッダーテキストY余白（px）
    constexpr float STATUS_TEXT_OFFSET_X = 20.0f; // ステータステキストX余白（px）
    constexpr float STATUS_TEXT_OFFSET_Y = 6.0f;  // ステータステキストY余白（px）

    // カラー定義
    const DirectX::SimpleMath::Vector4 COL_SCREEN_DIM(0.0f, 0.0f, 0.0f, 0.45f);
    const DirectX::SimpleMath::Vector4 COL_PANEL_BORDER(0.35f, 0.45f, 0.65f, 0.90f);
    const DirectX::SimpleMath::Vector4 COL_PANEL_BG(0.06f, 0.08f, 0.14f, 0.92f);
    const DirectX::SimpleMath::Vector4 COL_HEADER_BG(0.12f, 0.16f, 0.28f, 0.98f);
    const DirectX::SimpleMath::Vector4 COL_STATUS_BG(0.09f, 0.12f, 0.20f, 0.96f);
    const DirectX::SimpleMath::Vector4 COL_STATUS_DIVIDER(0.35f, 0.45f, 0.65f, 0.65f);

    const DirectX::SimpleMath::Vector4 COL_SELF_BORDER(0.30f, 0.65f, 1.00f, 0.95f);
    const DirectX::SimpleMath::Vector4 COL_SELF_FILL(0.12f, 0.32f, 0.58f, 0.95f);
    const DirectX::SimpleMath::Vector4 COL_SELF_LABEL(0.55f, 0.85f, 1.00f, 1.00f);

    const DirectX::SimpleMath::Vector4 COL_ENEMY_BORDER(1.00f, 0.45f, 0.35f, 0.95f);
    const DirectX::SimpleMath::Vector4 COL_ENEMY_FILL(0.48f, 0.16f, 0.16f, 0.95f);
    const DirectX::SimpleMath::Vector4 COL_ENEMY_LABEL(1.00f, 0.65f, 0.55f, 1.00f);

    const DirectX::SimpleMath::Vector4 COL_SYS_BORDER(0.85f, 0.72f, 0.25f, 0.90f);
    const DirectX::SimpleMath::Vector4 COL_SYS_FILL(0.18f, 0.17f, 0.12f, 0.92f);
    const DirectX::SimpleMath::Vector4 COL_SYS_TEXT(1.00f, 0.92f, 0.45f, 1.00f);

    const DirectX::SimpleMath::Vector4 COL_HEADER_TEXT(0.90f, 0.95f, 1.00f, 1.00f);
    const DirectX::SimpleMath::Vector4 COL_STATUS_TEXT(0.65f, 0.92f, 1.00f, 1.00f);
}

// ============================================================================
// 描画・計測ヘルパー
// ============================================================================
namespace
{
    // テキスト各行の最大推定ピクセル幅を計算する（全角・半角を区別）
    float MeasureTextPixelWidth(const std::wstring& text)
    {
        float maxW = 0.0f;
        float curW = 0.0f;
        for (const wchar_t ch : text)
        {
            if (ch == L'\n')
            {
                maxW = (std::max)(maxW, curW);
                curW = 0.0f;
            }
            else if (ch <= ChatLogStyle::ASCII_MAX_CODE)
            {
                curW += ChatLogStyle::HALFWIDTH_CHAR_W;
            }
            else
            {
                curW += ChatLogStyle::FULLWIDTH_CHAR_W;
            }
        }
        return (std::max)(maxW, curW);
    }

    // 単色2D矩形を描画する
    void DrawSolidRect(DirectX::PrimitiveBatch<DirectX::VertexPositionColor>* batch, float x, float y, float w, float h,
                       const DirectX::SimpleMath::Vector4& col)
    {
        const DirectX::VertexPositionColor v0(DirectX::SimpleMath::Vector3(x, y, 0.0f), col);
        const DirectX::VertexPositionColor v1(DirectX::SimpleMath::Vector3(x + w, y, 0.0f), col);
        const DirectX::VertexPositionColor v2(DirectX::SimpleMath::Vector3(x, y + h, 0.0f), col);
        const DirectX::VertexPositionColor v3(DirectX::SimpleMath::Vector3(x + w, y + h, 0.0f), col);
        batch->DrawTriangle(v0, v1, v2);
        batch->DrawTriangle(v2, v1, v3);
    }

    // 二重枠付き吹き出しボックスを描画する
    void DrawBubbleBox(DirectX::PrimitiveBatch<DirectX::VertexPositionColor>* batch, float x, float y, float w, float h,
                       float borderThickness, const DirectX::SimpleMath::Vector4& borderCol,
                       const DirectX::SimpleMath::Vector4& fillCol)
    {
        DrawSolidRect(batch, x - borderThickness, y - borderThickness, w + borderThickness * 2.0f,
                      h + borderThickness * 2.0f, borderCol);
        DrawSolidRect(batch, x, y, w, h, fillCol);
    }
}

void GameLogManager::Initialize(ID3D11Device* device, ID3D11DeviceContext* context)
{
    (void)context;
    m_logs.clear();
    m_showLogWindow = false;
    m_isButtonHovered = false;
    m_scrollY = 0.0f;
    m_maxScrollY = 0.0f;
    m_lastScrollWheel = 0;
    m_hasInitScrollWheel = false;

    DirectX::CreateWICTextureFromFile(device, ChatLogStyle::BUTTON_TEXTURE_PATH, nullptr,
                                      m_logButtonTexture.ReleaseAndGetAddressOf());

    DirectX::BasicEffect tempEffect(device);
    tempEffect.SetVertexColorEnabled(true);
    tempEffect.SetTextureEnabled(false);

    const void* shaderByteCode = nullptr;
    size_t byteCodeLength = 0;
    tempEffect.GetVertexShaderBytecode(&shaderByteCode, &byteCodeLength);
    device->CreateInputLayout(DirectX::VertexPositionColor::InputElements,
                              DirectX::VertexPositionColor::InputElementCount, shaderByteCode, byteCodeLength,
                              m_colorInputLayout.ReleaseAndGetAddressOf());
}

GameLogManager::LogSpeaker GameLogManager::DetectSpeaker(const std::wstring& message)
{
    if (message.rfind(L"あなた", 0) == 0)
    {
        return LogSpeaker::Self;
    }
    if (message.rfind(L"あいて", 0) == 0 || message.rfind(L"相手", 0) == 0)
    {
        return LogSpeaker::Enemy;
    }
    return LogSpeaker::System;
}

std::wstring GameLogManager::WrapLogText(const std::wstring& message, size_t& outLineCount, size_t& outMaxChars)
{
    std::wstring wrapped = {};
    size_t currentChars = 0;
    outLineCount = 1;
    outMaxChars = 1;

    for (const wchar_t ch : message)
    {
        if (ch == L'\n')
        {
            outMaxChars = (std::max)(outMaxChars, currentChars);
            currentChars = 0;
            outLineCount++;
            wrapped += ch;
            continue;
        }

        if (currentChars >= ChatLogStyle::MAX_CHARS_PER_LINE)
        {
            outMaxChars = (std::max)(outMaxChars, currentChars);
            wrapped += L'\n';
            currentChars = 0;
            outLineCount++;
        }

        wrapped += ch;
        currentChars++;
    }
    outMaxChars = (std::max)(outMaxChars, currentChars);
    return wrapped;
}

void GameLogManager::AddLog(const std::wstring& message)
{
    LogEntry entry = {};
    entry.speaker = DetectSpeaker(message);
    entry.text = WrapLogText(message, entry.lineCount, entry.maxLineChars);

    m_logs.push_back(std::move(entry));

    // 新しいログが追加されたら一番下（最新）へ自動スクロール
    m_scrollY = 0.0f;
}

void GameLogManager::Update(const DirectX::Mouse::State& mouseState, float screenWidth, float screenHeight)
{
    (void)screenWidth;
    (void)screenHeight;

    m_isButtonHovered = (mouseState.x >= m_logButtonRect.left && mouseState.x <= m_logButtonRect.right &&
                         mouseState.y >= m_logButtonRect.top && mouseState.y <= m_logButtonRect.bottom);

    if (!m_hasInitScrollWheel)
    {
        m_lastScrollWheel = mouseState.scrollWheelValue;
        m_hasInitScrollWheel = true;
    }

    const int scrollDelta = mouseState.scrollWheelValue - m_lastScrollWheel;
    m_lastScrollWheel = mouseState.scrollWheelValue;

    if (m_showLogWindow && scrollDelta != 0)
    {
        m_scrollY += (scrollDelta > 0) ? ChatLogStyle::SCROLL_SPEED : -ChatLogStyle::SCROLL_SPEED;
        m_scrollY = std::clamp(m_scrollY, 0.0f, m_maxScrollY);
    }
}

void GameLogManager::ToggleWindow()
{
    m_showLogWindow = !m_showLogWindow;
    if (m_showLogWindow)
    {
        m_scrollY = 0.0f;
    }
}

bool GameLogManager::IsButtonClicked(DirectX::Mouse::ButtonStateTracker& tracker) const
{
    return m_isButtonHovered && (tracker.leftButton == DirectX::Mouse::ButtonStateTracker::PRESSED);
}

void GameLogManager::RenderButton(ID3D11DeviceContext* context,
                                  DirectX::PrimitiveBatch<DirectX::VertexPositionTexture>* batch,
                                  DirectX::BasicEffect* effect, ID3D11InputLayout* inputLayout)
{
    if (!m_logButtonTexture || !batch || !effect)
    {
        return;
    }

    const float baseW = static_cast<float>(m_logButtonRect.right - m_logButtonRect.left);
    const float baseH = static_cast<float>(m_logButtonRect.bottom - m_logButtonRect.top);
    const float scale = m_isButtonHovered ? ChatLogStyle::HOVER_SCALE : ChatLogStyle::NORMAL_SCALE;

    const float bWidth = baseW * scale;
    const float bHeight = baseH * scale;

    // 中心基準で拡大縮小するため、増分の半分だけ左上座標を補正する
    const float btnX = static_cast<float>(m_logButtonRect.left) - (bWidth - baseW) * ChatLogStyle::HALF_SCALE;
    const float btnY = static_cast<float>(m_logButtonRect.top) - (bHeight - baseH) * ChatLogStyle::HALF_SCALE;

    context->IASetInputLayout(inputLayout);
    effect->SetTexture(m_logButtonTexture.Get());
    effect->Apply(context);

    batch->Begin();
    const DirectX::VertexPositionTexture v0(DirectX::SimpleMath::Vector3(btnX, btnY, 0.0f),
                                            DirectX::SimpleMath::Vector2(0.0f, 0.0f));
    const DirectX::VertexPositionTexture v1(DirectX::SimpleMath::Vector3(btnX + bWidth, btnY, 0.0f),
                                            DirectX::SimpleMath::Vector2(1.0f, 0.0f));
    const DirectX::VertexPositionTexture v2(DirectX::SimpleMath::Vector3(btnX, btnY + bHeight, 0.0f),
                                            DirectX::SimpleMath::Vector2(0.0f, 1.0f));
    const DirectX::VertexPositionTexture v3(DirectX::SimpleMath::Vector3(btnX + bWidth, btnY + bHeight, 0.0f),
                                            DirectX::SimpleMath::Vector2(1.0f, 1.0f));
    batch->DrawTriangle(v0, v1, v2);
    batch->DrawTriangle(v2, v1, v3);
    batch->End();
}

GameLogManager::PanelBounds GameLogManager::CalculatePanelBounds(float screenWidth, float screenHeight) const
{
    PanelBounds bounds = {};
    bounds.panelX = ChatLogStyle::PANEL_MARGIN_X;
    bounds.panelY = ChatLogStyle::PANEL_MARGIN_TOP;
    bounds.panelW = (std::max)(ChatLogStyle::PANEL_MIN_WIDTH, screenWidth - ChatLogStyle::PANEL_MARGIN_X * 2.0f);
    bounds.panelH = (std::max)(ChatLogStyle::PANEL_MIN_HEIGHT,
                               screenHeight - ChatLogStyle::PANEL_MARGIN_TOP - ChatLogStyle::PANEL_MARGIN_BOTTOM);

    bounds.statusBarY = bounds.panelY + ChatLogStyle::HEADER_HEIGHT;
    bounds.contentTop = bounds.statusBarY + ChatLogStyle::STATUS_BAR_HEIGHT + ChatLogStyle::CONTENT_PADDING_Y;
    bounds.contentBottom = bounds.panelY + bounds.panelH - ChatLogStyle::CONTENT_PADDING_Y;
    bounds.contentHeight = (std::max)(ChatLogStyle::CONTENT_MIN_HEIGHT, bounds.contentBottom - bounds.contentTop);
    return bounds;
}

std::vector<GameLogManager::LayoutItem> GameLogManager::BuildLayout(const PanelBounds& bounds, float& outBaseOffsetY)
{
    std::vector<LayoutItem> layoutItems = {};
    layoutItems.reserve(m_logs.size());

    const float maxBubbleW = bounds.panelW * ChatLogStyle::BUBBLE_MAX_WIDTH_RATIO;
    float totalContentH = 0.0f;

    for (size_t i = 0; i < m_logs.size(); ++i)
    {
        const auto& entry = m_logs[i];

        const float textW = MeasureTextPixelWidth(entry.text) + ChatLogStyle::BUBBLE_TEXT_MARGIN;
        const float boxW =
            std::clamp(textW + ChatLogStyle::BUBBLE_PAD_X * 2.0f, ChatLogStyle::BUBBLE_MIN_WIDTH, maxBubbleW);
        const float boxH =
            static_cast<float>(entry.lineCount) * ChatLogStyle::LINE_HEIGHT + ChatLogStyle::BUBBLE_PAD_Y * 2.0f;

        const float labelH = (entry.speaker == LogSpeaker::System) ? 0.0f : ChatLogStyle::SPEAKER_LABEL_H;
        const float blockH = labelH + boxH;

        LayoutItem item = {};
        item.logIndex = i;
        item.boxW = boxW;
        item.boxH = boxH;
        item.boxY = totalContentH + labelH;

        if (entry.speaker == LogSpeaker::Self)
        {
            item.boxX = (bounds.panelX + bounds.panelW) - ChatLogStyle::CHAT_SIDE_PADDING - boxW;
        }
        else if (entry.speaker == LogSpeaker::Enemy)
        {
            item.boxX = bounds.panelX + ChatLogStyle::CHAT_SIDE_PADDING;
        }
        else
        {
            item.boxX = bounds.panelX + (bounds.panelW - boxW) * ChatLogStyle::HALF_SCALE;
        }

        layoutItems.push_back(item);
        totalContentH += blockH + ChatLogStyle::ENTRY_GAP_Y;
    }

    if (totalContentH > ChatLogStyle::ENTRY_GAP_Y)
    {
        totalContentH -= ChatLogStyle::ENTRY_GAP_Y;
    }

    m_maxScrollY = (std::max)(0.0f, totalContentH - bounds.contentHeight);
    m_scrollY = std::clamp(m_scrollY, 0.0f, m_maxScrollY);

    // 履歴が表示領域に収まる間は上詰め、あふれたら最新ログを下端基準で表示する
    outBaseOffsetY = (totalContentH <= bounds.contentHeight) ? bounds.contentTop
                                                             : (bounds.contentBottom - totalContentH + m_scrollY);

    return layoutItems;
}

void GameLogManager::RenderPanelBackground(DirectX::PrimitiveBatch<DirectX::VertexPositionColor>* batchColor,
                                           const PanelBounds& bounds, float screenWidth, float screenHeight) const
{
    DrawSolidRect(batchColor, 0.0f, 0.0f, screenWidth, screenHeight, ChatLogStyle::COL_SCREEN_DIM);

    const float border = ChatLogStyle::PANEL_BORDER_THICKNESS;
    DrawSolidRect(batchColor, bounds.panelX - border, bounds.panelY - border, bounds.panelW + border * 2.0f,
                  bounds.panelH + border * 2.0f, ChatLogStyle::COL_PANEL_BORDER);
    DrawSolidRect(batchColor, bounds.panelX, bounds.panelY, bounds.panelW, bounds.panelH, ChatLogStyle::COL_PANEL_BG);
    DrawSolidRect(batchColor, bounds.panelX, bounds.panelY, bounds.panelW, ChatLogStyle::HEADER_HEIGHT,
                  ChatLogStyle::COL_HEADER_BG);

    DrawSolidRect(batchColor, bounds.panelX, bounds.statusBarY, bounds.panelW, ChatLogStyle::STATUS_BAR_HEIGHT,
                  ChatLogStyle::COL_STATUS_BG);
    DrawSolidRect(batchColor, bounds.panelX, bounds.statusBarY + ChatLogStyle::STATUS_BAR_HEIGHT - 1.0f, bounds.panelW,
                  ChatLogStyle::STATUS_DIVIDER_H, ChatLogStyle::COL_STATUS_DIVIDER);
}

void GameLogManager::RenderBubbles(DirectX::PrimitiveBatch<DirectX::VertexPositionColor>* batchColor,
                                   const PanelBounds& bounds, const std::vector<LayoutItem>& layoutItems,
                                   float baseOffsetY) const
{
    for (const auto& item : layoutItems)
    {
        const auto& entry = m_logs[item.logIndex];
        const float drawY = baseOffsetY + item.boxY;
        const float topEdge = drawY - ((entry.speaker == LogSpeaker::System) ? 0.0f : ChatLogStyle::SPEAKER_LABEL_H);
        const float bottomEdge = drawY + item.boxH;

        if (topEdge < bounds.contentTop || bottomEdge > bounds.contentBottom)
        {
            continue;
        }

        if (entry.speaker == LogSpeaker::Self)
        {
            DrawBubbleBox(batchColor, item.boxX, drawY, item.boxW, item.boxH, ChatLogStyle::BUBBLE_BORDER_PLAYER,
                          ChatLogStyle::COL_SELF_BORDER, ChatLogStyle::COL_SELF_FILL);

            const float tailX = item.boxX + item.boxW;
            const float tailY = drawY + ChatLogStyle::TAIL_OFFSET_Y;
            const DirectX::VertexPositionColor t0(DirectX::SimpleMath::Vector3(tailX, tailY, 0.0f),
                                                  ChatLogStyle::COL_SELF_BORDER);
            const DirectX::VertexPositionColor t1(
                DirectX::SimpleMath::Vector3(tailX + ChatLogStyle::TAIL_SIZE,
                                             tailY + ChatLogStyle::TAIL_HEIGHT * ChatLogStyle::HALF_SCALE, 0.0f),
                ChatLogStyle::COL_SELF_BORDER);
            const DirectX::VertexPositionColor t2(
                DirectX::SimpleMath::Vector3(tailX, tailY + ChatLogStyle::TAIL_HEIGHT, 0.0f),
                ChatLogStyle::COL_SELF_BORDER);
            batchColor->DrawTriangle(t0, t1, t2);
        }
        else if (entry.speaker == LogSpeaker::Enemy)
        {
            DrawBubbleBox(batchColor, item.boxX, drawY, item.boxW, item.boxH, ChatLogStyle::BUBBLE_BORDER_PLAYER,
                          ChatLogStyle::COL_ENEMY_BORDER, ChatLogStyle::COL_ENEMY_FILL);

            const float tailX = item.boxX;
            const float tailY = drawY + ChatLogStyle::TAIL_OFFSET_Y;
            const DirectX::VertexPositionColor t0(DirectX::SimpleMath::Vector3(tailX, tailY, 0.0f),
                                                  ChatLogStyle::COL_ENEMY_BORDER);
            const DirectX::VertexPositionColor t1(
                DirectX::SimpleMath::Vector3(tailX, tailY + ChatLogStyle::TAIL_HEIGHT, 0.0f),
                ChatLogStyle::COL_ENEMY_BORDER);
            const DirectX::VertexPositionColor t2(
                DirectX::SimpleMath::Vector3(tailX - ChatLogStyle::TAIL_SIZE,
                                             tailY + ChatLogStyle::TAIL_HEIGHT * ChatLogStyle::HALF_SCALE, 0.0f),
                ChatLogStyle::COL_ENEMY_BORDER);
            batchColor->DrawTriangle(t0, t1, t2);
        }
        else
        {
            DrawBubbleBox(batchColor, item.boxX, drawY, item.boxW, item.boxH, ChatLogStyle::BUBBLE_BORDER_SYSTEM,
                          ChatLogStyle::COL_SYS_BORDER, ChatLogStyle::COL_SYS_FILL);
        }
    }
}

void GameLogManager::RenderTexts(Imase::DebugRenderer& debugRenderer, const PanelBounds& bounds,
                                 const std::vector<LayoutItem>& layoutItems, float baseOffsetY, int currentTurn,
                                 int maxTurns, int p1PaintedTiles, int p2PaintedTiles, bool showPaintedTiles) const
{
    debugRenderer.DrawText(DirectX::SimpleMath::Vector2(bounds.panelX + ChatLogStyle::HEADER_TEXT_OFFSET_X,
                                                        bounds.panelY + ChatLogStyle::HEADER_TEXT_OFFSET_Y),
                           ChatLogStyle::COL_HEADER_TEXT, L"BATTLE LOG  (ホイールでスクロール / LOGボタンで閉じる)");

    const int remainingTurns = (std::max)(0, maxTurns - currentTurn);
    wchar_t statusBuf[LogConstants::STATUS_BUFFER_SIZE] = {};
    if (showPaintedTiles)
    {
        swprintf_s(statusBuf,
                   L"【現在手数】 %d / %d手 (残り %d手)      【陣地塗り】 青(1P): %dマス  vs  赤(2P): %dマス",
                   currentTurn, maxTurns, remainingTurns, p1PaintedTiles, p2PaintedTiles);
    }
    else
    {
        swprintf_s(statusBuf,
                   L"【現在手数】 %d / %d手 (残り %d手)      【ルール】 オリジナル（王撃破 / 満了時は歩兵数）",
                   currentTurn, maxTurns, remainingTurns);
    }
    debugRenderer.DrawText(DirectX::SimpleMath::Vector2(bounds.panelX + ChatLogStyle::STATUS_TEXT_OFFSET_X,
                                                        bounds.statusBarY + ChatLogStyle::STATUS_TEXT_OFFSET_Y),
                           ChatLogStyle::COL_STATUS_TEXT, statusBuf);

    for (const auto& item : layoutItems)
    {
        const auto& entry = m_logs[item.logIndex];
        const float drawY = baseOffsetY + item.boxY;
        const float topEdge = drawY - ((entry.speaker == LogSpeaker::System) ? 0.0f : ChatLogStyle::SPEAKER_LABEL_H);
        const float bottomEdge = drawY + item.boxH;

        if (topEdge < bounds.contentTop || bottomEdge > bounds.contentBottom)
        {
            continue;
        }

        const DirectX::SimpleMath::Vector2 textPos(item.boxX + ChatLogStyle::BUBBLE_PAD_X,
                                                   drawY + ChatLogStyle::BUBBLE_PAD_Y);

        if (entry.speaker == LogSpeaker::Self)
        {
            debugRenderer.DrawText(
                DirectX::SimpleMath::Vector2(item.boxX + item.boxW - ChatLogStyle::SELF_LABEL_RIGHT_OFFSET,
                                             topEdge + ChatLogStyle::SPEAKER_LABEL_OFFSET_Y),
                ChatLogStyle::COL_SELF_LABEL, L"YOU");
            debugRenderer.DrawText(textPos, DirectX::Colors::White, entry.text);
        }
        else if (entry.speaker == LogSpeaker::Enemy)
        {
            debugRenderer.DrawText(
                DirectX::SimpleMath::Vector2(item.boxX, topEdge + ChatLogStyle::SPEAKER_LABEL_OFFSET_Y),
                ChatLogStyle::COL_ENEMY_LABEL, L"OPPONENT");
            debugRenderer.DrawText(textPos, DirectX::Colors::White, entry.text);
        }
        else
        {
            debugRenderer.DrawText(textPos, ChatLogStyle::COL_SYS_TEXT, entry.text);
        }
    }
}

void GameLogManager::Render(ID3D11DeviceContext* context, DirectX::CommonStates& states,
                            Imase::DebugRenderer& debugRenderer,
                            DirectX::PrimitiveBatch<DirectX::VertexPositionColor>* batchColor,
                            DirectX::BasicEffect* effectColor, float screenWidth, float screenHeight, int currentTurn,
                            int maxTurns, int p1PaintedTiles, int p2PaintedTiles, bool showPaintedTiles)
{
    if (!m_showLogWindow || batchColor == nullptr || effectColor == nullptr || !m_colorInputLayout)
    {
        return;
    }

    const DirectX::SimpleMath::Matrix projection =
        DirectX::SimpleMath::Matrix::CreateOrthographicOffCenter(0.0f, screenWidth, screenHeight, 0.0f, 0.0f, 1.0f);
    effectColor->SetProjection(projection);
    effectColor->SetWorld(DirectX::SimpleMath::Matrix::Identity);
    effectColor->SetView(DirectX::SimpleMath::Matrix::Identity);
    effectColor->SetVertexColorEnabled(true);
    effectColor->SetTextureEnabled(false);

    context->IASetInputLayout(m_colorInputLayout.Get());
    context->OMSetBlendState(states.AlphaBlend(), nullptr, 0xFFFFFFFF);
    context->RSSetState(states.CullNone());
    context->OMSetDepthStencilState(states.DepthNone(), 0);
    effectColor->Apply(context);

    const PanelBounds bounds = CalculatePanelBounds(screenWidth, screenHeight);
    float baseOffsetY = 0.0f;
    const std::vector<LayoutItem> layoutItems = BuildLayout(bounds, baseOffsetY);

    batchColor->Begin();
    RenderPanelBackground(batchColor, bounds, screenWidth, screenHeight);
    RenderBubbles(batchColor, bounds, layoutItems, baseOffsetY);
    batchColor->End();

    RenderTexts(debugRenderer, bounds, layoutItems, baseOffsetY, currentTurn, maxTurns, p1PaintedTiles, p2PaintedTiles,
                showPaintedTiles);

    effectColor->SetWorld(DirectX::SimpleMath::Matrix::Identity);
    effectColor->SetView(DirectX::SimpleMath::Matrix::Identity);
    effectColor->SetProjection(DirectX::SimpleMath::Matrix::Identity);
    context->OMSetDepthStencilState(states.DepthDefault(), 0);
}