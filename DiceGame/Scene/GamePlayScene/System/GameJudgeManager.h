//--------------------------------------------------------------------------------------
// File: GameJudgeManager.h
// 作成者: 福井爽太
// 概要: 勝敗判定・結果ログ出力・ゲーム終了時のリザルトダイアログ操作および描画を制御するマネージャークラス
//--------------------------------------------------------------------------------------
#pragma once

#include <memory>
#include <string>
#include <wrl/client.h>
#include <d3d11.h>
#include <CommonStates.h>
#include <Effects.h>
#include <Keyboard.h>
#include <Mouse.h>
#include <PrimitiveBatch.h>
#include <SimpleMath.h>
#include <VertexTypes.h>
#include "DiceBattleGame.h"

namespace Imase
{
    class DebugRenderer;
}

class GameLogManager;

// ============================================================================
// 勝敗判定マネージャー定数定義
// ============================================================================
namespace JudgeConstants
{
    constexpr int INDEX_RETRY = 0; // ダイアログの「RETRY」ボタンインデックス
    constexpr int INDEX_TITLE = 1; // ダイアログの「TITLE」ボタンインデックス
}

// ============================================================================
// 勝敗判定およびゲーム終了時のリザルトダイアログ画面制御マネージャー
// ============================================================================
class GameJudgeManager
{
public:
    enum class ResultState
    {
        None, // 試合進行中
        Win,  // 勝利
        Lose, // 敗北
        Draw  // 引き分け
    };

    enum class Action
    {
        None,
        Retry,    // 再戦
        GoToTitle // タイトルへ戻る
    };

    GameJudgeManager() = default;
    ~GameJudgeManager() = default;

    /// @brief 描画バッチやシェーダーリソースを初期化する
    void Initialize(ID3D11Device* device, ID3D11DeviceContext* context);

    /// @brief ゲーム全体の勝敗状態を評価・判定し、決着時に計算式・比較ログを出力する
    void JudgeGame(const DiceBattleGame& gameLogic, PlayerType myPlayerType, GameLogManager* logManager = nullptr);

    /// @brief デバッグ用に勝敗結果を手動で設定する
    void SetResult(ResultState state)
    {
        m_resultState = state;
        m_p1FormulaText = L"1P(BLUE): --";
        m_p2FormulaText = L"2P(RED) : --";
        m_compareText = L"DEBUG RESULT";
    }

    /// @brief ゲームセット済みかどうかを返す
    bool IsGameOver() const
    {
        return m_resultState != ResultState::None;
    }

    /// @brief ダイアログのマウス・キーボード選択操作を更新する
    /// @return 決定されたアクション（未決定時は Action::None）
    Action Update(const DirectX::Mouse::State& mouseState, const DirectX::Mouse::ButtonStateTracker& mouseTracker,
                  const DirectX::Keyboard::KeyboardStateTracker& kbTracker);

    /// @brief デバッグ用強制勝敗ショートカット（Ctrl + W / M）を処理する
    /// @return ショートカットが発動した場合 true
    bool HandleDebugShortcuts(const DirectX::Keyboard::State& kbState,
                              const DirectX::Keyboard::KeyboardStateTracker& kbTracker);

    /// @brief 決着済みならダイアログ操作を更新し、未決着ならアニメーション完了時に勝敗を評価する
    /// @return 現在ゲーム終了状態であれば true
    bool EvaluateOrUpdate(const DiceBattleGame& gameLogic, PlayerType myPlayerType, bool isAnimating,
                          const DirectX::Mouse::State& mouseState,
                          const DirectX::Mouse::ButtonStateTracker& mouseTracker,
                          const DirectX::Keyboard::KeyboardStateTracker& kbTracker, GameLogManager* logManager,
                          Action& outAction);

    /// @brief 決着時ダイアログ（暗転背景・ウィンドウ・計算式比較・ボタン・結果文字）を描画する
    void Render(ID3D11DeviceContext* context, const DirectX::CommonStates& states, Imase::DebugRenderer& debugRenderer,
                float screenWidth, float screenHeight);

    ResultState GetResultState() const
    {
        return m_resultState;
    }

    int GetSelectedIndex() const
    {
        return m_selectIndex;
    }

private:
    /// @brief 試合決着時のスコア計算式または決着理由文字列を構築する
    void BuildScoreBreakdown(const DiceBattleGame& gameLogic);

    /// @brief 試合決着時の計算式・比較ログおよび勝敗結果ログを出力する
    void LogGameResult(const DiceBattleGame& gameLogic, GameLogManager* logManager) const;

    /// @brief 2D矩形ポリゴンをプリミティブバッチへ追加する
    void DrawQuad2D(float x, float y, float w, float h, const DirectX::SimpleMath::Vector4& color);

    /// @brief 暗転背景・ダイアログ枠・RETRY/TITLEボタン矩形を描画しボタン判定矩形を更新する
    void RenderDialogBoxes(float screenWidth, float screenHeight, float dialogX, float dialogY);

    /// @brief 勝敗タイトル・計算式比較およびRETRY/TITLEボタンラベル文字列を描画する
    void RenderDialogText(Imase::DebugRenderer& debugRenderer, float dialogX, float dialogY) const;

private:
    ResultState m_resultState = ResultState::None;   // 現在の勝敗状態
    int m_selectIndex = JudgeConstants::INDEX_RETRY; // 選択インデックス

    std::wstring m_p1FormulaText = L""; // 1Pの計算式と解テキスト
    std::wstring m_p2FormulaText = L""; // 2Pの計算式と解テキスト
    std::wstring m_compareText = L"";   // 双方の比較・勝者判定理由テキスト

    RECT m_retryButtonRect = {0, 0, 0, 0}; // 「RETRY」ボタンの判定矩形
    RECT m_titleButtonRect = {0, 0, 0, 0}; // 「TITLE」ボタンの判定矩形
    bool m_isRetryHovered = false;         // RETRYボタンホバーフラグ
    bool m_isTitleHovered = false;         // TITLEボタンホバーフラグ

    std::unique_ptr<DirectX::PrimitiveBatch<DirectX::VertexPositionColor>> m_colorPrimitiveBatch = nullptr;
    std::unique_ptr<DirectX::BasicEffect> m_colorEffect = nullptr;
    Microsoft::WRL::ComPtr<ID3D11InputLayout> m_colorInputLayout = nullptr;
};