#pragma once

#include <SFML/Graphics.hpp>
#include <string>

class Button
{
private:
    sf::RectangleShape shape;
    sf::Text text;
    sf::Font font;

    sf::Color idleColor;
    sf::Color hoverColor;
    sf::Color activeColor;
    bool fontLoaded;

public:
    Button(float x, float y, float width, float height,
        std::string buttonText);

    void update(sf::Vector2f mousePos);
    void render(sf::RenderWindow& window);

    bool isPressed(sf::Vector2f mousePos);
};