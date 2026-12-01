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
#include <PrimitiveBatch.h>
#include <VertexTypes.h>
#include <SimpleMath.h>
#include <Mouse.h>
#include <Keyboard.h>
#include "DiceViewer.h"

namespace Imase
{
    class DebugRenderer;
}

class Dice;
class GamePlayUIController;

// ダイスチェック画面（ビューワー）のモーダル表示・描画および開閉制御クラス
class DiceViewerController
{
public:
    DiceViewerController() = default;
    ~DiceViewerController() = default;

    // 初期化処理を行う関数
    // 引数 device: Direct3D11デバイス, context: デバイスコンテキスト, aspectRatio: 画面アスペクト比
    void Initialize(ID3D11Device* device, ID3D11DeviceContext* context, float aspectRatio);

    // ダイスチェック画面の更新（開閉・ボタン押下・カメラ操作）を行う関数
    // 引数 dt: デルタタイム, mouseState: マウス状態, mouseTracker: マウストラッカー, kbTracker: キーボードトラッカー,
    //      uiController: UIコントローラー参照, targetDice: 対象のダイスモデルポインタ, screenWidth, screenHeight:
    //      画面サイズ
    // 戻り値: ビューワー制御中・処理済みの場合は true
    bool Update(float dt, const DirectX::Mouse::State& mouseState,
                const DirectX::Mouse::ButtonStateTracker& mouseTracker,
                const DirectX::Keyboard::KeyboardStateTracker& kbTracker, const GamePlayUIController& uiController,
                Dice* targetDice, float screenWidth, float screenHeight);

    // ダイスチェック画面および対象3Dダイスモデルの描画を行う関数
    // 引数 context: デバイスコンテキスト, states: コモンステート, debugRenderer: デバッグレンダラー参照,
    //      uiController: UIコントローラー参照, targetDice: 対象のダイスモデルポインタ, screenWidth, screenHeight:
    //      画面サイズ
    void Render(ID3D11DeviceContext* context, DirectX::CommonStates& states, Imase::DebugRenderer& debugRenderer,
                const GamePlayUIController& uiController, Dice* targetDice, float screenWidth, float screenHeight);

    // ダイスチェック画面を開く関数
    // 引数 targetDice: 対象ダイスポインタ
    void Open(Dice* targetDice = nullptr);

    // ダイスチェック画面を閉じる関数
    void Close()
    {
        m_diceViewer.Close();
    }

    // ダイスチェック画面が開かれているかを取得する関数
    // 戻り値: 開いている場合 true
    bool IsOpen() const
    {
        return m_diceViewer.IsOpen();
    }

private:
    // 指定した矩形領域に単色2Dボックスを描画するヘルパー関数
    void DrawColoredBox(const RECT& rect, const DirectX::SimpleMath::Vector4& color);

    // モーダル背景およびリセット・閉じるボタン矩形を描画するヘルパー関数
    void RenderOverlayUI(ID3D11DeviceContext* context, DirectX::CommonStates& states,
                         const GamePlayUIController& uiController, float screenWidth, float screenHeight);

    // ダイスチェック画面の操作ガイドおよびボタンラベルテキストを描画するヘルパー関数
    static void RenderOverlayTexts(Imase::DebugRenderer& debugRenderer, float screenWidth);

    // ビューワーカメラで自由回転・ズームされた3Dダイスモデルを描画するヘルパー関数
    void RenderTargetDice(ID3D11DeviceContext* context, DirectX::CommonStates& states, Dice* targetDice) const;

private:
    DiceViewer m_diceViewer = {}; // 内部ビューワーモデル
    std::unique_ptr<DirectX::PrimitiveBatch<DirectX::VertexPositionColor>> m_colorPrimitiveBatch =
        nullptr;                                                            // 2Dカラーバッチ
    std::unique_ptr<DirectX::BasicEffect> m_colorEffect = nullptr;          // カラーエフェクト
    Microsoft::WRL::ComPtr<ID3D11InputLayout> m_colorInputLayout = nullptr; // カラー描画用入力レイアウト
};