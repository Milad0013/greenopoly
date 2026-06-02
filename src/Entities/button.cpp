#include "button.h"
#include <iostream>
#include <filesystem>
#include <vector>

Button::Button(float x, float y, float width, float height,
    std::string buttonText)
    : text(font), fontLoaded(false)
{
    shape.setPosition(sf::Vector2f(x, y));
    shape.setSize(sf::Vector2f(width, height));

    idleColor = sf::Color(70, 70, 70);
    hoverColor = sf::Color(150, 150, 150);
    activeColor = sf::Color(20, 20, 20);

    shape.setFillColor(idleColor);

    
    std::vector<std::filesystem::path> fontCandidates = {
        "font.ttf",
        "assets/font.ttf",
        "assets/fonts/game_font.ttf",
        "/System/Library/Fonts/Supplemental/Arial.ttf",
        "/System/Library/Fonts/Supplemental/Helvetica.ttf"
    };
    for (const auto& p : fontCandidates) {
        if (font.openFromFile(p)) {
            fontLoaded = true;
            break;
        }
    }

    if (fontLoaded)
    {
        text.setString(buttonText);
        text.setCharacterSize(20);
        text.setFillColor(sf::Color::White);

        text.setPosition(sf::Vector2f(
            x + width / 4.f,
            y + height / 4.f
        ));
    }
    else
    {
        std::cout << "Failed to load a button font\n";
    }
}

void Button::update(sf::Vector2f mousePos)
{
    if (shape.getGlobalBounds().contains(mousePos))
    {
        shape.setFillColor(hoverColor);
    }
    else
    {
        shape.setFillColor(idleColor);
    }
}

void Button::render(sf::RenderWindow& window)
{
    window.draw(shape);

    if (fontLoaded)
    {
        window.draw(text);
    }
}

bool Button::isPressed(sf::Vector2f mousePos)
{
    if (shape.getGlobalBounds().contains(mousePos))
    {
        return true;
    }
    return false;
}
