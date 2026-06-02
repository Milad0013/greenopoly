#pragma once

#include <string>
#include <vector>

class Player;

enum class PropertyColor
{
    NONE = 0,
    BLUE,
    CYAN,
    MAGENTA,
    ORANGE,
    RED,
    YELLOW,
    GREEN,
    DARK_BLUE,

    // Compatibility aliases used by older source files.
    None = NONE,
    Blue = BLUE,
    Cyan = CYAN,
    Magenta = MAGENTA,
    Orange = ORANGE,
    Red = RED,
    Yellow = YELLOW,
    Green = GREEN,
    DarkBlue = DARK_BLUE
};

class Property
{
protected:
    std::string name;
    PropertyColor color;
    int cost;
    int baseCost;
    std::vector<int> rents;
    int enhancementCost;
    int emissionsDelta;
    int emissionsPerEnhancement;
    int currentEnhancements;
    bool mortgaged;
    int ownerIndex;
    Player* owner;
    bool flagship;

public:
    Property(const std::string& name,
             PropertyColor color,
             int cost,
             const std::vector<int>& rents,
             int enhancementCost,
             int emissionsDelta,
             int emissionsPerEnhancement)
          : name(name),
            color(color),
            cost(cost),
            baseCost(cost),
            rents(rents),
            enhancementCost(enhancementCost),
          emissionsDelta(emissionsDelta),
          emissionsPerEnhancement(emissionsPerEnhancement),
          currentEnhancements(0),
          mortgaged(false),
          ownerIndex(-1),
          owner(nullptr),
          flagship(false)
    {
    }

    virtual ~Property() = default;

    const std::string& getName() const { return name; }
    PropertyColor getColor() const { return color; }
    int getCost() const { return cost; }
    int getEnhancementCost() const { return enhancementCost; }
    int getCurrentEnhancements() const { return currentEnhancements; }
    bool getIsMortgaged() const { return mortgaged; }
    int getOwnerIndex() const { return ownerIndex; }
    int getEmissionsDelta() const { return emissionsDelta; }
    int getEmissionsPerEnhancement() const { return emissionsPerEnhancement; }
    bool isFlagship() const { return flagship; }
    Player* getOwner() const { return owner; }

    void setOwner(Player* newOwner) { owner = newOwner; }
    void setOwnerIndex(int index) { ownerIndex = index; }
    void setFlagship(bool isFlagshipProperty) { flagship = isFlagshipProperty; }
    void setMortgaged(bool value) { mortgaged = value; }
    void setCost(int value) { cost = value; }

    void addEnhancement()
    {
        if (currentEnhancements < 4) ++currentEnhancements;
    }

    void resetEnhancements()
    {
        currentEnhancements = 0;
    }

    void resetCost()
    {
        cost = baseCost;
    }

    int getTotalEmissions() const
    {
        if (mortgaged) return 0;
        return emissionsDelta + currentEnhancements * emissionsPerEnhancement;
    }

    virtual int getCurrentRent() const
    {
        if (mortgaged || rents.empty()) return 0;
        const int idx = (currentEnhancements < static_cast<int>(rents.size()))
                            ? currentEnhancements
                            : static_cast<int>(rents.size()) - 1;
        return rents[idx];
    }
};
