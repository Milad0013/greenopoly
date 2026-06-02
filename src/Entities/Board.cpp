#include "Board.h"
#include <stdexcept>
#include <iostream>
#include <utility>

using namespace std;

static unique_ptr<BoardTile> plain(const string& name, TileType type, int pos)
{
    return make_unique<BoardTile>(name, type, pos, nullptr);
}

static unique_ptr<BoardTile> makeProp(
    const string& name, int pos, PropertyColor color,
    int cost, vector<int> rents, int enhCost,
    int emDelta, int emPerEnh)
{
    // Properties now enter play with a larger upfront footprint so warming matters sooner.
    auto prop = make_unique<Property>(name, color, cost, rents, enhCost, emDelta + 2, emPerEnh);
    return make_unique<BoardTile>(name, TileType::PROPERTY, pos, std::move(prop));
}

static unique_ptr<BoardTile> makeTransit(const string& name, int pos, int stationNum, int cost)
{
    auto t = make_unique<Transit>(name, stationNum, cost);
    return make_unique<BoardTile>(name, TileType::TRANSIT, pos, std::move(t));
}

static unique_ptr<BoardTile> makeUtility(const string& name, int pos, const string& utype, int cost)
{
    auto u = make_unique<Utility>(name, utype, cost);
    return make_unique<BoardTile>(name, TileType::UTILITY, pos, std::move(u));
}

void Board::initTiles()
{
    tiles.clear();
    tiles.reserve(40);

    // 0 - Start
    tiles.push_back(plain("Global Climate Fund", TileType::START, 0));

    // 1 - Blue
    tiles.push_back(makeProp("Low-income Retrofits A", 1, PropertyColor::Blue,
        69, {2, 10, 30, 90, 160, 250}, 50, -1, -1));

    // 2 - Blue
    tiles.push_back(makeProp("Low-income Retrofits B", 2, PropertyColor::Blue,
        69, {4, 20, 60, 180, 320, 450}, 50, -1, -1));

    // 3 - Event
    tiles.push_back(plain("Climate Event", TileType::EVENT_CARD, 3));

    // 4 - Blue
    tiles.push_back(makeProp("Community Resilience Grants", 4, PropertyColor::Blue,
        115, {6, 30, 90, 270, 400, 550}, 50, -2, -1));

    // 5 - Utility / Transit
    tiles.push_back(makeTransit("Public Transit Hub", 5, 1, 230));

    // 6 - Cyan
    tiles.push_back(makeProp("Urban Solar Rooftops A", 6, PropertyColor::Cyan,
        115, {6, 30, 90, 270, 400, 550}, 50, -2, -1));

    // 7 - Cyan
    tiles.push_back(makeProp("Urban Solar Rooftops B", 7, PropertyColor::Cyan,
        138, {8, 40, 100, 300, 450, 600}, 50, -2, -1));

    // 8 - Income Tax
    tiles.push_back(plain("Income Tax", TileType::TAX, 8));

    // 9 - Yellow
    tiles.push_back(makeProp("Onshore Wind Farm A", 9, PropertyColor::Yellow,
        161, {10, 50, 150, 450, 625, 750}, 100, -2, -1));

    // 10 - Summit
    tiles.push_back(plain("Climate Summit", TileType::SUMMIT, 10));

    // 11 - Blue
    tiles.push_back(makeProp("Community Resilience Grants B", 11, PropertyColor::Blue,
        138, {8, 40, 100, 300, 450, 600}, 50, -2, -1));

    // 12 - Policy Card
    tiles.push_back(plain("Policy Card", TileType::POLICY_CARD, 12));

    // 13 - Yellow
    tiles.push_back(makeProp("Onshore Wind Farm B", 13, PropertyColor::Yellow,
        161, {10, 50, 150, 450, 625, 750}, 100, -3, -2));

    // 14 - Event
    tiles.push_back(plain("Climate Event", TileType::EVENT_CARD, 14));

    // 15 - Red
    tiles.push_back(makeProp("Reforestation Corridor B", 15, PropertyColor::Red,
        184, {12, 60, 180, 500, 700, 900}, 100, -3, -2));

    // 16 - Utility
    tiles.push_back(makeUtility("Green Grid Utility", 16, "Green Grid", 173));

    // 17 - Cyan
    tiles.push_back(makeProp("Urban Solar Rooftops C", 17, PropertyColor::Cyan,
        138, {8, 40, 100, 300, 450, 600}, 50, -2, -1));

    // 18 - Utility
    tiles.push_back(makeUtility("Clean Water Utility", 18, "Clean Water", 173));

    // 19 - Green
    tiles.push_back(makeProp("Industrial Heat Pumps A", 19, PropertyColor::Green,
        230, {18, 90, 250, 700, 875, 1050}, 150, 4, -1));

    // 20 - Free Parking
    tiles.push_back(plain("Free Parking Lot", TileType::FREE_PARKING, 20));

    // 21 - Magenta
    tiles.push_back(makeProp("Direct Air Capture (DAC) Site B", 21, PropertyColor::Magenta,
        276, {20, 100, 300, 750, 925, 1100}, 150, 10, -3));

    // 22 - Event Card
    tiles.push_back(plain("Climate Event", TileType::EVENT_CARD, 22));

    // 23 - Yellow
    tiles.push_back(makeProp("Offshore Wind Farm", 23, PropertyColor::Yellow,
        161, {10, 50, 150, 450, 625, 750}, 100, 3, -1));

    // 24 - Yellow
    tiles.push_back(makeProp("Mangrove Restoration", 24, PropertyColor::Yellow,
        161, {10, 50, 150, 450, 625, 750}, 100, -3, -2));

    // 25 - Utility / Transit
    tiles.push_back(makeTransit("Green Port", 25, 2, 230));

    // 26 - Red
    tiles.push_back(makeProp("Geothermal Plant", 26, PropertyColor::Red,
        207, {14, 70, 200, 550, 750, 950}, 100, 5, -2));

    // 27 - Red
    tiles.push_back(makeProp("Small Modular Reactors (SMR)", 27, PropertyColor::Red,
        207, {14, 70, 200, 550, 750, 950}, 100, 7, -3));

    // 28 - Policy Card
    tiles.push_back(plain("Policy Card", TileType::POLICY_CARD, 28));

    // 29 - Red
    tiles.push_back(makeProp("Geothermal Plant B", 29, PropertyColor::Red,
        230, {16, 80, 220, 600, 800, 1000}, 100, 5, -2));

    // 30 - Go To Summit
    tiles.push_back(plain("Go To Climate Summit", TileType::GO_TO_SUMMIT, 30));

    // 31 - Green
    tiles.push_back(makeProp("Industrial Heat Pumps B", 31, PropertyColor::Green,
        253, {18, 90, 250, 700, 875, 1050}, 150, 4, -1));

    // 32 - Green
    tiles.push_back(makeProp("Green Cement R&D", 32, PropertyColor::Green,
        253, {18, 90, 250, 700, 875, 1050}, 150, 8, -2));

    // 33 - Utility / Transit
    tiles.push_back(makeTransit("International Freight Hub", 33, 4, 230));

    // 34 - Green
    tiles.push_back(makeProp("Direct Air Capture (DAC) Site A", 34, PropertyColor::Green,
        253, {18, 90, 250, 700, 875, 1050}, 150, 10, -3));

    // 35 - Policy Card
    tiles.push_back(plain("Policy Card", TileType::POLICY_CARD, 35));

    // 36 - Magenta
    tiles.push_back(makeProp("Biochar Facilities", 36, PropertyColor::Magenta,
        276, {20, 100, 300, 750, 925, 1100}, 150, -3, -2));

    // 37 - Magenta
    tiles.push_back(makeProp("Wetland Restoration", 37, PropertyColor::Magenta,
        299, {22, 110, 330, 800, 975, 1150}, 200, -4, -2));

    // 38 - Luxury Tax
    tiles.push_back(plain("Luxury Tax", TileType::TAX, 38));

    // 39 - Magenta
    tiles.push_back(makeProp("Agroforestry Program", 39, PropertyColor::Magenta,
        299, {22, 110, 330, 800, 975, 1150}, 200, -4, -2));

    if (tiles.size() != 40)
        throw runtime_error("Board init failed: expected 40 tiles, got " + to_string(tiles.size()));
}

Board::Board()
{
    initTiles();
}

BoardTile& Board::getTile(int position)
{
    if (position < 0 || position >= (int)tiles.size())
        throw out_of_range("Board position out of range: " + to_string(position));
    return *tiles[position];
}

Property* Board::getProperty(int position)
{
    return getTile(position).getProperty();
}

TileType Board::getTileType(int position) const
{
    if (position < 0 || position >= (int)tiles.size())
        throw out_of_range("Board position out of range: " + to_string(position));
    return tiles[position]->getType();
}

vector<Property*> Board::getPropertiesByColor(PropertyColor color)
{
    vector<Property*> result;
    for (auto& tile : tiles)
    {
        Property* p = tile->getProperty();
        if (p && p->getColor() == color)
            result.push_back(p);
    }
    return result;
}

int Board::getTileCount() const
{
    return (int)tiles.size();
}

void Board::resetProperties()
{
    for (auto& tile : tiles)
    {
        Property* prop = tile->getProperty();
        if (!prop) continue;
        prop->setOwner(nullptr);
        prop->setOwnerIndex(-1);
        prop->setMortgaged(false);
        prop->resetCost();
        prop->resetEnhancements();
        prop->setFlagship(false);
    }
}

void Board::displayBoard() const
{
    cout << "\n=== GREENOPOLY BOARD ===\n";
    for (auto& tile : tiles)
        tile->display(nullptr);
}

void Board::displayBoard(sf::RenderWindow&) const
{
    // Rendering is handled by UIManager::showBoard().
}
