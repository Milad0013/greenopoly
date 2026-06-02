#include "player.h"
#include <algorithm>

namespace
{
bool isHeatPumpProperty(const Property* property)
{
    return property && property->getName().find("Industrial Heat Pumps") != std::string::npos;
}
}

Player::Player(std::string name, int startCash, sf::Color color)
    : name(std::move(name)),
      cash(startCash),
      position(0),
      pieceColor(color),
      emissionsTally(0),
      inSummit(false),
      summitTurns(0),
      carbonCredits(0)
{
}

void Player::move(int spaces)
{
    position = (position + spaces) % 40;
    if (position < 0) position += 40;
}

bool Player::moveTowards(int targetPos, sf::Time)
{
    position = targetPos % 40;
    if (position < 0) position += 40;
    return true;
}

void Player::draw(sf::RenderWindow& window) const
{
    sf::CircleShape token(8.f);
    token.setFillColor(pieceColor);

    const int row = position / 10;
    const int col = position % 10;
    token.setPosition(sf::Vector2f(16.f + static_cast<float>(col * 18),
                                   16.f + static_cast<float>(row * 18)));
    window.draw(token);
}

void Player::addCash(int amount)
{
    cash += amount;
}

void Player::deductCash(int amount)
{
    cash -= amount;
}

void Player::payRent(int amount, Player& landlord)
{
    const int safeAmount = std::max(0, std::min(amount, cash));
    deductCash(safeAmount);
    landlord.addCash(safeAmount);
}

int Player::calculateMaintenanceFees() const
{
    int fee = 0;
    for (const Property* prop : ownedProperties)
    {
        if (!prop) continue;
        if (!isHeatPumpProperty(prop)) continue;
        fee += prop->getCurrentEnhancements() * 10;
    }
    return fee;
}

void Player::addProperty(Property* prop)
{
    if (!prop) return;
    if (std::find(ownedProperties.begin(), ownedProperties.end(), prop) != ownedProperties.end()) return;
    ownedProperties.push_back(prop);
}

void Player::removeProperty(Property* prop)
{
    ownedProperties.erase(std::remove(ownedProperties.begin(), ownedProperties.end(), prop), ownedProperties.end());
}

bool Player::hasMonopoly(PropertyColor color)
{
    int count = 0;
    for (Property* prop : ownedProperties)
    {
        if (prop && prop->getColor() == color) ++count;
    }

    if (color == PropertyColor::Blue || color == PropertyColor::DarkBlue)
        return count >= 2;

    return count >= 3;
}

int Player::calculateNetEmissions() const
{
    int totalEmissions = 0;
    for (Property* prop : ownedProperties)
    {
        if (!prop) continue;
        totalEmissions += prop->getTotalEmissions();
    }
    return totalEmissions;
}

bool Player::getBankruptcy() const
{
    return cash < 0;
}

void Player::displayStatus() const
{
    std::cout << "Player: " << name << " | Cash: " << cash << " GF\n";
    std::cout << "Pos: " << position << " | Credits: " << carbonCredits << '\n';
}

void Player::sendToSummit()
{
    inSummit = true;
    summitTurns = 3;
    position = 10;
}

void Player::releaseFromSummit()
{
    inSummit = false;
    summitTurns = 0;
}

bool Player::isInSummit() const
{
    return inSummit;
}

bool Player::getInSummit() const
{
    return inSummit;
}

void Player::updateSummitStatus()
{
    if (!inSummit || summitTurns <= 0) return;
    --summitTurns;
    if (summitTurns == 0) releaseFromSummit();
}

std::vector<int> Player::getOwnedProperties() const
{
    // Legacy API expects board indices; not available in this model.
    return {};
}

void Player::addCarbonCredits(int amount)
{
    carbonCredits += amount;
}

void Player::useCarbonCredits(int amount)
{
    if (carbonCredits >= amount) carbonCredits -= amount;
}
