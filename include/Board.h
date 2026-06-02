#pragma once
#include <vector>
#include <memory>
#include <string>
#include <SFML/Graphics.hpp>
#include "BoardTile.h"
#include "Property.h"
#include "Transit.h"
#include "Utility.h"

using namespace std;

class Board
{
private:
    vector<unique_ptr<BoardTile>> tiles;

    void initTiles();

public:
    Board();

    BoardTile& getTile(int position);
    Property* getProperty(int position);
    TileType getTileType(int position) const;
    vector<Property*> getPropertiesByColor(PropertyColor color);
    int getTileCount() const;
    void resetProperties();
    void displayBoard() const;
    void displayBoard(sf::RenderWindow&) const;
};
