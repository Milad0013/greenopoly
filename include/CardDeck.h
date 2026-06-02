#pragma once
#include <vector>
#include <memory>
#include <random>
#include <stdexcept>
#include <algorithm>
#include "Card.h"

using namespace std;

class CardDeck
{
    vector<unique_ptr<Card>> cards;
    mt19937 rng;

public:
    CardDeck();
    explicit CardDeck(uint32_t seed);

    void add(unique_ptr<Card> card);
    size_t size() const;
    bool empty() const;

    void shuffle();

    Card& draw();
    Card& drawAndDisplay(GameContext& ctx);
    Card& peek() const;
};
