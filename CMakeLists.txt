cmake_minimum_required(VERSION 3.20)
project(greenopoly LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(SFML 3 REQUIRED COMPONENTS Graphics Window System Audio)

add_executable(greenopoly
    src/main.cpp
    src/Card/Card.cpp
    src/Card/CardDeck.cpp
    src/Card/CardDeckFactory.cpp
    src/Card/EventCard.cpp
    src/Card/PolicyCard.cpp
    src/Entities/Board.cpp
    src/Entities/Dice.cpp
    src/Entities/Game.cpp
    src/Entities/Player.cpp
    src/Entities/Transit.cpp
    src/Entities/Utility.cpp
    src/Entities/button.cpp
    src/UIManager.cpp
)

target_include_directories(greenopoly PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/lib
)

target_link_libraries(greenopoly PRIVATE
    SFML::Graphics
    SFML::Window
    SFML::System
    SFML::Audio
)

# ---- Automated Test Target (Catch2) ----
add_executable(run_tests
    tests/test_main.cpp
    src/Card/Card.cpp
    src/Card/CardDeck.cpp
    src/Entities/Player.cpp
    src/Entities/Dice.cpp
    src/Entities/Board.cpp
    src/Entities/Transit.cpp
    src/Entities/Utility.cpp
    src/Entities/button.cpp
)

target_include_directories(run_tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/lib
    ${CMAKE_CURRENT_SOURCE_DIR}/tests
)

target_link_libraries(run_tests PRIVATE
    SFML::Graphics
    SFML::Window
    SFML::System
)

enable_testing()
add_test(NAME GreenopolyTests COMMAND run_tests)
