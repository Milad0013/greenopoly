/* Implementation of the Game Controller for Greenopoly.
 */

#include "Game.h"
#include "player.h"
#include "Board.h"
#include "UIManager.h"
#include "Dice.h"
#include "CardDeckFactory.h"
#include "Transit.h"
#include "Utility.h"
#include <algorithm>
#include <iomanip>
#include <sstream>

namespace
{
struct CardEffectSnapshot
{
    int cash = 0;
    int carbonCredits = 0;
    int carbonTally = 0;
    int enhancementsOwned = 0;
    double warming = 0.0;
};

int totalEnhancementsOwned(const Player& player)
{
    int total = 0;
    for (Property* property : player.getOwnedPropertyPointers()) {
        if (!property) continue;
        total += property->getCurrentEnhancements();
    }
    return total;
}

int totalBuiltAssetsOwned(const Player& player)
{
    int total = 0;
    for (Property* property : player.getOwnedPropertyPointers()) {
        if (!property) continue;
        total += 1 + property->getCurrentEnhancements();
    }
    return total;
}

CardEffectSnapshot captureCardEffectSnapshot(
    Player& player,
    double warmingTracker,
    const std::unordered_map<Player*, int>& carbonTallies)
{
    CardEffectSnapshot snapshot;
    snapshot.cash = player.getCash();
    snapshot.carbonCredits = player.getCarbonCredits();
    snapshot.enhancementsOwned = totalEnhancementsOwned(player);
    snapshot.warming = warmingTracker;

    const auto tallyIt = carbonTallies.find(&player);
    snapshot.carbonTally = (tallyIt == carbonTallies.end()) ? 0 : tallyIt->second;
    return snapshot;
}

void appendSummaryPart(std::vector<std::string>& parts, const std::string& part)
{
    if (!part.empty()) parts.push_back(part);
}

std::string joinSummaryParts(const std::vector<std::string>& parts)
{
    if (parts.empty()) return {};

    std::ostringstream out;
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (i > 0) out << "  |  ";
        out << parts[i];
    }
    return out.str();
}

std::string formatSignedIntDelta(const std::string& label, int before, int after, const std::string& unit)
{
    const int delta = after - before;
    if (delta == 0) return {};

    std::ostringstream out;
    out << label << ' ' << (delta > 0 ? "+" : "") << delta;
    if (!unit.empty()) out << ' ' << unit;
    return out.str();
}

std::string formatSignedDoubleDelta(const std::string& label, double before, double after, const std::string& unit)
{
    const double delta = after - before;
    if (std::fabs(delta) < 0.0005) return {};

    std::ostringstream out;
    out << std::fixed << std::setprecision(2);
    out << label << ' ' << (delta > 0.0 ? "+" : "") << delta;
    if (!unit.empty()) out << ' ' << unit;
    return out.str();
}

std::string cardFollowupNote(const std::string& title,
                             const CardEffectSnapshot& before,
                             const CardEffectSnapshot& after)
{
    if (title == "Feed-in Tariff Boost") {
        return "Temporary renewable fee boost stored for a later rent check.";
    }
    if (title == "Environmental Review") {
        return "An opponent project was marked as paused for one round.";
    }
    if (title == "Net-Metering") {
        return "Rooftop fee multiplier bonus is now stored.";
    }
    if (title == "Drought") {
        return "Drought status was applied for this round.";
    }
    if (title == "Storm Surge") {
        return "Storm-surge dues were checked for all players.";
    }
    if (title == "Carbon Market Crash") {
        return "A temporary fee modifier was stored until a later rent check.";
    }
    if (title == "Breakthrough!") {
        return "DAC and SMR fee bonus is now stored.";
    }
    if (title == "Efficiency Rebates" && before.enhancementsOwned == 0) {
        return "No enhancements were owned, so no rebate was awarded.";
    }
    if (title == "Heatwave" && before.enhancementsOwned == 0) {
        return "No enhancements were owned, so the heatwave charged no GF.";
    }
    if (title == "Spend Credits to Mitigate" &&
        before.carbonCredits == after.carbonCredits &&
        std::fabs(after.warming - before.warming) < 0.0005) {
        return "Not enough carbon credits were available to mitigate warming.";
    }
    return {};
}

std::string buildCardEffectSummary(const std::string& title,
                                   const CardEffectSnapshot& before,
                                   const CardEffectSnapshot& after)
{
    std::vector<std::string> parts;
    appendSummaryPart(parts, formatSignedIntDelta("Cash", before.cash, after.cash, "GF"));
    appendSummaryPart(parts, formatSignedIntDelta("Carbon Credits", before.carbonCredits, after.carbonCredits, ""));
    appendSummaryPart(parts, formatSignedIntDelta("Carbon Tally", before.carbonTally, after.carbonTally, ""));
    appendSummaryPart(parts, formatSignedDoubleDelta("Warming", before.warming, after.warming, "C"));
    appendSummaryPart(parts, cardFollowupNote(title, before, after));

    if (parts.empty()) {
        return "No immediate cash or warming change was visible from this card.";
    }
    return joinSummaryParts(parts);
}

bool hasNameFragment(const Property& property, const std::string& fragment)
{
    return property.getName().find(fragment) != std::string::npos;
}

bool isHeatPumpProperty(const Property& property)
{
    return hasNameFragment(property, "Industrial Heat Pumps");
}

bool isEfficiencyProperty(const Property& property)
{
    return hasNameFragment(property, "Retrofits");
}

bool isRooftopProperty(const Property& property)
{
    return hasNameFragment(property, "Rooftops");
}

bool isRenewableProperty(const Property& property)
{
    return hasNameFragment(property, "Rooftops") ||
           hasNameFragment(property, "Wind Farm") ||
           hasNameFragment(property, "Geothermal");
}

bool isCleanWaterUtilityProperty(const Property& property)
{
    return hasNameFragment(property, "Clean Water Utility");
}

bool isAgroforestryProperty(const Property& property)
{
    return hasNameFragment(property, "Agroforestry");
}

bool isDacOrSmrProperty(const Property& property)
{
    return hasNameFragment(property, "DAC") ||
           hasNameFragment(property, "SMR") ||
           hasNameFragment(property, "Small Modular Reactors");
}

bool isHighValueFlagshipColor(PropertyColor color)
{
    return color == PropertyColor::RED ||
           color == PropertyColor::GREEN ||
           color == PropertyColor::BLUE;
}

int applyPercentModifier(int value, int percent)
{
    if (value <= 0 || percent == 0) return std::max(0, value);
    return std::max(0, static_cast<int>(std::lround(static_cast<double>(value) *
                                                    (100.0 + static_cast<double>(percent)) / 100.0)));
}

int applyRentBalanceMultiplier(int rent)
{
    constexpr double kRentBalanceMultiplier = 1.75;
    if (rent <= 0) return 0;
    return std::max(0, static_cast<int>(std::lround(static_cast<double>(rent) * kRentBalanceMultiplier)));
}
} // namespace

Game::Game() 
    : window(),
      currentState(GameState::TitleMenu),
      currentTurnState(TurnState::WaitingForRoll),
      warmingTracker(1.10), // Baseline global temperature defined in requirements
      currentPlayerIndex(0),
      currentRound(1),
      passStartReward(200),
      doublesCount(0),
      lastDie1(0),
      lastDie2(0),
      lastDiceRollTotal(0),
      movementStepsRemaining(0),
      hasRolledDoubles(false),
      disasterMode(false),
      pendingPurchaseProperty(nullptr),
      movementStepAccumulator(sf::Time::Zero)
{
    // Instantiate core components via std::make_unique for exception safety
    gameBoard = std::make_unique<Board>();
    uiManager = std::make_unique<UIManager>();
    uiManager->initialize();
    uiManager->getWindow().setFramerateLimit(60);
    dice = std::make_unique<Dice>();
    policyDeck = CardDeckFactory::createPolicyDeck();
    eventDeck = CardDeckFactory::createEventDeck();
    setupGameContext();
}

Game::~Game() {
    // std::unique_ptr automatically deallocates memory for Board, UIManager, and Dice.
    // No manual delete calls required, ensuring no memory leaks.
}

void Game::run() {
    // The core architectural game loop.
    // Strictly adheres to the process->update->render paradigm.
    while (uiManager && uiManager->getWindow().isOpen()) {
        sf::Time deltaTime = frameClock.restart();
        
        processEvents();
        update(deltaTime);
        render();
    }
}

void Game::processEvents() {
    if (!uiManager) return;
    sf::RenderWindow& renderWindow = uiManager->getWindow();

    // Drain the OS event queue completely every frame
    while (const auto eventOpt = renderWindow.pollEvent()) {
        const sf::Event& event = *eventOpt;
        
        // Standard OS Window Closure override
        if (event.is<sf::Event::Closed>()) {
            renderWindow.close();
        }
        
        // Pass all raw events to UI Manager to handle hover states and button physics
        uiManager->handleInput(event);
        
        // FSM specific event mapping
        if (currentState == GameState::TitleMenu) {
            if (uiManager->isStartClicked()) {
                initializeGame(uiManager->getSelectedPlayerCount(),
                               uiManager->isHardModeSelected(),
                               uiManager->getSelectedPlayerNames());
            }
        }
        else if (currentState == GameState::Playing && currentTurnState == TurnState::WaitingForRoll) {
            if (playersArr[currentPlayerIndex].getBankruptcy()) {
                currentTurnState = TurnState::EndingTurn;
                uiManager->clearClick();
                continue;
            }
            // Listen for specific gameplay inputs or UI button confirms
            if (const auto* keyPressed = event.getIf<sf::Event::KeyPressed>();
                keyPressed && keyPressed->code == sf::Keyboard::Key::Space) {
                rollDice();
            }
            if (const auto* mouseReleased = event.getIf<sf::Event::MouseButtonReleased>();
                mouseReleased &&
                mouseReleased->button == sf::Mouse::Button::Left) {
                const sf::Vector2f mappedClick = renderWindow.mapPixelToCoords(mouseReleased->position);
                const float mx = mappedClick.x;
                const float my = mappedClick.y;

                if (uiManager->isRollButtonClicked(mx, my)) {
                    rollDice();
                } else if (uiManager->isEnhanceButtonClicked(mx, my)) {
                    handleBuildEnhancementAction();
                } else if (uiManager->isTradeButtonClicked(mx, my)) {
                    handleTradeAction();
                } else if (uiManager->isMothballButtonClicked(mx, my)) {
                    handleMothballAction();
                } else if (uiManager->isRestoreButtonClicked(mx, my)) {
                    handleRestoreAction();
                }
            }
        }

        uiManager->clearClick();
    }
}

void Game::update(sf::Time deltaTime) {
    if (uiManager) {
        uiManager->setTitleMenuActive(currentState == GameState::TitleMenu);
    }

    // Hierarchical State Machine execution branch
    switch (currentState) {
        case GameState::TitleMenu:
            uiManager->updateTitleMenu(deltaTime);
            break;
            
        case GameState::Initialization:
            // Synchronous execution handled in initializeGame
            break;
            
        case GameState::Playing:
            // Delegate to the microscopic turn FSM
            handlePlayingState(deltaTime);
            if (currentState == GameState::Playing) {
                evaluateImmediateWinCondition();
            }
            break;
            
        case GameState::GameOver:
            uiManager->updateGameOver(deltaTime);
            break;
    }
}

void Game::render() {
    if (!uiManager || !gameBoard) return;

    if (currentState == GameState::TitleMenu) {
        uiManager->drawTitleScreen();
        uiManager->display();
        return;
    }

    if ((currentState == GameState::Playing || currentState == GameState::GameOver) && !playersArr.empty()) {
        const int displayedEmissions = playersArr[currentPlayerIndex].calculateNetEmissions();
        uiManager->showBoard(*gameBoard,
                             playersArr,
                             currentPlayerIndex,
                             warmingTracker,
                             displayedEmissions,
                             lastDie1,
                             lastDie2);
        if (currentState == GameState::GameOver) {
            uiManager->drawGameOverOverlay();
        }
        uiManager->display();
    }
}

void Game::initializeGame(int numPlayers, bool isHardMode, const std::vector<std::string>& playerNames) {
    numPlayers = std::clamp(numPlayers, 2, 4);
    playersArr.clear();
    
    int startingCash = isHardMode? 1200 : 1500;
    passStartReward = isHardMode ? 125 : 150;
    
    // Pre-allocate vector capacity to avoid reallocation overhead
    playersArr.reserve(numPlayers);
    
    static const std::array<sf::Color, 4> pieceColors = {
        sf::Color(220, 50, 50),
        sf::Color(50, 120, 220),
        sf::Color(210, 170, 40),
        sf::Color(50, 180, 90)
    };

    for (int i = 0; i < numPlayers; ++i) {
        std::string name = "Player " + std::to_string(i + 1);
        if (i < static_cast<int>(playerNames.size()) && !playerNames[i].empty()) {
            name = playerNames[i];
        }
        playersArr.emplace_back(name, startingCash, pieceColors[static_cast<std::size_t>(i) % pieceColors.size()]);
    }
    
    warmingTracker = 1.10;
    currentPlayerIndex = 0;
    currentRound = 1;
    doublesCount = 0;
    lastDie1 = 0;
    lastDie2 = 0;
    lastDiceRollTotal = 0;
    movementStepsRemaining = 0;
    movementStepAccumulator = sf::Time::Zero;
    hasRolledDoubles = false;
    disasterMode = false;
    pendingPurchaseProperty = nullptr;
    temporaryModifierInts.clear();
    playerTags.clear();
    carbonTallies.clear();
    propertyModifierInts.clear();
    propertyTags.clear();
    policyDeck = CardDeckFactory::createPolicyDeck();
    eventDeck = CardDeckFactory::createEventDeck();
    setupGameContext();
    
    gameBoard->resetProperties();
    const bool useFourPlayerNormalPricing = !isHardMode && numPlayers == 4;
    const double propertyValueMultiplier =
        isHardMode ? (1.40 / 1.15)
                   : (useFourPlayerNormalPricing ? 1.15 : 1.0);
    if (propertyValueMultiplier != 1.0) {
        for (int position = 0; position < gameBoard->getTileCount(); ++position) {
            Property* property = gameBoard->getProperty(position);
            if (!property) continue;

            property->setCost(std::max(1, static_cast<int>(std::lround(property->getCost() * propertyValueMultiplier))));
        }
    }
    // cardDeckFactory->shuffleDecks(); // Dependency injection placeholder
    std::vector<int> openingRolls(playersArr.size(), 0);
    int highestRollIndex = 0;
    int highestRoll = -1;
    for (std::size_t i = 0; i < playersArr.size(); ++i) {
        openingRolls[i] = dice->roll() + dice->roll();
        if (openingRolls[i] > highestRoll) {
            highestRoll = openingRolls[i];
            highestRollIndex = static_cast<int>(i);
        }
    }
    
    currentState = GameState::Playing;
    currentTurnState = TurnState::WaitingForRoll;
    currentPlayerIndex = highestRollIndex;

    if (uiManager) {
        uiManager->setTitleMenuActive(false);
        uiManager->updateCurrentPlayerTurn(currentPlayerIndex, playersArr[currentPlayerIndex].getName());
        uiManager->updateWarmingTrackerDisplay(warmingTracker);
        uiManager->logEvent(std::string("Mode: ") + (isHardMode ? "Hard" : "Normal"));
        uiManager->logEvent(playersArr[currentPlayerIndex].getName() + " takes the first turn");
    }
}

void Game::rollDice() {
    Player& activePlayer = playersArr[currentPlayerIndex];
    int die1 = dice->roll();
    int die2 = dice->roll();
    lastDie1 = die1;
    lastDie2 = die2;
    lastDiceRollTotal = die1 + die2;
    
    if (die1 == die2) {
        hasRolledDoubles = true;
        doublesCount++;
    } else {
        hasRolledDoubles = false;
        doublesCount = 0;
    }
    
    uiManager->displayDiceRoll(die1, die2);

    if (activePlayer.getInSummit()) {
        if (die1 == die2) {
            activePlayer.releaseFromSummit();
            uiManager->logEvent(activePlayer.getName() + " rolled doubles and leaves Climate Summit.");
        } else {
            activePlayer.updateSummitStatus();
            uiManager->logEvent(activePlayer.getName() + " remains in Climate Summit.");
            currentTurnState = TurnState::EndingTurn;
            return;
        }
    }
    
    // Rule Enforcement: 3 Consecutive Doubles -> Climate Summit
    if (doublesCount == 3) {
        std::cout << "Player rolled doubles 3 times! Sending to Climate Summit.\n";
        handleJailMechanics();
        currentTurnState = TurnState::EndingTurn;
        return;
    }
    
    movementStepsRemaining = lastDiceRollTotal;
    movementStepAccumulator = sf::Time::Zero;
    currentTurnState = TurnState::Moving;
}

void Game::handlePlayingState(sf::Time deltaTime) {
    // Microscopic Turn FSM dispatcher
    switch (currentTurnState) {
        case TurnState::WaitingForRoll:
            // Input handled synchronously in processEvents()
            if (!playersArr.empty() && playersArr[currentPlayerIndex].getBankruptcy()) {
                currentTurnState = TurnState::EndingTurn;
            }
            break;
            
        case TurnState::Moving:
            executeMovement(deltaTime);
            break;
            
        case TurnState::ResolvingTile:
            evaluateTileLanded();
            break;
            
        case TurnState::WaitingForAction:
            // Suspended awaiting user interaction
            break;
            
        case TurnState::EndingTurn:
            finalizeTurn();
            break;
    }
}

void Game::executeMovement(sf::Time deltaTime) {
    Player& activePlayer = playersArr[currentPlayerIndex];
    if (movementStepsRemaining <= 0) {
        currentTurnState = TurnState::ResolvingTile;
        return;
    }

    movementStepAccumulator += deltaTime;
    constexpr float stepDurationSeconds = 0.14f;
    const sf::Time stepDuration = sf::seconds(stepDurationSeconds);

    while (movementStepAccumulator >= stepDuration && movementStepsRemaining > 0) {
        movementStepAccumulator -= stepDuration;
        const int nextPos = (activePlayer.getPosition() + 1) % 40;
        activePlayer.setPosition(nextPos);
        --movementStepsRemaining;

        if (nextPos == 0) {
            activePlayer.addCash(passStartReward);
            updateWarmingTracker(currentPlayerIndex);

            const int maintenanceCost = activePlayer.calculateMaintenanceFees();
            if (maintenanceCost > 0) {
                activePlayer.deductCash(maintenanceCost);
                uiManager->logEvent("Maintenance Fees Deducted: " + std::to_string(maintenanceCost) + " GF");
            }
        }
    }

    if (movementStepsRemaining <= 0) {
        currentTurnState = TurnState::ResolvingTile;
    }
}

void Game::evaluateTileLanded() {
    Player& activePlayer = playersArr[currentPlayerIndex];
    BoardTile& landedTile = gameBoard->getTile(activePlayer.getPosition());
    
    uiManager->notifyTileLanded(landedTile.getName(), activePlayer.getName());
    
    // Cast and check if tile is a property to handle economic transactions
    if (landedTile.isProperty()) {
        Property* prop = landedTile.getProperty();
        const bool ownerIndexValid =
            prop->getOwnerIndex() >= 0 && prop->getOwnerIndex() < static_cast<int>(playersArr.size());
        const bool ownerStateConsistent =
            (prop->getOwner() == nullptr && prop->getOwnerIndex() < 0) ||
            (ownerIndexValid && prop->getOwner() == &playersArr[prop->getOwnerIndex()]);

        if (!ownerStateConsistent) {
            prop->setOwner(nullptr);
            prop->setOwnerIndex(-1);
        }

        const bool propertyUnowned = (prop->getOwnerIndex() < 0 && prop->getOwner() == nullptr);
        if (propertyUnowned) {
            const DialogResult purchaseDecision =
                uiManager->showPropertyPurchaseDialog(activePlayer.getName(),
                                                     *prop,
                                                     activePlayer.getCash(),
                                                     activePlayer.getCarbonCredits());
            if (purchaseDecision == DialogResult::BUY) {
                if (prop->getOwnerIndex() >= 0 || prop->getOwner() != nullptr) {
                    uiManager->showMessage(prop->getName() + " is already owned and cannot be purchased.",
                                           sf::Color(255, 168, 130));
                    uiManager->logEvent("Purchase blocked: " + prop->getName() + " is already owned.");
                    pendingPurchaseProperty = nullptr;
                    currentTurnState = TurnState::EndingTurn;
                    return;
                }

                int cost = prop->getCost();
                const int maxUsableCredits = getMaxUsableCarbonCredits(activePlayer, cost);
                if (maxUsableCredits > 0) {
                    const int creditsToUse = uiManager->showCarbonCreditSpendDialog(
                        activePlayer.getName(),
                        prop->getName(),
                        cost,
                        activePlayer.getCash(),
                        activePlayer.getCarbonCredits(),
                        maxUsableCredits,
                        prop);
                    cost = applyCarbonCreditDiscount(activePlayer, cost, creditsToUse, prop->getName());
                }
                if (activePlayer.getCash() >= cost) {
                    activePlayer.deductCash(cost);
                    activePlayer.addProperty(prop);
                    prop->setOwner(&activePlayer);
                    prop->setOwnerIndex(currentPlayerIndex);
                    applyPropertyEmissions(activePlayer, *prop);
                    awardOwnershipBonuses(activePlayer, *prop);
                    uiManager->logEvent(activePlayer.getName() + " purchased " + prop->getName());
                    if (prop->getEnhancementCost() > 0) {
                        if (canBuildEnhancementsOnProperty(activePlayer, *prop)) {
                            uiManager->logEvent("Enhancements are available from the Enhance action.");
                        } else {
                            uiManager->logEvent("Enhancements unlock after completing the full color group.");
                        }
                    }
                } else {
                    const int shortfall = std::max(0, cost - activePlayer.getCash());
                    uiManager->showAlertDialog("Not enough GF",
                                               activePlayer.getName() + " needs " +
                                               std::to_string(shortfall) + " more GF to buy " +
                                               prop->getName() + ". The property remains unowned.");
                    uiManager->showMessage(activePlayer.getName() + " cannot afford " + prop->getName() + ". Purchase cancelled.",
                                           sf::Color(255, 168, 130));
                    uiManager->logEvent("Purchase failed: not enough GF to buy " + prop->getName() + ". It remains unowned.");
                }
            } else {
                uiManager->logEvent(activePlayer.getName() + " declined to buy " + prop->getName() + ". It remains unowned.");
            }

            pendingPurchaseProperty = nullptr;
            currentTurnState = TurnState::EndingTurn;
        } 
        else if (prop->getOwnerIndex()!= currentPlayerIndex &&!prop->getIsMortgaged()) {
            // Owned by opponent -> Calculate and exact Impact Rent
            Player& owner = playersArr[prop->getOwnerIndex()];
            const int rentOwed = calculateOwnedPropertyRent(prop, owner);

            bool canPayRent = activePlayer.getCash() >= rentOwed;
            if (!canPayRent) {
                canPayRent = resolveDebtBySelling(activePlayer, rentOwed);
            }

            if (canPayRent) {
                activePlayer.payRent(rentOwed, owner);
                uiManager->showMessage(activePlayer.getName() + " paid rent of " +
                                       std::to_string(rentOwed) + " GF to " +
                                       owner.getName() + " for " + prop->getName() + ".",
                                       sf::Color(255, 192, 92));
                uiManager->showCashDeduction(currentPlayerIndex, rentOwed, prop->getName());
                uiManager->logEvent("Impact Rent Paid: " + std::to_string(rentOwed) +
                                    " GF for " + prop->getName());
            } else {
                const int remainder = std::max(0, activePlayer.getCash());
                if (remainder > 0) {
                    activePlayer.payRent(remainder, owner);
                    uiManager->showMessage(activePlayer.getName() + " paid the last " +
                                           std::to_string(remainder) + " GF in rent for " +
                                           prop->getName() + " to " + owner.getName() +
                                           " before going bankrupt.",
                                           sf::Color(255, 150, 120));
                    uiManager->showCashDeduction(currentPlayerIndex, remainder, prop->getName());
                }
                eliminatePlayer(activePlayer);

                if (countActivePlayers() <= 1) {
                    for (std::size_t i = 0; i < playersArr.size(); ++i) {
                        if (!playersArr[i].getBankruptcy()) {
                            uiManager->setWinner(static_cast<int>(i));
                            currentState = GameState::GameOver;
                            break;
                        }
                    }
                }
            }
            
            pendingPurchaseProperty = nullptr;
            currentTurnState = TurnState::EndingTurn;
        } else {
            // Owned by self or currently mothballed (mortgaged)
            pendingPurchaseProperty = nullptr;
            currentTurnState = TurnState::EndingTurn;
        }
    }
    else {
        pendingPurchaseProperty = nullptr;
        switch (landedTile.getType()) {
            case TileType::EVENT_CARD:
                drawAndResolveCard(CardType::Event, activePlayer);
                break;

            case TileType::POLICY_CARD:
                drawAndResolveCard(CardType::Policy, activePlayer);
                break;

            case TileType::GO_TO_SUMMIT:
                handleJailMechanics();
                uiManager->logEvent(activePlayer.getName() + " has been sent to Climate Summit.");
                break;

            case TileType::TAX: {
                int amountOwed = 0;
                if (landedTile.getName().find("Carbon Tax") != std::string::npos ||
                    landedTile.getName().find("Income Tax") != std::string::npos) {
                    amountOwed = std::min(100, std::max(0, activePlayer.getCash() / 20));
                } else {
                    amountOwed = 10 * calculateBuiltAssets(activePlayer);
                }

                bool canPayTax = activePlayer.getCash() >= amountOwed;
                if (!canPayTax) canPayTax = resolveDebtBySelling(activePlayer, amountOwed);

                if (canPayTax) {
                    activePlayer.deductCash(amountOwed);
                    uiManager->showCashDeduction(currentPlayerIndex, amountOwed, landedTile.getName());
                    uiManager->logEvent(activePlayer.getName() + " paid " + std::to_string(amountOwed) + " GF in taxes.");
                } else {
                    eliminatePlayer(activePlayer);
                    if (countActivePlayers() <= 1) {
                        for (std::size_t i = 0; i < playersArr.size(); ++i) {
                            if (!playersArr[i].getBankruptcy()) {
                                uiManager->setWinner(static_cast<int>(i));
                                break;
                            }
                        }
                        currentState = GameState::GameOver;
                    }
                }
                break;
            }

            default:
                break;
        }
        currentTurnState = TurnState::EndingTurn;
    }
}

void Game::setupGameContext()
{
    gameContext.addFunds = [](Player& player, int amount) {
        player.addCash(std::max(0, amount));
    };

    gameContext.takeFunds = [](Player& player, int amount) {
        player.deductCash(std::max(0, amount));
    };

    gameContext.transferFunds = [](Player& to, Player& from, int amount) {
        const int safeAmount = std::max(0, std::min(amount, from.getCash()));
        from.deductCash(safeAmount);
        to.addCash(safeAmount);
    };

    gameContext.changeWarming = [this](double delta) {
        warmingTracker += delta;
        if (uiManager) uiManager->updateWarmingTrackerDisplay(warmingTracker);
        checkLossCondition();
    };

    gameContext.getWarming = [this]() {
        return warmingTracker;
    };

    gameContext.broadcast = [this](const std::string& message) {
        if (!uiManager) return;
        uiManager->showMessage(message);
        uiManager->logEvent(message);
    };

    gameContext.setTemporaryModifierInt = [this](Player& player, const std::string& key, int value) {
        temporaryModifierInts[&player][key] = value;
    };

    gameContext.getTemporaryModifierInt = [this](Player& player, const std::string& key) {
        auto playerIt = temporaryModifierInts.find(&player);
        if (playerIt == temporaryModifierInts.end()) return 0;
        auto valueIt = playerIt->second.find(key);
        return (valueIt == playerIt->second.end()) ? 0 : valueIt->second;
    };

    gameContext.clearTemporaryModifier = [this](Player& player, const std::string& key) {
        auto playerIt = temporaryModifierInts.find(&player);
        if (playerIt == temporaryModifierInts.end()) return;
        playerIt->second.erase(key);
    };

    gameContext.setTemporaryPropertyModifierInt = [this](Player& sourcePlayer,
                                                         Property& property,
                                                         const std::string& key,
                                                         int value) {
        propertyModifierInts[&property][key] = value;
        propertyModifierInts[&property]["expires_on_turn_start_player"] = getPlayerIndex(&sourcePlayer);
    };

    gameContext.getPropertyModifierInt = [this](Property& property, const std::string& key) {
        auto propertyIt = propertyModifierInts.find(&property);
        if (propertyIt == propertyModifierInts.end()) return 0;
        auto valueIt = propertyIt->second.find(key);
        return (valueIt == propertyIt->second.end()) ? 0 : valueIt->second;
    };

    gameContext.setTemporaryPropertyTag = [this](Player& sourcePlayer,
                                                 Property& property,
                                                 const std::string& key,
                                                 bool value) {
        propertyTags[&property][key] = value;
        propertyModifierInts[&property]["expires_on_turn_start_player"] = getPlayerIndex(&sourcePlayer);
    };

    gameContext.getPropertyTag = [this](Property& property, const std::string& key) {
        auto propertyIt = propertyTags.find(&property);
        if (propertyIt == propertyTags.end()) return false;
        auto valueIt = propertyIt->second.find(key);
        return valueIt != propertyIt->second.end() && valueIt->second;
    };

    gameContext.chooseProperty = [this](Player& player,
                                        const std::string& title,
                                        const std::string& subtitle,
                                        const std::vector<Property*>& properties,
                                        bool showRestoreCost) -> Property* {
        if (!uiManager || properties.empty()) return nullptr;
        const int selection = uiManager->showPropertySelectionDialog(player.getName(),
                                                                     title,
                                                                     subtitle,
                                                                     properties,
                                                                     showRestoreCost);
        if (selection < 0 || selection >= static_cast<int>(properties.size())) return nullptr;
        return properties[static_cast<std::size_t>(selection)];
    };

    gameContext.getEnhancementsOwned = [](Player& player) {
        return totalEnhancementsOwned(player);
    };

    gameContext.getBuiltAssetsOwned = [](Player& player) {
        return totalBuiltAssetsOwned(player);
    };

    gameContext.ownsTag = [this](Player& player, const std::string& tag) {
        auto playerIt = playerTags.find(&player);
        if (playerIt == playerTags.end()) return false;
        auto tagIt = playerIt->second.find(tag);
        return tagIt != playerIt->second.end() && tagIt->second;
    };

    gameContext.setTag = [this](Player& player, const std::string& tag, bool value) {
        playerTags[&player][tag] = value;
    };

    gameContext.getCarbonTally = [this](Player& player) {
        auto it = carbonTallies.find(&player);
        return it == carbonTallies.end() ? 0 : it->second;
    };

    gameContext.addCarbonTally = [this](Player& player, int delta) {
        carbonTallies[&player] += delta;
        player.setEmissionsTally(player.getEmissionsTally() + delta);
    };

    gameContext.resetCarbonTally = [this](Player& player) {
        carbonTallies[&player] = 0;
        player.setEmissionsTally(0);
    };

    gameContext.getCarbonCredits = [](Player& player) {
        return player.getCarbonCredits();
    };

    gameContext.addCarbonCredits = [](Player& player, int amount) {
        player.addCarbonCredits(std::max(0, amount));
    };

    gameContext.spendCarbonCredits = [](Player& player, int amount) {
        if (amount <= 0) return true;
        if (player.getCarbonCredits() < amount) return false;
        player.useCarbonCredits(amount);
        return true;
    };

    gameContext.isDisasterMode = [this]() {
        return disasterMode;
    };
}

std::vector<Player*> Game::getPlayerPointers()
{
    std::vector<Player*> out;
    out.reserve(playersArr.size());
    for (Player& player : playersArr) out.push_back(&player);
    return out;
}

int Game::getPlayerIndex(const Player* player) const
{
    if (!player) return -1;
    for (std::size_t i = 0; i < playersArr.size(); ++i) {
        if (&playersArr[i] == player) return static_cast<int>(i);
    }
    return -1;
}

int Game::calculateOwnedPropertyRent(Property* property, Player& owner) const
{
    if (!property) return 0;

    if (auto* transit = dynamic_cast<Transit*>(property)) {
        int ownerTransitCount = 0;
        for (Property* owned : owner.getOwnedPropertyPointers()) {
            if (dynamic_cast<Transit*>(owned) != nullptr) ++ownerTransitCount;
        }
        transit->setOwnerStationCountForRent(ownerTransitCount);
        return applyRentBalanceMultiplier(applyActiveRentModifiers(property, owner, transit->getCurrentRent()));
    }

    if (auto* utility = dynamic_cast<Utility*>(property)) {
        int ownerUtilityCount = 0;
        for (Property* owned : owner.getOwnedPropertyPointers()) {
            if (dynamic_cast<Utility*>(owned) != nullptr) ++ownerUtilityCount;
        }
        utility->setRentContext(lastDiceRollTotal, ownerUtilityCount >= 2);
        return applyRentBalanceMultiplier(applyActiveRentModifiers(property, owner, utility->getCurrentRent()));
    }

    int rent = property->getCurrentRent();
    if (property->getColor() != PropertyColor::NONE && owner.hasMonopoly(property->getColor())) {
        rent *= 2;
    }
    return applyRentBalanceMultiplier(applyActiveRentModifiers(property, owner, rent));
}

int Game::calculateBuiltAssets(const Player& player) const
{
    int builtAssets = 0;
    for (Property* property : player.getOwnedPropertyPointers()) {
        if (!property) continue;
        builtAssets += 1 + property->getCurrentEnhancements();
    }
    return builtAssets;
}

int Game::applyCarbonCreditDiscount(Player& player,
                                    int baseCost,
                                    int creditsToUse,
                                    const std::string& reason)
{
    constexpr int creditValue = 10;
    if (baseCost <= 0 || creditsToUse <= 0) return baseCost;

    const int availableCredits = player.getCarbonCredits();
    const int safeCreditsToUse = std::min({creditsToUse, availableCredits, baseCost / creditValue});
    if (safeCreditsToUse <= 0) return baseCost;

    player.useCarbonCredits(safeCreditsToUse);
    const int discountedCost = baseCost - (safeCreditsToUse * creditValue);
    if (uiManager) {
        uiManager->logEvent(player.getName() + " used " + std::to_string(safeCreditsToUse) +
                            " carbon credits for a " + std::to_string(safeCreditsToUse * creditValue) +
                            " GF discount on " + reason);
    }
    return discountedCost;
}

int Game::applyActiveRentModifiers(Property* property, Player& owner, int baseRent) const
{
    if (!property || baseRent <= 0) return std::max(0, baseRent);

    const auto propertyTagIt = propertyTags.find(property);
    if (propertyTagIt != propertyTags.end()) {
        auto pausedIt = propertyTagIt->second.find("paused_one_round");
        if (pausedIt != propertyTagIt->second.end() && pausedIt->second) {
            return 0;
        }
    }

    int modifiedRent = baseRent;
    int percentageModifier = 0;

    const auto propertyModifierIt = propertyModifierInts.find(property);
    if (propertyModifierIt != propertyModifierInts.end()) {
        auto feePctIt = propertyModifierIt->second.find("fee_pct");
        if (feePctIt != propertyModifierIt->second.end()) {
            percentageModifier += feePctIt->second;
        }
    }

    bool droughtActive = false;
    bool rooftopMultiplierActive = false;
    bool breakthroughActive = false;
    for (const auto& [playerPtr, modifiers] : temporaryModifierInts) {
        auto globalFeeIt = modifiers.find("global_fee_pct");
        if (globalFeeIt != modifiers.end()) percentageModifier += globalFeeIt->second;

        auto droughtIt = modifiers.find("drought_round_active");
        if (droughtIt != modifiers.end() && droughtIt->second > 0) droughtActive = true;

        auto breakthroughIt = modifiers.find("dac_smr_fee_pct");
        if (breakthroughIt != modifiers.end() && breakthroughIt->second != 0) {
            breakthroughActive = true;
        }

        if (playerPtr == &owner) {
            auto rooftopIt = modifiers.find("rooftop_fee_multiplier");
            if (rooftopIt != modifiers.end() && rooftopIt->second > 1) {
                rooftopMultiplierActive = true;
            }
        }
    }

    if (droughtActive && isAgroforestryProperty(*property)) {
        percentageModifier += 20;
    }

    if (breakthroughActive && isDacOrSmrProperty(*property)) {
        percentageModifier += 50;
    }

    modifiedRent = applyPercentModifier(modifiedRent, percentageModifier);

    if (droughtActive && isCleanWaterUtilityProperty(*property)) {
        modifiedRent *= 2;
    }

    if (rooftopMultiplierActive && isRooftopProperty(*property)) {
        modifiedRent *= 2;
    }

    return std::max(0, modifiedRent);
}

void Game::awardOwnershipBonuses(Player& player, Property& property)
{
    if (property.getEmissionsDelta() <= -3) {
        player.addCarbonCredits(1);
        uiManager->logEvent(player.getName() + " earned 1 carbon credit.");
    }

    refreshOwnershipBonuses(player);
}

void Game::refreshOwnershipBonuses(Player& player)
{
    int utilityCount = 0;
    int transitCount = 0;
    for (Property* owned : player.getOwnedPropertyPointers()) {
        if (!owned || owned->getIsMortgaged()) continue;
        if (dynamic_cast<Utility*>(owned) != nullptr) ++utilityCount;
        if (dynamic_cast<Transit*>(owned) != nullptr) ++transitCount;
    }

    const bool shouldHaveUtilityBonus = utilityCount >= 2;
    const bool hasUtilityBonus = playerTags[&player]["utility_pair_bonus_awarded"];
    if (shouldHaveUtilityBonus && !hasUtilityBonus) {
        playerTags[&player]["utility_pair_bonus_awarded"] = true;
        warmingTracker -= 0.05;
        if (uiManager) uiManager->updateWarmingTrackerDisplay(warmingTracker);
        if (uiManager) uiManager->logEvent(player.getName() + " activated the utility pair bonus (-0.05 C).");
    } else if (!shouldHaveUtilityBonus && hasUtilityBonus) {
        playerTags[&player]["utility_pair_bonus_awarded"] = false;
        warmingTracker += 0.05;
        if (uiManager) uiManager->updateWarmingTrackerDisplay(warmingTracker);
        if (uiManager) uiManager->logEvent(player.getName() + " lost the utility pair bonus (+0.05 C).");
    }

    const bool shouldHaveTransitBonus = transitCount >= 3;
    const bool hasTransitBonus = playerTags[&player]["transit_bonus_awarded"];
    if (shouldHaveTransitBonus && !hasTransitBonus) {
        playerTags[&player]["transit_bonus_awarded"] = true;
        warmingTracker -= 0.02;
        if (uiManager) uiManager->updateWarmingTrackerDisplay(warmingTracker);
        if (uiManager) uiManager->logEvent(player.getName() + " activated the transit mode-shift bonus (-0.02 C).");
    } else if (!shouldHaveTransitBonus && hasTransitBonus) {
        playerTags[&player]["transit_bonus_awarded"] = false;
        warmingTracker += 0.02;
        if (uiManager) uiManager->updateWarmingTrackerDisplay(warmingTracker);
        if (uiManager) uiManager->logEvent(player.getName() + " lost the transit mode-shift bonus (+0.02 C).");
    }

    checkLossCondition();
}

void Game::refreshFlagshipStatus(Property& property)
{
    property.setFlagship(propertyQualifiesAsFlagship(property));
}

void Game::refreshPlayerFlagships(Player& player)
{
    for (Property* property : player.getOwnedPropertyPointers()) {
        if (!property) continue;
        refreshFlagshipStatus(*property);
    }
}

bool Game::propertyQualifiesAsFlagship(const Property& property) const
{
    return property.getOwner() != nullptr &&
           !property.getIsMortgaged() &&
           property.getCurrentEnhancements() >= 4 &&
           isHighValueFlagshipColor(property.getColor());
}

bool Game::playerMeetsNetZeroVictory(const Player& player) const
{
    if (player.getBankruptcy()) return false;
    if (player.calculateNetEmissions() > 0) return false;

    for (Property* property : player.getOwnedPropertyPointers()) {
        if (!property) continue;
        if (propertyQualifiesAsFlagship(*property)) return true;
    }

    return false;
}

int Game::calculatePortfolioValue(const Player& player) const
{
    int totalValue = 0;
    for (Property* property : player.getOwnedPropertyPointers()) {
        if (!property) continue;
        totalValue += property->getCost();
        totalValue += property->getCurrentEnhancements() * property->getEnhancementCost();
    }
    return totalValue;
}

int Game::findNetZeroWinnerIndex()
{
    int winnerIndex = -1;
    int bestEmissions = 0;
    int bestPortfolioValue = 0;

    for (std::size_t i = 0; i < playersArr.size(); ++i) {
        Player& player = playersArr[i];
        refreshPlayerFlagships(player);
        if (!playerMeetsNetZeroVictory(player)) continue;

        const int emissions = player.calculateNetEmissions();
        const int portfolioValue = calculatePortfolioValue(player);
        if (winnerIndex < 0 ||
            emissions < bestEmissions ||
            (emissions == bestEmissions && portfolioValue > bestPortfolioValue)) {
            winnerIndex = static_cast<int>(i);
            bestEmissions = emissions;
            bestPortfolioValue = portfolioValue;
        }
    }

    return winnerIndex;
}

void Game::evaluateImmediateWinCondition()
{
    if (currentState != GameState::Playing) return;

    const int winnerIndex = findNetZeroWinnerIndex();
    if (winnerIndex < 0) return;

    if (uiManager) {
        const Player& winner = playersArr[static_cast<std::size_t>(winnerIndex)];
        uiManager->logEvent(winner.getName() + " wins by reaching a Net-Zero Portfolio with a flagship project.");
        uiManager->showMessage(winner.getName() + " reached Net-Zero Portfolio and wins!",
                               sf::Color(160, 240, 185));
        uiManager->setWinner(winnerIndex);
    }
    currentState = GameState::GameOver;
}

void Game::applyPropertyEmissions(Player& player, const Property& property)
{
    adjustEnvironmentalImpact(player, property, 1);
}

void Game::adjustEnvironmentalImpact(Player& player, const Property& property, int direction)
{
    const int safeDirection = (direction < 0) ? -1 : 1;
    const int totalEmissions = property.getTotalEmissions() * safeDirection;
    player.setEmissionsTally(player.getEmissionsTally() + totalEmissions);
    carbonTallies[&player] += totalEmissions;
}

void Game::transferProperty(Property* property, Player& from, Player& to, int toIndex)
{
    if (!property) return;
    if (property->getOwner() != &from) return;

    adjustEnvironmentalImpact(from, *property, -1);
    from.removeProperty(property);

    property->setOwner(&to);
    property->setOwnerIndex(toIndex);
    to.addProperty(property);

    adjustEnvironmentalImpact(to, *property, 1);
    refreshFlagshipStatus(*property);
    refreshOwnershipBonuses(from);
    awardOwnershipBonuses(to, *property);
}

void Game::handleTradeAction()
{
    if (!uiManager || currentPlayerIndex < 0 || currentPlayerIndex >= static_cast<int>(playersArr.size())) return;

    Player& activePlayer = playersArr[currentPlayerIndex];
    TradeProposal proposal;
    if (!uiManager->showTradeDialog(playersArr, currentPlayerIndex, proposal)) {
        uiManager->logEvent("Trade cancelled.");
        return;
    }

    if (proposal.partnerIndex < 0 ||
        proposal.partnerIndex >= static_cast<int>(playersArr.size()) ||
        proposal.partnerIndex == currentPlayerIndex ||
        playersArr[proposal.partnerIndex].getBankruptcy()) {
        uiManager->logEvent("Trade failed: invalid partner.");
        return;
    }

    Player& partner = playersArr[proposal.partnerIndex];
    const auto& activeOwned = activePlayer.getOwnedPropertyPointers();
    const auto& partnerOwned = partner.getOwnedPropertyPointers();

    Property* offeredProperty = nullptr;
    if (proposal.givePropertyIndex >= 0 && proposal.givePropertyIndex < static_cast<int>(activeOwned.size())) {
        offeredProperty = activeOwned[static_cast<std::size_t>(proposal.givePropertyIndex)];
    }

    Property* requestedProperty = nullptr;
    if (proposal.receivePropertyIndex >= 0 && proposal.receivePropertyIndex < static_cast<int>(partnerOwned.size())) {
        requestedProperty = partnerOwned[static_cast<std::size_t>(proposal.receivePropertyIndex)];
    }

    if ((proposal.givePropertyIndex >= 0 &&
         (!offeredProperty || offeredProperty->getOwner() != &activePlayer || offeredProperty->getIsMortgaged())) ||
        (proposal.receivePropertyIndex >= 0 &&
         (!requestedProperty || requestedProperty->getOwner() != &partner || requestedProperty->getIsMortgaged()))) {
        uiManager->logEvent("Trade failed: one of the selected properties is no longer eligible.");
        return;
    }

    if (proposal.gfFromActive > activePlayer.getCash() ||
        proposal.gfFromPartner > partner.getCash() ||
        proposal.creditsFromActive > activePlayer.getCarbonCredits() ||
        proposal.creditsFromPartner > partner.getCarbonCredits()) {
        uiManager->logEvent("Trade failed: funds changed before the offer was accepted.");
        return;
    }

    if (proposal.gfFromActive > 0) {
        activePlayer.deductCash(proposal.gfFromActive);
        partner.addCash(proposal.gfFromActive);
    }
    if (proposal.gfFromPartner > 0) {
        partner.deductCash(proposal.gfFromPartner);
        activePlayer.addCash(proposal.gfFromPartner);
    }
    if (proposal.creditsFromActive > 0) {
        activePlayer.useCarbonCredits(proposal.creditsFromActive);
        partner.addCarbonCredits(proposal.creditsFromActive);
    }
    if (proposal.creditsFromPartner > 0) {
        partner.useCarbonCredits(proposal.creditsFromPartner);
        activePlayer.addCarbonCredits(proposal.creditsFromPartner);
    }

    if (offeredProperty) {
        transferProperty(offeredProperty, activePlayer, partner, proposal.partnerIndex);
    }
    if (requestedProperty) {
        transferProperty(requestedProperty, partner, activePlayer, currentPlayerIndex);
    }

    uiManager->logEvent(activePlayer.getName() + " completed a trade with " + partner.getName() + ".");
}

bool Game::canBuildEnhancementsOnProperty(const Player& player, const Property& property) const
{
    if (property.getColor() == PropertyColor::NONE ||
        property.getEnhancementCost() <= 0 ||
        property.getCurrentEnhancements() >= 4 ||
        property.getIsMortgaged()) {
        return false;
    }

    const std::vector<Property*> groupProperties = gameBoard->getPropertiesByColor(property.getColor());
    if (groupProperties.empty()) return false;

    for (Property* groupProperty : groupProperties) {
        if (!groupProperty) return false;
        if (groupProperty->getOwner() != &player || groupProperty->getIsMortgaged()) {
            return false;
        }
    }

    return true;
}

int Game::getMaxUsableCarbonCredits(const Player& player, int baseCost) const
{
    if (baseCost <= 0) return 0;
    return std::min(player.getCarbonCredits(), baseCost / 10);
}

void Game::buildEnhancementsForProperty(Player& player, Property& property)
{
    if (!uiManager) return;

    while (canBuildEnhancementsOnProperty(player, property)) {
        const int enhancementCost = property.getEnhancementCost();
        const int buyingPower = player.getCash() + (player.getCarbonCredits() * 10);
        if (buyingPower < enhancementCost) {
            uiManager->showAlertDialog("Not enough GF",
                                       player.getName() + " needs more funds to build on " +
                                       property.getName() + ".");
            break;
        }

        const bool buyEnhancement =
            uiManager->showEnhancementPurchaseDialog(player.getName(),
                                                     property,
                                                     player.getCash(),
                                                     player.getCarbonCredits());
        if (!buyEnhancement) break;

        int finalCost = enhancementCost;
        const int maxUsableCredits = getMaxUsableCarbonCredits(player, enhancementCost);
        if (maxUsableCredits > 0) {
            const int creditsToUse = uiManager->showCarbonCreditSpendDialog(
                player.getName(),
                property.getName() + " enhancement",
                enhancementCost,
                player.getCash(),
                player.getCarbonCredits(),
                maxUsableCredits,
                &property);
            finalCost = applyCarbonCreditDiscount(player,
                                                  enhancementCost,
                                                  creditsToUse,
                                                  property.getName() + " enhancement");
        }

        if (player.getCash() < finalCost) {
            uiManager->showAlertDialog("Not enough GF",
                                       player.getName() + " cannot cover the remaining " +
                                       std::to_string(finalCost) + " GF enhancement cost for " +
                                       property.getName() + ".");
            break;
        }

        player.deductCash(finalCost);
        property.addEnhancement();
        refreshFlagshipStatus(property);
        player.setEmissionsTally(player.getEmissionsTally() + property.getEmissionsPerEnhancement());
        carbonTallies[&player] += property.getEmissionsPerEnhancement();
        if (property.getEmissionsPerEnhancement() <= -2) {
            player.addCarbonCredits(1);
            uiManager->logEvent(player.getName() + " earned 1 carbon credit from the enhancement.");
        }
        uiManager->logEvent(player.getName() + " built enhancement on " + property.getName());
        evaluateImmediateWinCondition();
        if (currentState == GameState::GameOver) return;
    }
}

void Game::handleBuildEnhancementAction()
{
    if (!uiManager || currentPlayerIndex < 0 || currentPlayerIndex >= static_cast<int>(playersArr.size())) return;

    Player& activePlayer = playersArr[currentPlayerIndex];
    std::vector<Property*> eligibleProperties;
    for (Property* property : activePlayer.getOwnedPropertyPointers()) {
        if (!property) continue;
        if (canBuildEnhancementsOnProperty(activePlayer, *property)) {
            eligibleProperties.push_back(property);
        }
    }

    if (eligibleProperties.empty()) {
        uiManager->logEvent("No eligible properties can be enhanced right now.");
        return;
    }

    const int selection = uiManager->showPropertySelectionDialog(
        activePlayer.getName(),
        "Build an Enhancement",
        "Select a full-set property with no mothballed group members.",
        eligibleProperties,
        false);
    if (selection < 0 || selection >= static_cast<int>(eligibleProperties.size())) {
        uiManager->logEvent("Enhancement action cancelled.");
        return;
    }

    buildEnhancementsForProperty(activePlayer, *eligibleProperties[static_cast<std::size_t>(selection)]);
}

void Game::handleMothballAction()
{
    if (!uiManager || currentPlayerIndex < 0 || currentPlayerIndex >= static_cast<int>(playersArr.size())) return;

    Player& activePlayer = playersArr[currentPlayerIndex];
    std::vector<Property*> eligibleProperties;
    for (Property* property : activePlayer.getOwnedPropertyPointers()) {
        if (!property || property->getIsMortgaged()) continue;
        if (property->getCurrentEnhancements() > 0) continue;
        eligibleProperties.push_back(property);
    }

    if (eligibleProperties.empty()) {
        uiManager->logEvent("No eligible properties to mothball. Enhancements must be removed first.");
        return;
    }

    const int selection = uiManager->showPropertySelectionDialog(
        activePlayer.getName(),
        "Mothball a Property",
        "Gain 50% of the purchase cost. Rent and emissions are suspended until restored.",
        eligibleProperties,
        false);
    if (selection < 0 || selection >= static_cast<int>(eligibleProperties.size())) {
        uiManager->logEvent("Mothball action cancelled.");
        return;
    }

    Property* chosenProperty = eligibleProperties[static_cast<std::size_t>(selection)];
    adjustEnvironmentalImpact(activePlayer, *chosenProperty, -1);
    chosenProperty->setMortgaged(true);
    refreshFlagshipStatus(*chosenProperty);
    refreshOwnershipBonuses(activePlayer);

    const int payout = chosenProperty->getCost() / 2;
    activePlayer.addCash(payout);
    uiManager->logEvent(activePlayer.getName() + " mothballed " + chosenProperty->getName() +
                        " for " + std::to_string(payout) + " GF.");
}

void Game::handleRestoreAction()
{
    if (!uiManager || currentPlayerIndex < 0 || currentPlayerIndex >= static_cast<int>(playersArr.size())) return;

    Player& activePlayer = playersArr[currentPlayerIndex];
    std::vector<Property*> mortgagedProperties;
    for (Property* property : activePlayer.getOwnedPropertyPointers()) {
        if (!property || !property->getIsMortgaged()) continue;
        mortgagedProperties.push_back(property);
    }

    if (mortgagedProperties.empty()) {
        uiManager->logEvent("No mothballed properties are available to restore.");
        return;
    }

    const int selection = uiManager->showPropertySelectionDialog(
        activePlayer.getName(),
        "Restore a Property",
        "Restoring costs 110% of the mothball value and reactivates rent and emissions.",
        mortgagedProperties,
        true);
    if (selection < 0 || selection >= static_cast<int>(mortgagedProperties.size())) {
        uiManager->logEvent("Restore action cancelled.");
        return;
    }

    Property* chosenProperty = mortgagedProperties[static_cast<std::size_t>(selection)];
    const int restoreCost = static_cast<int>(std::lround(chosenProperty->getCost() * 0.55));
    if (activePlayer.getCash() < restoreCost) {
        uiManager->logEvent("Not enough GF to restore " + chosenProperty->getName() + ".");
        return;
    }

    activePlayer.deductCash(restoreCost);
    chosenProperty->setMortgaged(false);
    adjustEnvironmentalImpact(activePlayer, *chosenProperty, 1);
    refreshFlagshipStatus(*chosenProperty);
    awardOwnershipBonuses(activePlayer, *chosenProperty);
    uiManager->logEvent(activePlayer.getName() + " restored " + chosenProperty->getName() +
                        " for " + std::to_string(restoreCost) + " GF.");
}

int Game::countActivePlayers() const
{
    int count = 0;
    for (const Player& player : playersArr) {
        if (!player.getBankruptcy()) ++count;
    }
    return count;
}

int Game::findNextActivePlayerIndex(int fromIndex) const
{
    if (playersArr.empty()) return -1;

    const int total = static_cast<int>(playersArr.size());
    for (int step = 1; step <= total; ++step) {
        const int idx = (fromIndex + step) % total;
        if (!playersArr[idx].getBankruptcy()) return idx;
    }
    return -1;
}

bool Game::resolveDebtBySelling(Player& debtor, int amountOwed)
{
    while (debtor.getCash() < amountOwed) {
        std::vector<Property*> sellable;
        for (Property* prop : debtor.getOwnedPropertyPointers()) {
            if (!prop) continue;
            if (prop->getOwner() == &debtor && prop->getOwnerIndex() == getPlayerIndex(&debtor)) {
                sellable.push_back(prop);
            }
        }

        if (sellable.empty()) return false;

        const int chosenIdx = uiManager->showDebtSaleDialog(debtor.getName(), debtor, amountOwed, sellable);
        if (chosenIdx < 0 || chosenIdx >= static_cast<int>(sellable.size())) return false;

        Property* sold = sellable[static_cast<std::size_t>(chosenIdx)];
        const int saleValue = (sold->getCost() / 2) +
                              (sold->getCurrentEnhancements() * sold->getEnhancementCost()) / 2;

        adjustEnvironmentalImpact(debtor, *sold, -1);
        debtor.removeProperty(sold);
        sold->setOwner(nullptr);
        sold->setOwnerIndex(-1);
        sold->setMortgaged(false);
        sold->resetEnhancements();
        sold->setFlagship(false);
        refreshOwnershipBonuses(debtor);
        debtor.addCash(std::max(0, saleValue));

        uiManager->logEvent(debtor.getName() + " sold " + sold->getName() +
                            " for " + std::to_string(std::max(0, saleValue)) + " GF");
    }

    return debtor.getCash() >= amountOwed;
}

void Game::eliminatePlayer(Player& player)
{
    clearTurnStartTemporaryEffects(player);

    std::vector<Property*> owned = player.getOwnedPropertyPointers();
    for (Property* prop : owned) {
        if (!prop) continue;
        adjustEnvironmentalImpact(player, *prop, -1);
        prop->setOwner(nullptr);
        prop->setOwnerIndex(-1);
        prop->setMortgaged(false);
        prop->resetEnhancements();
        prop->setFlagship(false);
        player.removeProperty(prop);
        refreshOwnershipBonuses(player);
    }

    if (player.getCash() >= 0) {
        player.deductCash(player.getCash() + 1);
    }

    uiManager->logEvent(player.getName() + " has been eliminated.");
}

void Game::drawAndResolveCard(CardType type, Player& activePlayer)
{
    CardDeck* deck = (type == CardType::Policy) ? policyDeck.get() : eventDeck.get();
    if (!deck || deck->empty()) return;

    Card& card = deck->draw();
    const CardEffectSnapshot before = captureCardEffectSnapshot(activePlayer, warmingTracker, carbonTallies);
    auto allPlayers = getPlayerPointers();
    card.execute(activePlayer, allPlayers, gameContext);
    const CardEffectSnapshot after = captureCardEffectSnapshot(activePlayer, warmingTracker, carbonTallies);
    const std::string effectSummary = buildCardEffectSummary(card.getTitle(), before, after);

    if (uiManager) {
        const bool isEvent = (type == CardType::Event);
        uiManager->logEvent(std::string(isEvent ? "Climate Event: " : "Policy Card: ") + card.getTitle());
        uiManager->logEvent(effectSummary);
        uiManager->showCardEffect(card.getTitle(), card.getDescription(), isEvent, effectSummary);
        uiManager->showMessage(effectSummary,
                               isEvent ? sf::Color(255, 186, 120)
                                       : sf::Color(170, 225, 255));
    }
}

void Game::updateWarmingTracker(int playerIndex) {
    Player& activePlayer = playersArr[playerIndex];
    const auto tallyIt = carbonTallies.find(&activePlayer);
    int tally = (tallyIt == carbonTallies.end()) ? activePlayer.getEmissionsTally() : tallyIt->second;
    
    // Balance update: temperature reacts faster so emissions shifts are visible in play.
    constexpr int emissionsPerTick = 4;
    int thresholdChunks = tally / emissionsPerTick; 
    double tempShift = thresholdChunks * 0.01;
    
    warmingTracker += tempShift;
    
    // Reset the calculated portion of the tally, retaining the fractional remainder
    int remainder = tally % 8;
    activePlayer.setEmissionsTally(remainder);
    carbonTallies[&activePlayer] = remainder;
    
    uiManager->updateWarmingTrackerDisplay(warmingTracker);
    
    checkLossCondition();
}

void Game::clearTurnStartTemporaryEffects(Player& player)
{
    temporaryModifierInts.erase(&player);

    const int playerIndex = getPlayerIndex(&player);
    for (auto modifierIt = propertyModifierInts.begin(); modifierIt != propertyModifierInts.end(); ) {
        auto expiryIt = modifierIt->second.find("expires_on_turn_start_player");
        if (expiryIt != modifierIt->second.end() && expiryIt->second == playerIndex) {
            Property* property = modifierIt->first;
            modifierIt = propertyModifierInts.erase(modifierIt);
            if (property) propertyTags.erase(property);
        } else {
            ++modifierIt;
        }
    }
}

void Game::handleJailMechanics() {
    Player& activePlayer = playersArr[currentPlayerIndex];
    activePlayer.sendToSummit(); // Sets position to Summit index, toggles inSummit flag
    doublesCount = 0;            // Zero out anomalous variables
    hasRolledDoubles = false;
}

void Game::finalizeTurn() {
    pendingPurchaseProperty = nullptr;
    if (playersArr.empty()) return;

    if (countActivePlayers() <= 1) {
        for (std::size_t i = 0; i < playersArr.size(); ++i) {
            if (!playersArr[i].getBankruptcy()) {
                uiManager->setWinner(static_cast<int>(i));
                break;
            }
        }
        currentState = GameState::GameOver;
        return;
    }

    // 1. Evaluate Victory Conditions algorithmically
    evaluateImmediateWinCondition();
    if (currentState == GameState::GameOver) return;
    
    // 2. Handle 'Doubles' anomaly for consecutive extra turns
    if (hasRolledDoubles &&
        !playersArr[currentPlayerIndex].getBankruptcy() &&
        !playersArr[currentPlayerIndex].getInSummit()) {
        currentTurnState = TurnState::WaitingForRoll;
        uiManager->logEvent("Rolled doubles! Take another turn.");
        return; // Halt execution, keeping currentPlayerIndex identical
    }
    
    // 3. Reset Turn Variables & Pass Control to next client
    doublesCount = 0;
    hasRolledDoubles = false;
    
    const int previousIndex = currentPlayerIndex;
    currentPlayerIndex = findNextActivePlayerIndex(currentPlayerIndex);
    if (currentPlayerIndex < 0) {
        currentState = GameState::GameOver;
        return;
    }

    if (currentPlayerIndex != previousIndex) {
        clearTurnStartTemporaryEffects(playersArr[currentPlayerIndex]);
    }
    
    // Track Macroscopic Rounds
    if (currentPlayerIndex <= previousIndex) {
        currentRound++;
    }
    
    currentTurnState = TurnState::WaitingForRoll;
    uiManager->updateCurrentPlayerTurn(currentPlayerIndex, playersArr[currentPlayerIndex].getName());
}

bool Game::checkWinCondition() {
    Player& activePlayer = playersArr[currentPlayerIndex];

    refreshPlayerFlagships(activePlayer);
    return playerMeetsNetZeroVictory(activePlayer);
}

void Game::checkLossCondition() {
    // Terminal parameter verification
    if (warmingTracker >= 2.00) {
        uiManager->triggerWarningAnimation("CATASTROPHIC WARMING REACHED: GAME OVER.");
        currentState = GameState::GameOver;
    }
}
