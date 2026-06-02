/**
 * Greenopoly Automated Unit Tests
 * Framework: Catch2 v2 (single-header)
 * Scope: Core game-logic classes
 *
 * Classes under test:
 *   Player, Property, Transit, Utility, Dice, Board, CardDeck
 *
 * Build:
 *   g++ -std=c++17 -I../include -I. test_main.cpp \
 *       ../src/Entities/Player.cpp ../src/Entities/Dice.cpp \
 *       ../src/Entities/Board.cpp ../src/Entities/Transit.cpp \
 *       ../src/Entities/Utility.cpp ../src/Card/Card.cpp \
 *       ../src/Card/CardDeck.cpp ../src/Entities/button.cpp \
 *       -lsfml-graphics -lsfml-window -lsfml-system -o run_tests
 */

#define CATCH_CONFIG_MAIN
#include "catch.hpp"

#include "player.h"
#include "Property.h"
#include "Transit.h"
#include "Utility.h"
#include "Dice.h"
#include "Board.h"
#include "CardDeck.h"
#include "Card.h"

// ============================================================================
//  SECTION 1 – Player Tests
// ============================================================================

TEST_CASE("Player initialises with correct starting values", "[Player]")
{
    Player p("Alice", 1500, sf::Color::Red);

    REQUIRE(p.getName() == "Alice");
    REQUIRE(p.getCash() == 1500);
    REQUIRE(p.getPosition() == 0);
    REQUIRE(p.getEmissionsTally() == 0);
    REQUIRE(p.getCarbonCredits() == 0);
    REQUIRE(p.isInSummit() == false);
    REQUIRE(p.getOwnedPropertyCount() == 0);
}

TEST_CASE("Player hard-mode starting cash", "[Player]")
{
    Player p("Bob", 1200, sf::Color::Blue);
    REQUIRE(p.getCash() == 1200);
}

TEST_CASE("Player movement wraps around 40-tile board", "[Player]")
{
    Player p("Carol", 1500, sf::Color::Green);

    SECTION("Simple forward movement")
    {
        p.move(7);
        REQUIRE(p.getPosition() == 7);
    }

    SECTION("Wrap-around from position 38")
    {
        p.setPosition(38);
        p.move(5);
        REQUIRE(p.getPosition() == 3);
    }

    SECTION("Full lap returns to start")
    {
        p.move(40);
        REQUIRE(p.getPosition() == 0);
    }

    SECTION("Move from position 0 by 12")
    {
        p.move(12);
        REQUIRE(p.getPosition() == 12);
    }
}

TEST_CASE("Player cash operations", "[Player]")
{
    Player p("Dave", 1500, sf::Color::Yellow);

    SECTION("addCash increases balance")
    {
        p.addCash(200);
        REQUIRE(p.getCash() == 1700);
    }

    SECTION("deductCash decreases balance")
    {
        p.deductCash(300);
        REQUIRE(p.getCash() == 1200);
    }

    SECTION("Bankruptcy detected when cash goes negative")
    {
        p.deductCash(1600);
        REQUIRE(p.getCash() == -100);
        REQUIRE(p.getBankruptcy() == true);
    }

    SECTION("Player is not bankrupt at zero cash")
    {
        p.deductCash(1500);
        REQUIRE(p.getCash() == 0);
        REQUIRE(p.getBankruptcy() == false);
    }
}

TEST_CASE("Player rent payment transfers funds correctly", "[Player]")
{
    Player tenant("Tenant", 1000, sf::Color::Red);
    Player landlord("Landlord", 500, sf::Color::Blue);

    tenant.payRent(200, landlord);

    REQUIRE(tenant.getCash() == 800);
    REQUIRE(landlord.getCash() == 700);
}

TEST_CASE("Player rent payment capped at available cash", "[Player]")
{
    Player tenant("Tenant", 100, sf::Color::Red);
    Player landlord("Landlord", 500, sf::Color::Blue);

    tenant.payRent(300, landlord);

    REQUIRE(tenant.getCash() == 0);
    REQUIRE(landlord.getCash() == 600);
}

TEST_CASE("Player net emissions calculated from owned properties", "[Player]")
{
    Player p("Emitter", 1500, sf::Color::Green);

    Property propA("Solar A", PropertyColor::Cyan, 100, {10}, 50, -3, -1);
    Property propB("Wind B",  PropertyColor::Yellow, 200, {20}, 100, 5, 2);

    p.addProperty(&propA);
    p.addProperty(&propB);

    REQUIRE(p.calculateNetEmissions() == 2);
}

TEST_CASE("Player monopoly detection", "[Player]")
{
    Player p("Mono", 5000, sf::Color::Red);

    Property b1("Blue A", PropertyColor::Blue, 60, {2}, 50, -1, -1);
    Property b2("Blue B", PropertyColor::Blue, 60, {4}, 50, -1, -1);

    p.addProperty(&b1);
    REQUIRE(p.hasMonopoly(PropertyColor::Blue) == false);

    p.addProperty(&b2);
    REQUIRE(p.hasMonopoly(PropertyColor::Blue) == true);
}

TEST_CASE("Player summit mechanics", "[Player]")
{
    Player p("Summit", 1500, sf::Color::Magenta);

    p.sendToSummit();
    REQUIRE(p.isInSummit() == true);
    REQUIRE(p.getPosition() == 10);

    p.updateSummitStatus();
    REQUIRE(p.isInSummit() == true);

    p.updateSummitStatus();
    REQUIRE(p.isInSummit() == true);

    p.updateSummitStatus();
    REQUIRE(p.isInSummit() == false);
}

TEST_CASE("Player carbon credit operations", "[Player]")
{
    Player p("CreditUser", 1500, sf::Color::Cyan);

    p.addCarbonCredits(10);
    REQUIRE(p.getCarbonCredits() == 10);

    p.useCarbonCredits(4);
    REQUIRE(p.getCarbonCredits() == 6);

    p.useCarbonCredits(100);
    REQUIRE(p.getCarbonCredits() == 6);
}

TEST_CASE("Player property add and remove", "[Player]")
{
    Player p("Owner", 1500, sf::Color::White);
    Property prop("Test Prop", PropertyColor::Red, 200, {10}, 50, -2, -1);

    p.addProperty(&prop);
    REQUIRE(p.getOwnedPropertyCount() == 1);

    p.addProperty(&prop);
    REQUIRE(p.getOwnedPropertyCount() == 1);

    p.removeProperty(&prop);
    REQUIRE(p.getOwnedPropertyCount() == 0);
}

// ============================================================================
//  SECTION 2 – Property Tests
// ============================================================================

TEST_CASE("Property initialises with correct defaults", "[Property]")
{
    Property p("Solar Farm", PropertyColor::Cyan, 150,
               {10, 30, 90, 270, 400, 550}, 50, -2, -1);

    REQUIRE(p.getName() == "Solar Farm");
    REQUIRE(p.getColor() == PropertyColor::Cyan);
    REQUIRE(p.getCost() == 150);
    REQUIRE(p.getCurrentEnhancements() == 0);
    REQUIRE(p.getIsMortgaged() == false);
    REQUIRE(p.getOwnerIndex() == -1);
    REQUIRE(p.isFlagship() == false);
}

TEST_CASE("Property rent scales with enhancements", "[Property]")
{
    Property p("Wind Farm", PropertyColor::Yellow, 200,
               {10, 50, 150, 450, 625, 750}, 100, -3, -2);

    REQUIRE(p.getCurrentRent() == 10);

    p.addEnhancement();
    REQUIRE(p.getCurrentRent() == 50);

    p.addEnhancement();
    REQUIRE(p.getCurrentRent() == 150);

    p.addEnhancement();
    REQUIRE(p.getCurrentRent() == 450);

    p.addEnhancement();
    REQUIRE(p.getCurrentRent() == 625);
}

TEST_CASE("Property enhancement capped at 4", "[Property]")
{
    Property p("Cap Test", PropertyColor::Red, 100, {5, 10, 15, 20, 25}, 50, -1, -1);

    for (int i = 0; i < 10; ++i) p.addEnhancement();

    REQUIRE(p.getCurrentEnhancements() == 4);
}

TEST_CASE("Property emissions calculation", "[Property]")
{
    Property p("Emission Test", PropertyColor::Green, 200, {10}, 50, -4, -2);

    REQUIRE(p.getTotalEmissions() == -4);

    p.addEnhancement();
    REQUIRE(p.getTotalEmissions() == -6);

    p.addEnhancement();
    REQUIRE(p.getTotalEmissions() == -8);
}

TEST_CASE("Mortgaged property returns zero rent and zero emissions", "[Property]")
{
    Property p("Mortgage Test", PropertyColor::Orange, 180,
               {12, 60, 180}, 100, -3, -2);

    p.addEnhancement();
    REQUIRE(p.getCurrentRent() > 0);
    REQUIRE(p.getTotalEmissions() != 0);

    p.setMortgaged(true);
    REQUIRE(p.getCurrentRent() == 0);
    REQUIRE(p.getTotalEmissions() == 0);
}

TEST_CASE("Property reset enhancements", "[Property]")
{
    Property p("Reset Test", PropertyColor::Magenta, 100, {5, 10, 15}, 50, -1, -1);
    p.addEnhancement();
    p.addEnhancement();
    REQUIRE(p.getCurrentEnhancements() == 2);

    p.resetEnhancements();
    REQUIRE(p.getCurrentEnhancements() == 0);
}

TEST_CASE("Property ownership assignment", "[Property]")
{
    Property p("Owner Test", PropertyColor::Blue, 60, {2}, 50, -1, -1);

    REQUIRE(p.getOwnerIndex() == -1);
    REQUIRE(p.getOwner() == nullptr);

    Player owner("Owner", 1500, sf::Color::Red);
    p.setOwner(&owner);
    p.setOwnerIndex(0);

    REQUIRE(p.getOwner() == &owner);
    REQUIRE(p.getOwnerIndex() == 0);
}

// ============================================================================
//  SECTION 3 – Transit Tests
// ============================================================================

TEST_CASE("Transit fee scales with station count", "[Transit]")
{
    Transit t("Public Transit Hub", 1, 230);

    REQUIRE(t.calculateFee(1) == 25);
    REQUIRE(t.calculateFee(2) == 50);
    REQUIRE(t.calculateFee(3) == 100);
    REQUIRE(t.calculateFee(4) == 200);
}

TEST_CASE("Transit fee clamps out-of-range values", "[Transit]")
{
    Transit t("Transit Clamp", 1, 200);

    REQUIRE(t.calculateFee(0) == 25);
    REQUIRE(t.calculateFee(5) == 200);
    REQUIRE(t.calculateFee(-1) == 25);
}

TEST_CASE("Transit getCurrentRent uses cached station count", "[Transit]")
{
    Transit t("Transit Rent", 2, 200);

    t.setOwnerStationCountForRent(3);
    REQUIRE(t.getCurrentRent() == 100);

    t.setMortgaged(true);
    REQUIRE(t.getCurrentRent() == 0);
}

// ============================================================================
//  SECTION 4 – Utility Tests
// ============================================================================

TEST_CASE("Utility fee with single ownership", "[Utility]")
{
    Utility u("Green Grid", "Green Grid", 173);

    REQUIRE(u.calculateFee(7, false) == 28);
    REQUIRE(u.calculateFee(12, false) == 48);
}

TEST_CASE("Utility fee with both utilities owned", "[Utility]")
{
    Utility u("Carbon Sink", "Carbon Sink", 173);

    REQUIRE(u.calculateFee(7, true) == 70);
    REQUIRE(u.calculateFee(12, true) == 120);
}

TEST_CASE("Utility fee with zero dice roll", "[Utility]")
{
    Utility u("Edge Case", "Edge", 150);
    REQUIRE(u.calculateFee(0, false) == 0);
    REQUIRE(u.calculateFee(0, true) == 0);
}

TEST_CASE("Utility getCurrentRent uses cached context", "[Utility]")
{
    Utility u("Cached Utility", "Type", 150);

    u.setRentContext(8, true);
    REQUIRE(u.getCurrentRent() == 80);

    u.setMortgaged(true);
    REQUIRE(u.getCurrentRent() == 0);
}

// ============================================================================
//  SECTION 5 – Dice Tests
// ============================================================================

TEST_CASE("Dice produces values in range 1-6", "[Dice]")
{
    Dice d;
    for (int i = 0; i < 1000; ++i)
    {
        int val = d.roll();
        REQUIRE(val >= 1);
        REQUIRE(val <= 6);
    }
}

TEST_CASE("Dice with deterministic seed produces repeatable results", "[Dice]")
{
    Dice d1(42);
    Dice d2(42);

    for (int i = 0; i < 20; ++i)
    {
        REQUIRE(d1.roll() == d2.roll());
    }
}

TEST_CASE("Dice getValue returns last rolled value", "[Dice]")
{
    Dice d(99);
    int rolled = d.roll();
    REQUIRE(d.getValue() == rolled);
}

TEST_CASE("Dice reseed changes sequence", "[Dice]")
{
    Dice d(42);
    int first = d.roll();

    d.reseed(99);
    Dice d2(99);
    REQUIRE(d.roll() == d2.roll());
}

// ============================================================================
//  SECTION 6 – Board Tests
// ============================================================================

TEST_CASE("Board has exactly 40 tiles", "[Board]")
{
    Board b;
    REQUIRE(b.getTileCount() == 40);
}

TEST_CASE("Board tile 0 is START tile", "[Board]")
{
    Board b;
    REQUIRE(b.getTileType(0) == TileType::START);
    REQUIRE(b.getTile(0).getName() == "Global Climate Fund");
}

TEST_CASE("Board tile 10 is Summit", "[Board]")
{
    Board b;
    REQUIRE(b.getTileType(10) == TileType::SUMMIT);
}

TEST_CASE("Board property retrieval for property tiles", "[Board]")
{
    Board b;

    Property* prop = b.getProperty(1);
    REQUIRE(prop != nullptr);
    REQUIRE(prop->getName() == "Low-income Retrofits A");
}

TEST_CASE("Board returns nullptr for non-property tiles", "[Board]")
{
    Board b;
    Property* prop = b.getProperty(0);
    REQUIRE(prop == nullptr);
}

TEST_CASE("Board colour group retrieval returns correct count", "[Board]")
{
    Board b;
    auto blueProps = b.getPropertiesByColor(PropertyColor::Blue);

    REQUIRE(blueProps.size() >= 2);

    for (Property* p : blueProps)
    {
        REQUIRE(p->getColor() == PropertyColor::Blue);
    }
}

TEST_CASE("Board resetProperties clears all ownership", "[Board]")
{
    Board b;
    Property* prop = b.getProperty(1);
    REQUIRE(prop != nullptr);

    Player owner("TestOwner", 1500, sf::Color::Red);
    prop->setOwner(&owner);
    prop->setOwnerIndex(0);
    prop->addEnhancement();

    b.resetProperties();

    Property* reset = b.getProperty(1);
    REQUIRE(reset->getOwnerIndex() == -1);
    REQUIRE(reset->getCurrentEnhancements() == 0);
}

// ============================================================================
//  SECTION 7 – CardDeck Tests
// ============================================================================

class TestCard : public Card
{
public:
    bool executed = false;
    TestCard(const std::string& title)
        : Card(title, "Test description", CardType::Policy) {}

    void execute(Player&, std::vector<Player*>&, GameContext&) override
    {
        executed = true;
    }
};

TEST_CASE("CardDeck starts empty", "[CardDeck]")
{
    CardDeck deck;
    REQUIRE(deck.empty() == true);
    REQUIRE(deck.size() == 0);
}

TEST_CASE("CardDeck add and size", "[CardDeck]")
{
    CardDeck deck;
    deck.add(std::make_unique<TestCard>("Card A"));
    deck.add(std::make_unique<TestCard>("Card B"));
    deck.add(std::make_unique<TestCard>("Card C"));

    REQUIRE(deck.size() == 3);
    REQUIRE(deck.empty() == false);
}

TEST_CASE("CardDeck draw cycles cards", "[CardDeck]")
{
    CardDeck deck(42);
    deck.add(std::make_unique<TestCard>("First"));
    deck.add(std::make_unique<TestCard>("Second"));

    Card& drawn1 = deck.draw();
    REQUIRE(drawn1.getTitle() == "First");

    Card& drawn2 = deck.draw();
    REQUIRE(drawn2.getTitle() == "Second");

    Card& drawn3 = deck.draw();
    REQUIRE(drawn3.getTitle() == "First");

    REQUIRE(deck.size() == 2);
}

TEST_CASE("CardDeck draw from empty deck throws", "[CardDeck]")
{
    CardDeck deck;
    REQUIRE_THROWS_AS(deck.draw(), std::runtime_error);
}

TEST_CASE("CardDeck peek does not remove card", "[CardDeck]")
{
    CardDeck deck;
    deck.add(std::make_unique<TestCard>("PeekMe"));

    Card& peeked = deck.peek();
    REQUIRE(peeked.getTitle() == "PeekMe");
    REQUIRE(deck.size() == 1);
}

TEST_CASE("CardDeck shuffle changes card order", "[CardDeck]")
{
    CardDeck deck(12345);
    for (int i = 0; i < 20; ++i)
    {
        deck.add(std::make_unique<TestCard>("Card_" + std::to_string(i)));
    }

    std::string firstBefore = deck.peek().getTitle();
    deck.shuffle();
    std::string firstAfter = deck.peek().getTitle();

    REQUIRE(firstBefore != firstAfter);
}

TEST_CASE("CardDeck rejects null card", "[CardDeck]")
{
    CardDeck deck;
    REQUIRE_THROWS_AS(deck.add(nullptr), std::invalid_argument);
}

// ============================================================================
//  SECTION 8 – Integration-style Tests
// ============================================================================

TEST_CASE("Full property purchase and emission flow", "[Integration]")
{
    Player buyer("Buyer", 1500, sf::Color::Red);
    Property prop("Reforestation", PropertyColor::Green, 200,
                  {12, 60, 180, 500, 700, 900}, 100, -3, -2);

    buyer.deductCash(prop.getCost());
    prop.setOwner(&buyer);
    prop.setOwnerIndex(0);
    buyer.addProperty(&prop);

    REQUIRE(buyer.getCash() == 1300);
    REQUIRE(buyer.getOwnedPropertyCount() == 1);
    REQUIRE(buyer.calculateNetEmissions() == -3);

    for (int i = 0; i < 2; ++i)
    {
        buyer.deductCash(prop.getEnhancementCost());
        prop.addEnhancement();
    }

    REQUIRE(buyer.getCash() == 1100);
    REQUIRE(prop.getCurrentEnhancements() == 2);
    REQUIRE(buyer.calculateNetEmissions() == -7);
    REQUIRE(prop.getCurrentRent() == 180);
}

TEST_CASE("Rent payment between two players", "[Integration]")
{
    Player tenant("Tenant", 1500, sf::Color::Blue);
    Player landlord("Landlord", 1500, sf::Color::Red);

    Property prop("Wind Farm", PropertyColor::Yellow, 200,
                  {10, 50, 150}, 100, -2, -1);
    prop.setOwner(&landlord);
    prop.setOwnerIndex(1);
    landlord.addProperty(&prop);

    prop.addEnhancement();

    int rent = prop.getCurrentRent();
    REQUIRE(rent == 50);

    tenant.payRent(rent, landlord);
    REQUIRE(tenant.getCash() == 1450);
    REQUIRE(landlord.getCash() == 1550);
}

TEST_CASE("Mortgage-restore cycle preserves property state", "[Integration]")
{
    Property prop("Cycle Test", PropertyColor::Red, 180,
                  {12, 60, 180}, 100, -3, -2);

    prop.addEnhancement();
    REQUIRE(prop.getCurrentRent() == 60);
    REQUIRE(prop.getTotalEmissions() == -5);

    prop.setMortgaged(true);
    REQUIRE(prop.getCurrentRent() == 0);
    REQUIRE(prop.getTotalEmissions() == 0);

    prop.setMortgaged(false);
    REQUIRE(prop.getCurrentRent() == 60);
    REQUIRE(prop.getTotalEmissions() == -5);
}