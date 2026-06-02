#pragma once
#include <memory>
#include <random>
#include "CardDeck.h"
#include "PolicyCard.h"
#include "EventCard.h"

using namespace std;

struct CardDeckFactory
{
    static unique_ptr<CardDeck> createPolicyDeck(uint32_t seed = 0);
    static unique_ptr<CardDeck> createEventDeck(uint32_t seed = 0);
};
