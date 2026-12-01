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

// サウンド全般の共通定数定義
namespace SoundConstants
{
    constexpr float DEFAULT_BGM_VOLUME = 0.5f; // BGM再生時のデフォルト音量 (0.0f〜1.0f)
    constexpr float DEFAULT_SE_VOLUME = 1.0f;  // SE再生時のデフォルト音量 (0.0f〜1.0f)
    constexpr float SND_DEFAULT_PITCH = 0.0f;  // SE再生時のデフォルトピッチ変更値
    constexpr float SND_DEFAULT_PAN = 0.0f;    // SE再生時のデフォルトパンニング
}

// ゲーム固有のBGM種別（既存シーンとの互換用）
enum class BGMType
{
    Title,
    Select,
    Lobby,
    Play
};

// ゲーム固有のSE種別（既存シーンとの互換用）
enum class SEType
{
    DiceRoll
};

// 任意の文字列キーでBGMおよびSEの読み込み・再生・停止・音量を一括管理する汎用シングルトンクラス
class SoundManager
{
public:
    static SoundManager& GetInstance()
    {
        static SoundManager instance;
        return instance;
    }

    // オーディオエンジンの初期化を行う関数
    bool Initialize();

    // 毎フレームのオーディオエンジン状態更新を行う関数
    void Update();

    // 文字列キー版の読み込み・再生API（汎用インターフェース）
    bool LoadBGM(const std::string& key, const std::wstring& filePath);
    bool LoadSE(const std::string& key, const std::wstring& filePath);
    void PlayBGM(const std::string& key, bool loop = true, float volume = SoundConstants::DEFAULT_BGM_VOLUME);
    void PlaySE(const std::string& key, float volume = SoundConstants::DEFAULT_SE_VOLUME);

    // enum版の読み込み・再生API（既存コード互換用オーバーロード）
    bool LoadBGM(BGMType type, const std::wstring& filePath);
    bool LoadSE(SEType type, const std::wstring& filePath);
    void PlayBGM(BGMType type, bool loop = true, float volume = SoundConstants::DEFAULT_BGM_VOLUME);
    void PlaySE(SEType type, float volume = SoundConstants::DEFAULT_SE_VOLUME);

    // 再生中のBGMを停止する関数
    void StopBGM();

    // 再生中のBGM音量を設定する関数
    void SetBGMVolume(float volume);

    // オーディオ全体のマスター音量を設定する関数
    void SetMasterVolume(float volume);

    // 全音源リソースを解放し再生を停止する関数
    void ClearAll();

private:
    SoundManager() = default;
    ~SoundManager() = default;

    SoundManager(const SoundManager&) = delete;
    SoundManager& operator=(const SoundManager&) = delete;

    // 指定したBGMキーがすでに再生中かどうかを判定する関数
    bool IsSameBGMPlaying(const std::string& key) const;

    // BGM種別を内部管理用キー文字列へ変換する関数
    static std::string ConvertBGMTypeToKey(BGMType type);

    // SE種別を内部管理用キー文字列へ変換する関数
    static std::string ConvertSETypeToKey(SEType type);

private:
    std::unique_ptr<DirectX::AudioEngine> m_audioEngine = nullptr;

    std::unordered_map<std::string, std::unique_ptr<DirectX::SoundEffect>> m_bgmMap = {};
    std::unordered_map<std::string, std::unique_ptr<DirectX::SoundEffect>> m_seMap = {};
    std::unique_ptr<DirectX::SoundEffectInstance> m_currentBGMInstance = nullptr;

    std::string m_currentBGMKey = "";
    bool m_isPlaying = false;
};