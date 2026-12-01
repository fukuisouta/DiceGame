//--------------------------------------------------------------------------------------
// File: CardDeckManager.h
// 作成者: 福井爽太
// 概要: カードデッキ全体の生成、初期化、シャッフル手札ドローおよび手札配置管理を行うクラス
//--------------------------------------------------------------------------------------
#pragma once

#include "Card.h"
#include <vector>
#include <memory>
#include <random>
#include <algorithm>

// デッキマネージャー定数定義
namespace DeckConstants
{
    constexpr size_t TEX_INDEX_DESTROY = 0;    // 破壊カードテクスチャインデックス
    constexpr size_t TEX_INDEX_REROLL = 1;     // 再振カードテクスチャインデックス
    constexpr size_t TEX_INDEX_PROTECTION = 2; // 守護カードテクスチャインデックス
    constexpr size_t TEX_INDEX_REVIVE = 3;     // 蘇生カードテクスチャインデックス
    constexpr size_t TEX_INDEX_EARTHQUAKE = 4; // 地震カードテクスチャインデックス
    constexpr size_t TEX_INDEX_FREEZE = 5;     // 凍結カードテクスチャインデックス
    constexpr size_t TEX_INDEX_DOUBLE = 6;     // 倍化カードテクスチャインデックス

    constexpr size_t TOTAL_CARD_TYPES = 7;   // 全カード種類の総数
    constexpr size_t HAND_DRAW_COUNT = 3;    // 手札ドロー枚数
    constexpr float HAND_START_X = 300.0f;   // 手札配置開始X座標
    constexpr float HAND_SPACING_X = 150.0f; // 手札配置間隔
    constexpr float HAND_POS_Y = 600.0f;     // 手札配置Y座標
}

// カードデッキ全体の生成、初期化、シャッフル手札ドローの管理クラス
class CardDeckManager
{
public:
    CardDeckManager()
    {
        std::random_device rd = {};
        m_randomEngine = std::mt19937(rd());
    }
    ~CardDeckManager() = default;

    // 全7種類のカードを初期化・マスターデッキへ登録する関数
    // 引数 textures: テクスチャ配列参照
    void InitializeDeck(const std::vector<ID3D11ShaderResourceView*>& textures)
    {
        m_masterDeck.clear();
        if (textures.size() < DeckConstants::TOTAL_CARD_TYPES)
        {
            return;
        }

        m_masterDeck.push_back(std::make_shared<Card>(
            CardType::Destroy, L"Destroy", textures[DeckConstants::TEX_INDEX_DESTROY], L"あいてのこまをはかいする"));
        m_masterDeck.push_back(std::make_shared<Card>(
            CardType::Reroll, L"Reroll", textures[DeckConstants::TEX_INDEX_REROLL], L"ダイスをふりなおす"));
        m_masterDeck.push_back(std::make_shared<Card>(CardType::Protection, L"Protection",
                                                      textures[DeckConstants::TEX_INDEX_PROTECTION],
                                                      L"1ターンのあいだ、じぶんのコマをまもる"));
        m_masterDeck.push_back(std::make_shared<Card>(CardType::Revive, L"Revive",
                                                      textures[DeckConstants::TEX_INDEX_REVIVE],
                                                      L"たおされたみかたのこまをてまえ２ぎょうにふっかつさせる"));
        m_masterDeck.push_back(std::make_shared<Card>(CardType::Earthquake, L"Earthquake",
                                                      textures[DeckConstants::TEX_INDEX_EARTHQUAKE],
                                                      L"ばんめんのぜんこまのでめをランダムにへんこうする"));
        m_masterDeck.push_back(std::make_shared<Card>(CardType::Freeze, L"Freeze",
                                                      textures[DeckConstants::TEX_INDEX_FREEZE],
                                                      L"つぎのあいてのターンをスキップさせる"));
        m_masterDeck.push_back(std::make_shared<Card>(CardType::Double, L"Double",
                                                      textures[DeckConstants::TEX_INDEX_DOUBLE],
                                                      L"のこりいどうステップすうを2ばいにする"));
    }

    // 重複なしでカードを抽出し手札領域に配置ドローする関数
    // 戻り値: 手札カードリスト
    std::vector<std::shared_ptr<Card>> DrawHand()
    {
        if (m_masterDeck.empty())
        {
            return {};
        }

        std::vector<std::shared_ptr<Card>> tempDeck = m_masterDeck;
        std::shuffle(tempDeck.begin(), tempDeck.end(), m_randomEngine);

        const size_t drawCount = (std::min)(DeckConstants::HAND_DRAW_COUNT, tempDeck.size());
        std::vector<std::shared_ptr<Card>> hand(tempDeck.begin(), tempDeck.begin() + drawCount);

        LayoutHandCards(hand);
        return hand;
    }

private:
    // 抽出された手札カードの画面表示座標および未使用状態を初期化するヘルパー関数
    static void LayoutHandCards(std::vector<std::shared_ptr<Card>>& hand)
    {
        for (size_t i = 0; i < hand.size(); ++i)
        {
            const float x = DeckConstants::HAND_START_X + static_cast<float>(i) * DeckConstants::HAND_SPACING_X;
            const float y = DeckConstants::HAND_POS_Y;
            hand[i]->SetPosition(DirectX::SimpleMath::Vector2(x, y));
            hand[i]->SetUsed(false);
        }
    }

private:
    std::vector<std::shared_ptr<Card>> m_masterDeck = {}; // 全カードリスト
    std::mt19937 m_randomEngine = {};                     // 乱数生成器
};