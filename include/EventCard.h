#pragma once
#include "Card.h"

using namespace std;

class EventCard : public Card
{
    function<void(Player&, vector<Player*>&, GameContext&)> effect;

public:
    EventCard(string t, string d, function<void(Player&, vector<Player*>&, GameContext&)> fx);
    void execute(Player& activePlayer, vector<Player*>& allPlayers, GameContext& ctx) override;
};
