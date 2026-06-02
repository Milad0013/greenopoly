# Greenopoly

Greenopoly is a local multiplayer climate-themed board game built in C++17 with SFML 3. Players race to build a strong green portfolio, manage emissions, use policy and event cards, and either outlast the table financially or reach a net-zero flagship win before global warming reaches the loss threshold.

This README is written to match the current implemented build in this repository, including recent gameplay, UI, and balance changes.

## Current Game Snapshot

- Players: `2-4` local players
- Engine: `C++17` + `SFML 3`
- Build target: `greenopoly`
- Start temperature: `1.10 C`
- Global loss threshold: `2.00 C`
- Win paths:
  - last non-bankrupt player
  - immediate net-zero flagship victory

## Core Features

- Title screen with player-count selection, custom player names, and mode selection
- Full board with properties, utilities, transit, taxes, policy cards, event cards, Summit, Free Parking, and Go To Summit
- Property buying with optional carbon-credit discounts
- Standalone `Trade`, `Enhance`, `Mothball`, and `Restore` actions
- Rent, tax, and purchase messaging in both popups and sidebar status cards
- Global warming tracker with live temperature display
- Per-player net-emissions tracking in the sidebar
- Policy and event decks with implemented gameplay effects
- Fullscreen toggle and background music support

## Requirements

- CMake `3.20+`
- C++17 compiler
- SFML 3 with:
  - Graphics
  - Window
  - System
  - Audio

## Build And Run

Run from the repository root so asset paths resolve correctly.

### macOS

```bash
brew install cmake sfml
cmake -S . -B build
cmake --build build -j
./build/greenopoly
```

### Linux

```bash
sudo apt update
sudo apt install -y cmake g++ libsfml-dev
cmake -S . -B build
cmake --build build -j
./build/greenopoly
```

### Windows (Visual Studio)

Install SFML 3 first, then point CMake at it with `CMAKE_PREFIX_PATH`.

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DCMAKE_PREFIX_PATH="C:\path\to\SFML"
cmake --build build --config Release
.\build\Release\greenopoly.exe
```

## Controls

- Mouse:
  - left click for all gameplay buttons, dialogs, and sidebar actions
  - hover at the bottom of the sidebar to reveal the action dock
- Keyboard:
  - type player names on the title screen
  - `F11` or `Alt+Enter` toggles fullscreen
- Audio:
  - use the top-right audio button to mute or unmute music

## Modes And Setup

### Normal Mode

- Starting cash: `1500 GF`
- Pass Start reward: `150 GF`
- Base board prices in this repository already include the normal-mode rebalance

### Hard Mode

- Starting cash: `1200 GF`
- Pass Start reward: `125 GF`
- Property prices are scaled to about `+40%` overall versus the original baseline

### Team Balance Note

The current build also applies a hidden extra `+15%` property-cost increase in `4-player normal` games to reduce full-board buyouts in the opening cycle. The title-screen text does not mention this, but the runtime economy does apply it.

## How A Turn Works

1. Roll the dice.
2. Move step-by-step around the board.
3. If you pass `Global Climate Fund`:
   - collect the pass-Start reward
   - convert accumulated emissions into warming changes
   - pay maintenance fees if applicable
4. Resolve the landed tile.
5. Use sidebar actions if desired and available:
   - `Trade`
   - `Enhance`
   - `Mothball`
   - `Restore`
6. End the turn and pass to the next active player.

## Board Tile Types

- `Start`: Global Climate Fund
- `Property`: Standard color-group projects
- `Transit`: Transport/logistics style income properties
- `Utility`: Utility-type income properties
- `Tax`: Income Tax and Luxury Tax
- `Policy Card`: Policies that impact economy and gameplay
- `Event Card`: Events that impact global warming and properties
- `Summit`: Jail equivalent to monopoly
- `Go To Summit`: Go to jail
- `Free Parking`: Calm tile with no effects or penalties.

The current wired board order is documented in [BOARD_LAYOUT_CURRENT.md](BOARD_LAYOUT_CURRENT.md).

## Economy Rules In The Current Build

### Buying Properties

- Landing on an unowned property opens a purchase dialog.
- If the player cannot afford it, a blocking popup explains the shortfall.
- If the player clicks `No`, the property remains unowned.
- There is no automatic auction system in the current build.

### Carbon Credits

- Carbon credits can be spent when buying a property or enhancement.
- Credit value is currently `10 GF` per credit.
- The player chooses how many credits to spend through a dedicated popup.

### Rent

- Landing on another player’s active property charges rent.
- Color-group monopolies double base rent on standard properties.
- Rent is currently multiplied by a global balance multiplier of `1.75`.
- The payer sees:
  - a clear payment message
  - a red deduction badge in the sidebar for `5` seconds

### Taxes

- `Income Tax`: `5%` of current cash, capped at `100 GF`
- `Luxury Tax`: `10 GF` per built asset
- Built assets currently mean:
  - owned properties
  - plus all enhancements on those properties
- Tax payments also show the red sidebar deduction badge

## Property Actions

### Enhance

- A property can be enhanced only if:
  - it belongs to a color group
  - its group is fully owned by the player
  - none of the group members are mothballed
  - it has fewer than `4` enhancements
- Maximum enhancements per property: `4`

### Mothball

- A property can be mothballed only if it has `0` enhancements.
- Mothballing:
  - pays back `50%` of purchase cost
  - suspends rent
  - suspends emissions
  - removes flagship eligibility while inactive

### Restore

- Restoring a mothballed property costs `55%` of the property cost.
- Restoring reactivates:
  - rent
  - emissions
  - ownership bonuses
  - flagship eligibility if requirements are met

### Trade

- Players can trade:
  - properties
  - GF
  - carbon credits

## Emissions, Warming, And Maintenance

### Net Emissions

- Each player’s net emissions are calculated from owned properties and their enhancements.
- The sidebar now shows each player’s real net-emissions total:
  - red if above `0`
  - green if below `0`
  - black if exactly `0`

### Warming Tracker

- The warming tracker starts at `1.10 C`.
- Temperature is displayed to `2` decimal places.
- Warming changes come from:
  - passing Start with accumulated emissions
  - ownership and enhancement effects
  - policy and event cards

### Maintenance

- Passing Start triggers maintenance checks.
- Current maintenance rule:
  - `10 GF` per enhancement on `Industrial Heat Pumps` properties

## Summit Rules

- Landing on `Go To Climate Summit` sends the player directly to the Summit tile.
- Rolling doubles `3` times in a row also sends the player directly to the Summit tile.
- A player in Summit:
  - stays there for up to `3` turns
  - leaves early by rolling doubles
- Sending a player to Summit skips Start and does not award pass-Start money.

## Policy And Event Cards

### Policy Deck

- `Feed-in Tariff Boost`
- `Carbon Dividend`
- `Efficiency Rebates`
- `Carbon Tally Boost`
- `Credit Grant`
- `Environmental Review`
- `Net-Metering`

### Event Deck

- `Storm Surge`
- `Drought`
- `Carbon Market Crash`
- `Heatwave`
- `Breakthrough!`
- `Spend Credits to Mitigate`

These card effects are implemented in code and are part of normal gameplay in the current build.

## Win And Loss Conditions

### Bankruptcy Victory

If only one non-bankrupt player remains, that player wins.

### Net-Zero Flagship Victory

A player wins immediately if both are true:

- their net emissions are `<= 0`
- they own at least one qualifying flagship property

Current flagship rule:

- property must be active, not mothballed
- property must have `4` enhancements
- property color must be one of:
  - `Blue`
  - `Red`
  - `Green`

If multiple players qualify during the same evaluation window, tie-breaking uses:

1. lower net emissions
2. higher portfolio value

### Global Loss Condition

If warming reaches `2.00 C`, the game ends immediately.

## UI Notes

- The sidebar now includes:
  - current warming
  - dice panel
  - current-turn player panel
  - current-player net-emissions panel
  - per-player stats cards
  - hover-reveal action dock
- In `4-player` games:
  - the title screen grows to fit all name fields cleanly
  - sidebar cards use a more compact layout
  - the action buttons sit in a reveal-on-hover dock to save space
- Property names in trade and selection dialogs are color-coded to match their group

## Assets

- Board, token, avatar, popup, and cardback assets are loaded from `assets/`
- Background music is loaded from:
  - `assets/audio/` first
  - then `assets/`
- Supported music formats:
  - `.ogg`
  - `.wav`
  - `.flac`
  - `.mp3`

## Project Structure

- `src/Entities/` - board, game flow, player, transit, utility, buttons
- `src/Card/` - card models, decks, and card factory
- `src/UIManager.cpp` - all primary SFML UI rendering and dialogs
- `include/` - public headers
- `assets/` - board art, tokens, avatars, audio, and UI textures
- `BOARD_LAYOUT_CURRENT.md` - current board order reference

## Known Implementation Notes

- Disaster Mode is not implemented even though the warming UI shows a warning at `1.5 C`.
- The README documents the actual runtime balance values, including the hidden `4-player normal` property-cost adjustment used to improve pacing.
