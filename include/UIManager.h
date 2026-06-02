#pragma once
#include <SFML/Graphics.hpp>
#include <SFML/Audio.hpp>
#include <string>
#include <vector>
#include <array>
#include "player.h"
#include "Board.h"
#include "Property.h"

// UIManager.h  –  SFML Window & Greenopoly Board Renderer
// Author: Mahmoud Shheideh (Team 19)

enum class DialogResult { NONE, BUY, CANCEL };

struct TradeProposal {
    int partnerIndex = -1;
    int givePropertyIndex = -1;
    int receivePropertyIndex = -1;
    int gfFromActive = 0;
    int gfFromPartner = 0;
    int creditsFromActive = 0;
    int creditsFromPartner = 0;
};

struct SidebarCashDeduction {
    bool active = false;
    int amount = 0;
    std::string propertyName;
    sf::Clock clock;
};

class UIManager {
public:
    // ── Window dimensions ─────────────────────
    static constexpr int   WINDOW_W   = 1280;
    static constexpr int   WINDOW_H   = 720;

    // ── Board geometry ────────────────────────
    static constexpr float BOARD_X    = 0.f;
    static constexpr float BOARD_Y    = 0.f;
    static constexpr float BOARD_SIZE = 720.f;
    // OG_Board.png is laid out with larger Monopoly-style corners.
    static constexpr float CORNER     = 108.f;
    static constexpr float SIDE       = (BOARD_SIZE - 2.f * CORNER) / 9.f;

    // ── Sidebar ───────────────────────────────
    static constexpr float SIDEBAR_X  = 730.f;
    static constexpr float SIDEBAR_W  = 550.f;

    UIManager();
    ~UIManager() = default;

    bool initialize();   // call once before game loop

    // ── Window lifecycle ──────────────────────
    bool              isWindowOpen() const;
    void              pollEvents();
    void              handleInput(const sf::Event& event);
    void              clear();
    void              display();
    sf::RenderWindow& getWindow() { return window; }

    // Compatibility wrappers used by Game controller.
    void updateTitleMenu(sf::Time deltaTime);
    void updateGameOver(sf::Time deltaTime);
    void drawTitleScreen();
    void setTitleMenuActive(bool active);
    int getSelectedPlayerCount() const;
    std::vector<std::string> getSelectedPlayerNames() const;
    bool isHardModeSelected() const;
    void drawHUD(const std::vector<Player>& players, double warming, int currentPlayerIndex);
    void drawGameOverOverlay();
    void logEvent(const std::string& message);
    void updateCurrentPlayerTurn(int playerIndex, const std::string& playerName);
    void triggerWarningAnimation(const std::string& message);
    void showCashDeduction(int playerIndex, int amount, const std::string& propertyName);

    // ═══════════════════════════════════════════
    //  REQUIRED FUNCTIONS (task document)
    // ═══════════════════════════════════════════

    // Renders the full game state every frame
    void showBoard(Board&                    board,
                   const std::vector<Player>& players,
                   int                        currentPlayerIndex,
                   double                     warmingTracker,
                   int                        displayedEmissions,
                   int                        die1 = 0,
                   int                        die2 = 0);

    // Redraws all player tokens after a move
    void updatePlayerPosition(const std::vector<Player>& players);

    // Warming Tracker bar + large number display
    void drawWarmingTracker(double level, float sx, float& curY);

    // GF cash counter badges for all players
    void drawGreenFundsCounter(const std::vector<Player>& players,
                                float sx, float& curY);

    // ═══════════════════════════════════════════
    //  FSM POLLING METHODS  (required by Game.h)
    //  Marwan calls these to check if the player
    //  has clicked something before changing state
    // ═══════════════════════════════════════════

    // Returns true if player clicked the Start/New Game button
    bool isStartClicked() const;

    // Returns true if player clicked Roll Dice button
    bool isRollButtonClicked(float mouseX, float mouseY) const;
    bool isRollButtonClicked() const;

    // Returns true if player confirmed a property purchase (BUY)
    bool isPurchaseConfirmed() const;

    bool isEnhanceButtonClicked(float mouseX, float mouseY) const;
    bool isTradeButtonClicked(float mouseX, float mouseY) const;
    bool isMothballButtonClicked(float mouseX, float mouseY) const;
    bool isRestoreButtonClicked(float mouseX, float mouseY) const;

    // ═══════════════════════════════════════════
    //  GUI STATE-UPDATE TRIGGERS  (called by Game)
    // ═══════════════════════════════════════════

    // Shows the two dice values on screen
    void displayDiceRoll(int die1, int die2);

    // Shows property purchase prompt for the given property
    void promptPurchase(Property* prop);

    // Updates the warming tracker display with new value
    void updateWarmingTrackerDisplay(double newLevel);

    // Shows the winner banner for the given player index
    void setWinner(int playerIndex);

    // ── Sidebar sections ──────────────────────
    void drawSidebar    (const std::vector<Player>& players,
                         int currentPlayerIndex,
                         double warmingTracker,
                         int displayedEmissions, int die1, int die2);
    void drawDicePanel  (int die1, int die2, float sx, float& curY);
    void drawPlayerPanel(const std::vector<Player>& players,
                         int currentPlayerIndex, float sx, float& curY);
    void drawCarbonTally(const std::string& playerName, int displayedEmissions, float sx, float& curY);

    // ── Notifications & dialogs ───────────────
    void showMessage        (const std::string& msg,
                              sf::Color color = sf::Color(255,255,100));
    void notifyTileLanded   (const std::string& tileName, const std::string& playerName);
    void showTurnStart      (int playerIndex, const std::string& playerName);
    void displayRent        (int amount);
    void displayPropertyInfo(const Property& prop);
    void showCardEffect     (const std::string& title,
                              const std::string& description,
                              bool isEvent,
                              const std::string& effectSummary = "");
    void showAlertDialog    (const std::string& title,
                              const std::string& message,
                              const std::string& buttonLabel = "OK");
    int showCarbonCreditSpendDialog(const std::string& playerName,
                                    const std::string& purchaseName,
                                    int baseCost,
                                    int playerCash,
                                    int availableCredits,
                                    int maxCreditsUsable,
                                    const Property* propertyContext = nullptr);

    // Blocking purchase dialog
    DialogResult showPropertyPurchaseDialog(const std::string& playerName,
                                            const Property& prop,
                                            int playerCash,
                                            int playerCredits);

    void showWinScreen     (const std::string& winnerName, int totalRounds);
    void showGameOverScreen(double finalTemp);
    bool showEnhancementPurchaseDialog(const std::string& playerName,
                                       const Property& prop,
                                       int playerCash,
                                       int playerCredits);
    int showDebtSaleDialog(const std::string& playerName,
                           const Player& debtor,
                           int amountOwed,
                           const std::vector<Property*>& sellableProperties);
    int showPropertySelectionDialog(const std::string& playerName,
                                    const std::string& title,
                                    const std::string& subtitle,
                                    const std::vector<Property*>& properties,
                                    bool showRestoreCost = false);
    bool showTradeDialog(const std::vector<Player>& players,
                         int activePlayerIndex,
                         TradeProposal& proposal);

    // Input helpers
    bool isBuyButtonClicked(float mouseX, float mouseY) const;
    sf::Vector2i getLastClick() const { return lastClick; }
    bool         wasClicked()   const { return clicked; }
    void         clearClick()         { clicked = false; }

private:
    // ── SFML resources ────────────────────────
    sf::RenderWindow window;
    sf::Font         font;
    bool             fontLoaded;

    // ── Tanzil's textures ─────────────────────
    sf::Texture boardTexture;
    sf::Texture dieTextures[6];          // 1die.png – 6die.png
    sf::Texture tokenTextures[4];        // Player1Token.png – Player4Token.png
    sf::Texture avatarTextures[4];       // Player1Avatar.png – Player4Avatar.png
    sf::Texture cardbackEventTexture;
    sf::Texture cardbackPolicyTexture;
    sf::Texture radiationTrackerTexture;
    sf::Texture popupTexture;

    bool boardLoaded;
    bool dieLoaded[6];
    bool tokenLoaded[4];
    bool avatarLoaded[4];
    bool cardbackEventLoaded;
    bool cardbackPolicyLoaded;
    bool radiationTrackerLoaded;
    bool popupLoaded;

    // ── Notification state ────────────────────
    std::string currentMessage;
    sf::Color   messageColor;
    sf::Clock   messageClock;
    float       messageDuration;

    // ── Cached game state (for GUI triggers) ──
    int    cachedDie1, cachedDie2;
    double cachedWarmingLevel;
    int    winnerIndex;
    bool   showWinnerBanner;

    // ── FSM click flags ───────────────────────
    bool purchaseConfirmed;
    bool startClicked;

    // ── Button rects ──────────────────────────
    sf::FloatRect rollBtnRect;
    sf::FloatRect buyBtnRect;
    sf::FloatRect startBtnRect;
    sf::FloatRect playerCountMinusRect;
    sf::FloatRect playerCountPlusRect;
    sf::FloatRect normalModeRect;
    sf::FloatRect hardModeRect;
    sf::FloatRect audioBtnRect;
    sf::FloatRect tradeBtnRect;
    sf::FloatRect enhanceBtnRect;
    sf::FloatRect mothballBtnRect;
    sf::FloatRect restoreBtnRect;
    std::array<sf::FloatRect, 4> nameFieldRects;

    // ── Input state ───────────────────────────
    sf::Vector2i     lastClick;
    bool             clicked;
    std::vector<int> lastPlayerPositions;
    bool             titleMenuActive;
    int              selectedPlayerCount;
    bool             hardModeSelected;
    float            actionDockReveal;
    std::array<std::string, 4> selectedPlayerNames;
    int              activeNameField;
    bool             activeNameFieldSelectAll;
    sf::Clock        textCaretClock;
    Board*           lastRenderedBoard;
    const std::vector<Player>* lastRenderedPlayers;
    int              lastRenderedCurrentPlayerIndex;
    int              lastRenderedEmissions;
    sf::Music        backgroundMusic;
    bool             musicLoaded;
    bool             musicMuted;
    bool             fullscreenEnabled;
    std::array<std::array<sf::Vector2f, 4>, 40> playerTokenSlots;
    std::array<sf::Vector2f, 40> propertyOwnerMarkerPositions;
    std::array<SidebarCashDeduction, 4> sidebarCashDeductions;

    static sf::Color getPlayerColor(int playerIndex);

    // ── Private helpers ───────────────────────
    void initializeBoardMarkerCoordinates();
    void setTileMarkerCoordinates(int tileIndex, const sf::FloatRect& bounds);
    void recreateWindow();
    void updateView();
    void toggleFullscreen();
    void drawBoardBackground();
    void drawCachedBoardFrame();
    void drawAudioButton();
    void drawTileOverlays   (Board& board);
    void drawTileOverlay    (int index, BoardTile& tile);
    void drawPlayerTokens   (const std::vector<Player>& players);
    void drawEnhancementDots(const sf::FloatRect& b, int count, int idx);
    void drawButton         (const sf::FloatRect& rect,
                              const std::string& label, sf::Color fill,
                              sf::Color textColor = sf::Color::White);
    void drawSprite         (const sf::Texture& tex,
                              float x, float y, float w, float h);

    sf::FloatRect getTileBounds        (int idx) const;
    sf::FloatRect getColorBandBounds   (int idx, const sf::FloatRect& b) const;
    sf::Color     getPropertyGroupColor(PropertyColor color) const;
    sf::Color     getTileBackground    (TileType type) const;

    void drawRect  (float x, float y, float w, float h,
                    sf::Color fill,
                    sf::Color outline      = sf::Color::Black,
                    float     outlineThick = 1.f);
    void drawText  (const std::string& text, float x, float y,
                    unsigned int size,
                    sf::Color color    = sf::Color::White,
                    float     rotation = 0.f,
                    bool       bold    = false);
    std::vector<std::string> wrapTextToWidth(const std::string& text,
                                             float maxWidth,
                                             unsigned int size,
                                             bool bold = false) const;
    void drawCenteredWrappedText(const std::string& text,
                                 const sf::FloatRect& bounds,
                                 unsigned int size,
                                 sf::Color color = sf::Color::White,
                                 bool bold = false);
    void drawCircle(float x, float y, float radius, sf::Color fill,
                    sf::Color outline      = sf::Color::Black,
                    float     outlineThick = 1.f);
};
