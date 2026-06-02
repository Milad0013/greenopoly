#pragma once

#include <string>
#include "Property.h"

class Transit : public Property
{
private:
    int stationNumber;
    int ownerStationCountForRent;

public:
    Transit(const std::string& name, int stationNumber, int cost);

    // Returns 25 / 50 / 100 / 200 based on stations owned by landlord.
    int calculateFee(int ownerStationCount) const;

    // Uses cached ownership context for board rent resolution.
    int getCurrentRent() const;

    void setOwnerStationCountForRent(int ownerStationCount);
    int getStationNumber() const;
};
