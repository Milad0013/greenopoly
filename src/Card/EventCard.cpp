#include "EventCard.h"
#include <utility>

using namespace std;

EventCard::EventCard(string t, string d, function<void(Player&, vector<Player*>&, GameContext&)> fx)
    : Card(std::move(t), std::move(d), CardType::Event), effect(std::move(fx)) {}

void EventCard::execute(Player& activePlayer, vector<Player*>& allPlayers, GameContext& ctx)
{
    if (effect) effect(activePlayer, allPlayers, ctx);
}
