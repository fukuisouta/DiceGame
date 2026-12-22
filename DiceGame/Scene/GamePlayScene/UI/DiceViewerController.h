//--------------------------------------------------------------------------------------
// File: DiceViewerController.h
// 作成者: 福井爽太
// 概要: ダイスチェック画面（ビューワー）のモーダル表示・2D/3D描画および開閉制御クラス
//--------------------------------------------------------------------------------------
#pragma once

#include <memory>
#include <d3d11.h>
#include <wrl/client.h>
#include <CommonStates.h>
#include <Effects.h>
#include <Keyboard.h>
#include <Mouse.h>
#include <PrimitiveBatch.h>
#include <SimpleMath.h>
#include <VertexTypes.h>
#include "DiceViewer.h"

namespace Imase
{
    class DebugRenderer;
}

class Dice;
class GamePlayUIController;

// ============================================================================
// ダイスチェック画面（ビューワー）モーダル制御クラス
// ============================================================================
class DiceViewerController
{
public:
    DiceViewerController() = default;
    ~DiceViewerController() = default;

    /// @brief 2D描画リソースおよび内部ビューワーの初期化を行う
    /// @param device Direct3D11デバイス
    /// @param context デバイスコンテキスト
    /// @param aspectRatio 画面アスペクト比
    void Initialize(ID3D11Device* device, ID3D11DeviceContext* context, float aspectRatio);

    /// @brief ダイスチェック画面の開閉・ボタン押下・カメラ操作を更新する
    /// @param dt 経過時間（秒）
    /// @param mouseState マウス状態
    /// @param mouseTracker マウストラッカー
    /// @param kbTracker キーボードトラッカー
    /// @param uiController UIコントローラー参照
    /// @param targetDice 対象のダイスモデルポインタ
    /// @param screenWidth 画面幅（px）
    /// @param screenHeight 画面高さ（px）
    /// @return ビューワー制御中・処理済みの場合は true
    bool Update(float dt, const DirectX::Mouse::State& mouseState,
                const DirectX::Mouse::ButtonStateTracker& mouseTracker,
                const DirectX::Keyboard::KeyboardStateTracker& kbTracker, const GamePlayUIController& uiController,
                Dice* targetDice, float screenWidth, float screenHeight);

    /// @brief ダイスチェック画面オーバーレイおよび対象3Dダイスモデルの描画を行う
    void Render(ID3D11DeviceContext* context, DirectX::CommonStates& states, Imase::DebugRenderer& debugRenderer,
                const GamePlayUIController& uiController, Dice* targetDice, float screenWidth, float screenHeight);

    /// @brief ダイスチェック画面を開く
    /// @param targetDice 対象ダイスポインタ（指定時は姿勢を引き継ぐ）
    void Open(Dice* targetDice = nullptr);

    /// @brief ダイスチェック画面を閉じる
    void Close()
    {
        m_diceViewer.Close();
    }

    /// @brief ダイスチェック画面が開かれているかを返す
    /// @return 開いている場合 true
    bool IsOpen() const
    {
        return m_diceViewer.IsOpen();
    }

private:
    /// @brief 指定した矩形領域に単色2Dボックスを描画する
    void DrawColoredBox(const RECT& rect, const DirectX::SimpleMath::Vector4& color);

    /// @brief モーダル背景およびリセット・閉じるボタン矩形を描画する
    void RenderOverlayUI(ID3D11DeviceContext* context, DirectX::CommonStates& states,
                         const GamePlayUIController& uiController, float screenWidth, float screenHeight);

    /// @brief 操作ガイドおよびボタンラベルテキストを描画する
    static void RenderOverlayTexts(Imase::DebugRenderer& debugRenderer, float screenWidth);

    /// @brief ビューワーカメラで自由回転・ズームされた3Dダイスモデルを描画する
    void RenderTargetDice(ID3D11DeviceContext* context, DirectX::CommonStates& states, Dice* targetDice) const;

private:
    DiceViewer m_diceViewer = {}; // 内部ビューワーモデル
    std::unique_ptr<DirectX::PrimitiveBatch<DirectX::VertexPositionColor>> m_colorPrimitiveBatch =
        nullptr;                                                            // 2Dカラーバッチ
    std::unique_ptr<DirectX::BasicEffect> m_colorEffect = nullptr;          // カラーエフェクト
    Microsoft::WRL::ComPtr<ID3D11InputLayout> m_colorInputLayout = nullptr; // カラー描画用入力レイアウト
};