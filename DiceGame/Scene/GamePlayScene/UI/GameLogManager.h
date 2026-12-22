//--------------------------------------------------------------------------------------
// File: GameLogManager.h
// 作成者: 福井爽太
// 概要: 対戦行動ログの蓄積・チャット吹き出し表示およびUIボタン管理クラス
//--------------------------------------------------------------------------------------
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
    constexpr size_t STATUS_BUFFER_SIZE = 128; // ステータスバー文字列用バッファサイズ
    constexpr int DEFAULT_MAX_TURNS = 30;      // デフォルト最大手数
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
        std::wstring text = {};
        size_t lineCount = 1;
        size_t maxLineChars = 1;
    };

    GameLogManager() = default;
    ~GameLogManager() = default;

    // テクスチャ・入力レイアウト等の初期化を行う関数
    void Initialize(ID3D11Device* device, ID3D11DeviceContext* context);

    // メッセージ文字列を話者分類および折り返し整形して履歴へ追加する関数
    void AddLog(const std::wstring& message);

    // 書式付き文字列をログへ追加する関数
    void AddLogFormat(const wchar_t* fmt, ...)
    {
        wchar_t buffer[LogConstants::FORMAT_BUFFER_SIZE] = {};
        va_list args = nullptr;
        va_start(args, fmt);
        vswprintf_s(buffer, _countof(buffer), fmt, args);
        va_end(args);
        AddLog(buffer);
    }

    // マウスホバーおよびログウィンドウ内のホイールスクロールを更新する関数
    void Update(const DirectX::Mouse::State& mouseState, float screenWidth, float screenHeight);

    // チャット形式ログウィンドウ全体の描画を行う関数
    void Render(ID3D11DeviceContext* context, DirectX::CommonStates& states, Imase::DebugRenderer& debugRenderer,
                DirectX::PrimitiveBatch<DirectX::VertexPositionColor>* batchColor, DirectX::BasicEffect* effectColor,
                float screenWidth, float screenHeight, int currentTurn = 0,
                int maxTurns = LogConstants::DEFAULT_MAX_TURNS, int p1PaintedTiles = 0, int p2PaintedTiles = 0,
                bool showPaintedTiles = true);

    // ログ開閉UIボタンを描画する関数
    void RenderButton(ID3D11DeviceContext* context, DirectX::PrimitiveBatch<DirectX::VertexPositionTexture>* batch,
                      DirectX::BasicEffect* effect, ID3D11InputLayout* inputLayout);

    // ログウィンドウの表示・非表示を切り替える関数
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

    // メッセージ先頭文字列から話者（自分・相手・システム）を判定するヘルパー関数
    static LogSpeaker DetectSpeaker(const std::wstring& message);

    // 1行あたりの最大文字数でメッセージを改行整形するヘルパー関数
    static std::wstring WrapLogText(const std::wstring& message, size_t& outLineCount, size_t& outMaxChars);

    // ウィンドウパネルとコンテンツ領域の座標境界を算出するヘルパー関数
    PanelBounds CalculatePanelBounds(float screenWidth, float screenHeight) const;

    // 各ログエントリの吹き出し配置レイアウトを計算するヘルパー関数
    std::vector<LayoutItem> BuildLayout(const PanelBounds& bounds, float& outBaseOffsetY);

    // ログウィンドウ背景・ヘッダー・ステータスバーを描画するヘルパー関数
    void RenderPanelBackground(DirectX::PrimitiveBatch<DirectX::VertexPositionColor>* batchColor,
                               const PanelBounds& bounds, float screenWidth, float screenHeight) const;

    // 各ログ吹き出しの枠・塗りつぶし・しっぽポリゴンを描画するヘルパー関数
    void RenderBubbles(DirectX::PrimitiveBatch<DirectX::VertexPositionColor>* batchColor, const PanelBounds& bounds,
                       const std::vector<LayoutItem>& layoutItems, float baseOffsetY) const;

    // ヘッダー・戦況ステータス・各吹き出し内テキストを描画するヘルパー関数
    void RenderTexts(Imase::DebugRenderer& debugRenderer, const PanelBounds& bounds,
                     const std::vector<LayoutItem>& layoutItems, float baseOffsetY, int currentTurn, int maxTurns,
                     int p1PaintedTiles, int p2PaintedTiles, bool showPaintedTiles) const;

private:
    std::vector<LogEntry> m_logs = {};   // チャットログ履歴
    bool m_showLogWindow = false;        // ウィンドウ表示フラグ
    bool m_isButtonHovered = false;      // ボタンホバーフラグ
    RECT m_logButtonRect = {0, 0, 0, 0}; // ボタン判定領域
    float m_scrollY = 0.0f;              // ピクセル単位の縦スクロール量（下端基準オフセット）
    float m_maxScrollY = 0.0f;           // 最大スクロール可能量
    int m_lastScrollWheel = 0;           // 前フレームのマウスホイール累計値
    bool m_hasInitScrollWheel = false;   // ホイール初期値取得済みフラグ

    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_logButtonTexture = nullptr; // LOGボタンテクスチャ
    Microsoft::WRL::ComPtr<ID3D11InputLayout> m_colorInputLayout = nullptr;        // カラー描画用入力レイアウト
};