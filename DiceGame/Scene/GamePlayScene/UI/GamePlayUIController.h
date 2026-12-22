//--------------------------------------------------------------------------------------
// File: GamePlayUIController.h
// 作成者: 福井爽太
// 概要: ゲームプレイ中のUIボタン描画・ホバー判定・JSONレイアウト管理およびデバッグ配置調整クラス
//--------------------------------------------------------------------------------------
#pragma once

#include <array>
#include <fstream>
#include <memory>
#include <string>
#include <d3d11.h>
#include <wrl/client.h>
#include <CommonStates.h>
#include <Effects.h>
#include <Keyboard.h>
#include <Mouse.h>
#include <PrimitiveBatch.h>
#include <SimpleMath.h>
#include <VertexTypes.h>
#include <nlohmann/json.hpp>
#include "../System/DiceBattleGame.h"
#include "CameraButton.h"
#include "Framework/ObjectData.h"

class GameLogManager;
class CameraManager;
class ParticleManager;

namespace Imase
{
    class DebugRenderer;
}

// ============================================================================
// UIレイアウト用デフォルト値定数定義
// ============================================================================
namespace UIConstants
{
    constexpr float DEFAULT_DICE_CHECK_REL_X = 0.0f;     // ダイスチェックボタン基準X比率（左端）
    constexpr float DEFAULT_DICE_CHECK_REL_Y = 0.0f;     // ダイスチェックボタン基準Y比率（上端）
    constexpr float DEFAULT_DICE_CHECK_WIDTH = 180.0f;   // ダイスチェックボタン幅（px）
    constexpr float DEFAULT_DICE_CHECK_HEIGHT = 100.0f;  // ダイスチェックボタン高さ（px）
    constexpr float DEFAULT_DICE_CHECK_MARGIN_X = 20.0f; // ダイスチェックボタンX余白（px）
    constexpr float DEFAULT_DICE_CHECK_MARGIN_Y = 20.0f; // ダイスチェックボタンY余白（px）

    constexpr float DEFAULT_CAMERA_REL_X = 0.0f;      // カメラ切替ボタン基準X比率（左端）
    constexpr float DEFAULT_CAMERA_REL_Y = 0.0f;      // カメラ切替ボタン基準Y比率（上端）
    constexpr float DEFAULT_CAMERA_WIDTH = 140.0f;    // カメラ切替ボタン幅（px）
    constexpr float DEFAULT_CAMERA_HEIGHT = 60.0f;    // カメラ切替ボタン高さ（px）
    constexpr float DEFAULT_CAMERA_MARGIN_X = 220.0f; // カメラ切替ボタンX余白（px）
    constexpr float DEFAULT_CAMERA_MARGIN_Y = 20.0f;  // カメラ切替ボタンY余白（px）

    constexpr float DEFAULT_LOG_REL_X = 1.0f;      // ログボタン基準X比率（右端）
    constexpr float DEFAULT_LOG_REL_Y = 0.0f;      // ログボタン基準Y比率（上端）
    constexpr float DEFAULT_LOG_WIDTH = 180.0f;    // ログボタン幅（px）
    constexpr float DEFAULT_LOG_HEIGHT = 100.0f;   // ログボタン高さ（px）
    constexpr float DEFAULT_LOG_MARGIN_X = -20.0f; // ログボタンX余白（px）
    constexpr float DEFAULT_LOG_MARGIN_Y = 20.0f;  // ログボタンY余白（px）

    constexpr float DEFAULT_ROLL_REL_X = 1.0f;      // ダイス振りボタン基準X比率（右端）
    constexpr float DEFAULT_ROLL_REL_Y = 1.0f;      // ダイス振りボタン基準Y比率（下端）
    constexpr float DEFAULT_ROLL_WIDTH = 220.0f;    // ダイス振りボタン幅（px）
    constexpr float DEFAULT_ROLL_HEIGHT = 120.0f;   // ダイス振りボタン高さ（px）
    constexpr float DEFAULT_ROLL_MARGIN_X = -20.0f; // ダイス振りボタンX余白（px）
    constexpr float DEFAULT_ROLL_MARGIN_Y = -20.0f; // ダイス振りボタンY余白（px）

    constexpr float ARROW_DEFAULT_REL_X = 1.0f; // 方向矢印群の基準X比率（右端）
    constexpr float ARROW_DEFAULT_REL_Y = 1.0f; // 方向矢印群の基準Y比率（下端）
    constexpr float ARROW_BUTTON_SIZE = 85.0f;  // 方向矢印ボタン1辺のサイズ（px）
    constexpr float ARROW_SPACING = 15.0f;      // 方向矢印ボタン同士の間隔（px）

    constexpr int JSON_INDENT_SPACES = 4; // JSON保存時のインデント幅（スペース数）
}

// UIボタンの位置・サイズ設定用構造体
struct UIButtonLayout
{
    float relX = 0.0f;    // 画面横幅の比率 (0.0 = 左端, 1.0 = 右端)
    float relY = 0.0f;    // 画面縦幅の比率 (0.0 = 上端, 1.0 = 下端)
    float width = 100.0f; // ボタンの横幅（px）
    float height = 50.0f; // ボタンの縦幅（px）
    float marginX = 0.0f; // ピクセル補正オフセットX（px）
    float marginY = 0.0f; // ピクセル補正オフセットY（px）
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

// ============================================================================
// ゲームプレイ中のUIボタン描画・レイアウト管理クラス
// ============================================================================
class GamePlayUIController
{
public:
    GamePlayUIController() = default;
    ~GamePlayUIController() = default;

    /// @brief 描画バッチ・テクスチャ・JSONレイアウトの初期化を行う
    void Initialize(ID3D11Device* device, ID3D11DeviceContext* context);

    /// @brief 配置オブジェクトからカメラ切替ボタンの矩形座標を設定する
    void SetCameraBtnFromPlacedObject(const PlacedObject& obj, float orthoWidth, float orthoHeight, float screenWidth,
                                      float screenHeight)
    {
        m_cameraButton.SetFromPlacedObject(obj, orthoWidth, orthoHeight, screenWidth, screenHeight);
    }

    /// @brief ダイスチェックボタンのレイアウト設定を更新する
    void SetDiceCheckLayout(float relX, float relY, float width, float height, float marginX = 0.0f,
                            float marginY = 0.0f)
    {
        m_diceCheckLayout = {relX, relY, width, height, marginX, marginY};
    }

    /// @brief カメラ切替ボタンのレイアウト設定を更新する
    void SetCameraLayout(float relX, float relY, float width, float height, float marginX = 0.0f, float marginY = 0.0f)
    {
        m_cameraLayout = {relX, relY, width, height, marginX, marginY};
    }

    /// @brief ログボタンのレイアウト設定を更新する
    void SetLogButtonLayout(float relX, float relY, float width, float height, float marginX = 0.0f,
                            float marginY = 0.0f)
    {
        m_logLayout = {relX, relY, width, height, marginX, marginY};
    }

    /// @brief ダイス振りボタンのレイアウト設定を更新する
    void SetRollButtonLayout(float relX, float relY, float width, float height, float marginX = 0.0f,
                             float marginY = 0.0f)
    {
        m_rollLayout = {relX, relY, width, height, marginX, marginY};
    }

    /// @brief 現在のUIボタンレイアウト設定をJSONファイルへ保存する
    /// @param filePath 保存先JSONファイルパス
    /// @return 保存に成功した場合 true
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

    /// @brief JSONファイルからUIボタンレイアウト設定を読み込む
    /// @param filePath 読み込み元JSONファイルパス
    /// @return 読み込みに成功した場合 true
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

    /// @brief F1/F5キー・矢印キー・PageUp/DownによるリアルタイムUI配置調整を更新する
    void UpdateDebugAdjustment(const DirectX::Keyboard::KeyboardStateTracker& kbTracker,
                               const DirectX::Keyboard::State& kbState);

    /// @brief 各HUDボタンのスクリーン矩形およびマウスホバー状態を更新する
    void Update(const DirectX::Mouse::State& mouseState, float screenWidth, float screenHeight, bool isClient,
                PlayerType currentTurn, PlayerType myPlayerType, bool isWaitingForRoll, int remainingSteps,
                bool isAnyPieceMoving, bool isDiceViewerOpen, bool isGameOver, bool isLogButtonHovered, bool isSelected,
                RECT& outLogButtonRect);

    /// @brief 共通HUDボタン（ログ開閉・カメラ切替）のクリック処理をまとめて実行する
    void HandleGlobalButtons(const DirectX::Mouse::State& mouseState,
                             const DirectX::Mouse::ButtonStateTracker& mouseTracker, GameLogManager& logManager,
                             CameraManager& cameraManager, ParticleManager& particleManager);

    /// @brief 全HUDボタンおよびデバッグ選択枠の2D描画を行う
    void Render(ID3D11DeviceContext* context, const DirectX::CommonStates& states, ID3D11Device* device,
                float screenWidth, float screenHeight, PlayerType currentTurn, PlayerType myPlayerType,
                bool isWaitingForRoll, int remainingSteps, bool isDiceViewerOpen, bool isGameOver, bool isDraw,
                PlayerType winnerPlayer, const std::wstring& turnNoticeText, float turnNoticeTimer,
                bool isLogButtonHovered, const RECT& logRect);

    /// @brief ターン通知バナーのオーバーレイ描画を行う
    void RenderTurnNotice(ID3D11DeviceContext* context, const DirectX::CommonStates& states,
                          Imase::DebugRenderer& debugRenderer, float screenWidth, float screenHeight,
                          const std::wstring& noticeText);

    // 外部2Dシステム（ParticleManager / GameLogManager）用の共有バッチ・エフェクト取得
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
    /// @brief 2D描画用バッチ・エフェクト・入力レイアウトを初期化する
    void InitializeRenderResources(ID3D11Device* device, ID3D11DeviceContext* context);

    /// @brief 各UIボタンおよび矢印ボタンのテクスチャを読み込む
    void LoadButtonTextures(ID3D11Device* device);

    /// @brief 読み込んだテクスチャの元アスペクト比に合わせてボタン高さを補正する
    static void FitLayoutAspectRatio(ID3D11ShaderResourceView* srv, UIButtonLayout& layout);

    /// @brief ビューワー表示中のリセット・閉じるボタン矩形とホバー状態を更新する
    void UpdateViewerButtonStates(const DirectX::Mouse::State& mouseState, float screenWidth);

    /// @brief テクスチャ付きUIボタンを1枚描画する
    void DrawTextureButton(ID3D11DeviceContext* context, ID3D11ShaderResourceView* tex, const RECT& rect,
                           bool isHovered, float hoverScale);

    /// @brief 移動用方向矢印ボタン1つ分の矩形計算および描画を行う
    void DrawArrowButton(ID3D11DeviceContext* context, ID3D11ShaderResourceView* tex, bool isHovered, float baseW,
                         float baseH, float cx, float cy, RECT& outRect);

    /// @brief デバッグ調整選択中のUIボタン外枠ハイライトを描画する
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

    UIDebugTarget m_debugTarget = UIDebugTarget::None; // デバッグ配置調整中の対象ボタン

    float m_arrowRelX = UIConstants::ARROW_DEFAULT_REL_X;     // 方向矢印群の基準X比率
    float m_arrowRelY = UIConstants::ARROW_DEFAULT_REL_Y;     // 方向矢印群の基準Y比率
    float m_arrowButtonSize = UIConstants::ARROW_BUTTON_SIZE; // 方向矢印ボタンサイズ（px）
    float m_arrowSpacing = UIConstants::ARROW_SPACING;        // 方向矢印ボタン間隔（px）

    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_rollDiceButtonTexture = nullptr;  // ダイス振りボタン画像
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_diceCheckButtonTexture = nullptr; // ダイスチェックボタン画像
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_logButtonTexture = nullptr;       // ログボタン画像
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_arrowUpTexture = nullptr;         // 上矢印ボタン画像
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_arrowDownTexture = nullptr;       // 下矢印ボタン画像
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_arrowLeftTexture = nullptr;       // 左矢印ボタン画像
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_arrowRightTexture = nullptr;      // 右矢印ボタン画像

    CameraButton m_cameraButton = {}; // カメラ切替ボタン管理インスタンス

    RECT m_rollButtonRect = {0, 0, 0, 0};        // ダイス振りボタン判定領域
    RECT m_btnDiceCheckRect = {0, 0, 0, 0};      // ダイスチェックボタン判定領域
    RECT m_btnDiceCheckCloseRect = {0, 0, 0, 0}; // ビューワー閉じるボタン判定領域
    RECT m_btnDiceCheckResetRect = {0, 0, 0, 0}; // ビューワーリセットボタン判定領域

    RECT m_btnUpRect = {0, 0, 0, 0};    // 上矢印ボタン判定領域
    RECT m_btnDownRect = {0, 0, 0, 0};  // 下矢印ボタン判定領域
    RECT m_btnLeftRect = {0, 0, 0, 0};  // 左矢印ボタン判定領域
    RECT m_btnRightRect = {0, 0, 0, 0}; // 右矢印ボタン判定領域

    bool m_isRollButtonHovered = false;     // ダイス振りボタンホバー中フラグ
    bool m_isDiceCheckBtnHovered = false;   // ダイスチェックボタンホバー中フラグ
    bool m_isDiceCheckResetHovered = false; // ビューワーリセットボタンホバー中フラグ
    bool m_isDiceCheckCloseHovered = false; // ビューワー閉じるボタンホバー中フラグ

    bool m_isUpHovered = false;    // 上矢印ボタンホバー中フラグ
    bool m_isDownHovered = false;  // 下矢印ボタンホバー中フラグ
    bool m_isLeftHovered = false;  // 左矢印ボタンホバー中フラグ
    bool m_isRightHovered = false; // 右矢印ボタンホバー中フラグ

    std::unique_ptr<DirectX::PrimitiveBatch<DirectX::VertexPositionTexture>> m_primitiveBatch =
        nullptr; // テクスチャ2Dバッチ
    std::unique_ptr<DirectX::PrimitiveBatch<DirectX::VertexPositionColor>> m_colorPrimitiveBatch =
        nullptr;                                                              // カラー2Dバッチ
    std::unique_ptr<DirectX::BasicEffect> m_effect = nullptr;                 // テクスチャ描画エフェクト
    std::unique_ptr<DirectX::BasicEffect> m_colorEffect = nullptr;            // カラー描画エフェクト
    Microsoft::WRL::ComPtr<ID3D11InputLayout> m_textureInputLayout = nullptr; // テクスチャ入力レイアウト
    Microsoft::WRL::ComPtr<ID3D11InputLayout> m_colorInputLayout = nullptr;   // カラー入力レイアウト
};