//--------------------------------------------------------------------------------------
// File: GameLogManager.h
// 作成者: 福井爽太
// 概要: 対戦行動ログの蓄積・チャット吹き出し表示およびUIボタン管理クラス
//--------------------------------------------------------------------------------------
#pragma once

#include <cstdarg>
#include <cwchar>
#include <string>
#include <vector>
#include <d3d11.h>
#include <wrl/client.h>
#include <CommonStates.h>
#include <Effects.h>
#include <Mouse.h>
#include <PrimitiveBatch.h>
#include <SimpleMath.h>
#include <VertexTypes.h>

namespace Imase
{
    class DebugRenderer;
}

// ============================================================================
// ログマネージャー定数定義
// ============================================================================
namespace LogConstants
{
    constexpr size_t FORMAT_BUFFER_SIZE = 512; // ログフォーマット用バッファサイズ（文字数）
    constexpr size_t STATUS_BUFFER_SIZE = 128; // ステータスバー文字列用バッファサイズ（文字数）
    constexpr int DEFAULT_MAX_TURNS = 30;      // デフォルト最大手数
}

// ============================================================================
// 対戦行動ログの蓄積・チャット吹き出し表示およびUIボタン管理クラス
// ============================================================================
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
        LogSpeaker speaker = LogSpeaker::System; // 発言者区分
        std::wstring text = {};                  // 折り返し整形済みテキスト
        size_t lineCount = 1;                    // 行数
        size_t maxLineChars = 1;                 // 最長行の文字数
    };

    GameLogManager() = default;
    ~GameLogManager() = default;

    /// @brief テクスチャおよび入力レイアウト等の初期化を行う
    void Initialize(ID3D11Device* device, ID3D11DeviceContext* context);

    /// @brief メッセージ文字列を話者分類および折り返し整形して履歴へ追加する
    void AddLog(const std::wstring& message);

    /// @brief 書式付き文字列を整形してログへ追加する
    void AddLogFormat(const wchar_t* fmt, ...)
    {
        wchar_t buffer[LogConstants::FORMAT_BUFFER_SIZE] = {};
        va_list args = nullptr;
        va_start(args, fmt);
        vswprintf_s(buffer, _countof(buffer), fmt, args);
        va_end(args);
        AddLog(buffer);
    }

    /// @brief マウスホバー判定およびログウィンドウ内のホイールスクロールを更新する
    void Update(const DirectX::Mouse::State& mouseState, float screenWidth, float screenHeight);

    /// @brief チャット形式ログウィンドウ全体の描画を行う
    void Render(ID3D11DeviceContext* context, DirectX::CommonStates& states, Imase::DebugRenderer& debugRenderer,
                DirectX::PrimitiveBatch<DirectX::VertexPositionColor>* batchColor, DirectX::BasicEffect* effectColor,
                float screenWidth, float screenHeight, int currentTurn = 0,
                int maxTurns = LogConstants::DEFAULT_MAX_TURNS, int p1PaintedTiles = 0, int p2PaintedTiles = 0,
                bool showPaintedTiles = true);

    /// @brief ログ開閉UIボタンを描画する
    void RenderButton(ID3D11DeviceContext* context, DirectX::PrimitiveBatch<DirectX::VertexPositionTexture>* batch,
                      DirectX::BasicEffect* effect, ID3D11InputLayout* inputLayout);

    /// @brief ログウィンドウの表示・非表示を切り替える
    void ToggleWindow();

    /// @brief ログボタンがホバー中であるかを返す
    bool IsButtonHovered() const
    {
        return m_isButtonHovered;
    }

    /// @brief ログボタンがこのフレームでクリックされたかを返す
    bool IsButtonClicked(DirectX::Mouse::ButtonStateTracker& tracker) const;

    /// @brief ログウィンドウが現在表示中であるかを返す
    bool IsWindowVisible() const
    {
        return m_showLogWindow;
    }

    /// @brief ログボタンの判定矩形を取得する
    const RECT& GetButtonRect() const
    {
        return m_logButtonRect;
    }

    /// @brief ログボタンの判定矩形を設定する
    void SetButtonRect(const RECT& rect)
    {
        m_logButtonRect = rect;
    }

private:
    struct LayoutItem
    {
        size_t logIndex = 0; // 対象ログのインデックス
        float boxX = 0.0f;   // 吹き出し左上X座標
        float boxY = 0.0f;   // コンテンツ先頭からの相対Y座標
        float boxW = 0.0f;   // 吹き出し幅
        float boxH = 0.0f;   // 吹き出し高さ
    };

    struct PanelBounds
    {
        float panelX = 0.0f;        // パネル左上X座標
        float panelY = 0.0f;        // パネル左上Y座標
        float panelW = 0.0f;        // パネル幅
        float panelH = 0.0f;        // パネル高さ
        float statusBarY = 0.0f;    // ステータスバー上端Y座標
        float contentTop = 0.0f;    // ログ表示領域の上端Y座標
        float contentBottom = 0.0f; // ログ表示領域の下端Y座標
        float contentHeight = 0.0f; // ログ表示領域の高さ
    };

    /// @brief メッセージ先頭文字列から話者（自分・相手・システム）を判定する
    static LogSpeaker DetectSpeaker(const std::wstring& message);

    /// @brief 1行あたりの最大文字数でメッセージを改行整形する
    static std::wstring WrapLogText(const std::wstring& message, size_t& outLineCount, size_t& outMaxChars);

    /// @brief ウィンドウパネルとコンテンツ領域の座標境界を算出する
    PanelBounds CalculatePanelBounds(float screenWidth, float screenHeight) const;

    /// @brief 各ログエントリの吹き出し配置レイアウトを計算する
    std::vector<LayoutItem> BuildLayout(const PanelBounds& bounds, float& outBaseOffsetY);

    /// @brief ログウィンドウ背景・ヘッダー・ステータスバーを描画する
    void RenderPanelBackground(DirectX::PrimitiveBatch<DirectX::VertexPositionColor>* batchColor,
                               const PanelBounds& bounds, float screenWidth, float screenHeight) const;

    /// @brief 各ログ吹き出しの枠・塗りつぶし・しっぽポリゴンを描画する
    void RenderBubbles(DirectX::PrimitiveBatch<DirectX::VertexPositionColor>* batchColor, const PanelBounds& bounds,
                       const std::vector<LayoutItem>& layoutItems, float baseOffsetY) const;

    /// @brief ヘッダー・戦況ステータス・各吹き出し内テキストを描画する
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