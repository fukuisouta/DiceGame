//--------------------------------------------------------------------------------------
// File: SoundManager.cpp
// 作成者: 福井爽太
// 概要: BGMおよびSEの読み込み・再生・停止・音量調整を一括管理するシングルトンクラスの実装
//--------------------------------------------------------------------------------------
#include "pch.h"
#include "SoundManager.h"

std::string SoundManager::ConvertBGMTypeToKey(BGMType type)
{
    switch (type)
    {
        case BGMType::Title:
            return "BGM_Title";
        case BGMType::Select:
            return "BGM_Select";
        case BGMType::Lobby:
            return "BGM_Lobby";
        case BGMType::Play:
            return "BGM_Play";
        default:
            return "BGM_Unknown";
    }
}

std::string SoundManager::ConvertSETypeToKey(SEType type)
{
    switch (type)
    {
        case SEType::DiceRoll:
            return "SE_DiceRoll";
        default:
            return "SE_Unknown";
    }
}

// DirectXTKオーディオエンジンの初期化
bool SoundManager::Initialize()
{
    DirectX::AUDIO_ENGINE_FLAGS eflags = DirectX::AudioEngine_Default;
#if defined(_DEBUG)
    eflags |= DirectX::AudioEngine_Debug;
#endif

    try
    {
        m_audioEngine = std::make_unique<DirectX::AudioEngine>(eflags);
        return true;
    }
    catch (...)
    {
        OutputDebugStringA("[SoundManager] AudioEngine の生成に失敗しました。\n");
        return false;
    }
}

// 毎フレームのオーディオエンジン状態更新
void SoundManager::Update()
{
    if (m_audioEngine && !m_audioEngine->Update())
    {
        if (m_audioEngine->IsCriticalError())
        {
            OutputDebugStringA("[SoundManager] AudioEngine Critical Error!\n");
        }
    }
}

// 指定したキー名でBGM音源ファイルをロードして登録
bool SoundManager::LoadBGM(const std::string& key, const std::wstring& filePath)
{
    if (!m_audioEngine)
    {
        return false;
    }

    try
    {
        m_bgmMap[key] = std::make_unique<DirectX::SoundEffect>(m_audioEngine.get(), filePath.c_str());
        return true;
    }
    catch (...)
    {
        OutputDebugStringA(("[SoundManager] BGM読み込み失敗: " + key + "\n").c_str());
        return false;
    }
}

// 指定したキー名でSE音源ファイルをロードして登録
bool SoundManager::LoadSE(const std::string& key, const std::wstring& filePath)
{
    if (!m_audioEngine)
    {
        return false;
    }

    try
    {
        m_seMap[key] = std::make_unique<DirectX::SoundEffect>(m_audioEngine.get(), filePath.c_str());
        return true;
    }
    catch (...)
    {
        OutputDebugStringA(("[SoundManager] SE読み込み失敗: " + key + "\n").c_str());
        return false;
    }
}

// 同一BGMが既に再生中かどうかの判定
bool SoundManager::IsSameBGMPlaying(const std::string& key) const
{
    return (m_isPlaying && m_currentBGMKey == key && m_currentBGMInstance &&
            m_currentBGMInstance->GetState() == DirectX::SoundState::PLAYING);
}

// 指定したキー名のBGMを再生
void SoundManager::PlayBGM(const std::string& key, bool loop, float volume)
{
    if (IsSameBGMPlaying(key))
    {
        return;
    }

    StopBGM();

    auto it = m_bgmMap.find(key);
    if (it != m_bgmMap.end() && it->second)
    {
        m_currentBGMInstance = it->second->CreateInstance();
        if (m_currentBGMInstance)
        {
            m_currentBGMInstance->SetVolume(volume);
            m_currentBGMInstance->Play(loop);
            m_currentBGMKey = key;
            m_isPlaying = true;
        }
    }
    else
    {
        OutputDebugStringA(("[SoundManager] 未登録のBGMキーです: " + key + "\n").c_str());
    }
}

// 指定したキー名のSEをワンショット再生
void SoundManager::PlaySE(const std::string& key, float volume)
{
    auto it = m_seMap.find(key);
    if (it != m_seMap.end() && it->second)
    {
        it->second->Play(volume, SoundConstants::SND_DEFAULT_PITCH, SoundConstants::SND_DEFAULT_PAN);
    }
    else
    {
        OutputDebugStringA(("[SoundManager] 未登録のSEキーです: " + key + "\n").c_str());
    }
}

// enum版互換オーバーロード
bool SoundManager::LoadBGM(BGMType type, const std::wstring& filePath)
{
    return LoadBGM(ConvertBGMTypeToKey(type), filePath);
}

bool SoundManager::LoadSE(SEType type, const std::wstring& filePath)
{
    return LoadSE(ConvertSETypeToKey(type), filePath);
}

void SoundManager::PlayBGM(BGMType type, bool loop, float volume)
{
    PlayBGM(ConvertBGMTypeToKey(type), loop, volume);
}

void SoundManager::PlaySE(SEType type, float volume)
{
    PlaySE(ConvertSETypeToKey(type), volume);
}

// 現在再生中のBGMを停止
void SoundManager::StopBGM()
{
    if (m_currentBGMInstance)
    {
        m_currentBGMInstance->Stop(true);
        m_currentBGMInstance.reset();
    }
    m_isPlaying = false;
    m_currentBGMKey.clear();
}

// 再生中のBGM音量を変更
void SoundManager::SetBGMVolume(float volume)
{
    if (m_currentBGMInstance)
    {
        m_currentBGMInstance->SetVolume(volume);
    }
}

// オーディオエンジン全体のマスター音量を変更
void SoundManager::SetMasterVolume(float volume)
{
    if (m_audioEngine)
    {
        m_audioEngine->SetMasterVolume(volume);
    }
}

// 再生停止および全音源リソースの解放
void SoundManager::ClearAll()
{
    StopBGM();
    m_bgmMap.clear();
    m_seMap.clear();
}