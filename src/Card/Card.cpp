#include "Card.h"
#include <utility>

using namespace std;

Card::Card(string t, string d, CardType ct) : title(std::move(t)), description(std::move(d)), type(ct) {}
Card::~Card() = default;

const string& Card::getTitle() const { return title; }
const string& Card::getDescription() const { return description; }
CardType Card::getType() const { return type; }

void Card::display(GameContext& ctx) const
{
    if (ctx.broadcast) ctx.broadcast(title + ": " + description);
}
