#pragma once

#include <memory>
#include <string>
#include "Property.h"

struct GameContext;

enum class TileType
{
    START = 0,
    PROPERTY,
    TRANSIT,
    UTILITY,
    TAX,
    POLICY_CARD,
    EVENT_CARD,
    VISITING,
    GO_TO_SUMMIT,
    FREE_PARKING,
    SUMMIT,

    // Compatibility aliases used by UI code.
    CARBON_TAX = TAX,
    CARBON_SPIKE = TAX,
    CLIMATE_EVENT = EVENT_CARD,
    SUMMIT_VISIT = VISITING,
    GREEN_GRANTS = FREE_PARKING,
    BACK_TO_START = START
};

class BoardTile
{
private:
    std::string name;
    TileType type;
    int position;
    std::unique_ptr<Property> property;

public:
    BoardTile(const std::string& name, TileType type, int position, std::unique_ptr<Property> property)
        : name(name), type(type), position(position), property(std::move(property))
    {
    }

    const std::string& getName() const { return name; }
    TileType getType() const { return type; }
    int getPosition() const { return position; }
    bool isProperty() const { return property != nullptr; }
    Property* getProperty() const { return property.get(); }

    void display(GameContext*) const {}
};
