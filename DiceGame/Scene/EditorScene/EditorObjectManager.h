//--------------------------------------------------------------------------------------
// File: EditorObjectManager.h
// 作成者: 福井爽太
// 概要: エディタ上の3D/2D配置オブジェクトの生成・複製・レイキャスト選択・JSON入出力を管理するクラス
//--------------------------------------------------------------------------------------
#pragma once

#include <Effects.h>
#include <memory>
#include <string>
#include <filesystem>
#include "EditorContext.h"
#include "EditorCameraController.h"

// エディタオブジェクト管理固有定数定義
namespace EditorObjectConstants
{
    constexpr float NDC_SCALE = 2.0f;                              // スクリーン座標からNDC(-1~+1)への変換倍率
    constexpr const wchar_t* MODEL_DIR_WIDE = L"Resources/Models"; // モデル読み込み基準ディレクトリ(ワイド文字列)
    constexpr const char* MODEL_DIR_NARROW = "Resources/Models/";  // モデルパス結合用プレフィックス
}

// エディタ上の配置オブジェクト統括管理クラス
class EditorObjectManager
{
public:
    EditorObjectManager() = default;
    ~EditorObjectManager() = default;

    // エフェクトファクトリの初期化を行う関数
    void Initialize(ID3D11Device* device);

    // JSONファイルからシーンデータを読み込み配置オブジェクトを構築する関数
    bool LoadFromJson(ID3D11Device* device, EditorState& state, EditorCameraController& camera,
                      const std::string& filePath);

    // 現在の配置オブジェクト一覧をJSONファイルへ保存する関数
    void SaveToJson(const EditorState& state, const std::string& filePath) const;

    // ウィンドウへドラッグ＆ドロップされたファイル(.json/.png/.jpg/.cmo)を処理する関数
    void HandleFileDropped(ID3D11Device* device, EditorState& state, EditorCameraController& camera,
                           const std::wstring& fullPath);

    // キーボードショートカットおよびマウスクリックによるオブジェクト選択を更新する関数
    void UpdateSelectionAndShortcuts(EditorState& state, float viewWidth, float viewHeight);

    // 選択中のオブジェクトをクリップボードへコピーする関数
    void CopySelected(const EditorState& state);

    // クリップボード内のオブジェクトをオフセット付きでシーンへ貼り付ける関数
    void Paste(EditorState& state);

    // 指定インデックスのオブジェクトをオフセット付きで複製する関数
    void Duplicate(EditorState& state, int index);

    // クリップボードに有効なコピーデータが存在するかを返す関数
    bool HasClipboard() const
    {
        return m_hasClipboard;
    }

private:
    // ドロップされた2D画像ファイルから配置オブジェクトを生成・追加する関数
    void AddImageObject(EditorState& state, const std::filesystem::path& filePath) const;

    // ドロップされた3Dモデル(.cmo)ファイルから配置オブジェクトを生成・追加する関数
    void AddModelObject(ID3D11Device* device, EditorState& state, const std::filesystem::path& filePath) const;

    // 指定オブジェクトを複製し、位置オフセットと連番名を付与してシーンへ追加する共通ヘルパー
    void CloneAndInsertObject(EditorState& state, const PlacedObject& sourceObj) const;

    // Ctrl+C / Ctrl+V / Ctrl+D のキーボードショートカット入力を処理する関数
    void ProcessKeyboardShortcuts(EditorState& state);

    // マウスクリック位置からレイを飛ばし、最も手前のオブジェクトを選択する関数
    void PickObjectByMouse(EditorState& state, float viewWidth, float viewHeight) const;

    // レイとAABB（軸平行境界ボックス）の交差判定を行うヘルパー
    static bool RayIntersectsAABB(const DirectX::SimpleMath::Vector3& rayOrigin,
                                  const DirectX::SimpleMath::Vector3& rayDir,
                                  const DirectX::SimpleMath::Vector3& boxMin,
                                  const DirectX::SimpleMath::Vector3& boxMax, float& outT);

private:
    std::unique_ptr<DirectX::EffectFactory> m_fxFactory = nullptr;
    PlacedObject m_clipboardObject = {};
    bool m_hasClipboard = false;
};