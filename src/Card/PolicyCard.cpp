#include "PolicyCard.h"
#include <utility>

using namespace std;

PolicyCard::PolicyCard(string t, string d, function<void(Player&, vector<Player*>&, GameContext&)> fx)
    : Card(std::move(t), std::move(d), CardType::Policy), effect(std::move(fx)) {}

void PolicyCard::execute(Player& activePlayer, vector<Player*>& allPlayers, GameContext& ctx)
{
    if (effect) effect(activePlayer, allPlayers, ctx);
}
