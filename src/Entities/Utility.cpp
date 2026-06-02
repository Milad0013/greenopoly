#include "Utility.h"
#include <algorithm>

Utility::Utility(const std::string& name, const std::string& type, int cost)
    : Property(name, PropertyColor::NONE, cost, {0}, 0, 0, 0),
      utilityType(type),
      lastDiceRoll(0),
      ownerHasBothUtilitiesForRent(false)
{
}

int Utility::calculateFee(int diceRoll, bool ownerHasBothUtilities) const
{
    const int safeRoll = std::max(0, diceRoll);
    return (ownerHasBothUtilities ? 10 : 4) * safeRoll;
}

int Utility::getCurrentRent() const
{
    if (getIsMortgaged()) return 0;
    return calculateFee(lastDiceRoll, ownerHasBothUtilitiesForRent);
}

void Utility::setRentContext(int diceRoll, bool ownerHasBothUtilities)
{
    lastDiceRoll = std::max(0, diceRoll);
    ownerHasBothUtilitiesForRent = ownerHasBothUtilities;
}

const std::string& Utility::getUtilityType() const
{
    return utilityType;
}
