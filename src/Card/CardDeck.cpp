#include "CardDeck.h"
#include <utility>

using namespace std;

static uint32_t defaultSeed()
{
    random_device rd;
    return rd();
}

CardDeck::CardDeck() : rng(defaultSeed()) {}
CardDeck::CardDeck(uint32_t seed) : rng(seed) {}

void CardDeck::add(unique_ptr<Card> card)
{
    if (!card) throw invalid_argument("null card");
    cards.push_back(std::move(card));
}

size_t CardDeck::size() const { return cards.size(); }
bool CardDeck::empty() const { return cards.empty(); }

void CardDeck::shuffle()
{
    std::shuffle(cards.begin(), cards.end(), rng);
}

Card& CardDeck::peek() const
{
    if (cards.empty()) throw runtime_error("deck empty");
    return *cards.front();
}

Card& CardDeck::draw()
{
    if (cards.empty()) throw runtime_error("deck empty");
    auto top = std::move(cards.front());
    cards.erase(cards.begin());
    cards.push_back(std::move(top));
    return *cards.back();
}

Card& CardDeck::drawAndDisplay(GameContext& ctx)
{
    Card& c = draw();
    c.display(ctx);
    return c;
}
