#pragma once
#include <string>
#include <vector>
#include <functional>

using namespace std;

class Player;
class Property;

enum class CardType { Policy, Event };

struct GameContext
{
    function<void(Player&, int)> addFunds;
    function<void(Player&, int)> takeFunds;
    function<void(Player& to, Player& from, int)> transferFunds;

    function<void(double)> changeWarming;
    function<double()> getWarming;

    function<void(const string&)> broadcast;

    function<void(Player&, const string&, int)> setTemporaryModifierInt;
    function<int(Player&, const string&)> getTemporaryModifierInt;
    function<void(Player&, const string&)> clearTemporaryModifier;
    function<void(Player&, Property&, const string&, int)> setTemporaryPropertyModifierInt;
    function<int(Property&, const string&)> getPropertyModifierInt;
    function<void(Player&, Property&, const string&, bool)> setTemporaryPropertyTag;
    function<bool(Property&, const string&)> getPropertyTag;
    function<Property*(Player&, const string&, const string&, const vector<Property*>&, bool)> chooseProperty;

    function<int(Player&)> getEnhancementsOwned;
    function<int(Player&)> getBuiltAssetsOwned;

    function<bool(Player&, const string&)> ownsTag;
    function<void(Player&, const string&, bool)> setTag;

    function<int(Player&)> getCarbonTally;
    function<void(Player&, int)> addCarbonTally;
    function<void(Player&)> resetCarbonTally;

    function<int(Player&)> getCarbonCredits;
    function<void(Player&, int)> addCarbonCredits;
    function<bool(Player&, int)> spendCarbonCredits;

    function<bool()> isDisasterMode;
};

class Card
{
protected:
    string title;
    string description;
    CardType type;

public:
    Card(string t, string d, CardType ct);
    virtual ~Card();
    const string& getTitle() const;
    const string& getDescription() const;
    CardType getType() const;

    virtual void display(GameContext& ctx) const;
    virtual void execute(Player& activePlayer, vector<Player*>& allPlayers, GameContext& ctx) = 0;
};
