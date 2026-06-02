#include "CardDeckFactory.h"
#include "player.h"
#include "Property.h"
#include <algorithm>

using namespace std;

namespace
{
bool hasNameFragment(const Property* property, const string& fragment)
{
    return property && property->getName().find(fragment) != string::npos;
}

bool isRenewableProperty(const Property* property)
{
    return hasNameFragment(property, "Rooftops") ||
           hasNameFragment(property, "Wind Farm") ||
           hasNameFragment(property, "Geothermal");
}

bool isEfficiencyOrHeatPumpProperty(const Property* property)
{
    return hasNameFragment(property, "Retrofits") ||
           hasNameFragment(property, "Industrial Heat Pumps");
}

bool isCoastalProperty(const Property* property)
{
    return hasNameFragment(property, "Offshore Wind") ||
           hasNameFragment(property, "Green Port") ||
           hasNameFragment(property, "Mangrove") ||
           hasNameFragment(property, "Wetland");
}
}

static uint32_t normalizeSeed(uint32_t seed)
{
    if (seed != 0) return seed;
    random_device rd;
    return rd();
}

unique_ptr<CardDeck> CardDeckFactory::createPolicyDeck(uint32_t seed)
{
    auto deck = make_unique<CardDeck>(normalizeSeed(seed));

    deck->add(make_unique<PolicyCard>(
        "Feed-in Tariff Boost",
        "Choose one renewable; fees +25% until your next turn.",
        [](Player& p, vector<Player*>&, GameContext& ctx)
        {
            vector<Property*> renewableProperties;
            for (Property* property : p.getOwnedPropertyPointers()) {
                if (isRenewableProperty(property) && !property->getIsMortgaged()) {
                    renewableProperties.push_back(property);
                }
            }

            if (renewableProperties.empty()) {
                if (ctx.broadcast) ctx.broadcast("Feed-in Tariff Boost found no eligible renewable project.");
                return;
            }

            Property* chosen = renewableProperties.front();
            if (ctx.chooseProperty) {
                Property* selected = ctx.chooseProperty(
                    p,
                    "Feed-in Tariff Boost",
                    "Choose one renewable project to gain +25% fees until your next turn.",
                    renewableProperties,
                    false);
                if (!selected) return;
                chosen = selected;
            }

            if (ctx.setTemporaryPropertyModifierInt) {
                ctx.setTemporaryPropertyModifierInt(p, *chosen, "fee_pct", 25);
            }
            if (ctx.broadcast) ctx.broadcast("Feed-in Tariff Boost applied to " + chosen->getName());
        }
    ));

    deck->add(make_unique<PolicyCard>(
        "Carbon Dividend",
        "Collect 50 GF from each opponent.",
        [](Player& p, vector<Player*>& players, GameContext& ctx)
        {
            if (ctx.transferFunds)
            {
                for (auto* other : players)
                {
                    if (!other || other == &p) continue;
                    ctx.transferFunds(p, *other, 50);
                }
            }
            if (ctx.broadcast) ctx.broadcast("Carbon Dividend resolved");
        }
    ));

    deck->add(make_unique<PolicyCard>(
        "Efficiency Rebates",
        "Refund 20 GF per Enhancement you own.",
        [](Player& p, vector<Player*>&, GameContext& ctx)
        {
            int enhancements = 0;
            for (Property* property : p.getOwnedPropertyPointers()) {
                if (!isEfficiencyOrHeatPumpProperty(property)) continue;
                enhancements += property->getCurrentEnhancements();
            }
            if (ctx.addFunds) ctx.addFunds(p, 20 * enhancements);
            if (ctx.broadcast) ctx.broadcast("Efficiency Rebates resolved");
        }
    ));

    deck->add(make_unique<PolicyCard>(
        "Carbon Tally Boost",
        "Gain 2 Carbon Tally points.",
        [](Player& p, vector<Player*>&, GameContext& ctx)
        {
            if (ctx.addCarbonTally) ctx.addCarbonTally(p, 2);
            if (ctx.broadcast) ctx.broadcast("Carbon Tally Boost resolved");
        }
    ));

    deck->add(make_unique<PolicyCard>(
        "Credit Grant",
        "Gain 3 Carbon Credits.",
        [](Player& p, vector<Player*>&, GameContext& ctx)
        {
            if (ctx.addCarbonCredits) ctx.addCarbonCredits(p, 3);
            if (ctx.broadcast) ctx.broadcast("Credit Grant resolved");
        }
    ));

    deck->add(make_unique<PolicyCard>(
        "Environmental Review",
        "One opponent’s project is paused for one round.",
        [](Player& p, vector<Player*>& players, GameContext& ctx)
        {
            vector<Property*> opponentProjects;
            for (auto* other : players)
            {
                if (!other || other == &p) continue;
                for (Property* property : other->getOwnedPropertyPointers()) {
                    if (!property || property->getIsMortgaged()) continue;
                    opponentProjects.push_back(property);
                }
            }

            if (opponentProjects.empty()) {
                if (ctx.broadcast) ctx.broadcast("Environmental Review found no eligible opponent project.");
                return;
            }

            Property* chosen = opponentProjects.front();
            if (ctx.chooseProperty) {
                Property* selected = ctx.chooseProperty(
                    p,
                    "Environmental Review",
                    "Choose one opponent project to pause for one full round.",
                    opponentProjects,
                    false);
                if (!selected) return;
                chosen = selected;
            }

            if (ctx.setTemporaryPropertyTag) {
                ctx.setTemporaryPropertyTag(p, *chosen, "paused_one_round", true);
            }
            if (ctx.broadcast) ctx.broadcast("Environmental Review paused " + chosen->getName());
        }
    ));

    deck->add(make_unique<PolicyCard>(
        "Net-Metering",
        "Your Rooftops fee multiplier becomes 2 for one round.",
        [](Player& p, vector<Player*>&, GameContext& ctx)
        {
            if (ctx.setTemporaryModifierInt) ctx.setTemporaryModifierInt(p, "rooftop_fee_multiplier", 2);
            if (ctx.broadcast) ctx.broadcast("Net-Metering applied");
        }
    ));

    deck->shuffle();
    return deck;
}

unique_ptr<CardDeck> CardDeckFactory::createEventDeck(uint32_t seed)
{
    auto deck = make_unique<CardDeck>(normalizeSeed(seed));

    deck->add(make_unique<EventCard>(
        "Storm Surge",
        "Affected players pay their storm surge due amount (set by rules).",
        [](Player&, vector<Player*>& players, GameContext& ctx)
        {
            if (!ctx.takeFunds) return;
            for (auto* pl : players)
            {
                if (!pl) continue;
                for (Property* property : pl->getOwnedPropertyPointers()) {
                    if (!isCoastalProperty(property) || property->getIsMortgaged()) continue;
                    if (property->getCurrentEnhancements() > 0) continue;
                    ctx.takeFunds(*pl, 50);
                }
            }
            if (ctx.broadcast) ctx.broadcast("Storm Surge resolved");
        }
    ));

    deck->add(make_unique<EventCard>(
        "Drought",
        "Drought is active for one round (rules apply fee changes).",
        [](Player& p, vector<Player*>&, GameContext& ctx)
        {
            if (ctx.setTemporaryModifierInt) ctx.setTemporaryModifierInt(p, "drought_round_active", 1);
            if (ctx.broadcast) ctx.broadcast("Drought applied");
        }
    ));

    deck->add(make_unique<EventCard>(
        "Carbon Market Crash",
        "Fees -25% until your next turn; Warming -0.05 C.",
        [](Player& p, vector<Player*>&, GameContext& ctx)
        {
            if (ctx.setTemporaryModifierInt) ctx.setTemporaryModifierInt(p, "global_fee_pct", -25);
            if (ctx.changeWarming) ctx.changeWarming(-0.05);
            if (ctx.broadcast) ctx.broadcast("Carbon Market Crash resolved");
        }
    ));

    deck->add(make_unique<EventCard>(
        "Heatwave",
        "Pay 10 GF per Enhancement you own; Warming +0.08 C.",
        [](Player& p, vector<Player*>&, GameContext& ctx)
        {
            int enh = 0;
            if (ctx.getEnhancementsOwned) enh = ctx.getEnhancementsOwned(p);
            if (enh < 0) enh = 0;
            if (ctx.takeFunds) ctx.takeFunds(p, 10 * enh);
            if (ctx.changeWarming) ctx.changeWarming(0.075);
            if (ctx.broadcast) ctx.broadcast("Heatwave resolved");
        }
    ));

    deck->add(make_unique<EventCard>(
        "Breakthrough!",
        "DAC & SMR fees +50% for one round; Warming +0.05 C.",
        [](Player& p, vector<Player*>&, GameContext& ctx)
        {
            if (ctx.setTemporaryModifierInt) ctx.setTemporaryModifierInt(p, "dac_smr_fee_pct", 50);
            if (ctx.changeWarming) ctx.changeWarming(0.045);
            if (ctx.broadcast) ctx.broadcast("Breakthrough resolved");
        }
    ));

    deck->add(make_unique<EventCard>(
        "Spend Credits to Mitigate",
        "Spend 2 Carbon Credits to reduce warming by 0.02 C.",
        [](Player& p, vector<Player*>&, GameContext& ctx)
        {
            bool ok = false;
            if (ctx.spendCarbonCredits) ok = ctx.spendCarbonCredits(p, 2);
            if (ok && ctx.changeWarming) ctx.changeWarming(-0.02);
            if (ctx.broadcast) ctx.broadcast(ok ? "Mitigation successful" : "Not enough Carbon Credits");
        }
    ));

    deck->shuffle();
    return deck;
}
