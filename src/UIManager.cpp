// UIManager.cpp  –  SFML 2.x rendering implementation
// Author: Mahmoud Shheideh (Team 19)

#include "UIManager.h"
#include "BoardTile.h"
#include "Property.h"
#include "Transit.h"
#include "Utility.h"
#include <sstream>
#include <iomanip>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <optional>
#include <cstdint>
#include <filesystem>

namespace
{
namespace fs = std::filesystem;

sf::Color propertyMenuAccentColor(const Property* property)
{
    if (!property) return sf::Color(70, 92, 138);

    if (dynamic_cast<const Transit*>(property) != nullptr) {
        return sf::Color(166, 122, 52);
    }
    if (dynamic_cast<const Utility*>(property) != nullptr) {
        return sf::Color(54, 134, 214);
    }

    switch (property->getColor()) {
        case PropertyColor::BLUE: return sf::Color(30, 90, 255);
        case PropertyColor::CYAN: return sf::Color(0, 150, 170);
        case PropertyColor::MAGENTA: return sf::Color(190, 52, 190);
        case PropertyColor::RED: return sf::Color(214, 34, 34);
        case PropertyColor::YELLOW: return sf::Color(176, 146, 0);
        case PropertyColor::GREEN: return sf::Color(24, 154, 36);
        default: return sf::Color(70, 92, 138);
    }
}

sf::Color emissionsTextColor(int emissions)
{
    if (emissions > 0) return sf::Color(190, 52, 52);
    if (emissions < 0) return sf::Color(26, 138, 52);
    return sf::Color(24, 24, 24);
}

fs::path canonicalOrSelf(const fs::path& p)
{
    std::error_code ec;
    fs::path out = fs::weakly_canonical(p, ec);
    return ec ? p : out;
}

fs::path detectAssetsRoot()
{
    std::error_code ec;
    std::vector<fs::path> roots;

    fs::path cwd = fs::current_path(ec);
    if (!ec) {
        roots.push_back(cwd);
        roots.push_back(cwd.parent_path());
        roots.push_back(cwd.parent_path().parent_path());
    }

    fs::path filePath = fs::path(__FILE__);
    if (filePath.is_relative() && !cwd.empty()) filePath = cwd / filePath;
    filePath = canonicalOrSelf(filePath);
    roots.push_back(filePath.parent_path());                // src
    roots.push_back(filePath.parent_path().parent_path());  // project root

    for (const auto& root : roots) {
        if (root.empty()) continue;
        fs::path assets = root / "assets";
        if (fs::exists(assets, ec) && fs::is_directory(assets, ec)) return assets;
        if (root.filename() == "assets" && fs::exists(root, ec)) return root;
    }

    return {};
}

template <typename Loader>
bool loadFirstExisting(const std::vector<fs::path>& candidates, Loader&& loader, fs::path* loadedPath = nullptr)
{
    std::error_code ec;
    for (const auto& p : candidates) {
        if (p.empty()) continue;
        if (!fs::exists(p, ec)) continue;
        if (loader(p)) {
            if (loadedPath) *loadedPath = p;
            return true;
        }
    }
    return false;
}

std::vector<fs::path> collectAudioCandidates(const fs::path& assetsRoot)
{
    std::vector<fs::path> candidates;
    std::vector<fs::path> searchRoots;
    std::error_code ec;

    if (!assetsRoot.empty()) {
        searchRoots.push_back(assetsRoot / "audio");
        searchRoots.push_back(assetsRoot);
    }
    searchRoots.push_back("assets/audio");
    searchRoots.push_back("assets");

    for (const auto& root : searchRoots) {
        if (root.empty() || !fs::exists(root, ec) || !fs::is_directory(root, ec)) continue;

        std::vector<fs::path> foundInRoot;
        for (const auto& entry : fs::directory_iterator(root, ec)) {
            if (ec || !entry.is_regular_file()) continue;

            std::string extension = entry.path().extension().string();
            std::transform(extension.begin(), extension.end(), extension.begin(),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

            if (extension == ".ogg" || extension == ".wav" || extension == ".flac" || extension == ".mp3") {
                foundInRoot.push_back(entry.path());
            }
        }

        std::sort(foundInRoot.begin(), foundInRoot.end());
        candidates.insert(candidates.end(), foundInRoot.begin(), foundInRoot.end());
    }

    return candidates;
}

sf::Vector2f mapEventPosition(const sf::RenderWindow& window, sf::Vector2i pixelPosition)
{
    return window.mapPixelToCoords(pixelPosition);
}

std::string normalizeDisplayText(std::string text)
{
    const std::array<std::pair<std::string_view, std::string_view>, 10> replacements = {{
        {u8"\u2018", "'"},
        {u8"\u2019", "'"},
        {u8"\u201C", "\""},
        {u8"\u201D", "\""},
        {u8"\u2013", "-"},
        {u8"\u2014", "-"},
        {u8"\u2026", "..."},
        {u8"\u00A0", " "},
        {u8"\u2212", "-"},
        {u8"\u00B0", " deg "}
    }};

    for (const auto& [from, to] : replacements) {
        std::size_t pos = 0;
        while ((pos = text.find(from.data(), pos, from.size())) != std::string::npos) {
            text.replace(pos, from.size(), to.data(), to.size());
            pos += to.size();
        }
    }

    return text;
}
} // namespace


//  Player colours (fixed per index – pieceColor has no public getter)
sf::Color UIManager::getPlayerColor(int idx)
{
    switch (idx) {
        case 0:  return sf::Color(220, 50,  50);
        case 1:  return sf::Color(50,  120, 220);
        case 2:  return sf::Color(200, 160, 30);
        case 3:  return sf::Color(50,  180, 80);
        default: return sf::Color(180, 180, 180);
    }
}

//  Constructor
UIManager::UIManager()
    : window(),
      fontLoaded(false),
      boardLoaded(false),
      cardbackEventLoaded(false), cardbackPolicyLoaded(false),
      radiationTrackerLoaded(false), popupLoaded(false),
      messageDuration(3.5f),
      cachedDie1(0), cachedDie2(0),
      cachedWarmingLevel(1.10),
      winnerIndex(-1), showWinnerBanner(false),
      purchaseConfirmed(false),
      startClicked(false),
      clicked(false), lastClick(0,0),
      titleMenuActive(true),
      selectedPlayerCount(2),
      hardModeSelected(false),
      actionDockReveal(0.f),
      selectedPlayerNames({"Player 1", "Player 2", "Player 3", "Player 4"}),
      activeNameField(-1),
      activeNameFieldSelectAll(false),
      lastRenderedBoard(nullptr),
      lastRenderedPlayers(nullptr),
      lastRenderedCurrentPlayerIndex(0),
      lastRenderedEmissions(0),
      musicLoaded(false),
      musicMuted(false),
      fullscreenEnabled(false)
{
    for (int i=0;i<6;i++) dieLoaded[i]    = false;
    for (int i=0;i<4;i++) tokenLoaded[i]  = false;
    for (int i=0;i<4;i++) avatarLoaded[i] = false;
    recreateWindow();
    initializeBoardMarkerCoordinates();
}

//  initialize()  – loads Tanzil's assets, sets up buttons
bool UIManager::initialize()
{
    const fs::path assetsRoot = detectAssetsRoot();
    if (!assetsRoot.empty()) {
        std::cout << "[UIManager] Assets root: " << assetsRoot << "\n";
    } else {
        std::cout << "[UIManager] Assets root not detected; using relative fallback paths.\n";
    }

    auto assetCandidates = [&assetsRoot](const std::string& fileName) {
        std::vector<fs::path> candidates;
        if (!assetsRoot.empty()) {
            candidates.push_back(assetsRoot / fileName);
            candidates.push_back(assetsRoot / "images" / fileName);
        }
        candidates.push_back(fs::path("assets") / fileName);
        candidates.push_back(fs::path("assets/images") / fileName);
        return candidates;
    };

    // Font: try project-local first, then platform fallbacks.
    std::vector<fs::path> fontCandidates;
    if (!assetsRoot.empty()) {
        fontCandidates.push_back(assetsRoot / "fonts" / "game_font.ttf");
        fontCandidates.push_back(assetsRoot / "game_font.ttf");
        fontCandidates.push_back(assetsRoot / "font.ttf");
    }
    fontCandidates.push_back("/System/Library/Fonts/Supplemental/Arial.ttf");
    fontCandidates.push_back("/System/Library/Fonts/Supplemental/Helvetica.ttf");
    fontCandidates.push_back("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf");
    fontCandidates.push_back("/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf");
    fontCandidates.push_back("C:/Windows/Fonts/arial.ttf");
    fontCandidates.push_back("C:/Windows/Fonts/verdana.ttf");

    fs::path loadedFontPath;
    fontLoaded = loadFirstExisting(fontCandidates,
        [this](const fs::path& p) { return font.openFromFile(p); },
        &loadedFontPath);
    if (fontLoaded) {
        std::cout << "[UIManager] Font loaded: " << loadedFontPath << "\n";
        font.setSmooth(true);
    } else {
        std::cerr << "[UIManager] No usable font found.\n";
    }

    // Board image (supports both OG_Board.png and legacy OG Board.png naming).
    fs::path boardPath;
    boardLoaded = loadFirstExisting(
        {
            assetsRoot / "OG_Board.png",
            assetsRoot / "OG Board.png",
            assetsRoot / "images" / "OG_Board.png",
            assetsRoot / "images" / "OG Board.png",
            fs::path("assets/OG_Board.png"),
            fs::path("assets/OG Board.png"),
            fs::path("assets/images/OG_Board.png"),
            fs::path("assets/images/OG Board.png")
        },
        [this](const fs::path& p) { return boardTexture.loadFromFile(p); },
        &boardPath);
    if (boardLoaded) {
        boardTexture.setSmooth(true);
        std::cout << "[UIManager] Board loaded: " << boardPath << "\n";
    } else {
        std::cout << "[UIManager] Board image missing, using fallback rendering.\n";
    }

    // Dice images (1die.png – 6die.png)
    for (int i = 0; i < 6; ++i) {
        const std::string file = std::to_string(i + 1) + "die.png";
        dieLoaded[i] = loadFirstExisting(
            assetCandidates(file),
            [this, i](const fs::path& p) { return dieTextures[i].loadFromFile(p); });
        if (dieLoaded[i]) dieTextures[i].setSmooth(true);
    }

    // Token images (Player1Token.png – Player4Token.png)
    for (int i = 0; i < 4; ++i) {
        const std::string file = "Player" + std::to_string(i + 1) + "Token.png";
        tokenLoaded[i] = loadFirstExisting(
            assetCandidates(file),
            [this, i](const fs::path& p) { return tokenTextures[i].loadFromFile(p); });
        if (tokenLoaded[i]) tokenTextures[i].setSmooth(true);
    }

    // Avatar images (Player1Avatar.png – Player4Avatar.png)
    for (int i = 0; i < 4; ++i) {
        const std::string file = "Player" + std::to_string(i + 1) + "Avatar.png";
        avatarLoaded[i] = loadFirstExisting(
            assetCandidates(file),
            [this, i](const fs::path& p) { return avatarTextures[i].loadFromFile(p); });
        if (avatarLoaded[i]) avatarTextures[i].setSmooth(true);
    }

    // Card backs
    cardbackEventLoaded = loadFirstExisting(
        assetCandidates("CardbackEvent.png"),
        [this](const fs::path& p) { return cardbackEventTexture.loadFromFile(p); });
    cardbackPolicyLoaded = loadFirstExisting(
        assetCandidates("CardbackPolicy.png"),
        [this](const fs::path& p) { return cardbackPolicyTexture.loadFromFile(p); });

    // Radiation tracker icon
    radiationTrackerLoaded = loadFirstExisting(
        assetCandidates("RadiationTracker.png"),
        [this](const fs::path& p) { return radiationTrackerTexture.loadFromFile(p); });

    // Popup background
    popupLoaded = loadFirstExisting(
        assetCandidates("PopUp.png"),
        [this](const fs::path& p) { return popupTexture.loadFromFile(p); });

    fs::path loadedMusicPath;
    const std::vector<fs::path> musicCandidates = collectAudioCandidates(assetsRoot);
    musicLoaded = loadFirstExisting(
        musicCandidates,
        [this](const fs::path& p) { return backgroundMusic.openFromFile(p); },
        &loadedMusicPath);
    if (musicLoaded) {
        backgroundMusic.setLooping(true);
        backgroundMusic.setVolume(35.f);
        backgroundMusic.play();
        std::cout << "[UIManager] Music loaded: " << loadedMusicPath << "\n";
    } else {
        std::cout << "[UIManager] Background music not found. Add any .ogg, .wav, .flac, or .mp3 file to "
                  << "\"assets/audio/\" (preferred) or \"assets/\".\n";
    }

    // Button positions
    rollBtnRect    = sf::FloatRect({SIDEBAR_X + 380.f, 200.f}, {70.f, 70.f});
    buyBtnRect     = sf::FloatRect({SIDEBAR_X + 20.f, 580.f}, {180.f, 40.f});
    startBtnRect   = sf::FloatRect({WINDOW_W / 2.f - 100.f, 500.f}, {200.f, 50.f});
    audioBtnRect   = sf::FloatRect({WINDOW_W - 120.f, 16.f}, {92.f, 36.f});
    tradeBtnRect   = sf::FloatRect({SIDEBAR_X + 10.f, WINDOW_H - 74.f}, {160.f, 44.f});
    enhanceBtnRect = sf::FloatRect({SIDEBAR_X + 135.f, WINDOW_H - 74.f}, {120.f, 44.f});
    mothballBtnRect = sf::FloatRect({SIDEBAR_X + 260.f, WINDOW_H - 74.f}, {120.f, 44.f});
    restoreBtnRect = sf::FloatRect({SIDEBAR_X + 385.f, WINDOW_H - 74.f}, {120.f, 44.f});

    return true;
}

void UIManager::initializeBoardMarkerCoordinates()
{
    for (int tileIndex = 0; tileIndex < 40; ++tileIndex) {
        setTileMarkerCoordinates(tileIndex, getTileBounds(tileIndex));
    }

    auto nudgePlayerSlots = [this](int tileIndex, float dx, float dy) {
        for (sf::Vector2f& slot : playerTokenSlots[tileIndex]) {
            slot.x += dx;
            slot.y += dy;
        }
    };

    // Kept explicit so we can calibrate individual tiles against the artwork.
    nudgePlayerSlots(0, -6.f, -8.f);
    nudgePlayerSlots(10, 6.f, -8.f);
    nudgePlayerSlots(20, 6.f, 8.f);
    nudgePlayerSlots(30, -6.f, 8.f);
}

void UIManager::setTileMarkerCoordinates(int tileIndex, const sf::FloatRect& bounds)
{
    const int mapped = (tileIndex + 10) % 40;
    const float left = bounds.position.x;
    const float top = bounds.position.y;
    const float width = bounds.size.x;
    const float height = bounds.size.y;

    auto px = [left, width](float t) { return left + width * t; };
    auto py = [top, height](float t) { return top + height * t; };
    propertyOwnerMarkerPositions[tileIndex] = sf::Vector2f(px(0.5f), py(0.5f));

    auto setSlots = [this, tileIndex](float x1, float x2, float y1, float y2) {
        playerTokenSlots[tileIndex][0] = sf::Vector2f(x1, y1);
        playerTokenSlots[tileIndex][1] = sf::Vector2f(x2, y1);
        playerTokenSlots[tileIndex][2] = sf::Vector2f(x1, y2);
        playerTokenSlots[tileIndex][3] = sf::Vector2f(x2, y2);
    };

    if (mapped == 0) {
        setSlots(px(0.28f), px(0.56f), py(0.24f), py(0.52f));
        return;
    }

    if (mapped >= 1 && mapped <= 9) {
        setSlots(px(0.32f), px(0.68f), py(0.42f), py(0.70f));
        return;
    }

    if (mapped == 10) {
        setSlots(px(0.44f), px(0.72f), py(0.24f), py(0.52f));
        return;
    }

    if (mapped >= 11 && mapped <= 19) {
        setSlots(px(0.30f), px(0.58f), py(0.30f), py(0.68f));
        return;
    }

    if (mapped == 20) {
        setSlots(px(0.44f), px(0.72f), py(0.44f), py(0.72f));
        return;
    }

    if (mapped >= 21 && mapped <= 29) {
        setSlots(px(0.32f), px(0.68f), py(0.30f), py(0.58f));
        return;
    }

    if (mapped == 30) {
        setSlots(px(0.28f), px(0.56f), py(0.44f), py(0.72f));
        return;
    }

    setSlots(px(0.42f), px(0.70f), py(0.30f), py(0.68f));
}

//  Window lifecycle
bool UIManager::isWindowOpen() const { return window.isOpen(); }

void UIManager::pollEvents()
{
    // Reset single-frame flags
    clicked           = false;
    purchaseConfirmed = false;
    startClicked      = false;

    while (const std::optional ev = window.pollEvent()) {
        handleInput(*ev);
    }
}

void UIManager::handleInput(const sf::Event& ev)
{
    if (ev.is<sf::Event::Closed>()) {
        window.close();
        return;
    }

    if (const auto* resized = ev.getIf<sf::Event::Resized>()) {
        if (resized->size.x > 0 && resized->size.y > 0) updateView();
        return;
    }

    if (const auto* keyPressed = ev.getIf<sf::Event::KeyPressed>()) {
        if (keyPressed->code == sf::Keyboard::Key::F11 ||
            (keyPressed->code == sf::Keyboard::Key::Enter && keyPressed->alt)) {
            toggleFullscreen();
            return;
        }
    }

    if (const auto* mouseReleased = ev.getIf<sf::Event::MouseButtonReleased>()) {
        if (mouseReleased->button != sf::Mouse::Button::Left) return;
        lastClick = mouseReleased->position;
        clicked   = true;
        const sf::Vector2f mappedClick = window.mapPixelToCoords(lastClick);
        const float mx = mappedClick.x;
        const float my = mappedClick.y;

        if (audioBtnRect.contains({mx, my})) {
            musicMuted = !musicMuted;
            if (musicLoaded) {
                if (musicMuted) {
                    backgroundMusic.pause();
                } else {
                    backgroundMusic.play();
                }
            }
            return;
        }

        if (titleMenuActive) {
            if (playerCountMinusRect.contains({mx, my})) {
                selectedPlayerCount = std::max(2, selectedPlayerCount - 1);
                if (activeNameField >= selectedPlayerCount) activeNameField = selectedPlayerCount - 1;
            } else if (playerCountPlusRect.contains({mx, my})) {
                selectedPlayerCount = std::min(4, selectedPlayerCount + 1);
            } else if (normalModeRect.contains({mx, my})) {
                hardModeSelected = false;
            } else if (hardModeRect.contains({mx, my})) {
                hardModeSelected = true;
            } else if (startBtnRect.contains({mx, my})) {
                startClicked = true;
            } else {
                int clickedField = -1;
                for (int i = 0; i < selectedPlayerCount; ++i) {
                    if (nameFieldRects[i].contains({mx, my})) {
                        clickedField = i;
                        break;
                    }
                }
                if (activeNameField != clickedField) {
                    activeNameField = clickedField;
                    activeNameFieldSelectAll = false;
                    textCaretClock.restart();
                } else {
                    activeNameField = clickedField;
                }
            }
        } else {
            if (buyBtnRect.contains({mx, my}))     purchaseConfirmed = true;
        }
    }

    if (titleMenuActive) {
        if (const auto* keyPressed = ev.getIf<sf::Event::KeyPressed>()) {
            if (activeNameField < 0 || activeNameField >= selectedPlayerCount) return;

            std::string& name = selectedPlayerNames[activeNameField];
            const bool commandPressed = keyPressed->system;

            if (commandPressed && keyPressed->code == sf::Keyboard::Key::A) {
                activeNameFieldSelectAll = true;
                textCaretClock.restart();
                return;
            }

            if (keyPressed->code == sf::Keyboard::Key::Backspace ||
                keyPressed->code == sf::Keyboard::Key::Delete) {
                if (activeNameFieldSelectAll) {
                    name.clear();
                    activeNameFieldSelectAll = false;
                } else if (!name.empty()) {
                    name.pop_back();
                }
                textCaretClock.restart();
                return;
            }
        }

        if (const auto* textEntered = ev.getIf<sf::Event::TextEntered>()) {
            if (activeNameField < 0 || activeNameField >= selectedPlayerCount) return;
            std::string& name = selectedPlayerNames[activeNameField];
            const char32_t ch = textEntered->unicode;

            if (ch == 8 || ch == 127) {
                return;
            }

            // Keep simple ASCII input for names.
            if (ch >= 32 && ch <= 126 && name.size() < 16) {
                if (activeNameFieldSelectAll) {
                    name.clear();
                    activeNameFieldSelectAll = false;
                }
                name.push_back(static_cast<char>(ch));
                textCaretClock.restart();
            }
        }
    }
}

void UIManager::recreateWindow()
{
    const sf::String title = "Greenopoly  -  Climate Race to Net-Zero";
    if (fullscreenEnabled) {
        window.create(sf::VideoMode::getDesktopMode(), title, sf::Style::Default, sf::State::Fullscreen);
    } else {
        window.create(sf::VideoMode({static_cast<unsigned int>(WINDOW_W), static_cast<unsigned int>(WINDOW_H)}),
                      title,
                      sf::Style::Default,
                      sf::State::Windowed);
    }

    window.setFramerateLimit(60);
    updateView();
}

void UIManager::updateView()
{
    sf::View view(sf::FloatRect({0.f, 0.f}, {static_cast<float>(WINDOW_W), static_cast<float>(WINDOW_H)}));

    const sf::Vector2u windowSize = window.getSize();
    if (windowSize.x == 0 || windowSize.y == 0) {
        window.setView(view);
        return;
    }

    const float targetRatio = static_cast<float>(WINDOW_W) / static_cast<float>(WINDOW_H);
    const float windowRatio = static_cast<float>(windowSize.x) / static_cast<float>(windowSize.y);

    float viewportWidth = 1.f;
    float viewportHeight = 1.f;
    float viewportLeft = 0.f;
    float viewportTop = 0.f;

    if (windowRatio > targetRatio) {
        viewportWidth = targetRatio / windowRatio;
        viewportLeft = (1.f - viewportWidth) * 0.5f;
    } else if (windowRatio < targetRatio) {
        viewportHeight = windowRatio / targetRatio;
        viewportTop = (1.f - viewportHeight) * 0.5f;
    }

    view.setViewport(sf::FloatRect({viewportLeft, viewportTop}, {viewportWidth, viewportHeight}));
    window.setView(view);
}

void UIManager::toggleFullscreen()
{
    fullscreenEnabled = !fullscreenEnabled;
    recreateWindow();
}

void UIManager::clear()   { window.clear(sf::Color(13, 27, 42)); }
void UIManager::display() { window.display(); }

void UIManager::updateTitleMenu(sf::Time)
{
}

void UIManager::updateGameOver(sf::Time)
{
}

void UIManager::drawTitleScreen()
{
    clear();
    drawRect(0.f, 0.f, static_cast<float>(WINDOW_W), static_cast<float>(WINDOW_H), sf::Color(9, 20, 38));

    const float panelW = 720.f;
    const float panelX = (WINDOW_W - panelW) / 2.f;
    const float panelY = 90.f;
    const float namesY = panelY + 228.f;
    const float panelH = std::max(500.f, (namesY + selectedPlayerCount * 52.f + 76.f) - panelY);
    drawRect(panelX, panelY, panelW, panelH, sf::Color(12, 30, 54), sf::Color(60, 110, 160), 2.f);

    if (fontLoaded) {
        sf::Text title(font);
        title.setString("GREENOPOLY");
        title.setCharacterSize(52);
        title.setStyle(sf::Text::Bold);
        title.setFillColor(sf::Color(220, 240, 220));
        sf::FloatRect tb = title.getLocalBounds();
        title.setPosition(sf::Vector2f(panelX + (panelW - tb.size.x) / 2.f - tb.position.x, panelY + 36.f));
        window.draw(title);

        sf::Text subtitle(font);
        subtitle.setString("Configure 2-4 players, then start");
        subtitle.setCharacterSize(18);
        subtitle.setFillColor(sf::Color(170, 205, 220));
        sf::FloatRect sb = subtitle.getLocalBounds();
        subtitle.setPosition(sf::Vector2f(panelX + (panelW - sb.size.x) / 2.f - sb.position.x, panelY + 102.f));
        window.draw(subtitle);
    } else {
        drawText("GREENOPOLY", panelX + 220.f, panelY + 40.f, 42, sf::Color(220, 240, 220), 0.f, true);
    }

    drawText("Players", panelX + 80.f, panelY + 160.f, 20, sf::Color(220, 230, 240), 0.f, true);
    playerCountMinusRect = sf::FloatRect({panelX + 240.f, panelY + 152.f}, {44.f, 36.f});
    playerCountPlusRect = sf::FloatRect({panelX + 344.f, panelY + 152.f}, {44.f, 36.f});
    drawButton(playerCountMinusRect, "-", sf::Color(40, 80, 120));
    drawButton(playerCountPlusRect, "+", sf::Color(40, 80, 120));
    drawText(std::to_string(selectedPlayerCount), panelX + 307.f, panelY + 157.f, 24, sf::Color::White, 0.f, true);

    drawText("Mode", panelX + 430.f, panelY + 160.f, 20, sf::Color(220, 230, 240), 0.f, true);
    normalModeRect = sf::FloatRect({panelX + 500.f, panelY + 152.f}, {92.f, 36.f});
    hardModeRect = sf::FloatRect({panelX + 602.f, panelY + 152.f}, {78.f, 36.f});
    drawButton(normalModeRect, "Normal", hardModeSelected ? sf::Color(35, 70, 110) : sf::Color(32, 115, 72));
    drawButton(hardModeRect, "Hard", hardModeSelected ? sf::Color(160, 72, 40) : sf::Color(35, 70, 110));
    drawText(hardModeSelected ? "Hard: Start 1200 GF, pass Start +125 GF, property costs +40%"
                              : "Normal: Start 1500 GF, pass Start +150 GF",
             panelX + 80.f, panelY + 198.f, 14, sf::Color(185, 210, 230));

    for (int i = 0; i < selectedPlayerCount; ++i) {
        const float rowY = namesY + i * 52.f;
        nameFieldRects[i] = sf::FloatRect({panelX + 80.f, rowY}, {560.f, 40.f});
        const sf::Color border = (activeNameField == i) ? sf::Color(120, 210, 140) : sf::Color(80, 120, 160);
        drawRect(nameFieldRects[i].position.x, nameFieldRects[i].position.y,
                 nameFieldRects[i].size.x, nameFieldRects[i].size.y,
                 sf::Color(18, 36, 64), border, 1.5f);
        drawText("P" + std::to_string(i + 1), panelX + 42.f, rowY + 10.f, 14, sf::Color(180, 205, 220), 0.f, true);
        const bool isActiveField = (activeNameField == i);
        const std::string shown = selectedPlayerNames[i];
        const sf::Color textColor = sf::Color(225, 235, 245);

        if (isActiveField && activeNameFieldSelectAll && !shown.empty() && fontLoaded) {
            sf::Text measure(font);
            measure.setCharacterSize(16);
            measure.setString(shown);
            const sf::FloatRect tb = measure.getLocalBounds();
            const float highlightX = panelX + 96.f;
            const float highlightY = rowY + 8.f;
            const float highlightW = std::max(6.f, tb.size.x + 4.f);
            drawRect(highlightX - 2.f, highlightY, highlightW, 24.f,
                     sf::Color(150, 160, 170, 150), sf::Color(0, 0, 0, 0), 0.f);
        }

        drawText(shown, panelX + 96.f, rowY + 10.f, 16, textColor);

        if (isActiveField) {
            const bool showCaret = (textCaretClock.getElapsedTime().asSeconds() < 0.5f) ||
                                   (std::fmod(textCaretClock.getElapsedTime().asSeconds(), 1.f) < 0.5f);
            if (showCaret) {
                float caretX = panelX + 98.f;
                if (!activeNameFieldSelectAll && !selectedPlayerNames[i].empty() && fontLoaded) {
                    sf::Text measure(font);
                    measure.setCharacterSize(16);
                    measure.setString(selectedPlayerNames[i]);
                    const sf::FloatRect tb = measure.getLocalBounds();
                    caretX += tb.size.x;
                }
                drawRect(caretX, rowY + 8.f, 1.5f, 24.f,
                         sf::Color(255, 255, 255, 220), sf::Color(0, 0, 0, 0), 0.f);
            }
        }
    }

    startBtnRect = sf::FloatRect({panelX + (panelW - 220.f) / 2.f, panelY + panelH - 76.f}, {220.f, 48.f});
    drawButton(startBtnRect, "START GAME", sf::Color(30, 120, 70));
    drawAudioButton();
}

void UIManager::setTitleMenuActive(bool active)
{
    titleMenuActive = active;
    if (!active) {
        activeNameField = -1;
        activeNameFieldSelectAll = false;
    }
}

int UIManager::getSelectedPlayerCount() const
{
    return selectedPlayerCount;
}

std::vector<std::string> UIManager::getSelectedPlayerNames() const
{
    std::vector<std::string> out;
    out.reserve(selectedPlayerCount);
    for (int i = 0; i < selectedPlayerCount; ++i) {
        if (selectedPlayerNames[i].empty()) {
            out.push_back("Player " + std::to_string(i + 1));
        } else {
            out.push_back(selectedPlayerNames[i]);
        }
    }
    return out;
}

bool UIManager::isHardModeSelected() const
{
    return hardModeSelected;
}

void UIManager::drawHUD(const std::vector<Player>& players, double warming, int currentPlayerIndex)
{
    float y = 15.f;
    drawSidebar(players, currentPlayerIndex, warming, 0, cachedDie1, cachedDie2);
    (void)y;
}

void UIManager::drawGameOverOverlay()
{
    const sf::FloatRect panel({82.f, 246.f}, {556.f, 148.f});
    drawRect(panel.position.x, panel.position.y, panel.size.x, panel.size.y,
             sf::Color(20, 5, 5, 228), sf::Color(220, 40, 40), 2.f);
    drawCenteredWrappedText("GAME OVER",
                            sf::FloatRect({panel.position.x + 24.f, panel.position.y + 18.f},
                                          {panel.size.x - 48.f, 42.f}),
                            36, sf::Color(235, 80, 80), true);

    if (winnerIndex >= 0 && lastRenderedPlayers &&
        winnerIndex < static_cast<int>(lastRenderedPlayers->size())) {
        const std::string winnerText =
            "Winner: " + (*lastRenderedPlayers)[static_cast<std::size_t>(winnerIndex)].getName();
        drawCenteredWrappedText(winnerText,
                                sf::FloatRect({panel.position.x + 28.f, panel.position.y + 78.f},
                                              {panel.size.x - 56.f, 28.f}),
                                20, sf::Color(246, 224, 178), true);
    }
}

void UIManager::logEvent(const std::string& message)
{
    showMessage(message, sf::Color(210, 220, 230));
}

void UIManager::updateCurrentPlayerTurn(int, const std::string& playerName)
{
    showMessage(playerName + "'s turn", sf::Color(160, 230, 180));
}

void UIManager::triggerWarningAnimation(const std::string& message)
{
    showMessage(message, sf::Color(240, 120, 120));
}

void UIManager::showCashDeduction(int playerIndex, int amount, const std::string& propertyName)
{
    if (playerIndex < 0 || playerIndex >= static_cast<int>(sidebarCashDeductions.size()) || amount <= 0) return;
    SidebarCashDeduction& deduction = sidebarCashDeductions[static_cast<std::size_t>(playerIndex)];
    deduction.active = true;
    deduction.amount = amount;
    deduction.propertyName = propertyName;
    deduction.clock.restart();
}

//  FSM POLLING METHODS  (Marwan's Game.h calls these)
bool UIManager::isStartClicked()      const { return startClicked; }
bool UIManager::isRollButtonClicked(float mx, float my) const
                                            { return rollBtnRect.contains({mx,my}); }
bool UIManager::isRollButtonClicked() const
{
    return clicked && rollBtnRect.contains(mapEventPosition(window, lastClick));
}
bool UIManager::isPurchaseConfirmed() const { return purchaseConfirmed; }
bool UIManager::isEnhanceButtonClicked(float mx, float my) const
{
    return enhanceBtnRect.contains({mx, my});
}
bool UIManager::isTradeButtonClicked(float mx, float my) const
{
    return tradeBtnRect.contains({mx, my});
}

bool UIManager::isMothballButtonClicked(float mx, float my) const
{
    return mothballBtnRect.contains({mx, my});
}

bool UIManager::isRestoreButtonClicked(float mx, float my) const
{
    return restoreBtnRect.contains({mx, my});
}

//  GUI STATE-UPDATE TRIGGERS  (Marwan's Game.cpp calls these)
void UIManager::displayDiceRoll(int die1, int die2)
{
    cachedDie1 = die1;
    cachedDie2 = die2;
    showMessage("Rolled: " + std::to_string(die1) + " + "
                + std::to_string(die2) + " = "
                + std::to_string(die1+die2),
                sf::Color(200, 240, 200));
}

void UIManager::promptPurchase(Property* prop)
{
    if (!prop) return;
    showMessage("Land on " + prop->getName()
                + " – Cost: " + std::to_string(prop->getCost()) + " GF",
                sf::Color(255, 220, 100));
}

void UIManager::updateWarmingTrackerDisplay(double newLevel)
{
    cachedWarmingLevel = newLevel;
}

void UIManager::setWinner(int playerIndex)
{
    winnerIndex       = playerIndex;
    showWinnerBanner  = true;
}

//  REQUIRED 1 – showBoard()
void UIManager::showBoard(Board&                    board,
                           const std::vector<Player>& players,
                           int                        currentPlayerIndex,
                           double                     warmingTracker,
                           int                        displayedEmissions,
                           int                        die1, int die2)
{
    lastRenderedBoard = &board;
    lastRenderedPlayers = &players;
    lastRenderedCurrentPlayerIndex = currentPlayerIndex;
    lastRenderedEmissions = displayedEmissions;
    cachedWarmingLevel = warmingTracker;
    cachedDie1 = die1;
    cachedDie2 = die2;

    clear();
    drawBoardBackground();
    drawTileOverlays(board);
    drawPlayerTokens(players);
    drawSidebar(players, currentPlayerIndex,
                warmingTracker, displayedEmissions, die1, die2);
    drawAudioButton();

    // Notification banner
    if (!currentMessage.empty()) {
        float elapsed = messageClock.getElapsedTime().asSeconds();
        if (elapsed < messageDuration) {
            float alpha = (elapsed > messageDuration-1.f)
                          ? messageDuration-elapsed : 1.f;
            sf::Color col = messageColor;
            col.a = static_cast<std::uint8_t>(255*alpha);
            drawRect(20.f, BOARD_SIZE - 54.f,
                     BOARD_SIZE - 40.f, 34.f,
                     sf::Color(0,0,0,static_cast<std::uint8_t>(160*alpha)),
                     sf::Color(0,0,0,0), 0.f);
            drawText(currentMessage, 32.f,
                     BOARD_SIZE - 46.f, 14, col);
        } else currentMessage.clear();
    }
}

void UIManager::drawCachedBoardFrame()
{
    if (lastRenderedBoard && lastRenderedPlayers) {
        showBoard(*lastRenderedBoard,
                  *lastRenderedPlayers,
                  lastRenderedCurrentPlayerIndex,
                  cachedWarmingLevel,
                  lastRenderedEmissions,
                  cachedDie1,
                  cachedDie2);
    } else {
        clear();
    }
}

void UIManager::drawAudioButton()
{
    const sf::Color fill = musicMuted ? sf::Color(120, 66, 66) : sf::Color(44, 92, 62);
    drawButton(audioBtnRect, musicMuted ? "Muted" : "Music", fill);
}

//  REQUIRED 2 – updatePlayerPosition()
void UIManager::updatePlayerPosition(const std::vector<Player>& players)
{
    drawPlayerTokens(players);
    lastPlayerPositions.resize(players.size());
    for (int i=0; i<static_cast<int>(players.size()); ++i)
        lastPlayerPositions[i] = players[i].getPosition();
}

//  Board background
void UIManager::drawBoardBackground()
{
    if (boardLoaded) {
        sf::Sprite boardSprite(boardTexture);
        const sf::Vector2u textureSize = boardTexture.getSize();
        boardSprite.setOrigin(sf::Vector2f(textureSize.x * 0.5f, textureSize.y * 0.5f));
        boardSprite.setScale(sf::Vector2f(BOARD_SIZE / static_cast<float>(textureSize.x),
                                          BOARD_SIZE / static_cast<float>(textureSize.y)));
        boardSprite.setPosition(sf::Vector2f(BOARD_X + BOARD_SIZE * 0.5f,
                                             BOARD_Y + BOARD_SIZE * 0.5f));
        boardSprite.setRotation(sf::degrees(-90.f));
        window.draw(boardSprite);
    } else {
        drawRect(BOARD_X, BOARD_Y, BOARD_SIZE, BOARD_SIZE,
                 sf::Color(13,27,55), sf::Color(60,90,140), 2.f);
        drawRect(BOARD_X+CORNER, BOARD_Y+CORNER,
                 BOARD_SIZE-2*CORNER, BOARD_SIZE-2*CORNER,
                 sf::Color(10,20,45), sf::Color(40,70,120), 1.5f);
        drawText("Greenopoly",
                 BOARD_X+CORNER+40, BOARD_Y+BOARD_SIZE/2.f-40,
                 36, sf::Color(210,170,80));
        drawText("Climate Race to Net-Zero",
                 BOARD_X+CORNER+15, BOARD_Y+BOARD_SIZE/2.f+10,
                 11, sf::Color(140,180,200));
    }
}

// ─── Tile overlays ─────────────────────────────────────────────────
void UIManager::drawTileOverlays(Board& board)
{
    int count = board.getTileCount();
    for (int i=0; i<count; ++i)
        drawTileOverlay(i, board.getTile(i));
}

void UIManager::drawTileOverlay(int index, BoardTile& tile)
{
    sf::FloatRect b = getTileBounds(index);

    if (!boardLoaded) {
        drawRect(b.position.x,b.position.y,b.size.x,b.size.y,
                 getTileBackground(tile.getType()),sf::Color(50,70,100),1.f);
        if (tile.isProperty()) {
            Property* prop = tile.getProperty();
            if (prop && prop->getColor()!=PropertyColor::NONE) {
                sf::FloatRect band = getColorBandBounds(index,b);
                drawRect(band.position.x,band.position.y,band.size.x,band.size.y,
                         getPropertyGroupColor(prop->getColor()),
                         sf::Color(0,0,0,0),0.f);
            }
        }
    }

    if (!boardLoaded && fontLoaded) {
        enum class VerticalAlignMode { Top, Center, Bottom };

        auto chooseFittedFontSize = [&](const sf::FloatRect& labelRect, int preferredSize) {
            for (int size = preferredSize; size >= 5; --size) {
                const auto lines = wrapTextToWidth(tile.getName(), labelRect.size.x, static_cast<unsigned int>(size), false);
                const float lineHeight = static_cast<float>(size) * 1.25f;
                if (lineHeight * static_cast<float>(lines.size()) <= labelRect.size.y) {
                    return static_cast<unsigned int>(size);
                }
            }
            return 5u;
        };

        auto drawAlignedWrappedText = [&](const sf::FloatRect& labelRect,
                                          unsigned int textSize,
                                          VerticalAlignMode alignMode) {
            const auto lines = wrapTextToWidth(tile.getName(), labelRect.size.x, textSize, false);
            const float lineHeight = static_cast<float>(textSize) * 1.15f;
            const float blockHeight = lineHeight * static_cast<float>(lines.size());

            float y = labelRect.position.y;
            if (alignMode == VerticalAlignMode::Center) {
                y += (labelRect.size.y - blockHeight) * 0.5f;
            } else if (alignMode == VerticalAlignMode::Bottom) {
                y += labelRect.size.y - blockHeight;
            }

            y = std::round(y);
            for (const std::string& line : lines) {
                sf::Text measure(font);
                measure.setString(line);
                measure.setCharacterSize(textSize);
                measure.setFillColor(sf::Color(250, 252, 255));
                measure.setStyle(sf::Text::Bold);
                measure.setOutlineColor(sf::Color(8, 16, 28, 220));
                measure.setOutlineThickness(0.9f);
                const sf::FloatRect tb = measure.getLocalBounds();
                const float x = std::round(labelRect.position.x + (labelRect.size.x - tb.size.x) * 0.5f - tb.position.x);
                measure.setPosition(sf::Vector2f(x, std::round(y - tb.position.y)));
                window.draw(measure);
                y += lineHeight;
            }
        };

        if (!(boardLoaded && (index == 0 || index == 10 || index == 20 || index == 30))) {
            sf::FloatRect labelRect = b;
            int preferredSize = 9;
            VerticalAlignMode alignMode = VerticalAlignMode::Center;

            if (index >= 1 && index <= 9) {
                labelRect = sf::FloatRect({b.position.x + 4.f, b.position.y + 18.f}, {b.size.x - 8.f, b.size.y - 22.f});
                preferredSize = 8;
                alignMode = VerticalAlignMode::Bottom;
            } else if (index >= 11 && index <= 19) {
                labelRect = sf::FloatRect({b.position.x + 4.f, b.position.y + 4.f}, {b.size.x - 20.f, b.size.y - 8.f});
                preferredSize = 8;
                alignMode = VerticalAlignMode::Center;
            } else if (index >= 21 && index <= 29) {
                labelRect = sf::FloatRect({b.position.x + 4.f, b.position.y + 4.f}, {b.size.x - 8.f, b.size.y - 22.f});
                preferredSize = 8;
                alignMode = VerticalAlignMode::Top;
            } else if (index >= 31 && index <= 39) {
                labelRect = sf::FloatRect({b.position.x + 18.f, b.position.y + 4.f}, {b.size.x - 22.f, b.size.y - 8.f});
                preferredSize = 8;
                alignMode = VerticalAlignMode::Center;
            } else {
                labelRect = sf::FloatRect({b.position.x + 4.f, b.position.y + 4.f}, {b.size.x - 8.f, b.size.y - 8.f});
                preferredSize = 8;
            }

            const unsigned int fittedSize = chooseFittedFontSize(labelRect, preferredSize);
            drawAlignedWrappedText(labelRect, fittedSize, alignMode);
        }
    }

    // Ownership dot + enhancement overlays (always drawn on top of image)
    if (tile.isProperty()) {
        Property* prop = tile.getProperty();
        if (prop) {
            // Uses getOwnerIndex() (confirmed in Property.h)
            if (prop->getOwnerIndex() >= 0 && prop->getOwner() != nullptr) {
                sf::Color oc = getPlayerColor(prop->getOwnerIndex());
                const sf::Vector2f markerPos = propertyOwnerMarkerPositions[index];
                const float markerRadius = std::max(4.f, std::min(b.size.x, b.size.y) * 0.12f);
                drawCircle(markerPos.x, markerPos.y, markerRadius,
                           oc, sf::Color::White, 1.f);
            }
            if (prop->getCurrentEnhancements() > 0)
                drawEnhancementDots(b, prop->getCurrentEnhancements(), index);

            // Uses getIsMortgaged() (confirmed in doc)
            if (prop->getIsMortgaged()) {
                drawRect(b.position.x,b.position.y,b.size.x,b.size.y,
                         sf::Color(60,60,60,140),sf::Color(0,0,0,0),0.f);
                drawText("X",b.position.x+b.size.x/2-4,b.position.y+b.size.y/2-7,
                         10,sf::Color(200,50,50));
            }
        }
    }
}

// ─── Player tokens – uses Tanzil's PlayerXToken.png ────────────────
void UIManager::drawPlayerTokens(const std::vector<Player>& players)
{
    const float tokenSize = 40.f;
    const float halfToken = tokenSize / 2.f;
    for (int pi=0; pi<static_cast<int>(players.size()); ++pi) {
        if (players[pi].getBankruptcy()) continue;

        const int tileIndex = players[pi].getPosition();
        const int slotIndex = std::clamp(pi, 0, 3);
        const sf::Vector2f slot = playerTokenSlots[tileIndex][slotIndex];

        if (pi<4 && tokenLoaded[pi]) {
            drawSprite(tokenTextures[pi], slot.x - halfToken, slot.y - halfToken, tokenSize, tokenSize);
        } else {
            sf::Color pc = getPlayerColor(pi);
            drawCircle(slot.x + 2.f, slot.y + 2.f, 18, sf::Color(0,0,0,130));
            drawCircle(slot.x, slot.y, 18, pc, sf::Color::White, 1.5f);
            drawText(std::to_string(pi+1), slot.x - 5.f, slot.y - 8.f, 14,
                     sf::Color::White);
        }
    }
}

// ─── Enhancement dots ──────────────────────────────────────────────
void UIManager::drawEnhancementDots(const sf::FloatRect& b,
                                     int count, int idx)
{
    const int mapped = (idx + 10) % 40;
    float ds=5.f, sx=b.position.x+2, sy=b.position.y+b.size.y-8;
    if(mapped>=11&&mapped<=19){sx=b.position.x+b.size.x-8;sy=b.position.y+2;}
    else if(mapped>=31&&mapped<=39){sx=b.position.x+2;sy=b.position.y+2;}
    for(int i=0;i<count;++i)
        drawRect(sx+i*(ds+2),sy,ds,ds,sf::Color(0,220,80),
                 sf::Color(0,0,0,0),0.f);
}

//  Sidebar
void UIManager::drawSidebar(const std::vector<Player>& players,
                              int    currentPlayerIndex,
                              double warmingTracker,
                              int    displayedEmissions,
                              int    die1, int die2)
{
    drawRect(SIDEBAR_X-5, 0, SIDEBAR_W+5, WINDOW_H,
             sf::Color(13,27,42), sf::Color(40,80,120), 2.f);

    const bool compactSidebar = players.size() >= 4;
    const float sectionGap = compactSidebar ? 6.f : 10.f;
    float curY = 15.f;
    drawWarmingTracker(warmingTracker, SIDEBAR_X, curY);   // REQUIRED
    curY += sectionGap;
    drawDicePanel(die1, die2, SIDEBAR_X, curY);
    curY += sectionGap;
    drawPlayerPanel(players, currentPlayerIndex, SIDEBAR_X, curY);
    curY += sectionGap;
    const std::string carbonPlayerName =
        (currentPlayerIndex >= 0 && currentPlayerIndex < static_cast<int>(players.size()))
            ? players[static_cast<std::size_t>(currentPlayerIndex)].getName()
            : "Current Player";
    drawCarbonTally(carbonPlayerName, displayedEmissions, SIDEBAR_X, curY);
    drawGreenFundsCounter(players, SIDEBAR_X, curY);       // REQUIRED

    const float dockPeekHeight = 16.f;
    const float dockFullHeight = 92.f;
    const float dockOpenY = static_cast<float>(WINDOW_H) - dockFullHeight;
    const float dockClosedY = static_cast<float>(WINDOW_H) - dockPeekHeight;
    const sf::Vector2f mouse = mapEventPosition(window, sf::Mouse::getPosition(window));
    const sf::FloatRect dockHoverRect({SIDEBAR_X - 5.f, dockOpenY - 14.f}, {SIDEBAR_W + 10.f, dockFullHeight + 18.f});
    const float dockTargetReveal = dockHoverRect.contains(mouse) ? 1.f : 0.f;
    actionDockReveal += (dockTargetReveal - actionDockReveal) * 0.18f;
    actionDockReveal = std::clamp(actionDockReveal, 0.f, 1.f);
    const float dockY = dockClosedY - (dockClosedY - dockOpenY) * actionDockReveal;

    drawRect(SIDEBAR_X - 5.f, dockY, SIDEBAR_W + 5.f, dockFullHeight,
             sf::Color(7, 16, 29, 238), sf::Color(56, 96, 138), 2.f);
    drawRect(SIDEBAR_X + 212.f, dockY + 6.f, 96.f, 4.f,
             sf::Color(150, 188, 215), sf::Color(0, 0, 0, 0), 0.f);
    drawText("Actions", SIDEBAR_X + 12.f, dockY + 12.f, 13, sf::Color(170, 205, 220), 0.f, true);

    const float buttonY = dockY + 32.f;
    const float buttonW = (SIDEBAR_W - 60.f) / 4.f;
    tradeBtnRect = sf::FloatRect({SIDEBAR_X + 10.f, buttonY}, {buttonW, 44.f});
    enhanceBtnRect = sf::FloatRect({SIDEBAR_X + 20.f + buttonW, buttonY}, {buttonW, 44.f});
    mothballBtnRect = sf::FloatRect({SIDEBAR_X + 30.f + buttonW * 2.f, buttonY}, {buttonW, 44.f});
    restoreBtnRect = sf::FloatRect({SIDEBAR_X + 40.f + buttonW * 3.f, buttonY}, {buttonW, 44.f});

    drawButton(tradeBtnRect, "Trade", sf::Color(33, 96, 128));
    drawButton(enhanceBtnRect, "Enhance", sf::Color(88, 114, 42));
    drawButton(mothballBtnRect, "Mothball", sf::Color(120, 88, 36));
    drawButton(restoreBtnRect, "Restore", sf::Color(48, 120, 76));
}

//  REQUIRED 3 – drawWarmingTracker()
//  Uses Tanzil's RadiationTracker.png icon
void UIManager::drawWarmingTracker(double level, float sx, float& curY)
{
    const float panelW = SIDEBAR_W - 30.f;
    const float iconSize = 60.f;

    if (radiationTrackerLoaded)
        drawSprite(radiationTrackerTexture, sx+10, curY, iconSize, iconSize);
    else {
        drawCircle(sx+40, curY+30, 28, sf::Color(200,180,0),
                   sf::Color(255,220,0), 2.f);
        drawText("!", sx+35, curY+18, 22, sf::Color(255,220,0));
    }

    // Large temperature number in white box
    float boxX=sx+80, boxW=144.f, boxH=60.f;
    drawRect(boxX, curY, boxW, boxH,
             sf::Color(240,240,240), sf::Color(160,160,160), 2.f);
    std::ostringstream ss;
    ss << std::fixed << std::setprecision(2) << level;
    sf::Color numCol = (level<1.3) ? sf::Color(20,160,20)
                     : (level<1.6) ? sf::Color(200,160,0)
                     : (level<1.8) ? sf::Color(220,100,0)
                                   : sf::Color(200,20,20);
    drawCenteredWrappedText(ss.str(),
                            sf::FloatRect({boxX + 6.f, curY + 4.f}, {boxW - 12.f, 40.f}),
                            34, numCol, true);
    drawText("Current Reading", boxX+8, curY+boxH+4, 9, sf::Color(140,170,200));
    drawText("WARMING C", boxX+8, curY+boxH+15, 9, sf::Color(140,170,200));
    curY += boxH + 34.f;

    // Progress bar
    float ratio = static_cast<float>((level-1.10)/(2.00-1.10));
    ratio = std::max(0.f, std::min(1.f, ratio));
    drawText("Progress To 2.0C Loss", sx + 10.f, curY, 10, sf::Color(160, 190, 220));
    curY += 14.f;
    drawRect(sx+10, curY, panelW, 13, sf::Color(30,50,70),
             sf::Color(0,0,0,0), 0.f);
    sf::Color fill = (ratio<0.3f) ? sf::Color(30,200,30)
                   : (ratio<0.55f)? sf::Color(200,200,30)
                   : (ratio<0.75f)? sf::Color(220,130,20)
                                  : sf::Color(220,40,20);
    drawRect(sx+10, curY, panelW*ratio, 13, fill,
             sf::Color(0,0,0,0), 0.f);
    drawRect(sx+10, curY, panelW, 13, sf::Color(0,0,0,0),
             sf::Color(60,100,140), 1.5f);
    drawText("1.10",sx+10,          curY+15, 9, sf::Color(120,160,200));
    drawText("1.50",sx+panelW*0.44f,curY+15, 9, sf::Color(120,160,200));
    drawText("2.00",sx+panelW-14,   curY+15, 9, sf::Color(200,60,60));
    curY += 38.f;

    if (level >= 1.5) {
        drawRect(sx+10, curY, panelW, 20,
                 sf::Color(160,20,20,210), sf::Color(255,60,60), 1.f);
        drawText("!! DISASTER MODE !!",sx+14,curY+3,11,
                 sf::Color(255,180,180));
        curY += 24.f;
    }
}

// ─── Dice panel – uses Tanzil's 1die–6die.png ──────────────────────
void UIManager::drawDicePanel(int die1, int die2, float sx, float& curY)
{
    const float panelW = SIDEBAR_W-30.f, panelH = 110.f;
    drawRect(sx+10, curY, panelW, panelH,
             sf::Color(10,10,10), sf::Color(50,80,110), 2.f);

    float diceY=curY+(panelH-60.f)/2.f, dieSize=60.f;

    auto drawDie = [&](int val, float x) {
        if (val>=1&&val<=6&&dieLoaded[val-1])
            drawSprite(dieTextures[val-1], x, diceY, dieSize, dieSize);
        else {
            drawRect(x,diceY,dieSize,dieSize,
                     sf::Color(25,25,25),sf::Color(200,200,200),2.f);
            drawText(val>0?std::to_string(val):"?",
                     x+20,diceY+18,18,sf::Color::White);
        }
    };
    drawDie(die1, sx+20);
    drawDie(die2, sx+94);

    // Red circle Roll button
    float btnCx = sx+panelW-42.f, btnCy = curY+panelH/2.f;
    rollBtnRect = sf::FloatRect({btnCx - 32.f, btnCy - 32.f}, {64.f, 64.f});
    drawCircle(btnCx, btnCy, 32.f,
               sf::Color(200,30,30), sf::Color(255,100,100), 2.f);
    if (fontLoaded) {
        sf::Text rollText(font);
        rollText.setString("Roll");
        rollText.setCharacterSize(13);
        rollText.setStyle(sf::Text::Bold);
        rollText.setFillColor(sf::Color::White);
        rollText.setOutlineColor(sf::Color(120, 0, 0, 180));
        rollText.setOutlineThickness(0.8f);
        const sf::FloatRect rb = rollText.getLocalBounds();
        rollText.setPosition(sf::Vector2f(std::round(btnCx - (rb.size.x * 0.5f) - rb.position.x),
                                          std::round(btnCy - (rb.size.y * 0.5f) - rb.position.y)));
        window.draw(rollText);
    }

    if (die1>0 && die2>0) {
        std::ostringstream ss;
        ss<<"Total: "<<die1+die2;
        if(die1==die2) ss<<"\nDBL!";
        drawText(ss.str(), sx+170, diceY+18, 11, sf::Color(160,210,255));
    }
    curY += panelH + 8.f;
}

// ─── Player panel – uses Tanzil's PlayerXAvatar.png ────────────────
void UIManager::drawPlayerPanel(const std::vector<Player>& players,
                                  int  currentPlayerIndex, float sx, float& curY)
{
    if (currentPlayerIndex<0 ||
        currentPlayerIndex>=static_cast<int>(players.size())) return;

    const Player& p    = players[currentPlayerIndex];
    const float   panelW = SIDEBAR_W-30.f;
    const float   avatarSize = 65.f;

    if (currentPlayerIndex<4 && avatarLoaded[currentPlayerIndex])
        drawSprite(avatarTextures[currentPlayerIndex], sx+15, curY,
                   avatarSize, avatarSize);
    else {
        sf::Color pc = getPlayerColor(currentPlayerIndex);
        drawCircle(sx+47, curY+18, 15, pc, sf::Color::White, 1.f);
        drawRect(sx+30, curY+34, 34, 30, pc, sf::Color::White, 1.f);
    }

    float boxX=sx+90, boxW=panelW-80.f;
    drawRect(boxX, curY, boxW, 65,
             sf::Color(240,240,240), sf::Color(160,160,160), 1.5f);
    drawText(p.getName(), boxX+8, curY+8, 16, sf::Color(30,30,30), 0.f, true);
    drawText("Current Turn", boxX+8, curY+34, 14, sf::Color(30,30,30));
    curY += 78.f;
}

//  REQUIRED 4 – drawGreenFundsCounter()
void UIManager::drawGreenFundsCounter(const std::vector<Player>& players,
                                       float sx, float& curY)
{
    if (players.empty()) return;
    const bool compactCards = players.size() >= 4;
    const float panelW = SIDEBAR_W - 30.f;
    const float cardX = sx + 10.f;
    const int columns = players.size() > 1 ? 2 : 1;
    const float colGap = 8.f;
    const float rowGap = compactCards ? 6.f : 8.f;
    const float cardW = (panelW - (columns - 1) * colGap) / static_cast<float>(columns);
    const float cardH = compactCards ? 84.f : 112.f;

    auto groupLabel = [](PropertyColor color) -> std::string {
        switch (color) {
            case PropertyColor::BLUE: return "Blue";
            case PropertyColor::CYAN: return "Cyan";
            case PropertyColor::MAGENTA: return "Magenta";
            case PropertyColor::ORANGE: return "Orange";
            case PropertyColor::RED: return "Red";
            case PropertyColor::YELLOW: return "Yellow";
            case PropertyColor::GREEN: return "Green";
            case PropertyColor::DARK_BLUE: return "Dark Blue";
            default: return "";
        }
    };

    auto chipTextColor = [](PropertyColor color) -> sf::Color {
        switch (color) {
            case PropertyColor::YELLOW:
            case PropertyColor::CYAN:
                return sf::Color(20, 28, 40);
            default:
                return sf::Color::White;
        }
    };

    auto measureTextWidth = [this](const std::string& text, unsigned int size, bool bold = false) {
        if (!fontLoaded) return static_cast<float>(text.size()) * size * 0.55f;
        sf::Text measure(font);
        measure.setString(text);
        measure.setCharacterSize(size);
        if (bold) measure.setStyle(sf::Text::Bold);
        const sf::FloatRect bounds = measure.getLocalBounds();
        return bounds.size.x;
    };

    drawText("Player Stats", cardX + 4.f, curY - 2.f, 14, sf::Color(170, 205, 220), 0.f, true);
    curY += 18.f;

    for (int i = 0; i < static_cast<int>(players.size()); ++i) {
        const Player& player = players[i];
        const int row = i / columns;
        const int col = i % columns;
        const float cardY = curY + row * (cardH + rowGap);
        const float cardLeft = cardX + col * (cardW + colGap);

        drawRect(cardLeft, cardY, cardW, cardH,
                 sf::Color(242, 244, 248), getPlayerColor(i), 2.f);

        std::ostringstream header;
        header << "P" << i + 1 << "  " << player.getName();
        drawText(header.str(), cardLeft + 8.f, cardY + 6.f, compactCards ? 10 : 11, sf::Color(24, 32, 46), 0.f, true);

        std::ostringstream cashText;
        cashText << player.getCash() << " GF";
        const float cashWidth = measureTextWidth(cashText.str(), compactCards ? 10U : 11U, true);
        drawText(cashText.str(), cardLeft + cardW - cashWidth - 10.f, cardY + 6.f, compactCards ? 10 : 11, sf::Color(24, 32, 46), 0.f, true);

        const int netEmissions = player.calculateNetEmissions();
        std::ostringstream emissionsText;
        emissionsText << "Emissions: " << (netEmissions > 0 ? "+" : "") << netEmissions;
        drawText(emissionsText.str(), cardLeft + 8.f, cardY + (compactCards ? 40.f : 48.f),
                 compactCards ? 9 : 10, emissionsTextColor(netEmissions), 0.f, true);

        bool showDeduction = false;
        float deductionAlpha = 1.f;
        std::string deductionText;
        if (i < static_cast<int>(sidebarCashDeductions.size())) {
            SidebarCashDeduction& deduction = sidebarCashDeductions[static_cast<std::size_t>(i)];
            if (deduction.active) {
                const float elapsed = deduction.clock.getElapsedTime().asSeconds();
                if (elapsed >= 5.f) {
                    deduction.active = false;
                } else {
                    showDeduction = true;
                    deductionAlpha = (elapsed > 4.f) ? (5.f - elapsed) : 1.f;
                    deductionText = deduction.propertyName + "  -" + std::to_string(deduction.amount) + " GF";
                }
            }
        }

        if (showDeduction) {
            const std::uint8_t fillAlpha = static_cast<std::uint8_t>(170.f * deductionAlpha);
            const std::uint8_t outlineAlpha = static_cast<std::uint8_t>(230.f * deductionAlpha);
            const std::uint8_t textAlpha = static_cast<std::uint8_t>(255.f * deductionAlpha);
            const sf::FloatRect deductionRect({cardLeft + 8.f, cardY + (compactCards ? 22.f : 24.f)},
                                              {cardW - 16.f, compactCards ? 16.f : 20.f});
            drawRect(deductionRect.position.x, deductionRect.position.y, deductionRect.size.x, deductionRect.size.y,
                     sf::Color(125, 28, 28, fillAlpha), sf::Color(230, 120, 120, outlineAlpha), 1.f);
            drawCenteredWrappedText(deductionText, deductionRect, compactCards ? 7 : 8,
                                    sf::Color(255, 218, 218, textAlpha), true);
        }

        if (player.getBankruptcy()) {
            drawText("Bankrupt", cardLeft + 8.f, cardY + (compactCards ? 52.f : 60.f),
                     compactCards ? 10 : 11, sf::Color(178, 56, 48), 0.f, true);
            continue;
        }

        std::ostringstream creditsText;
        creditsText << "Credits: " << player.getCarbonCredits();
        drawText(creditsText.str(), cardLeft + 8.f, cardY + (compactCards ? 52.f : 60.f),
                 compactCards ? 9 : 10, sf::Color(46, 60, 78));

        std::array<int, 9> groupCounts{};
        for (Property* property : player.getOwnedPropertyPointers()) {
            if (!property) continue;
            const PropertyColor color = property->getColor();
            const std::size_t index = static_cast<std::size_t>(color);
            if (color == PropertyColor::NONE || index >= groupCounts.size()) continue;
            ++groupCounts[index];
        }

        const float chipAreaTop = cardY + (compactCards ? 64.f : 74.f);
        const float chipAreaBottom = cardY + cardH - 6.f;
        bool drewAnyGroup = false;
        unsigned int chipTextSize = compactCards ? 6U : ((columns == 1) ? 8U : 7U);
        float chipHeight = compactCards ? 10.f : ((columns == 1) ? 13.f : 12.f);
        float chipPadX = compactCards ? 8.f : ((columns == 1) ? 12.f : 10.f);
        float chipGapX = (columns == 1) ? 6.f : 4.f;
        float chipGapY = compactCards ? 2.f : 4.f;
        float chipX = cardLeft + 8.f;
        float chipY = chipAreaTop;
        for (PropertyColor color : {PropertyColor::BLUE, PropertyColor::CYAN, PropertyColor::MAGENTA,
                                    PropertyColor::ORANGE, PropertyColor::RED, PropertyColor::YELLOW,
                                    PropertyColor::GREEN, PropertyColor::DARK_BLUE}) {
            const int count = groupCounts[static_cast<std::size_t>(color)];
            if (count <= 0) continue;

            drewAnyGroup = true;
            std::ostringstream label;
            label << groupLabel(color) << " x" << count;
            const float chipW = measureTextWidth(label.str(), chipTextSize, true) + chipPadX;
            if (chipX + chipW > cardLeft + cardW - 8.f) {
                chipX = cardLeft + 8.f;
                chipY += chipHeight + chipGapY;
            }
            if (chipY + chipHeight > chipAreaBottom) break;
            drawRect(chipX, chipY, chipW, chipHeight,
                     getPropertyGroupColor(color), sf::Color(255, 255, 255, 40), 0.8f);
            drawCenteredWrappedText(label.str(),
                                    sf::FloatRect({chipX + 2.f, chipY + 1.f}, {chipW - 4.f, chipHeight - 2.f}),
                                    chipTextSize, chipTextColor(color), true);
            chipX += chipW + chipGapX;
        }

        if (!drewAnyGroup) {
            drawText("No groups yet", cardLeft + 8.f, chipAreaTop + 4.f, 9, sf::Color(90, 104, 124));
        }
    }

    const int rows = (static_cast<int>(players.size()) + columns - 1) / columns;
    curY += rows * cardH + (rows - 1) * rowGap + 4.f;
}

// ─── Carbon tally ──────────────────────────────────────────────────
void UIManager::drawCarbonTally(const std::string& playerName, int displayedEmissions, float sx, float& curY)
{
    const float panelW = SIDEBAR_W - 30.f;
    const float panelH = 42.f;
    drawRect(sx + 10.f, curY, panelW, panelH,
             sf::Color(240,240,240), sf::Color(160,160,160), 1.5f);
    std::ostringstream ss;
    ss << playerName << " Net Emissions: " << (displayedEmissions > 0 ? "+" : "") << displayedEmissions;
    drawText(ss.str(), sx + 20.f, curY + 8.f, 15,
             emissionsTextColor(displayedEmissions),
             0.f, true);
    const sf::Color badgeColor = emissionsTextColor(displayedEmissions);
    drawCircle(sx + panelW - 28.f, curY + 21.f, 12.f,
               badgeColor, sf::Color(60, 60, 60), 1.f);
    if (fontLoaded) {
        sf::Text co2Text(font);
        co2Text.setString("CO2e");
        co2Text.setCharacterSize(7);
        co2Text.setStyle(sf::Text::Bold);
        co2Text.setFillColor(sf::Color::White);
        const sf::FloatRect cb = co2Text.getLocalBounds();
        co2Text.setPosition(sf::Vector2f(std::round((sx + panelW - 28.f) - (cb.size.x * 0.5f) - cb.position.x),
                                         std::round((curY + 21.f) - (cb.size.y * 0.5f) - cb.position.y)));
        window.draw(co2Text);
    }
    curY += panelH + 8.f;
}

//  Notifications
void UIManager::showMessage(const std::string& msg, sf::Color color)
{ currentMessage=msg; messageColor=color; messageClock.restart(); }

void UIManager::notifyTileLanded(const std::string& name, const std::string& playerName)
{ showMessage(playerName + " landed on: " + name,
              sf::Color(200,240,255)); }

void UIManager::showTurnStart(int pi, const std::string& name)
{ showMessage(name+"'s turn", sf::Color(100,255,150)); }

void UIManager::displayRent(int amount)
{ showMessage("Impact Rent: "+std::to_string(amount)+" GF",
              sf::Color(255,180,60)); }

void UIManager::displayPropertyInfo(const Property& prop)
{
    float px=CORNER+20,py=CORNER+20,pw=BOARD_SIZE-2*CORNER-40,ph=140.f;
    drawRect(px,py,pw,ph,sf::Color(10,20,40,240),
             getPropertyGroupColor(prop.getColor()),2.f);
    drawRect(px,py,pw,20,getPropertyGroupColor(prop.getColor()),
             sf::Color(0,0,0,0),0.f);
    drawText(prop.getName(),px+8,py+2,12,propertyMenuAccentColor(&prop));
    std::ostringstream ss;
    ss<<"Cost: "<<prop.getCost()<<" GF   Enh: "
      <<prop.getCurrentEnhancements()<<"/4";
    drawText(ss.str(),px+8,py+28,10,sf::Color(200,200,200));
    ss.str("");
    ss<<"Emissions: "<<(prop.getEmissionsDelta()>=0?"+":"")
      <<prop.getEmissionsDelta()<<" CO2e";
    drawText(ss.str(),px+8,py+46,10,
             prop.getEmissionsDelta()<=0?sf::Color(100,220,100)
                                        :sf::Color(220,120,60));
    ss.str("");
    ss<<"Rent: "<<prop.getCurrentRent()<<" GF";
    drawText(ss.str(),px+8,py+64,10,sf::Color(255,220,60));
    // isFlagship() check (from doc)
    if (prop.isFlagship())
        drawText("** FLAGSHIP **",px+8,py+82,10,sf::Color(255,200,0));
}

void UIManager::showCardEffect(const std::string& title,
                                const std::string& desc,
                                bool isEvent,
                                const std::string& effectSummary)
{
    const sf::FloatRect panel({102.f, 96.f}, {516.f, 452.f});
    const sf::FloatRect summaryBox({panel.position.x + 28.f, panel.position.y + 250.f}, {panel.size.x - 56.f, 96.f});
    const sf::FloatRect continueRect({panel.position.x + 150.f, panel.position.y + panel.size.y - 74.f}, {216.f, 48.f});

    while (window.isOpen()) {
        drawCachedBoardFrame();
        drawRect(0.f, 0.f, static_cast<float>(WINDOW_W), static_cast<float>(WINDOW_H),
                 sf::Color(4, 8, 16, 170), sf::Color(0, 0, 0, 0), 0.f);
        drawRect(panel.position.x, panel.position.y, panel.size.x, panel.size.y,
                 sf::Color(42, 70, 126, 246), sf::Color(224, 231, 244), 2.f);
        drawRect(panel.position.x, panel.position.y, panel.size.x, 44.f,
                 isEvent ? sf::Color(114, 46, 46, 250) : sf::Color(38, 60, 111, 250),
                 sf::Color(0, 0, 0, 0), 0.f);

        drawText(isEvent ? "Climate Event" : "Policy Card",
                 panel.position.x + 18.f, panel.position.y + 11.f, 20,
                 sf::Color(240, 244, 250), 0.f, true);

        sf::Texture& cardTexture = isEvent ? cardbackEventTexture : cardbackPolicyTexture;
        const bool cardLoaded = isEvent ? cardbackEventLoaded : cardbackPolicyLoaded;
        if (cardLoaded) {
            drawSprite(cardTexture, panel.position.x + panel.size.x - 106.f, panel.position.y + 58.f, 78.f, 104.f);
        }

        drawCenteredWrappedText(title,
                                sf::FloatRect({panel.position.x + 34.f, panel.position.y + 62.f}, {panel.size.x - 148.f, 54.f}),
                                24, sf::Color(238, 242, 249), true);
        drawCenteredWrappedText(desc,
                                sf::FloatRect({panel.position.x + 28.f, panel.position.y + 126.f}, {panel.size.x - 56.f, 102.f}),
                                18, sf::Color(216, 224, 240), false);

        drawRect(summaryBox.position.x, summaryBox.position.y, summaryBox.size.x, summaryBox.size.y,
                 sf::Color(233, 238, 246), isEvent ? sf::Color(170, 88, 88) : sf::Color(59, 86, 143), 1.5f);
        drawText("Effect Applied", summaryBox.position.x + 16.f, summaryBox.position.y + 12.f, 18,
                 isEvent ? sf::Color(130, 46, 46) : sf::Color(46, 67, 118), 0.f, true);
        drawCenteredWrappedText(effectSummary.empty() ? "The card resolved." : effectSummary,
                                sf::FloatRect({summaryBox.position.x + 18.f, summaryBox.position.y + 34.f},
                                              {summaryBox.size.x - 36.f, summaryBox.size.y - 42.f}),
                                15, sf::Color(53, 71, 111), false);

        drawButton(continueRect, "Continue", sf::Color(240, 240, 240), sf::Color(56, 82, 144));
        display();

        while (const std::optional ev = window.pollEvent()) {
            if (ev->is<sf::Event::Closed>()) {
                window.close();
                return;
            }
            if (const auto* keyPressed = ev->getIf<sf::Event::KeyPressed>()) {
                if (keyPressed->code == sf::Keyboard::Key::Enter ||
                    keyPressed->code == sf::Keyboard::Key::Space ||
                    keyPressed->code == sf::Keyboard::Key::Escape) {
                    return;
                }
            }
            if (const auto* mousePressed = ev->getIf<sf::Event::MouseButtonPressed>()) {
                if (mousePressed->button != sf::Mouse::Button::Left) continue;
                const sf::Vector2f click = mapEventPosition(window, mousePressed->position);
                if (continueRect.contains(click) || panel.contains(click)) return;
            }
        }
    }
}

void UIManager::showAlertDialog(const std::string& title,
                                const std::string& message,
                                const std::string& buttonLabel)
{
    const sf::FloatRect panel({110.f, 168.f}, {500.f, 250.f});
    const sf::FloatRect buttonRect({panel.position.x + 160.f, panel.position.y + panel.size.y - 72.f},
                                   {180.f, 46.f});

    while (window.isOpen()) {
        drawCachedBoardFrame();
        drawRect(0.f, 0.f, static_cast<float>(WINDOW_W), static_cast<float>(WINDOW_H),
                 sf::Color(4, 8, 16, 170), sf::Color(0, 0, 0, 0), 0.f);
        drawRect(panel.position.x, panel.position.y, panel.size.x, panel.size.y,
                 sf::Color(72, 48, 58, 246), sf::Color(240, 205, 210), 2.f);
        drawRect(panel.position.x, panel.position.y, panel.size.x, 44.f,
                 sf::Color(138, 58, 64, 250), sf::Color(0, 0, 0, 0), 0.f);

        drawText("Purchase Error", panel.position.x + 18.f, panel.position.y + 11.f,
                 20, sf::Color(252, 243, 244), 0.f, true);
        drawCenteredWrappedText(title,
                                sf::FloatRect({panel.position.x + 30.f, panel.position.y + 70.f},
                                              {panel.size.x - 60.f, 42.f}),
                                26, sf::Color(252, 243, 244), true);
        drawCenteredWrappedText(message,
                                sf::FloatRect({panel.position.x + 34.f, panel.position.y + 126.f},
                                              {panel.size.x - 68.f, 68.f}),
                                18, sf::Color(247, 230, 232), false);

        drawButton(buttonRect, buttonLabel, sf::Color(220, 109, 99), sf::Color::White);
        display();

        while (const std::optional ev = window.pollEvent()) {
            if (ev->is<sf::Event::Closed>()) {
                window.close();
                return;
            }
            if (const auto* keyPressed = ev->getIf<sf::Event::KeyPressed>()) {
                if (keyPressed->code == sf::Keyboard::Key::Enter ||
                    keyPressed->code == sf::Keyboard::Key::Space ||
                    keyPressed->code == sf::Keyboard::Key::Escape) {
                    return;
                }
            }
            if (const auto* mousePressed = ev->getIf<sf::Event::MouseButtonPressed>()) {
                if (mousePressed->button != sf::Mouse::Button::Left) continue;
                const sf::Vector2f click = mapEventPosition(window, mousePressed->position);
                if (buttonRect.contains(click)) return;
            }
        }
    }
}

int UIManager::showCarbonCreditSpendDialog(const std::string& playerName,
                                           const std::string& purchaseName,
                                           int baseCost,
                                           int playerCash,
                                           int availableCredits,
                                           int maxCreditsUsable,
                                           const Property* propertyContext)
{
    const sf::FloatRect panel({110.f, 118.f}, {500.f, 392.f});
    const sf::FloatRect minusRect({panel.position.x + 72.f, panel.position.y + 226.f}, {64.f, 42.f});
    const sf::FloatRect plusRect({panel.position.x + panel.size.x - 136.f, panel.position.y + 226.f}, {64.f, 42.f});
    const sf::FloatRect confirmRect({panel.position.x + 150.f, panel.position.y + panel.size.y - 60.f}, {200.f, 44.f});
    int selectedCredits = 0;
    maxCreditsUsable = std::max(0, maxCreditsUsable);

    while (window.isOpen()) {
        selectedCredits = std::clamp(selectedCredits, 0, maxCreditsUsable);
        const int discount = selectedCredits * 10;
        const int finalCost = std::max(0, baseCost - discount);
        const int cashAfterPurchase = playerCash - finalCost;

        drawCachedBoardFrame();
        drawRect(0.f, 0.f, static_cast<float>(WINDOW_W), static_cast<float>(WINDOW_H),
                 sf::Color(4, 8, 16, 170), sf::Color(0, 0, 0, 0), 0.f);
        drawRect(panel.position.x, panel.position.y, panel.size.x, panel.size.y,
                 sf::Color(46, 78, 68, 246), sf::Color(224, 238, 226), 2.f);
        drawRect(panel.position.x, panel.position.y, panel.size.x, 44.f,
                 sf::Color(32, 95, 72, 250), sf::Color(0, 0, 0, 0), 0.f);
        drawText("Turn: " + playerName, panel.position.x + 18.f, panel.position.y + 10.f,
                 20, sf::Color(244, 250, 245), 0.f, true);

        drawCenteredWrappedText("Spend Carbon Credits?",
                                sf::FloatRect({panel.position.x + 34.f, panel.position.y + 62.f}, {panel.size.x - 68.f, 38.f}),
                                26, sf::Color(242, 248, 244), true);
        drawCenteredWrappedText(purchaseName,
                                sf::FloatRect({panel.position.x + 36.f, panel.position.y + 100.f}, {panel.size.x - 72.f, 34.f}),
                                18, propertyMenuAccentColor(propertyContext), true);

        std::ostringstream summary;
        summary << "Base Cost: " << baseCost << " GF    Cash: " << playerCash << " GF";
        drawCenteredWrappedText(summary.str(),
                                sf::FloatRect({panel.position.x + 40.f, panel.position.y + 140.f}, {panel.size.x - 80.f, 28.f}),
                                18, sf::Color(229, 236, 231), false);

        std::ostringstream available;
        available << "Available Credits: " << availableCredits << "   (up to " << maxCreditsUsable << " usable)";
        drawCenteredWrappedText(available.str(),
                                sf::FloatRect({panel.position.x + 34.f, panel.position.y + 170.f}, {panel.size.x - 68.f, 24.f}),
                                15, sf::Color(208, 225, 214), false);

        drawButton(minusRect, "-", sf::Color(52, 86, 76), sf::Color::White);
        drawButton(plusRect, "+", sf::Color(52, 86, 76), sf::Color::White);
        drawRect(panel.position.x + 158.f, panel.position.y + 214.f, 184.f, 64.f,
                 sf::Color(234, 240, 235), sf::Color(64, 102, 89), 1.2f);
        drawCenteredWrappedText(std::to_string(selectedCredits) + " credits",
                                sf::FloatRect({panel.position.x + 166.f, panel.position.y + 220.f}, {168.f, 22.f}),
                                18, sf::Color(46, 74, 64), true);
        drawCenteredWrappedText("-" + std::to_string(discount) + " GF   ->   " + std::to_string(finalCost) + " GF",
                                sf::FloatRect({panel.position.x + 166.f, panel.position.y + 246.f}, {168.f, 20.f}),
                                13, cashAfterPurchase >= 0 ? sf::Color(54, 96, 72) : sf::Color(164, 60, 60), true);

        drawCenteredWrappedText("Cash after purchase: " + std::to_string(cashAfterPurchase) + " GF",
                                sf::FloatRect({panel.position.x + 52.f, panel.position.y + 304.f}, {panel.size.x - 104.f, 22.f}),
                                15, cashAfterPurchase >= 0 ? sf::Color(220, 238, 226) : sf::Color(255, 202, 202), true);

        drawButton(confirmRect, "Continue", sf::Color(230, 238, 232), sf::Color(41, 84, 63));
        display();

        while (const std::optional ev = window.pollEvent()) {
            if (ev->is<sf::Event::Closed>()) {
                window.close();
                return selectedCredits;
            }
            if (const auto* keyPressed = ev->getIf<sf::Event::KeyPressed>()) {
                if (keyPressed->code == sf::Keyboard::Key::Left && selectedCredits > 0) {
                    --selectedCredits;
                } else if (keyPressed->code == sf::Keyboard::Key::Right && selectedCredits < maxCreditsUsable) {
                    ++selectedCredits;
                } else if (keyPressed->code == sf::Keyboard::Key::Enter ||
                           keyPressed->code == sf::Keyboard::Key::Space ||
                           keyPressed->code == sf::Keyboard::Key::Escape) {
                    return selectedCredits;
                }
            }
            if (const auto* mousePressed = ev->getIf<sf::Event::MouseButtonPressed>()) {
                if (mousePressed->button != sf::Mouse::Button::Left) continue;
                const sf::Vector2f click = mapEventPosition(window, mousePressed->position);
                if (minusRect.contains(click) && selectedCredits > 0) {
                    --selectedCredits;
                } else if (plusRect.contains(click) && selectedCredits < maxCreditsUsable) {
                    ++selectedCredits;
                } else if (confirmRect.contains(click)) {
                    return selectedCredits;
                }
            }
        }
    }

    return selectedCredits;
}

DialogResult UIManager::showPropertyPurchaseDialog(const std::string& playerName,
                                                   const Property& prop,
                                                   int playerCash,
                                                   int playerCredits)
{
    const sf::FloatRect panel({110.f, 130.f}, {500.f, 430.f});
    const sf::FloatRect yesRect({panel.position.x + 44.f, panel.position.y + panel.size.y - 86.f}, {170.f, 54.f});
    const sf::FloatRect noRect({panel.position.x + panel.size.x - 214.f, panel.position.y + panel.size.y - 86.f}, {170.f, 54.f});
    const int availableBuyingPower = playerCash + (playerCredits * 10);
    const bool canAfford = availableBuyingPower >= prop.getCost();
    const int shortfall = std::max(0, prop.getCost() - availableBuyingPower);

    while (window.isOpen()) {
        drawCachedBoardFrame();
        drawRect(0.f, 0.f, static_cast<float>(WINDOW_W), static_cast<float>(WINDOW_H),
                 sf::Color(4, 8, 16, 170), sf::Color(0, 0, 0, 0), 0.f);
        drawRect(panel.position.x, panel.position.y, panel.size.x, panel.size.y,
                 sf::Color(54, 79, 138, 245), sf::Color(224, 231, 244), 2.f);
        drawRect(panel.position.x, panel.position.y, panel.size.x, 44.f,
                 sf::Color(38, 60, 111, 250), sf::Color(0, 0, 0, 0), 0.f);
        drawText("Turn: " + playerName, panel.position.x + 18.f, panel.position.y + 10.f,
                 20, sf::Color(240, 244, 250), 0.f, true);
        drawCenteredWrappedText(prop.getName(),
                                sf::FloatRect({panel.position.x + 50.f, panel.position.y + 70.f}, {400.f, 42.f}),
                                24, propertyMenuAccentColor(&prop), true);
        drawCenteredWrappedText("Would you like to buy this property?",
                                sf::FloatRect({panel.position.x + 36.f, panel.position.y + 138.f}, {428.f, 70.f}),
                                26, sf::Color(237, 241, 248), true);

        std::ostringstream finance;
        finance << "Cost: " << prop.getCost() << " GF    Cash: " << playerCash << " GF";
        drawCenteredWrappedText(finance.str(),
                                sf::FloatRect({panel.position.x + 48.f, panel.position.y + 236.f}, {404.f, 34.f}),
                                19, sf::Color(231, 235, 244), false);

        std::ostringstream credits;
        credits << "Carbon Credits: " << playerCredits << "   (1 credit = 10 GF discount)";
        drawCenteredWrappedText(credits.str(),
                                sf::FloatRect({panel.position.x + 36.f, panel.position.y + 266.f}, {428.f, 30.f}),
                                14, sf::Color(214, 223, 239), false);

        std::ostringstream emissions;
        emissions << "Emissions: " << (prop.getEmissionsDelta() >= 0 ? "+" : "") << prop.getEmissionsDelta() << " CO2e";
        drawCenteredWrappedText(emissions.str(),
                                sf::FloatRect({panel.position.x + 48.f, panel.position.y + 296.f}, {404.f, 32.f}),
                                17, sf::Color(207, 218, 239), false);

        if (!canAfford) {
            drawCenteredWrappedText("Buy unavailable: you need " + std::to_string(shortfall) +
                                    " more GF worth of funds.",
                                    sf::FloatRect({panel.position.x + 44.f, panel.position.y + 308.f}, {412.f, 34.f}),
                                    15, sf::Color(214, 188, 191), true);
        }

        const sf::Color buyFill = canAfford ? sf::Color(240, 240, 240) : sf::Color(110, 118, 124);
        const sf::Color buyText = canAfford ? sf::Color(56, 82, 144) : sf::Color(192, 199, 205);
        drawButton(yesRect, "Yes", buyFill, buyText);
        drawButton(noRect, "No", sf::Color(240, 240, 240), sf::Color(56, 82, 144));
        display();

        while (const std::optional ev = window.pollEvent()) {
            if (ev->is<sf::Event::Closed>()) {
                window.close();
                return DialogResult::CANCEL;
            }
            if (const auto* mousePressed = ev->getIf<sf::Event::MouseButtonPressed>()) {
                if (mousePressed->button != sf::Mouse::Button::Left) continue;
                const sf::Vector2f click = mapEventPosition(window, mousePressed->position);
                if (canAfford && yesRect.contains(click)) return DialogResult::BUY;
                if (noRect.contains(click)) return DialogResult::CANCEL;
            }
        }
    }

    return DialogResult::CANCEL;
}

bool UIManager::showEnhancementPurchaseDialog(const std::string& playerName,
                                              const Property& prop,
                                              int playerCash,
                                              int playerCredits)
{
    const int enhancementCost = prop.getEnhancementCost();
    if (enhancementCost <= 0) return false;

    const sf::FloatRect panel({110.f, 130.f}, {500.f, 400.f});
    const sf::FloatRect yesRect({panel.position.x + 44.f, panel.position.y + panel.size.y - 86.f}, {170.f, 54.f});
    const sf::FloatRect noRect({panel.position.x + panel.size.x - 214.f, panel.position.y + panel.size.y - 86.f}, {170.f, 54.f});
    const int availableBuyingPower = playerCash + (playerCredits * 10);
    const bool canAfford = availableBuyingPower >= enhancementCost;
    const int shortfall = std::max(0, enhancementCost - availableBuyingPower);

    while (window.isOpen()) {
        drawCachedBoardFrame();
        drawRect(0.f, 0.f, static_cast<float>(WINDOW_W), static_cast<float>(WINDOW_H),
                 sf::Color(4, 8, 16, 170), sf::Color(0, 0, 0, 0), 0.f);
        drawRect(panel.position.x, panel.position.y, panel.size.x, panel.size.y,
                 sf::Color(54, 79, 138, 245), sf::Color(224, 231, 244), 2.f);
        drawRect(panel.position.x, panel.position.y, panel.size.x, 44.f,
                 sf::Color(38, 60, 111, 250), sf::Color(0, 0, 0, 0), 0.f);
        drawText("Turn: " + playerName, panel.position.x + 18.f, panel.position.y + 10.f,
                 20, sf::Color(240, 244, 250), 0.f, true);
        drawCenteredWrappedText(prop.getName(),
                                sf::FloatRect({panel.position.x + 40.f, panel.position.y + 58.f}, {420.f, 28.f}),
                                20, propertyMenuAccentColor(&prop), true);

        const bool firstEnhancement = (prop.getCurrentEnhancements() == 0);
        drawCenteredWrappedText(firstEnhancement ? "Build an enhancement for this property?"
                                                 : "Build another enhancement?",
                                sf::FloatRect({panel.position.x + 36.f, panel.position.y + 92.f}, {428.f, 70.f}),
                                25, sf::Color(235, 240, 248), true);
        drawCenteredWrappedText("This increases impact rent and project value.",
                                sf::FloatRect({panel.position.x + 44.f, panel.position.y + 152.f}, {412.f, 42.f}),
                                18, sf::Color(207, 218, 239), false);

        std::ostringstream price;
        price << "Price -> " << enhancementCost << " GF";
        drawCenteredWrappedText(price.str(),
                                sf::FloatRect({panel.position.x + 54.f, panel.position.y + 208.f}, {392.f, 38.f}),
                                24, sf::Color(233, 236, 242), true);

        std::ostringstream status;
        status << "Enhancements: " << prop.getCurrentEnhancements() << "/4"
               << "  |  Cash: " << playerCash << " GF";
        drawCenteredWrappedText(status.str(),
                                sf::FloatRect({panel.position.x + 38.f, panel.position.y + 244.f}, {424.f, 42.f}),
                                15, sf::Color(208, 222, 246), true);
        drawCenteredWrappedText("Carbon Credits: " + std::to_string(playerCredits) + "   (1 credit = 10 GF discount)",
                                sf::FloatRect({panel.position.x + 38.f, panel.position.y + 284.f}, {424.f, 28.f}),
                                13, sf::Color(208, 222, 246), false);

        if (!canAfford) {
            drawCenteredWrappedText("Build unavailable: you need " + std::to_string(shortfall) +
                                    " more GF worth of funds.",
                                    sf::FloatRect({panel.position.x + 40.f, panel.position.y + 316.f}, {420.f, 24.f}),
                                    14, sf::Color(214, 188, 191), true);
        }

        const sf::Color buyFill = canAfford ? sf::Color(240, 240, 240) : sf::Color(110, 118, 124);
        const sf::Color buyText = canAfford ? sf::Color(56, 82, 144) : sf::Color(192, 199, 205);
        drawButton(yesRect, "Yes", buyFill, buyText);
        drawButton(noRect, "No", sf::Color(240, 240, 240), sf::Color(56, 82, 144));
        display();

        while (const std::optional ev = window.pollEvent()) {
            if (ev->is<sf::Event::Closed>()) {
                window.close();
                return false;
            }
            if (const auto* mousePressed = ev->getIf<sf::Event::MouseButtonPressed>()) {
                if (mousePressed->button != sf::Mouse::Button::Left) continue;
                const sf::Vector2f click = mapEventPosition(window, mousePressed->position);
                if (canAfford && yesRect.contains(click)) return true;
                if (noRect.contains(click)) return false;
            }
        }
    }

    return false;
}

int UIManager::showDebtSaleDialog(const std::string& playerName,
                                  const Player& debtor,
                                  int amountOwed,
                                  const std::vector<Property*>& sellableProperties)
{
    if (sellableProperties.empty()) return -1;

    const sf::FloatRect panel({88.f, 72.f}, {544.f, 576.f});
    const sf::FloatRect listBounds({120.f, 242.f}, {472.f, 280.f});
    const sf::FloatRect cancelRect({108.f, 582.f}, {220.f, 46.f});
    constexpr float rowHeight = 46.f;
    constexpr float gap = 8.f;
    const int visibleRows = std::max(1, static_cast<int>((listBounds.size.y + gap) / (rowHeight + gap)));
    int scrollOffset = 0;
    bool draggingThumb = false;
    float thumbGrabOffset = 0.f;

    while (window.isOpen()) {
        const int totalRows = static_cast<int>(sellableProperties.size());
        const int maxScrollOffset = std::max(0, totalRows - visibleRows);
        scrollOffset = std::clamp(scrollOffset, 0, maxScrollOffset);

        const sf::FloatRect trackRect({panel.position.x + panel.size.x - 24.f, listBounds.position.y}, {10.f, listBounds.size.y});
        sf::FloatRect thumbRect = trackRect;
        if (maxScrollOffset > 0) {
            const float thumbHeight = std::max(48.f, listBounds.size.y * (static_cast<float>(visibleRows) / static_cast<float>(totalRows)));
            const float travel = listBounds.size.y - thumbHeight;
            const float ratio = static_cast<float>(scrollOffset) / static_cast<float>(maxScrollOffset);
            thumbRect = sf::FloatRect({trackRect.position.x, trackRect.position.y + travel * ratio}, {trackRect.size.x, thumbHeight});
        }

        drawCachedBoardFrame();
        drawRect(0.f, 0.f, static_cast<float>(WINDOW_W), static_cast<float>(WINDOW_H),
                 sf::Color(4, 8, 16, 170), sf::Color(0, 0, 0, 0), 0.f);
        drawRect(panel.position.x, panel.position.y, panel.size.x, panel.size.y,
                 sf::Color(42, 70, 126, 246), sf::Color(224, 231, 244), 2.f);
        drawRect(panel.position.x, panel.position.y, panel.size.x, 44.f,
                 sf::Color(38, 60, 111, 250), sf::Color(0, 0, 0, 0), 0.f);
        drawText("Turn: " + playerName, 106.f, 82.f, 20, sf::Color(240, 244, 250), 0.f, true);
        drawText("Insufficient GF to pay impact rent", 136.f, 132.f, 28, sf::Color(233, 239, 252), 0.f, true);

        std::ostringstream header;
        header << "Amount Owed: " << amountOwed << " GF    Current Cash: " << debtor.getCash() << " GF";
        drawText(header.str(), 118.f, 178.f, 18, sf::Color(210, 223, 246), 0.f, true);

        drawText("Select one property to sell (50% of value + 50% enhancement value)", 95.f, 208.f, 17,
                 sf::Color(195, 212, 239), 0.f, true);

        std::vector<sf::FloatRect> saleRects;
        std::vector<int> visibleIndices;
        saleRects.reserve(static_cast<std::size_t>(visibleRows));
        visibleIndices.reserve(static_cast<std::size_t>(visibleRows));
        float y = listBounds.position.y;
        for (int slot = 0; slot < visibleRows; ++slot) {
            const int propertyIndex = scrollOffset + slot;
            if (propertyIndex >= totalRows) break;

            const Property* prop = sellableProperties[static_cast<std::size_t>(propertyIndex)];
            if (!prop) continue;
            const int resaleValue = (prop->getCost() / 2) +
                                    (prop->getCurrentEnhancements() * prop->getEnhancementCost()) / 2;
            sf::FloatRect rowRect({listBounds.position.x, y}, {listBounds.size.x, rowHeight});
            saleRects.push_back(rowRect);
            visibleIndices.push_back(propertyIndex);
            drawRect(rowRect.position.x, rowRect.position.y, rowRect.size.x, rowRect.size.y,
                     sf::Color(232, 236, 245), sf::Color(60, 86, 142), 1.2f);
            drawRect(rowRect.position.x + 6.f, rowRect.position.y + 6.f, 6.f, rowRect.size.y - 12.f,
                     propertyMenuAccentColor(prop), sf::Color(0, 0, 0, 0), 0.f);

            drawText(std::to_string(propertyIndex + 1) + ". " + prop->getName(),
                     rowRect.position.x + 18.f, y + 6.f, 15, propertyMenuAccentColor(prop), 0.f, true);
            std::ostringstream details;
            details << "Enh: " << prop->getCurrentEnhancements()
                    << "   |   Sell for " << resaleValue << " GF";
            drawText(details.str(), rowRect.position.x + 18.f, y + 24.f, 12, sf::Color(46, 67, 118), 0.f, false);
            y += rowHeight + gap;
        }

        if (maxScrollOffset > 0) {
            drawRect(trackRect.position.x, trackRect.position.y, trackRect.size.x, trackRect.size.y,
                     sf::Color(222, 228, 239), sf::Color(60, 86, 142), 1.f);
            drawRect(thumbRect.position.x, thumbRect.position.y, thumbRect.size.x, thumbRect.size.y,
                     sf::Color(92, 121, 182), sf::Color(34, 54, 95), 1.f);
        }

        drawButton(cancelRect, "Declare Defeat", sf::Color(175, 76, 70), sf::Color::White);
        display();

        while (const std::optional ev = window.pollEvent()) {
            if (ev->is<sf::Event::Closed>()) {
                window.close();
                return -1;
            }
            if (const auto* wheelScrolled = ev->getIf<sf::Event::MouseWheelScrolled>()) {
                const sf::Vector2f mouse = mapEventPosition(window, wheelScrolled->position);
                if (maxScrollOffset > 0 && (listBounds.contains(mouse) || trackRect.contains(mouse))) {
                    scrollOffset = std::clamp(scrollOffset - static_cast<int>(std::round(wheelScrolled->delta)),
                                              0, maxScrollOffset);
                }
            }
            if (const auto* mousePressed = ev->getIf<sf::Event::MouseButtonPressed>()) {
                if (mousePressed->button != sf::Mouse::Button::Left) continue;
                const sf::Vector2f click = mapEventPosition(window, mousePressed->position);
                if (maxScrollOffset > 0 && thumbRect.contains(click)) {
                    draggingThumb = true;
                    thumbGrabOffset = click.y - thumbRect.position.y;
                }
                if (cancelRect.contains(click)) return -1;
                for (std::size_t i = 0; i < saleRects.size(); ++i) {
                    if (saleRects[i].contains(click)) return visibleIndices[i];
                }
            }
            if (const auto* mouseMoved = ev->getIf<sf::Event::MouseMoved>()) {
                if (!draggingThumb || maxScrollOffset <= 0) continue;
                const float thumbHeight = thumbRect.size.y;
                const float travel = listBounds.size.y - thumbHeight;
                if (travel <= 0.f) continue;

                const sf::Vector2f mapped = mapEventPosition(window, mouseMoved->position);
                const float thumbTop = std::clamp(mapped.y - thumbGrabOffset,
                                                  trackRect.position.y,
                                                  trackRect.position.y + travel);
                const float ratio = (thumbTop - trackRect.position.y) / travel;
                scrollOffset = static_cast<int>(std::round(ratio * static_cast<float>(maxScrollOffset)));
            }
            if (const auto* mouseReleased = ev->getIf<sf::Event::MouseButtonReleased>()) {
                if (mouseReleased->button != sf::Mouse::Button::Left) continue;
                draggingThumb = false;
            }
        }
    }

    return -1;
}

int UIManager::showPropertySelectionDialog(const std::string& playerName,
                                           const std::string& title,
                                           const std::string& subtitle,
                                           const std::vector<Property*>& properties,
                                           bool showRestoreCost)
{
    if (properties.empty()) return -1;

    const sf::FloatRect panel({78.f, 72.f}, {564.f, 576.f});
    const sf::FloatRect cancelRect({panel.position.x + 164.f, panel.position.y + panel.size.y - 62.f}, {236.f, 42.f});
    const float listTop = panel.position.y + 152.f;
    const sf::FloatRect listBounds({panel.position.x + 28.f, listTop}, {panel.size.x - 76.f, 340.f});
    constexpr float rowHeight = 44.f;
    constexpr float gap = 8.f;
    const int visibleRows = std::max(1, static_cast<int>((listBounds.size.y + gap) / (rowHeight + gap)));
    int scrollOffset = 0;
    bool draggingThumb = false;
    float thumbGrabOffset = 0.f;

    while (window.isOpen()) {
        const int totalRows = static_cast<int>(properties.size());
        const int maxScrollOffset = std::max(0, totalRows - visibleRows);
        scrollOffset = std::clamp(scrollOffset, 0, maxScrollOffset);

        const sf::FloatRect trackRect({panel.position.x + panel.size.x - 24.f, listBounds.position.y}, {10.f, listBounds.size.y});
        sf::FloatRect thumbRect = trackRect;
        if (maxScrollOffset > 0) {
            const float thumbHeight = std::max(48.f, listBounds.size.y * (static_cast<float>(visibleRows) / static_cast<float>(totalRows)));
            const float travel = listBounds.size.y - thumbHeight;
            const float ratio = static_cast<float>(scrollOffset) / static_cast<float>(maxScrollOffset);
            thumbRect = sf::FloatRect({trackRect.position.x, trackRect.position.y + travel * ratio}, {trackRect.size.x, thumbHeight});
        }

        drawCachedBoardFrame();
        drawRect(0.f, 0.f, static_cast<float>(WINDOW_W), static_cast<float>(WINDOW_H),
                 sf::Color(4, 8, 16, 170), sf::Color(0, 0, 0, 0), 0.f);
        drawRect(panel.position.x, panel.position.y, panel.size.x, panel.size.y,
                 sf::Color(42, 70, 126, 246), sf::Color(224, 231, 244), 2.f);
        drawRect(panel.position.x, panel.position.y, panel.size.x, 44.f,
                 sf::Color(38, 60, 111, 250), sf::Color(0, 0, 0, 0), 0.f);
        drawText("Turn: " + playerName, panel.position.x + 18.f, panel.position.y + 10.f,
                 20, sf::Color(240, 244, 250), 0.f, true);
        drawCenteredWrappedText(title,
                                sf::FloatRect({panel.position.x + 32.f, panel.position.y + 58.f}, {panel.size.x - 64.f, 40.f}),
                                26, sf::Color(236, 240, 248), true);
        drawCenteredWrappedText(subtitle,
                                sf::FloatRect({panel.position.x + 26.f, panel.position.y + 102.f}, {panel.size.x - 52.f, 42.f}),
                                17, sf::Color(206, 221, 246), false);

        std::vector<sf::FloatRect> rowRects;
        std::vector<int> visibleIndices;
        rowRects.reserve(static_cast<std::size_t>(visibleRows));
        visibleIndices.reserve(static_cast<std::size_t>(visibleRows));
        float y = listBounds.position.y;
        for (int slot = 0; slot < visibleRows; ++slot) {
            const int propertyIndex = scrollOffset + slot;
            if (propertyIndex >= totalRows) break;

            const Property* property = properties[static_cast<std::size_t>(propertyIndex)];
            if (!property) continue;

            sf::FloatRect rowRect({listBounds.position.x, y}, {listBounds.size.x, rowHeight});
            rowRects.push_back(rowRect);
            visibleIndices.push_back(propertyIndex);
            drawRect(rowRect.position.x, rowRect.position.y, rowRect.size.x, rowRect.size.y,
                     sf::Color(233, 238, 246), sf::Color(59, 86, 143), 1.2f);
            drawRect(rowRect.position.x + 6.f, rowRect.position.y + 6.f, 6.f, rowRect.size.y - 12.f,
                     propertyMenuAccentColor(property), sf::Color(0, 0, 0, 0), 0.f);
            drawText(std::to_string(propertyIndex + 1) + ". " + property->getName(),
                     rowRect.position.x + 20.f, rowRect.position.y + 5.f, 14,
                     propertyMenuAccentColor(property), 0.f, true);
            std::ostringstream details;
            if (showRestoreCost) {
                details << "Restore: " << static_cast<int>(std::lround(property->getCost() * 0.55)) << " GF";
            } else {
                details << "Cost: " << property->getCost() << " GF";
            }
            drawText(details.str(), rowRect.position.x + 20.f, rowRect.position.y + 24.f,
                     12, sf::Color(46, 67, 118), 0.f, false);
            y += rowHeight + gap;
        }

        if (maxScrollOffset > 0) {
            drawRect(trackRect.position.x, trackRect.position.y, trackRect.size.x, trackRect.size.y,
                     sf::Color(222, 228, 239), sf::Color(60, 86, 142), 1.f);
            drawRect(thumbRect.position.x, thumbRect.position.y, thumbRect.size.x, thumbRect.size.y,
                     sf::Color(92, 121, 182), sf::Color(34, 54, 95), 1.f);
        }

        drawButton(cancelRect, "Cancel", sf::Color(175, 76, 70), sf::Color::White);
        display();

        while (const std::optional ev = window.pollEvent()) {
            if (ev->is<sf::Event::Closed>()) {
                window.close();
                return -1;
            }
            if (const auto* wheelScrolled = ev->getIf<sf::Event::MouseWheelScrolled>()) {
                const sf::Vector2f mouse = mapEventPosition(window, wheelScrolled->position);
                if (maxScrollOffset > 0 && (listBounds.contains(mouse) || trackRect.contains(mouse))) {
                    scrollOffset = std::clamp(scrollOffset - static_cast<int>(std::round(wheelScrolled->delta)),
                                              0, maxScrollOffset);
                }
            }
            if (const auto* mousePressed = ev->getIf<sf::Event::MouseButtonPressed>()) {
                if (mousePressed->button != sf::Mouse::Button::Left) continue;
                const sf::Vector2f click = mapEventPosition(window, mousePressed->position);
                if (maxScrollOffset > 0 && thumbRect.contains(click)) {
                    draggingThumb = true;
                    thumbGrabOffset = click.y - thumbRect.position.y;
                }
                if (cancelRect.contains(click)) return -1;
                for (std::size_t i = 0; i < rowRects.size(); ++i) {
                    if (rowRects[i].contains(click)) return visibleIndices[i];
                }
            }
            if (const auto* mouseMoved = ev->getIf<sf::Event::MouseMoved>()) {
                if (!draggingThumb || maxScrollOffset <= 0) continue;
                const float thumbHeight = thumbRect.size.y;
                const float travel = listBounds.size.y - thumbHeight;
                if (travel <= 0.f) continue;

                const sf::Vector2f mapped = mapEventPosition(window, mouseMoved->position);
                const float thumbTop = std::clamp(mapped.y - thumbGrabOffset,
                                                  trackRect.position.y,
                                                  trackRect.position.y + travel);
                const float ratio = (thumbTop - trackRect.position.y) / travel;
                scrollOffset = static_cast<int>(std::round(ratio * static_cast<float>(maxScrollOffset)));
            }

            if (const auto* mouseReleased = ev->getIf<sf::Event::MouseButtonReleased>()) {
                if (mouseReleased->button != sf::Mouse::Button::Left) continue;
                draggingThumb = false;
            }
        }
    }

    return -1;
}

bool UIManager::showTradeDialog(const std::vector<Player>& players,
                                int activePlayerIndex,
                                TradeProposal& proposal)
{
    if (activePlayerIndex < 0 || activePlayerIndex >= static_cast<int>(players.size())) return false;

    std::vector<int> partnerOptions;
    for (int i = 0; i < static_cast<int>(players.size()); ++i) {
        if (i == activePlayerIndex || players[i].getBankruptcy()) continue;
        partnerOptions.push_back(i);
    }

    if (partnerOptions.empty()) {
        const sf::FloatRect panel({250.f, 220.f}, {420.f, 180.f});
        const sf::FloatRect closeRect({panel.position.x + 128.f, panel.position.y + 118.f}, {164.f, 40.f});
        while (window.isOpen()) {
            drawCachedBoardFrame();
            drawRect(0.f, 0.f, static_cast<float>(WINDOW_W), static_cast<float>(WINDOW_H),
                     sf::Color(4, 8, 16, 170), sf::Color(0, 0, 0, 0), 0.f);
            drawRect(panel.position.x, panel.position.y, panel.size.x, panel.size.y,
                     sf::Color(42, 70, 126, 246), sf::Color(224, 231, 244), 2.f);
            drawCenteredWrappedText("No trade partners are available right now.",
                                    sf::FloatRect({panel.position.x + 24.f, panel.position.y + 34.f}, {panel.size.x - 48.f, 52.f}),
                                    24, sf::Color(236, 240, 248), true);
            drawCenteredWrappedText("Only active, non-bankrupt opponents can trade.",
                                    sf::FloatRect({panel.position.x + 28.f, panel.position.y + 88.f}, {panel.size.x - 56.f, 28.f}),
                                    16, sf::Color(206, 221, 246), false);
            drawButton(closeRect, "Close", sf::Color(57, 84, 142), sf::Color::White);
            display();

            while (const std::optional ev = window.pollEvent()) {
                if (ev->is<sf::Event::Closed>()) {
                    window.close();
                    return false;
                }
                if (const auto* mousePressed = ev->getIf<sf::Event::MouseButtonPressed>()) {
                    if (mousePressed->button != sf::Mouse::Button::Left) continue;
                    const sf::Vector2f click = mapEventPosition(window, mousePressed->position);
                    if (closeRect.contains(click)) return false;
                }
            }
        }
        return false;
    }

    TradeProposal working = proposal;
    int partnerCursor = 0;
    auto matchIt = std::find(partnerOptions.begin(), partnerOptions.end(), proposal.partnerIndex);
    if (matchIt != partnerOptions.end()) {
        partnerCursor = static_cast<int>(std::distance(partnerOptions.begin(), matchIt));
    }

    auto buildTradeableIndices = [](const Player& player) {
        std::vector<int> indices;
        const auto& owned = player.getOwnedPropertyPointers();
        for (int i = 0; i < static_cast<int>(owned.size()); ++i) {
            Property* property = owned[static_cast<std::size_t>(i)];
            if (!property || property->getIsMortgaged()) continue;
            indices.push_back(i);
        }
        return indices;
    };

    auto containsIndex = [](const std::vector<int>& values, int target) {
        return std::find(values.begin(), values.end(), target) != values.end();
    };

    auto summarizeTradeSide = [&](const Player& player, int propertyIndex, int gf, int credits) {
        std::vector<std::string> parts;
        const auto& owned = player.getOwnedPropertyPointers();
        if (propertyIndex >= 0 && propertyIndex < static_cast<int>(owned.size()) && owned[static_cast<std::size_t>(propertyIndex)]) {
            parts.push_back(owned[static_cast<std::size_t>(propertyIndex)]->getName());
        }
        if (gf > 0) parts.push_back(std::to_string(gf) + " GF");
        if (credits > 0) parts.push_back(std::to_string(credits) + " carbon credits");

        if (parts.empty()) return std::string("nothing");

        std::string combined;
        for (std::size_t i = 0; i < parts.size(); ++i) {
            if (!combined.empty()) combined += (i + 1 == parts.size()) ? " and " : ", ";
            combined += parts[i];
        }
        return combined;
    };

    auto syncSelections = [&]() {
        if (partnerCursor < 0) partnerCursor = 0;
        if (partnerCursor >= static_cast<int>(partnerOptions.size())) partnerCursor = static_cast<int>(partnerOptions.size()) - 1;
        working.partnerIndex = partnerOptions[static_cast<std::size_t>(partnerCursor)];

        const auto activeProperties = buildTradeableIndices(players[activePlayerIndex]);
        const auto partnerProperties = buildTradeableIndices(players[working.partnerIndex]);
        if (!containsIndex(activeProperties, working.givePropertyIndex)) working.givePropertyIndex = -1;
        if (!containsIndex(partnerProperties, working.receivePropertyIndex)) working.receivePropertyIndex = -1;

        working.gfFromActive = std::clamp(working.gfFromActive, 0, players[activePlayerIndex].getCash());
        working.gfFromPartner = std::clamp(working.gfFromPartner, 0, players[working.partnerIndex].getCash());
        working.creditsFromActive = std::clamp(working.creditsFromActive, 0, players[activePlayerIndex].getCarbonCredits());
        working.creditsFromPartner = std::clamp(working.creditsFromPartner, 0, players[working.partnerIndex].getCarbonCredits());
    };

    syncSelections();

    auto cyclePropertyIndex = [](const std::vector<int>& indices, int currentIndex, int direction) {
        if (indices.empty()) return -1;
        if (currentIndex < 0) {
            return direction > 0 ? indices.front() : indices.back();
        }

        auto it = std::find(indices.begin(), indices.end(), currentIndex);
        if (it == indices.end()) return direction > 0 ? indices.front() : indices.back();

        int pos = static_cast<int>(std::distance(indices.begin(), it)) + direction;
        if (pos < 0) return -1;
        if (pos >= static_cast<int>(indices.size())) return -1;
        return indices[static_cast<std::size_t>(pos)];
    };

    auto confirmTrade = [&](const TradeProposal& finalized) {
        const sf::FloatRect confirmPanel({220.f, 154.f}, {480.f, 320.f});
        const sf::FloatRect acceptRect({confirmPanel.position.x + 62.f, confirmPanel.position.y + 254.f}, {150.f, 44.f});
        const sf::FloatRect rejectRect({confirmPanel.position.x + 268.f, confirmPanel.position.y + 254.f}, {150.f, 44.f});
        const Player& activePlayer = players[activePlayerIndex];
        const Player& partner = players[finalized.partnerIndex];

        auto propertyForSummary = [](const Player& player, int propertyIndex) -> const Property* {
            const auto& owned = player.getOwnedPropertyPointers();
            if (propertyIndex < 0 || propertyIndex >= static_cast<int>(owned.size())) return nullptr;
            return owned[static_cast<std::size_t>(propertyIndex)];
        };

        auto extrasSummary = [](int gf, int credits) {
            std::vector<std::string> parts;
            if (gf > 0) parts.push_back(std::to_string(gf) + " GF");
            if (credits > 0) parts.push_back(std::to_string(credits) + " carbon credits");
            if (parts.empty()) return std::string("No GF or carbon credits.");

            std::string combined;
            for (std::size_t i = 0; i < parts.size(); ++i) {
                if (!combined.empty()) combined += (i + 1 == parts.size()) ? " and " : ", ";
                combined += parts[i];
            }
            return combined;
        };

        const Property* activeProperty = propertyForSummary(activePlayer, finalized.givePropertyIndex);
        const Property* partnerProperty = propertyForSummary(partner, finalized.receivePropertyIndex);
        const std::string activeExtras = extrasSummary(finalized.gfFromActive, finalized.creditsFromActive);
        const std::string partnerExtras = extrasSummary(finalized.gfFromPartner, finalized.creditsFromPartner);

        while (window.isOpen()) {
            drawCachedBoardFrame();
            drawRect(0.f, 0.f, static_cast<float>(WINDOW_W), static_cast<float>(WINDOW_H),
                     sf::Color(4, 8, 16, 178), sf::Color(0, 0, 0, 0), 0.f);
            drawRect(confirmPanel.position.x, confirmPanel.position.y, confirmPanel.size.x, confirmPanel.size.y,
                     sf::Color(42, 70, 126, 248), sf::Color(224, 231, 244), 2.f);
            drawCenteredWrappedText(partner.getName() + ", do you accept this trade?",
                                    sf::FloatRect({confirmPanel.position.x + 26.f, confirmPanel.position.y + 24.f},
                                                  {confirmPanel.size.x - 52.f, 42.f}),
                                    24, sf::Color(236, 240, 248), true);
            drawCenteredWrappedText(activePlayer.getName() + " offers:",
                                    sf::FloatRect({confirmPanel.position.x + 28.f, confirmPanel.position.y + 80.f},
                                                  {confirmPanel.size.x - 56.f, 22.f}),
                                    16, sf::Color(214, 226, 246), true);
            drawCenteredWrappedText(activeProperty ? activeProperty->getName() : "No property",
                                    sf::FloatRect({confirmPanel.position.x + 28.f, confirmPanel.position.y + 104.f},
                                                  {confirmPanel.size.x - 56.f, 24.f}),
                                    17, propertyMenuAccentColor(activeProperty), true);
            drawCenteredWrappedText(activeExtras,
                                    sf::FloatRect({confirmPanel.position.x + 28.f, confirmPanel.position.y + 130.f},
                                                  {confirmPanel.size.x - 56.f, 24.f}),
                                    15, sf::Color(214, 226, 246), false);

            drawCenteredWrappedText(partner.getName() + " offers:",
                                    sf::FloatRect({confirmPanel.position.x + 28.f, confirmPanel.position.y + 168.f},
                                                  {confirmPanel.size.x - 56.f, 22.f}),
                                    16, sf::Color(214, 226, 246), true);
            drawCenteredWrappedText(partnerProperty ? partnerProperty->getName() : "No property",
                                    sf::FloatRect({confirmPanel.position.x + 28.f, confirmPanel.position.y + 192.f},
                                                  {confirmPanel.size.x - 56.f, 24.f}),
                                    17, propertyMenuAccentColor(partnerProperty), true);
            drawCenteredWrappedText(partnerExtras,
                                    sf::FloatRect({confirmPanel.position.x + 28.f, confirmPanel.position.y + 218.f},
                                                  {confirmPanel.size.x - 56.f, 24.f}),
                                    15, sf::Color(214, 226, 246), false);
            drawButton(acceptRect, "Accept", sf::Color(48, 120, 76), sf::Color::White);
            drawButton(rejectRect, "Decline", sf::Color(160, 76, 70), sf::Color::White);
            display();

            while (const std::optional ev = window.pollEvent()) {
                if (ev->is<sf::Event::Closed>()) {
                    window.close();
                    return false;
                }
                if (const auto* mousePressed = ev->getIf<sf::Event::MouseButtonPressed>()) {
                    if (mousePressed->button != sf::Mouse::Button::Left) continue;
                    const sf::Vector2f click = mapEventPosition(window, mousePressed->position);
                    if (acceptRect.contains(click)) return true;
                    if (rejectRect.contains(click)) return false;
                }
            }
        }

        return false;
    };

    std::string validationMessage;
    const sf::FloatRect panel({200.f, 44.f}, {600.f, 632.f});
    const sf::FloatRect cancelRect({panel.position.x + 116.f, panel.position.y + panel.size.y - 58.f}, {150.f, 42.f});
    const sf::FloatRect proposeRect({panel.position.x + 334.f, panel.position.y + panel.size.y - 58.f}, {150.f, 42.f});

    while (window.isOpen()) {
        syncSelections();

        const auto activeProperties = buildTradeableIndices(players[activePlayerIndex]);
        const auto partnerProperties = buildTradeableIndices(players[working.partnerIndex]);
        const Player& activePlayer = players[activePlayerIndex];
        const Player& partner = players[working.partnerIndex];

        auto propertyForIndex = [](const Player& player, int propertyIndex) -> const Property* {
            const auto& owned = player.getOwnedPropertyPointers();
            if (propertyIndex < 0 || propertyIndex >= static_cast<int>(owned.size()) || !owned[static_cast<std::size_t>(propertyIndex)]) {
                return nullptr;
            }
            return owned[static_cast<std::size_t>(propertyIndex)];
        };

        auto propertyLabel = [&](const Player& player, int propertyIndex) {
            const Property* property = propertyForIndex(player, propertyIndex);
            return property ? property->getName() : std::string("None");
        };

        drawCachedBoardFrame();
        drawRect(0.f, 0.f, static_cast<float>(WINDOW_W), static_cast<float>(WINDOW_H),
                 sf::Color(4, 8, 16, 175), sf::Color(0, 0, 0, 0), 0.f);
        drawRect(panel.position.x, panel.position.y, panel.size.x, panel.size.y,
                 sf::Color(42, 70, 126, 246), sf::Color(224, 231, 244), 2.f);
        drawRect(panel.position.x, panel.position.y, panel.size.x, 44.f,
                 sf::Color(38, 60, 111, 250), sf::Color(0, 0, 0, 0), 0.f);
        drawText("Turn: " + activePlayer.getName(), panel.position.x + 18.f, panel.position.y + 10.f,
                 20, sf::Color(240, 244, 250), 0.f, true);
        drawCenteredWrappedText("Create a trade offer",
                                sf::FloatRect({panel.position.x + 32.f, panel.position.y + 58.f}, {panel.size.x - 64.f, 34.f}),
                                28, sf::Color(236, 240, 248), true);
        drawCenteredWrappedText("Trade GF, carbon credits, and one unmothballed property from each side.",
                                sf::FloatRect({panel.position.x + 24.f, panel.position.y + 96.f}, {panel.size.x - 48.f, 34.f}),
                                15, sf::Color(208, 222, 246), false);

        struct RowLayout {
            sf::FloatRect valueRect;
            sf::FloatRect leftRect;
            sf::FloatRect rightRect;
        };

        constexpr float tradeRowHeight = 36.f;
        constexpr float tradeRowGap = 8.f;

        auto drawRow = [&](float y,
                           const std::string& label,
                           const std::string& value,
                           sf::Color valueColor = sf::Color(46, 67, 118),
                           sf::Color accentFill = sf::Color(0, 0, 0, 0)) {
            drawText(label, panel.position.x + 36.f, y + 9.f, 16, sf::Color(236, 240, 248), 0.f, true);
            RowLayout row{
                sf::FloatRect({panel.position.x + 238.f, y}, {240.f, tradeRowHeight}),
                sf::FloatRect({panel.position.x + 494.f, y}, {42.f, tradeRowHeight}),
                sf::FloatRect({panel.position.x + 544.f, y}, {42.f, tradeRowHeight})
            };
            drawRect(row.valueRect.position.x, row.valueRect.position.y, row.valueRect.size.x, row.valueRect.size.y,
                     sf::Color(235, 239, 246), sf::Color(60, 86, 142), 1.3f);
            if (accentFill.a > 0) {
                drawRect(row.valueRect.position.x + 6.f, row.valueRect.position.y + 6.f, 6.f, row.valueRect.size.y - 12.f,
                         accentFill, sf::Color(0, 0, 0, 0), 0.f);
            }
            drawCenteredWrappedText(value,
                                    sf::FloatRect({row.valueRect.position.x + 16.f, row.valueRect.position.y + 2.f},
                                                  {row.valueRect.size.x - 24.f, row.valueRect.size.y - 4.f}),
                                    14, valueColor, false);
            drawButton(row.leftRect, "-", sf::Color(58, 84, 142), sf::Color::White);
            drawButton(row.rightRect, "+", sf::Color(58, 84, 142), sf::Color::White);
            return row;
        };

        float rowY = panel.position.y + 144.f;
        const RowLayout partnerRow = drawRow(rowY, "Trade With", partner.getName());
        rowY += tradeRowHeight + tradeRowGap;
        const Property* giveProperty = propertyForIndex(activePlayer, working.givePropertyIndex);
        const RowLayout giveRow = drawRow(rowY, "You Give", propertyLabel(activePlayer, working.givePropertyIndex),
                                          giveProperty ? propertyMenuAccentColor(giveProperty) : sf::Color(46, 67, 118),
                                          giveProperty ? propertyMenuAccentColor(giveProperty) : sf::Color(0, 0, 0, 0));
        rowY += tradeRowHeight + tradeRowGap;
        const Property* receiveProperty = propertyForIndex(partner, working.receivePropertyIndex);
        const RowLayout receiveRow = drawRow(rowY, "You Receive", propertyLabel(partner, working.receivePropertyIndex),
                                             receiveProperty ? propertyMenuAccentColor(receiveProperty) : sf::Color(46, 67, 118),
                                             receiveProperty ? propertyMenuAccentColor(receiveProperty) : sf::Color(0, 0, 0, 0));
        rowY += tradeRowHeight + tradeRowGap;
        const RowLayout activeGfRow = drawRow(rowY, "Your GF", std::to_string(working.gfFromActive) + " GF");
        rowY += tradeRowHeight + tradeRowGap;
        const RowLayout partnerGfRow = drawRow(rowY, "Their GF", std::to_string(working.gfFromPartner) + " GF");
        rowY += tradeRowHeight + tradeRowGap;
        const RowLayout activeCreditsRow = drawRow(rowY, "Your Credits", std::to_string(working.creditsFromActive));
        rowY += tradeRowHeight + tradeRowGap;
        const RowLayout partnerCreditsRow = drawRow(rowY, "Their Credits", std::to_string(working.creditsFromPartner));

        const float infoY = partnerCreditsRow.valueRect.position.y + partnerCreditsRow.valueRect.size.y + 10.f;
        drawText("Available: " + std::to_string(activePlayer.getCash()) + " GF, " +
                 std::to_string(activePlayer.getCarbonCredits()) + " credits",
                 panel.position.x + 44.f, infoY, 13, sf::Color(202, 218, 242));
        drawText("Partner: " + std::to_string(partner.getCash()) + " GF, " +
                 std::to_string(partner.getCarbonCredits()) + " credits",
                 panel.position.x + 44.f, infoY + 20.f, 13, sf::Color(202, 218, 242));

        if (!validationMessage.empty()) {
            drawCenteredWrappedText(validationMessage,
                                    sf::FloatRect({panel.position.x + 28.f, infoY + 40.f}, {panel.size.x - 56.f, 30.f}),
                                    13, sf::Color(255, 195, 195), false);
        }

        drawButton(cancelRect, "Cancel", sf::Color(160, 76, 70), sf::Color::White);
        drawButton(proposeRect, "Propose", sf::Color(48, 120, 76), sf::Color::White);
        display();

        while (const std::optional ev = window.pollEvent()) {
            if (ev->is<sf::Event::Closed>()) {
                window.close();
                return false;
            }

            if (const auto* mousePressed = ev->getIf<sf::Event::MouseButtonPressed>()) {
                if (mousePressed->button != sf::Mouse::Button::Left) continue;
                const sf::Vector2f click = mapEventPosition(window, mousePressed->position);

                if (cancelRect.contains(click)) return false;

                if (partnerRow.leftRect.contains(click)) {
                    partnerCursor = (partnerCursor - 1 + static_cast<int>(partnerOptions.size())) % static_cast<int>(partnerOptions.size());
                    validationMessage.clear();
                    break;
                }
                if (partnerRow.rightRect.contains(click)) {
                    partnerCursor = (partnerCursor + 1) % static_cast<int>(partnerOptions.size());
                    validationMessage.clear();
                    break;
                }
                if (giveRow.leftRect.contains(click)) {
                    working.givePropertyIndex = cyclePropertyIndex(activeProperties, working.givePropertyIndex, -1);
                    validationMessage.clear();
                    break;
                }
                if (giveRow.rightRect.contains(click)) {
                    working.givePropertyIndex = cyclePropertyIndex(activeProperties, working.givePropertyIndex, 1);
                    validationMessage.clear();
                    break;
                }
                if (receiveRow.leftRect.contains(click)) {
                    working.receivePropertyIndex = cyclePropertyIndex(partnerProperties, working.receivePropertyIndex, -1);
                    validationMessage.clear();
                    break;
                }
                if (receiveRow.rightRect.contains(click)) {
                    working.receivePropertyIndex = cyclePropertyIndex(partnerProperties, working.receivePropertyIndex, 1);
                    validationMessage.clear();
                    break;
                }
                if (activeGfRow.leftRect.contains(click)) {
                    working.gfFromActive = std::max(0, working.gfFromActive - 50);
                    validationMessage.clear();
                    break;
                }
                if (activeGfRow.rightRect.contains(click)) {
                    working.gfFromActive = std::min(activePlayer.getCash(), working.gfFromActive + 50);
                    validationMessage.clear();
                    break;
                }
                if (partnerGfRow.leftRect.contains(click)) {
                    working.gfFromPartner = std::max(0, working.gfFromPartner - 50);
                    validationMessage.clear();
                    break;
                }
                if (partnerGfRow.rightRect.contains(click)) {
                    working.gfFromPartner = std::min(partner.getCash(), working.gfFromPartner + 50);
                    validationMessage.clear();
                    break;
                }
                if (activeCreditsRow.leftRect.contains(click)) {
                    working.creditsFromActive = std::max(0, working.creditsFromActive - 1);
                    validationMessage.clear();
                    break;
                }
                if (activeCreditsRow.rightRect.contains(click)) {
                    working.creditsFromActive = std::min(activePlayer.getCarbonCredits(), working.creditsFromActive + 1);
                    validationMessage.clear();
                    break;
                }
                if (partnerCreditsRow.leftRect.contains(click)) {
                    working.creditsFromPartner = std::max(0, working.creditsFromPartner - 1);
                    validationMessage.clear();
                    break;
                }
                if (partnerCreditsRow.rightRect.contains(click)) {
                    working.creditsFromPartner = std::min(partner.getCarbonCredits(), working.creditsFromPartner + 1);
                    validationMessage.clear();
                    break;
                }

                if (proposeRect.contains(click)) {
                    const bool emptyTrade =
                        working.givePropertyIndex < 0 &&
                        working.receivePropertyIndex < 0 &&
                        working.gfFromActive == 0 &&
                        working.gfFromPartner == 0 &&
                        working.creditsFromActive == 0 &&
                        working.creditsFromPartner == 0;
                    if (emptyTrade) {
                        validationMessage = "Add at least one property, GF amount, or carbon credit to the offer.";
                        break;
                    }

                    if (confirmTrade(working)) {
                        proposal = working;
                        return true;
                    }

                    validationMessage = partner.getName() + " declined the offer.";
                    break;
                }
            }
        }
    }

    return false;
}

void UIManager::showWinScreen(const std::string& w,int r)
{
    clear();
    drawRect(0,0,WINDOW_W,WINDOW_H,sf::Color(8,25,8));
    drawText("NET-ZERO ACHIEVED!",120,200,40,sf::Color(0,230,80));
    drawText(w+" wins!",160,265,28,sf::Color(200,255,200));
    std::ostringstream ss; ss<<"Completed in "<<r<<" rounds.";
    drawText(ss.str(),200,315,16,sf::Color(150,200,150));
    drawText("Close window to exit.",250,385,13,sf::Color(100,120,100));
    window.display();
}

void UIManager::showGameOverScreen(double t)
{
    clear();
    drawRect(0,0,WINDOW_W,WINDOW_H,sf::Color(20,5,5));
    drawText("GAME OVER",280,200,44,sf::Color(230,40,40));
    std::ostringstream ss;
    ss<<"Temperature: "<<std::fixed<<std::setprecision(2)<<t<<" C";
    drawText(ss.str(),180,265,20,sf::Color(220,120,80));
    drawText("Close window to exit.",260,385,13,sf::Color(120,80,80));
    window.display();
}

bool UIManager::isBuyButtonClicked(float mx,float my) const
{ return buyBtnRect.contains({mx,my}); }

void UIManager::drawButton(const sf::FloatRect& r,const std::string& label,
                             sf::Color fill,sf::Color tc)
{
    drawRect(r.position.x,r.position.y,r.size.x,r.size.y,fill,sf::Color(200,200,200),1.5f);
    if(!fontLoaded)return;
    const unsigned int dynamicSize = static_cast<unsigned int>(std::clamp(r.size.y * 0.45f, 13.f, 36.f));
    sf::Text t(font); t.setString(label); t.setCharacterSize(dynamicSize);
    t.setFillColor(tc);
    sf::FloatRect tb=t.getLocalBounds();
    t.setPosition(sf::Vector2f(r.position.x+(r.size.x-tb.size.x)/2.f-tb.position.x,
                               r.position.y+(r.size.y-tb.size.y)/2.f-tb.position.y));
    window.draw(t);
}

void UIManager::drawSprite(const sf::Texture& tex,
                             float x,float y,float w,float h)
{
    sf::Sprite s(tex);
    sf::Vector2u sz=tex.getSize();
    s.setScale(sf::Vector2f(w/static_cast<float>(sz.x), h/static_cast<float>(sz.y)));
    s.setPosition(sf::Vector2f(x,y));
    window.draw(s);
}

sf::FloatRect UIManager::getTileBounds(int i) const
{
    const float bx=BOARD_X,by=BOARD_Y,bs=BOARD_SIZE,c=CORNER,s=SIDE;
    // The board texture is rotated into the standard Monopoly orientation
    // when drawn, so the logical tile layout can use the conventional mapping.
    const int mapped = i % 40;
    if(mapped==0)         return sf::FloatRect({bx+bs-c,          by+bs-c},          {c,c});
    if(mapped>=1&&mapped<=9)   return sf::FloatRect({bx+bs-c-mapped*s,      by+bs-c},          {s,c});
    if(mapped==10)        return sf::FloatRect({bx,               by+bs-c},          {c,c});
    if(mapped>=11&&mapped<=19) return sf::FloatRect({bx,               by+bs-c-(mapped-10)*s}, {c,s});
    if(mapped==20)        return sf::FloatRect({bx,               by},               {c,c});
    if(mapped>=21&&mapped<=29) return sf::FloatRect({bx+c+(mapped-21)*s,    by},               {s,c});
    if(mapped==30)        return sf::FloatRect({bx+bs-c,          by},               {c,c});
    /* 31-39 */           return sf::FloatRect({bx+bs-c,          by+c+(mapped-31)*s},    {c,s});
}

sf::FloatRect UIManager::getColorBandBounds(int i,const sf::FloatRect& b) const
{
    const int mapped = i % 40;
    const float B=14.f;
    if(mapped>=1&&mapped<=9)   return sf::FloatRect({b.position.x,             b.position.y},              {b.size.x,B});
    if(mapped>=11&&mapped<=19) return sf::FloatRect({b.position.x+b.size.x-B,  b.position.y},              {B,b.size.y});
    if(mapped>=21&&mapped<=29) return sf::FloatRect({b.position.x,              b.position.y+b.size.y-B},   {b.size.x,B});
    if(mapped>=31&&mapped<=39) return sf::FloatRect({b.position.x,              b.position.y},              {B,b.size.y});
    return sf::FloatRect({b.position.x,b.position.y}, {0.f,0.f});
}

sf::Color UIManager::getTileBackground(TileType t) const
{
    switch(t){
        case TileType::START:       return sf::Color(180,210,160);
        case TileType::PROPERTY:    return sf::Color(180,180,160);
        case TileType::TRANSIT:     return sf::Color(160,160,160);
        case TileType::UTILITY:     return sf::Color(150,175,200);
        case TileType::TAX:         return sf::Color(200,150,150);
        case TileType::POLICY_CARD: return sf::Color(150,170,210);
        case TileType::EVENT_CARD:  return sf::Color(210,170,140);
        case TileType::VISITING:    return sf::Color(160,160,190);
        case TileType::GO_TO_SUMMIT:return sf::Color(140,160,190);
        case TileType::FREE_PARKING:return sf::Color(160,200,160);
        case TileType::SUMMIT:      return sf::Color(150,160,180);
        default:                      return sf::Color(180,180,160);
    }
}

sf::Color UIManager::getPropertyGroupColor(PropertyColor c) const
{
    switch(c){
        case PropertyColor::BLUE:      return sf::Color(30, 90, 255);
        case PropertyColor::CYAN:      return sf::Color(0,  200,210);
        case PropertyColor::MAGENTA:   return sf::Color(200,40, 200);
        case PropertyColor::ORANGE:    return sf::Color(255,140,0  );
        case PropertyColor::RED:       return sf::Color(220,20, 20 );
        case PropertyColor::YELLOW:    return sf::Color(230,210,0  );
        case PropertyColor::GREEN:     return sf::Color(20, 180,20 );
        case PropertyColor::DARK_BLUE: return sf::Color(0,  0,  160);
        default:                       return sf::Color(150,150,150);
    }
}

void UIManager::drawRect(float x,float y,float w,float h,
                          sf::Color fill,sf::Color outline,float ot)
{
    sf::RectangleShape r({w,h}); r.setPosition(sf::Vector2f(x,y)); r.setFillColor(fill);
    if(ot>0.f){r.setOutlineColor(outline);r.setOutlineThickness(ot);}
    window.draw(r);
}

void UIManager::drawText(const std::string& text,float x,float y,
                          unsigned int size,sf::Color color,
                          float rotation,bool bold)
{
    if(!fontLoaded||text.empty())return;
    sf::Text t(font); t.setString(normalizeDisplayText(text));
    t.setCharacterSize(size); t.setFillColor(color); t.setPosition(sf::Vector2f(std::round(x), std::round(y)));
    if(bold) t.setStyle(sf::Text::Bold);
    const int luminance = static_cast<int>(color.r) + static_cast<int>(color.g) + static_cast<int>(color.b);
    t.setOutlineColor(luminance > 380 ? sf::Color(8, 12, 18, 190) : sf::Color(245, 248, 252, 120));
    t.setOutlineThickness(size <= 9 ? 0.5f : 0.8f);
    if(rotation!=0.f) t.setRotation(sf::degrees(rotation));
    window.draw(t);
}

std::vector<std::string> UIManager::wrapTextToWidth(const std::string& text,
                                                    float maxWidth,
                                                    unsigned int size,
                                                    bool bold) const
{
    if (!fontLoaded || text.empty()) return {text};

    const std::string normalized = normalizeDisplayText(text);
    std::istringstream words(normalized);
    std::vector<std::string> lines;
    std::string current;
    std::string word;

    while (words >> word) {
        const std::string candidate = current.empty() ? word : current + " " + word;
        sf::Text measure(font);
        measure.setString(candidate);
        measure.setCharacterSize(size);
        if (bold) measure.setStyle(sf::Text::Bold);

        if (!current.empty() && measure.getLocalBounds().size.x > maxWidth) {
            lines.push_back(current);
            current = word;
        } else {
            current = candidate;
        }
    }

    if (!current.empty()) lines.push_back(current);
    if (lines.empty()) lines.push_back(text);
    return lines;
}

void UIManager::drawCenteredWrappedText(const std::string& text,
                                        const sf::FloatRect& bounds,
                                        unsigned int size,
                                        sf::Color color,
                                        bool bold)
{
    const auto lines = wrapTextToWidth(text, bounds.size.x, size, bold);
    const float lineHeight = static_cast<float>(size) * 1.25f;
    const float blockHeight = lineHeight * static_cast<float>(lines.size());
    float y = bounds.position.y + (bounds.size.y - blockHeight) / 2.f;

    for (const std::string& line : lines) {
        if (!fontLoaded) {
            drawText(line, bounds.position.x + 4.f, y, size, color, 0.f, bold);
            y += lineHeight;
            continue;
        }

        sf::Text measure(font);
        measure.setString(line);
        measure.setCharacterSize(size);
        measure.setFillColor(color);
        if (bold) measure.setStyle(sf::Text::Bold);
        const sf::FloatRect tb = measure.getLocalBounds();
        measure.setPosition(sf::Vector2f(std::round(bounds.position.x + (bounds.size.x - tb.size.x) / 2.f - tb.position.x),
                                         std::round(y - tb.position.y)));
        window.draw(measure);
        y += lineHeight;
    }
}

void UIManager::drawCircle(float x,float y,float r,
                             sf::Color fill,sf::Color outline,float ot)
{
    sf::CircleShape c(r); c.setOrigin(sf::Vector2f(r,r)); c.setPosition(sf::Vector2f(x,y));
    c.setFillColor(fill);
    if(ot>0.f){c.setOutlineColor(outline);c.setOutlineThickness(ot);}
    window.draw(c);
}
