#ifndef PLAYER_H
#define PLAYER_H

#include <SFML/Graphics.hpp>
#include <SFML/System/Time.hpp>
#include <iostream>
#include <string>
#include <vector>
#include "Property.h"

class Player
{
private:
    std::string name;
    int cash;
    int position;
    sf::Color pieceColor;
    int emissionsTally;
    bool inSummit;
    int summitTurns;
    int carbonCredits;
    std::vector<Property*> ownedProperties;

public:
    Player(std::string name, int startCash, sf::Color color);

    // Movement & core actions
    void move(int spaces);
    bool moveTowards(int targetPos, sf::Time deltaTime);
    void draw(sf::RenderWindow& window) const;
    void addCash(int amount);
    void deductCash(int amount);
    void payRent(int amount, Player& landlord);
    int calculateMaintenanceFees() const;

    // Property management
    void addProperty(Property* prop);
    void removeProperty(Property* prop);
    bool hasMonopoly(PropertyColor color);

    // Status and game logic
    int calculateNetEmissions() const;
    bool getBankruptcy() const;
    void displayStatus() const;

    // Summit logic
    void sendToSummit();
    void releaseFromSummit();
    bool isInSummit() const;
    bool getInSummit() const;
    void updateSummitStatus();

    // Getters used by game/UI
    std::string getName() const { return name; }
    int getCash() const { return cash; }
    int getPosition() const { return position; }
    void setPosition(int newPosition) { position = newPosition; }
    int getEmissionsTally() const { return emissionsTally; }
    void setEmissionsTally(int value) { emissionsTally = value; }
    int getCarbonCredits() const { return carbonCredits; }
    int getOwnedPropertyCount() const { return static_cast<int>(ownedProperties.size()); }
    std::vector<int> getOwnedProperties() const;
    const std::vector<Property*>& getOwnedPropertyPointers() const { return ownedProperties; }

    // Carbon credits
    void addCarbonCredits(int amount);
    void useCarbonCredits(int amount);
};

#endif
