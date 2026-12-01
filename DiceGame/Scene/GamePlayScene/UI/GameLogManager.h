#pragma once

#include <d3d11.h>
#include <SimpleMath.h>
#include <PrimitiveBatch.h>
#include <VertexTypes.h>
#include <Effects.h>
#include <Mouse.h>
#include <CommonStates.h>
#include <wrl/client.h>
#include <vector>
#include <string>
#include <cwchar>
#include <cstdarg>

namespace Imase
{
    class DebugRenderer;
}

// ログマネージャー定数定義
namespace LogConstants
{
    constexpr size_t FORMAT_BUFFER_SIZE = 512; // ログフォーマット用バッファサイズ
    constexpr int DEFAULT_MAX_TURNS = 20;      // デフォルト最大手数
}

// 対戦行動ログの蓄積・チャット吹き出し表示およびUIボタン管理クラス
class GameLogManager
{
public:
    enum class LogSpeaker
    {
        Self,  // 自分（右側吹き出し）
        Enemy, // 相手（左側吹き出し）
        System // システム通知（中央バナー）
    };

    struct LogEntry
    {
        LogSpeaker speaker = LogSpeaker::System;
        std::wstring text;
        size_t lineCount = 1;
        size_t maxLineChars = 1;
    };

    GameLogManager() = default;
    ~GameLogManager() = default;

    void Initialize(ID3D11Device* device, ID3D11DeviceContext* context);
    void AddLog(const std::wstring& message);

    void AddLogFormat(const wchar_t* fmt, ...)
    {
        wchar_t buffer[LogConstants::FORMAT_BUFFER_SIZE];
        va_list args;
        va_start(args, fmt);
        vswprintf_s(buffer, _countof(buffer), fmt, args);
        va_end(args);
        AddLog(buffer);
    }

    void Update(const DirectX::Mouse::State& mouseState, float screenWidth, float screenHeight);

    void Render(ID3D11DeviceContext* context, DirectX::CommonStates& states, Imase::DebugRenderer& debugRenderer,
                DirectX::PrimitiveBatch<DirectX::VertexPositionColor>* batchColor, DirectX::BasicEffect* effectColor,
                float screenWidth, float screenHeight, int currentTurn = 0,
                int maxTurns = LogConstants::DEFAULT_MAX_TURNS, int p1PaintedTiles = 0, int p2PaintedTiles = 0);

    void RenderButton(ID3D11DeviceContext* context, DirectX::PrimitiveBatch<DirectX::VertexPositionTexture>* batch,
                      DirectX::BasicEffect* effect, ID3D11InputLayout* inputLayout);

    void ToggleWindow();

    bool IsButtonHovered() const
    {
        return m_isButtonHovered;
    }
    bool IsButtonClicked(DirectX::Mouse::ButtonStateTracker& tracker) const;
    bool IsWindowVisible() const
    {
        return m_showLogWindow;
    }

    const RECT& GetButtonRect() const
    {
        return m_logButtonRect;
    }
    void SetButtonRect(const RECT& rect)
    {
        m_logButtonRect = rect;
    }

private:
    struct LayoutItem
    {
        size_t logIndex = 0;
        float boxX = 0.0f;
        float boxY = 0.0f;
        float boxW = 0.0f;
        float boxH = 0.0f;
    };

    struct PanelBounds
    {
        float panelX = 0.0f;
        float panelY = 0.0f;
        float panelW = 0.0f;
        float panelH = 0.0f;
        float statusBarY = 0.0f;
        float contentTop = 0.0f;
        float contentBottom = 0.0f;
        float contentHeight = 0.0f;
    };

    PanelBounds CalculatePanelBounds(float screenWidth, float screenHeight) const;
    std::vector<LayoutItem> BuildLayout(const PanelBounds& bounds, float& outBaseOffsetY);

    void RenderPanelBackground(DirectX::PrimitiveBatch<DirectX::VertexPositionColor>* batchColor,
                               const PanelBounds& bounds, float screenWidth, float screenHeight) const;
    void RenderBubbles(DirectX::PrimitiveBatch<DirectX::VertexPositionColor>* batchColor, const PanelBounds& bounds,
                       const std::vector<LayoutItem>& layoutItems, float baseOffsetY) const;
    void RenderTexts(Imase::DebugRenderer& debugRenderer, const PanelBounds& bounds,
                     const std::vector<LayoutItem>& layoutItems, float baseOffsetY, int currentTurn, int maxTurns,
                     int p1PaintedTiles, int p2PaintedTiles) const;

private:
    std::vector<LogEntry> m_logs;        // チャットログ履歴
    bool m_showLogWindow = false;        // ウィンドウ表示フラグ
    bool m_isButtonHovered = false;      // ボタンホバーフラグ
    RECT m_logButtonRect = {0, 0, 0, 0}; // ボタン判定領域
    float m_scrollY = 0.0f;              // ピクセル単位の縦スクロール量（下端基準オフセット）
    float m_maxScrollY = 0.0f;           // 最大スクロール可能量
    int m_lastScrollWheel = 0;           // 前フレームのマウスホイール累計値
    bool m_hasInitScrollWheel = false;   // ホイール初期値取得済みフラグ

    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_logButtonTexture; // LOGボタンテクスチャ
};