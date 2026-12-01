//--------------------------------------------------------------------------------------
// File: GamePlayUIController.h
// 作成者: 福井爽太
// 概要: ゲームプレイ中のUIボタン描画・ホバー判定・JSONレイアウト管理およびデバッグ配置調整クラス
//--------------------------------------------------------------------------------------
#pragma once

#include <memory>
#include <array>
#include <string>
#include <fstream>
#include <wrl/client.h>
#include <d3d11.h>
#include <CommonStates.h>
#include <Effects.h>
#include <PrimitiveBatch.h>
#include <VertexTypes.h>
#include <SimpleMath.h>
#include <Mouse.h>
#include <Keyboard.h>
#include <nlohmann/json.hpp>
#include "../System/DiceBattleGame.h"
#include "Framework/ObjectData.h"
#include "CameraButton.h"

class GameLogManager;
class CameraManager;
class ParticleManager;

namespace Imase
{
    class DebugRenderer;
}

// UIレイアウト用デフォルト値定数定義
namespace UIConstants
{
    constexpr float DEFAULT_DICE_CHECK_REL_X = 0.0f;
    constexpr float DEFAULT_DICE_CHECK_REL_Y = 0.0f;
    constexpr float DEFAULT_DICE_CHECK_WIDTH = 180.0f;
    constexpr float DEFAULT_DICE_CHECK_HEIGHT = 100.0f;
    constexpr float DEFAULT_DICE_CHECK_MARGIN_X = 20.0f;
    constexpr float DEFAULT_DICE_CHECK_MARGIN_Y = 20.0f;

    constexpr float DEFAULT_CAMERA_REL_X = 0.0f;
    constexpr float DEFAULT_CAMERA_REL_Y = 0.0f;
    constexpr float DEFAULT_CAMERA_WIDTH = 140.0f;
    constexpr float DEFAULT_CAMERA_HEIGHT = 60.0f;
    constexpr float DEFAULT_CAMERA_MARGIN_X = 220.0f;
    constexpr float DEFAULT_CAMERA_MARGIN_Y = 20.0f;

    constexpr float DEFAULT_LOG_REL_X = 1.0f;
    constexpr float DEFAULT_LOG_REL_Y = 0.0f;
    constexpr float DEFAULT_LOG_WIDTH = 180.0f;
    constexpr float DEFAULT_LOG_HEIGHT = 100.0f;
    constexpr float DEFAULT_LOG_MARGIN_X = -20.0f;
    constexpr float DEFAULT_LOG_MARGIN_Y = 20.0f;

    constexpr float DEFAULT_ROLL_REL_X = 1.0f;
    constexpr float DEFAULT_ROLL_REL_Y = 1.0f;
    constexpr float DEFAULT_ROLL_WIDTH = 220.0f;
    constexpr float DEFAULT_ROLL_HEIGHT = 120.0f;
    constexpr float DEFAULT_ROLL_MARGIN_X = -20.0f;
    constexpr float DEFAULT_ROLL_MARGIN_Y = -20.0f;

    constexpr float ARROW_DEFAULT_REL_X = 1.0f;
    constexpr float ARROW_DEFAULT_REL_Y = 1.0f;
    constexpr float ARROW_BUTTON_SIZE = 85.0f;
    constexpr float ARROW_SPACING = 15.0f;

    constexpr int JSON_INDENT_SPACES = 4; // JSON保存時インデント幅
}

// UIボタンの位置・サイズ設定用構造体
struct UIButtonLayout
{
    float relX = 0.0f;    // 画面横幅の比率 (0.0 = 左端, 1.0 = 右端)
    float relY = 0.0f;    // 画面縦幅の比率 (0.0 = 上端, 1.0 = 下端)
    float width = 100.0f; // ボタンの横幅 (px)
    float height = 50.0f; // ボタンの縦幅 (px)
    float marginX = 0.0f; // ピクセル補正オフセットX
    float marginY = 0.0f; // ピクセル補正オフセットY
};

// 調整対象のボタン指定（デバッグ用）
enum class UIDebugTarget
{
    None,
    DiceCheck,
    Camera,
    Log,
    RollDice
};

// ゲームプレイ中のUIボタン描画およびレイアウト管理クラス
class GamePlayUIController
{
public:
    GamePlayUIController() = default;
    ~GamePlayUIController() = default;

    // 描画バッチ・テクスチャ・JSONレイアウトの初期化を行う関数
    void Initialize(ID3D11Device* device, ID3D11DeviceContext* context);

    void SetCameraBtnFromPlacedObject(const PlacedObject& obj, float orthoWidth, float orthoHeight, float screenWidth,
                                      float screenHeight)
    {
        m_cameraButton.SetFromPlacedObject(obj, orthoWidth, orthoHeight, screenWidth, screenHeight);
    }

    void SetDiceCheckLayout(float relX, float relY, float width, float height, float marginX = 0.0f,
                            float marginY = 0.0f)
    {
        m_diceCheckLayout = {relX, relY, width, height, marginX, marginY};
    }

    void SetCameraLayout(float relX, float relY, float width, float height, float marginX = 0.0f, float marginY = 0.0f)
    {
        m_cameraLayout = {relX, relY, width, height, marginX, marginY};
    }

    void SetLogButtonLayout(float relX, float relY, float width, float height, float marginX = 0.0f,
                            float marginY = 0.0f)
    {
        m_logLayout = {relX, relY, width, height, marginX, marginY};
    }

    void SetRollButtonLayout(float relX, float relY, float width, float height, float marginX = 0.0f,
                             float marginY = 0.0f)
    {
        m_rollLayout = {relX, relY, width, height, marginX, marginY};
    }

    // 現在のUIボタンレイアウト設定をJSONファイルへ保存する関数
    bool SaveLayoutToJson(const std::string& filePath = "Resources/Data/ui_layout.json") const
    {
        nlohmann::json j = {};
        j["DiceCheck"] = {{"relX", m_diceCheckLayout.relX},       {"relY", m_diceCheckLayout.relY},
                          {"width", m_diceCheckLayout.width},     {"height", m_diceCheckLayout.height},
                          {"marginX", m_diceCheckLayout.marginX}, {"marginY", m_diceCheckLayout.marginY}};
        j["Camera"] = {{"relX", m_cameraLayout.relX},       {"relY", m_cameraLayout.relY},
                       {"width", m_cameraLayout.width},     {"height", m_cameraLayout.height},
                       {"marginX", m_cameraLayout.marginX}, {"marginY", m_cameraLayout.marginY}};
        j["Log"] = {{"relX", m_logLayout.relX},     {"relY", m_logLayout.relY},       {"width", m_logLayout.width},
                    {"height", m_logLayout.height}, {"marginX", m_logLayout.marginX}, {"marginY", m_logLayout.marginY}};
        j["RollDice"] = {{"relX", m_rollLayout.relX},       {"relY", m_rollLayout.relY},
                         {"width", m_rollLayout.width},     {"height", m_rollLayout.height},
                         {"marginX", m_rollLayout.marginX}, {"marginY", m_rollLayout.marginY}};

        std::ofstream file(filePath);
        if (!file.is_open())
        {
            return false;
        }
        file << j.dump(UIConstants::JSON_INDENT_SPACES);
        return true;
    }

    // JSONファイルからUIボタンレイアウト設定を読み込む関数
    bool LoadLayoutFromJson(const std::string& filePath = "Resources/Data/ui_layout.json")
    {
        std::ifstream file(filePath);
        if (!file.is_open())
        {
            return false;
        }

        try
        {
            nlohmann::json j = {};
            file >> j;
            if (j.contains("DiceCheck"))
            {
                const auto& d = j["DiceCheck"];
                m_diceCheckLayout = {d["relX"], d["relY"], d["width"], d["height"], d["marginX"], d["marginY"]};
            }
            if (j.contains("Camera"))
            {
                const auto& c = j["Camera"];
                m_cameraLayout = {c["relX"], c["relY"], c["width"], c["height"], c["marginX"], c["marginY"]};
            }
            if (j.contains("Log"))
            {
                const auto& l = j["Log"];
                m_logLayout = {l["relX"], l["relY"], l["width"], l["height"], l["marginX"], l["marginY"]};
            }
            if (j.contains("RollDice"))
            {
                const auto& r = j["RollDice"];
                m_rollLayout = {r["relX"], r["relY"], r["width"], r["height"], r["marginX"], r["marginY"]};
            }
            return true;
        }
        catch (...)
        {
            return false;
        }
    }

    // F1/F5キー・矢印キーによるリアルタイムUI配置調整を更新する関数
    void UpdateDebugAdjustment(const DirectX::Keyboard::KeyboardStateTracker& kbTracker,
                               const DirectX::Keyboard::State& kbState);

    // 各HUDボタンのスクリーン矩形およびマウスホバー状態を更新する関数
    void Update(const DirectX::Mouse::State& mouseState, float screenWidth, float screenHeight, bool isClient,
                PlayerType currentTurn, PlayerType myPlayerType, bool isWaitingForRoll, int remainingSteps,
                bool isAnyPieceMoving, bool isDiceViewerOpen, bool isGameOver, bool isLogButtonHovered, bool isSelected,
                RECT& outLogButtonRect);

    // 共通HUDボタン（ログ開閉・カメラ切替）のクリック処理をまとめて実行する関数
    void HandleGlobalButtons(const DirectX::Mouse::State& mouseState,
                             const DirectX::Mouse::ButtonStateTracker& mouseTracker, GameLogManager& logManager,
                             CameraManager& cameraManager, ParticleManager& particleManager);

    // 全HUDボタンおよびデバッグ選択枠の2D描画を行う関数
    void Render(ID3D11DeviceContext* context, const DirectX::CommonStates& states, ID3D11Device* device,
                float screenWidth, float screenHeight, PlayerType currentTurn, PlayerType myPlayerType,
                bool isWaitingForRoll, int remainingSteps, bool isDiceViewerOpen, bool isGameOver, bool isDraw,
                PlayerType winnerPlayer, const std::wstring& turnNoticeText, float turnNoticeTimer,
                bool isLogButtonHovered, const RECT& logRect);

    // ターン通知バナーのオーバーレイ描画を行う関数
    void RenderTurnNotice(ID3D11DeviceContext* context, const DirectX::CommonStates& states,
                          Imase::DebugRenderer& debugRenderer, float screenWidth, float screenHeight,
                          const std::wstring& noticeText);

    // 外部2Dシステム（ParticleManager / GameLogManager）用の共有カラーバッチ・エフェクト取得
    DirectX::PrimitiveBatch<DirectX::VertexPositionColor>* GetColorBatch() const
    {
        return m_colorPrimitiveBatch.get();
    }
    DirectX::BasicEffect* GetColorEffect() const
    {
        return m_colorEffect.get();
    }
    ID3D11InputLayout* GetColorInputLayout() const
    {
        return m_colorInputLayout.Get();
    }
    DirectX::PrimitiveBatch<DirectX::VertexPositionTexture>* GetTextureBatch() const
    {
        return m_primitiveBatch.get();
    }
    DirectX::BasicEffect* GetTextureEffect() const
    {
        return m_effect.get();
    }
    ID3D11InputLayout* GetTextureInputLayout() const
    {
        return m_textureInputLayout.Get();
    }

    bool IsRollButtonHovered() const
    {
        return m_isRollButtonHovered;
    }
    bool IsDiceCheckBtnHovered() const
    {
        return m_isDiceCheckBtnHovered;
    }
    bool IsDiceCheckResetHovered() const
    {
        return m_isDiceCheckResetHovered;
    }
    bool IsDiceCheckCloseHovered() const
    {
        return m_isDiceCheckCloseHovered;
    }
    bool IsCameraBtnHovered() const
    {
        return m_cameraButton.IsHovered();
    }
    bool IsUpHovered() const
    {
        return m_isUpHovered;
    }
    bool IsDownHovered() const
    {
        return m_isDownHovered;
    }
    bool IsLeftHovered() const
    {
        return m_isLeftHovered;
    }
    bool IsRightHovered() const
    {
        return m_isRightHovered;
    }

    const RECT& GetRollButtonRect() const
    {
        return m_rollButtonRect;
    }
    const RECT& GetDiceCheckRect() const
    {
        return m_btnDiceCheckRect;
    }
    const RECT& GetCameraBtnRect() const
    {
        return m_cameraButton.GetRect();
    }

private:
    // 2D描画用バッチ・エフェクト・入力レイアウトを初期化するヘルパー関数
    void InitializeRenderResources(ID3D11Device* device, ID3D11DeviceContext* context);

    // 各UIボタンおよび矢印ボタンのテクスチャを読み込むヘルパー関数
    void LoadButtonTextures(ID3D11Device* device);

    // 読み込んだテクスチャの元アスペクト比に合わせてボタン高さを補正するヘルパー関数
    static void FitLayoutAspectRatio(ID3D11ShaderResourceView* srv, UIButtonLayout& layout);

    // ビューワー表示中のリセット・閉じるボタン矩形とホバー状態を更新するヘルパー関数
    void UpdateViewerButtonStates(const DirectX::Mouse::State& mouseState, float screenWidth);

    // テクスチャ付きUIボタンを1枚描画するヘルパー関数
    void DrawTextureButton(ID3D11DeviceContext* context, ID3D11ShaderResourceView* tex, const RECT& rect,
                           bool isHovered, float hoverScale);

    // 移動用方向矢印ボタン1つ分の矩形計算および描画を行うヘルパー関数
    void DrawArrowButton(ID3D11DeviceContext* context, ID3D11ShaderResourceView* tex, bool isHovered, float baseW,
                         float baseH, float cx, float cy, RECT& outRect);

    // デバッグ調整選択中のUIボタン外枠ハイライトを描画するヘルパー関数
    void DrawDebugHighlight(ID3D11DeviceContext* context, const RECT& rect);

private:
    UIButtonLayout m_diceCheckLayout = {
        UIConstants::DEFAULT_DICE_CHECK_REL_X,    UIConstants::DEFAULT_DICE_CHECK_REL_Y,
        UIConstants::DEFAULT_DICE_CHECK_WIDTH,    UIConstants::DEFAULT_DICE_CHECK_HEIGHT,
        UIConstants::DEFAULT_DICE_CHECK_MARGIN_X, UIConstants::DEFAULT_DICE_CHECK_MARGIN_Y};
    UIButtonLayout m_cameraLayout = {UIConstants::DEFAULT_CAMERA_REL_X,    UIConstants::DEFAULT_CAMERA_REL_Y,
                                     UIConstants::DEFAULT_CAMERA_WIDTH,    UIConstants::DEFAULT_CAMERA_HEIGHT,
                                     UIConstants::DEFAULT_CAMERA_MARGIN_X, UIConstants::DEFAULT_CAMERA_MARGIN_Y};
    UIButtonLayout m_logLayout = {UIConstants::DEFAULT_LOG_REL_X,    UIConstants::DEFAULT_LOG_REL_Y,
                                  UIConstants::DEFAULT_LOG_WIDTH,    UIConstants::DEFAULT_LOG_HEIGHT,
                                  UIConstants::DEFAULT_LOG_MARGIN_X, UIConstants::DEFAULT_LOG_MARGIN_Y};
    UIButtonLayout m_rollLayout = {UIConstants::DEFAULT_ROLL_REL_X,    UIConstants::DEFAULT_ROLL_REL_Y,
                                   UIConstants::DEFAULT_ROLL_WIDTH,    UIConstants::DEFAULT_ROLL_HEIGHT,
                                   UIConstants::DEFAULT_ROLL_MARGIN_X, UIConstants::DEFAULT_ROLL_MARGIN_Y};

    UIDebugTarget m_debugTarget = UIDebugTarget::None;

    float m_arrowRelX = UIConstants::ARROW_DEFAULT_REL_X;
    float m_arrowRelY = UIConstants::ARROW_DEFAULT_REL_Y;
    float m_arrowButtonSize = UIConstants::ARROW_BUTTON_SIZE;
    float m_arrowSpacing = UIConstants::ARROW_SPACING;

    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_rollDiceButtonTexture = nullptr;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_diceCheckButtonTexture = nullptr;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_logButtonTexture = nullptr;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_arrowUpTexture = nullptr;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_arrowDownTexture = nullptr;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_arrowLeftTexture = nullptr;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_arrowRightTexture = nullptr;

    CameraButton m_cameraButton = {};

    RECT m_rollButtonRect = {0, 0, 0, 0};
    RECT m_btnDiceCheckRect = {0, 0, 0, 0};
    RECT m_btnDiceCheckCloseRect = {0, 0, 0, 0};
    RECT m_btnDiceCheckResetRect = {0, 0, 0, 0};

    RECT m_btnUpRect = {0, 0, 0, 0};
    RECT m_btnDownRect = {0, 0, 0, 0};
    RECT m_btnLeftRect = {0, 0, 0, 0};
    RECT m_btnRightRect = {0, 0, 0, 0};

    bool m_isRollButtonHovered = false;
    bool m_isDiceCheckBtnHovered = false;
    bool m_isDiceCheckResetHovered = false;
    bool m_isDiceCheckCloseHovered = false;

    bool m_isUpHovered = false;
    bool m_isDownHovered = false;
    bool m_isLeftHovered = false;
    bool m_isRightHovered = false;

    std::unique_ptr<DirectX::PrimitiveBatch<DirectX::VertexPositionTexture>> m_primitiveBatch = nullptr;
    std::unique_ptr<DirectX::PrimitiveBatch<DirectX::VertexPositionColor>> m_colorPrimitiveBatch = nullptr;
    std::unique_ptr<DirectX::BasicEffect> m_effect = nullptr;
    std::unique_ptr<DirectX::BasicEffect> m_colorEffect = nullptr;
    Microsoft::WRL::ComPtr<ID3D11InputLayout> m_textureInputLayout = nullptr;
    Microsoft::WRL::ComPtr<ID3D11InputLayout> m_colorInputLayout = nullptr;
};