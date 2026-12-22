//--------------------------------------------------------------------------------------
// File: SoundManager.h
// 作成者: 福井爽太
// 概要: BGMおよびSEの読み込み・再生・停止・音量調整を一括管理するシングルトンクラス
//--------------------------------------------------------------------------------------
#pragma once

#include <Audio.h>
#include <memory>
#include <string>
#include <unordered_map>

// ============================================================================
// サウンド再生に関する共通定数定義
// ============================================================================
namespace SoundConstants
{
    constexpr float DEFAULT_BGM_VOLUME = 0.5f; // BGM再生時の標準音量（0.0f～1.0f）
    constexpr float DEFAULT_SE_VOLUME = 1.0f;  // SE再生時の標準音量（0.0f～1.0f）
    constexpr float SND_DEFAULT_PITCH = 0.0f;  // SE再生時の標準ピッチシフト値（0.0f = 原音）
    constexpr float SND_DEFAULT_PAN = 0.0f;    // SE再生時の標準左右パンニング（0.0f = 中央）
}

// ============================================================================
// ゲーム固有のBGM識別子（既存シーンとの互換用enum）
// ============================================================================
enum class BGMType
{
    Title,  // タイトル画面BGM
    Select, // モード・ステージ選択画面BGM
    Lobby,  // オンライン対戦ロビー待機BGM
    Play    // バトルプレイ中BGM
};

// ============================================================================
// ゲーム固有のSE（効果音）識別子（既存シーンとの互換用enum）
// ============================================================================
enum class SEType
{
    DiceRoll // ダイス投擲・バウンド・撃破効果音
};

// ============================================================================
// オーディオ統合管理シングルトンクラス
// DirectXTK の AudioEngine と SoundEffect をラップし、
// 任意の文字列キーまたは型安全な enum によってBGM（ストリーミング・ループ制御）と
// SE（ワンショット多重再生）を一元管理する
// ============================================================================
class SoundManager
{
public:
    /// @brief シングルトンインスタンスへの参照を取得する（Meyers Singleton）
    static SoundManager& GetInstance()
    {
        static SoundManager instance;
        return instance;
    }

    // ------------------------------------------------------------------------
    // ライフサイクル・エンジン更新
    // ------------------------------------------------------------------------

    /// @brief DirectXTK AudioEngine を初期化する
    /// @return 初期化成功時 true（オーディオデバイス無効環境などでは false）
    bool Initialize();

    /// @brief 毎フレーム呼び出し、オーディオエンジンの内部状態更新およびデバイスエラー監視を行う
    void Update();

    /// @brief 再生中のBGMを停止し、ロード済みの全BGM・SEリソースを解放する
    void ClearAll();

    // ------------------------------------------------------------------------
    // 文字列キー版 読み込み・再生API（新規シーン・拡張用汎用インターフェース）
    // ------------------------------------------------------------------------

    /// @brief 指定したキー名でWAVファイルをBGMとして読み込み登録する
    bool LoadBGM(const std::string& key, const std::wstring& filePath);

    /// @brief 指定したキー名でWAVファイルをSEとして読み込み登録する
    bool LoadSE(const std::string& key, const std::wstring& filePath);

    /// @brief 登録済みBGMを再生する（同一BGMが既に再生中の場合は途切れさせず継続する）
    void PlayBGM(const std::string& key, bool loop = true, float volume = SoundConstants::DEFAULT_BGM_VOLUME);

    /// @brief 登録済みSEをワンショット再生する（連続呼び出しによる同時発音に対応）
    void PlaySE(const std::string& key, float volume = SoundConstants::DEFAULT_SE_VOLUME);

    // ------------------------------------------------------------------------
    // enum版 読み込み・再生API（既存コード互換用オーバーロード）
    // ------------------------------------------------------------------------

    bool LoadBGM(BGMType type, const std::wstring& filePath);
    bool LoadSE(SEType type, const std::wstring& filePath);
    void PlayBGM(BGMType type, bool loop = true, float volume = SoundConstants::DEFAULT_BGM_VOLUME);
    void PlaySE(SEType type, float volume = SoundConstants::DEFAULT_SE_VOLUME);

    // ------------------------------------------------------------------------
    // 停止・音量コントロール
    // ------------------------------------------------------------------------

    /// @brief 現在再生中のBGMを即時停止し、インスタンスを破棄する
    void StopBGM();

    /// @brief 現在再生中のBGM音量を変更する（0.0f～1.0f）
    void SetBGMVolume(float volume);

    /// @brief BGM・SEを含むオーディオエンジン全体のマスター音量を変更する（0.0f～1.0f）
    void SetMasterVolume(float volume);

private:
    SoundManager() = default;
    ~SoundManager() = default;

    // シングルトンのためコピー・代入を禁止
    SoundManager(const SoundManager&) = delete;
    SoundManager& operator=(const SoundManager&) = delete;

    /// @brief 指定キーのBGMが現在再生中であるかを判定する（シーン遷移時のBGM継続判定用）
    bool IsSameBGMPlaying(const std::string& key) const;

    /// @brief BGMType列挙値を内部管理用の文字列キーへ変換する
    static std::string ConvertBGMTypeToKey(BGMType type);

    /// @brief SEType列挙値を内部管理用の文字列キーへ変換する
    static std::string ConvertSETypeToKey(SEType type);

private:
    std::unique_ptr<DirectX::AudioEngine> m_audioEngine; // DirectXTKオーディオエンジン本体

    std::unordered_map<std::string, std::unique_ptr<DirectX::SoundEffect>> m_bgmMap; // 登録済みBGM音源マップ
    std::unordered_map<std::string, std::unique_ptr<DirectX::SoundEffect>> m_seMap;  // 登録済みSE音源マップ
    std::unique_ptr<DirectX::SoundEffectInstance> m_currentBGMInstance;              // 現在再生中BGMの制御インスタンス

    std::string m_currentBGMKey; // 現在再生中BGMの識別キー
    bool m_isPlaying = false;    // BGM再生中フラグ
};