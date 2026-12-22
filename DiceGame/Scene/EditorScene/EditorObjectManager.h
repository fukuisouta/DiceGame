//--------------------------------------------------------------------------------------
// File: EditorObjectManager.h
// 作成者: 福井爽太
// 概要: エディタ上の3D/2D配置オブジェクトの生成・複製・レイキャスト選択・JSON入出力を管理するクラス
//--------------------------------------------------------------------------------------
#pragma once

#include <Effects.h>
#include <filesystem>
#include <memory>
#include <string>
#include "EditorCameraController.h"
#include "EditorContext.h"

// ============================================================================
// エディタオブジェクト管理固有定数
// ============================================================================
namespace EditorObjectConstants
{
    constexpr float NDC_SCALE = 2.0f; // スクリーン座標比率[0,1]をNDC幅[-1,+1]へ変換する倍率
    constexpr const wchar_t* MODEL_DIR_WIDE = L"Resources/Models"; // EffectFactory基準ディレクトリ（ワイド文字列）
    constexpr const char* MODEL_DIR_NARROW = "Resources/Models/";  // モデルファイル名と結合するパス接頭辞
}

// ============================================================================
// エディタ上の配置オブジェクト統括管理クラス
// ============================================================================
class EditorObjectManager
{
public:
    EditorObjectManager() = default;
    ~EditorObjectManager() = default;

    /// @brief モデル読み込み用の DirectX::EffectFactory を初期化する
    void Initialize(ID3D11Device* device);

    /// @brief JSONファイルからシーンデータを読み込み、配置オブジェクト群を再構築する
    /// @return 読み込み成功時 true
    bool LoadFromJson(ID3D11Device* device, EditorState& state, EditorCameraController& camera,
                      const std::string& filePath);

    /// @brief 現在の配置オブジェクト一覧をJSONファイルへ書き出す
    void SaveToJson(const EditorState& state, const std::string& filePath) const;

    /// @brief ウィンドウへドラッグ＆ドロップされたファイル（.json / .png / .jpg / .cmo）を種別ごとに処理する
    void HandleFileDropped(ID3D11Device* device, EditorState& state, EditorCameraController& camera,
                           const std::wstring& fullPath);

    /// @brief キーボードショートカットおよびマウスクリックによるオブジェクト選択を更新する
    void UpdateSelectionAndShortcuts(EditorState& state, float viewWidth, float viewHeight);

    /// @brief 現在選択中のオブジェクトをクリップボードへコピーする
    void CopySelected(const EditorState& state);

    /// @brief クリップボード内のオブジェクトをオフセット付きでシーンへ貼り付ける
    void Paste(EditorState& state);

    /// @brief 指定インデックスのオブジェクトをオフセット付きで複製する
    void Duplicate(EditorState& state, int index);

    /// @brief クリップボードに有効なコピーデータが存在するかどうかを返す
    bool HasClipboard() const
    {
        return m_hasClipboard;
    }

private:
    /// @brief ドロップされた2D画像ファイルからUI配置オブジェクトを生成・追加する
    void AddImageObject(EditorState& state, const std::filesystem::path& filePath) const;

    /// @brief ドロップされた3Dモデル(.cmo)から配置オブジェクトを生成・追加する
    void AddModelObject(ID3D11Device* device, EditorState& state, const std::filesystem::path& filePath) const;

    /// @brief 指定オブジェクトを複製し、位置オフセットと連番名を付与してシーンへ追加する
    void CloneAndInsertObject(EditorState& state, const PlacedObject& sourceObject) const;

    /// @brief Ctrl+C / Ctrl+V / Ctrl+D のショートカット入力を処理する
    void ProcessKeyboardShortcuts(EditorState& state);

    /// @brief マウスクリック位置からレイを飛ばし、最も手前のオブジェクトを選択する
    void PickObjectByMouse(EditorState& state, float viewWidth, float viewHeight) const;

    /// @brief スラブ法によりレイとAABB（軸平行境界ボックス）の交差距離を判定する
    /// @param outDistance 交差した場合のレイ原点からの距離（0以上）
    static bool RayIntersectsAABB(const DirectX::SimpleMath::Vector3& rayOrigin,
                                  const DirectX::SimpleMath::Vector3& rayDirection,
                                  const DirectX::SimpleMath::Vector3& boxMin,
                                  const DirectX::SimpleMath::Vector3& boxMax, float& outDistance);

private:
    std::unique_ptr<DirectX::EffectFactory> m_fxFactory = nullptr; // CMOモデル読み込み用エフェクトファクトリ
    PlacedObject m_clipboardObject = {};                           // コピー中オブジェクトの複製データ
    bool m_hasClipboard = false;                                   // クリップボード有効フラグ
};