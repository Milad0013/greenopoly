/**
 * Core game controller and state machine for Greenopoly.
 * Manages the main SFML application loop, the hierarchical finite state machine,
 * player turns, the economic/emissions engines, and the global Warming Tracker.
 */

#pragma once

#include <SFML/Graphics.hpp>
#include <SFML/Window.hpp>
#include <SFML/System.hpp>
#include <vector>
#include <memory>
#include <iostream>
#include <cmath>
#include <unordered_map>
#include <string>
#include <array>
#include "Card.h"

// Forward declarations to minimize compilation dependencies and speed up build times
class Player;
class Board;
class UIManager;
class CardDeck;
class Dice;
class Property;

/**
 * @enum GameState
 * @brief Macroscopic application states controlling the primary game loop.
 */
enum class GameState {
    TitleMenu,
    Initialization,
    Playing,
    GameOver
};

/**
 * @enum TurnState
 * @brief Microscopic turn phases for the active player within the Playing state.
 */
enum class TurnState {
    WaitingForRoll,
    Moving,
    ResolvingTile,
    WaitingForAction,
    EndingTurn
};

class Game {
private:
    // Core SFML Window and Timing mechanisms
    sf::RenderWindow window;
    sf::Clock frameClock;
    
    // State Machine Trackers
    GameState currentState;
    TurnState currentTurnState;
    
    // Core Game Entities managed via smart pointers for RAII compliance
    std::vector<Player> playersArr;
    std::unique_ptr<Board> gameBoard;
    std::unique_ptr<UIManager> uiManager;
    std::unique_ptr<Dice> dice;
    std::unique_ptr<CardDeck> policyDeck;
    std::unique_ptr<CardDeck> eventDeck;
    GameContext gameContext;
    std::unordered_map<Player*, std::unordered_map<std::string, int>> temporaryModifierInts;
    std::unordered_map<Player*, std::unordered_map<std::string, bool>> playerTags;
    std::unordered_map<Player*, int> carbonTallies;
    std::unordered_map<Property*, std::unordered_map<std::string, int>> propertyModifierInts;
    std::unordered_map<Property*, std::unordered_map<std::string, bool>> propertyTags;
    
    // Global Game Metrics mapping to core requirements
    double warmingTracker;           // Range: 0.0 to 2.0 (Terminal)
    int currentPlayerIndex;
    int currentRound;
    int passStartReward;
    
    // Turn-Specific Variables for resolving complex state interruptions
    int doublesCount;
    int lastDie1;
    int lastDie2;
    int lastDiceRollTotal;
    int movementStepsRemaining;
    bool hasRolledDoubles;
    bool disasterMode;
    Property* pendingPurchaseProperty;
    sf::Time movementStepAccumulator;
    
    // Private Helper Methods for Internal State Logic
    void processEvents();
    void update(sf::Time deltaTime);
    void render();
    
    void handlePlayingState(sf::Time deltaTime);
    void executeMovement(sf::Time deltaTime);
    void evaluateTileLanded();
    void finalizeTurn();
    void setupGameContext();
    std::vector<Player*> getPlayerPointers();
    void drawAndResolveCard(CardType type, Player& activePlayer);
    int getPlayerIndex(const Player* player) const;
    int calculateOwnedPropertyRent(Property* property, Player& owner) const;
    int calculateBuiltAssets(const Player& player) const;
    int applyCarbonCreditDiscount(Player& player, int baseCost, int creditsToUse, const std::string& reason);
    int getMaxUsableCarbonCredits(const Player& player, int baseCost) const;
    int applyActiveRentModifiers(Property* property, Player& owner, int baseRent) const;
    void awardOwnershipBonuses(Player& player, Property& property);
    void applyPropertyEmissions(Player& player, const Property& property);
    void adjustEnvironmentalImpact(Player& player, const Property& property, int direction);
    void refreshOwnershipBonuses(Player& player);
    void refreshFlagshipStatus(Property& property);
    void refreshPlayerFlagships(Player& player);
    bool propertyQualifiesAsFlagship(const Property& property) const;
    bool playerMeetsNetZeroVictory(const Player& player) const;
    int calculatePortfolioValue(const Player& player) const;
    int findNetZeroWinnerIndex();
    void evaluateImmediateWinCondition();
    void transferProperty(Property* property, Player& from, Player& to, int toIndex);
    void handleTradeAction();
    void handleBuildEnhancementAction();
    void handleMothballAction();
    void handleRestoreAction();
    bool canBuildEnhancementsOnProperty(const Player& player, const Property& property) const;
    void buildEnhancementsForProperty(Player& player, Property& property);
    bool resolveDebtBySelling(Player& debtor, int amountOwed);
    void eliminatePlayer(Player& player);
    int countActivePlayers() const;
    int findNextActivePlayerIndex(int fromIndex) const;
    void clearTurnStartTemporaryEffects(Player& player);

    void handleJailMechanics();

public:
    // Default constructor. Initializes the SFML window and sets baseline FSM states.
     
    Game();
    
    // Destructor for safe memory cleanup.
    ~Game();

    /**
     * Begins the core non-blocking application loop. 
     * Encapsulates event polling, updating, and rendering.
     */
    void run();

    /**
     * Initializes the board, decks, and player entities based on UI parameters.
     * numPlayers The number of players participating (2-4).
     * isHardMode If true, modifies starting capital from 1500 GF to 1200 GF.
     */
    void initializeGame(int numPlayers,
                        bool isHardMode = false,
                        const std::vector<std::string>& playerNames = {});

    /**
     * Executes the dice roll, checks for doubles anomalies, and transitions to movement.
     */
    void rollDice();

    /**
     * Converts the player's hidden carbon tally into a global temperature shift.
     * playerIndex: The index of the player who passed the Start tile.
     */
    void updateWarmingTracker(int playerIndex);

    /**
     * Evaluates the portfolio of the current player against Net-Zero conditions.
     * Checks both the emissions total and the presence of a flagship project.
     * return True if victory conditions are met, otherwise false.
     */
    bool checkWinCondition();
    
    /**
     * Evaluates the global Warming Tracker for the terminal failure state.
     */
    void checkLossCondition();
};
