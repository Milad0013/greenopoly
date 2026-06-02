#pragma once

#include <string>
#include "Property.h"

class Utility : public Property
{
private:
    std::string utilityType;
    int lastDiceRoll;
    bool ownerHasBothUtilitiesForRent;

public:
    Utility(const std::string& name, const std::string& utilityType, int cost);

    // Returns 4*diceRoll (one utility) or 10*diceRoll (both utilities).
    int calculateFee(int diceRoll, bool ownerHasBothUtilities) const;

    // Uses cached dice roll and ownership context for board rent resolution.
    int getCurrentRent() const;

    void setRentContext(int diceRoll, bool ownerHasBothUtilities);
    const std::string& getUtilityType() const;
};
