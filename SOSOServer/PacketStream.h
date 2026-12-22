//--------------------------------------------------------------------------------------
// File: PacketStream.h
// 作成者: 福井爽太
// 概要: バイト配列から安全に各種データ型を読み出す汎用デシリアライザークラス
//--------------------------------------------------------------------------------------
#pragma once

#include <cstdint>
#include <cstring>
#include <vector>

// ============================================================================
// バイト配列から安全に数値を読み出す汎用デシリアライザークラス
// ============================================================================
class PacketDataReader
{
public:
    /// @brief 解析対象のバイナリバッファを指定して初期化する
    /// @param buffer 解析対象のバイナリバッファ参照
    explicit PacketDataReader(const std::vector<uint8_t>& buffer) : m_buffer(buffer), m_offset(0) {}

    /// @brief 基本データ型を1つ読み進めて取得する
    /// @tparam T 読み出すデータ型
    /// @return 読み出した値（残量不足時はデフォルト値）
    template <typename T>
    T Read()
    {
        T value = {};
        if (m_offset + sizeof(T) <= m_buffer.size())
        {
            std::memcpy(&value, &m_buffer[m_offset], sizeof(T));
            m_offset += sizeof(T);
        }
        return value;
    }

    /// @brief 指定されたサイズ分のデータが読み込み可能か判定する
    /// @param size チェックするバイト数
    /// @return 読み込み可能な場合 true
    bool HasRemaining(size_t size = 1) const
    {
        return (m_offset + size <= m_buffer.size());
    }

private:
    const std::vector<uint8_t>& m_buffer; // バッファ参照
    size_t m_offset = 0;                  // 現在の読み込みオフセット位置
};