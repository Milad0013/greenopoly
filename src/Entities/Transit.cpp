#include "Transit.h"
#include <algorithm>

Transit::Transit(const std::string& name, int stationNum, int cost)
    : Property(name, PropertyColor::NONE, cost, {25, 50, 100, 200}, 0, 0, 0),
      stationNumber(stationNum),
      ownerStationCountForRent(1)
{
}

int Transit::calculateFee(int ownerStationCount) const
{
    const int clamped = std::clamp(ownerStationCount, 1, 4);
    switch (clamped) {
        case 1: return 25;
        case 2: return 50;
        case 3: return 100;
        default: return 200;
    }
}

int Transit::getCurrentRent() const
{
    if (getIsMortgaged()) return 0;
    return calculateFee(ownerStationCountForRent);
}

void Transit::setOwnerStationCountForRent(int ownerStationCount)
{
    ownerStationCountForRent = std::clamp(ownerStationCount, 1, 4);
}

int Transit::getStationNumber() const
{
    return stationNumber;
}
