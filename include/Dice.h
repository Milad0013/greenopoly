#pragma once
#include <random>
#include <cstdint>

using namespace std;

class Dice
{
    int value;
    mt19937 rng;
    uniform_int_distribution<int> dist;

public:
    Dice();
    explicit Dice(uint32_t seed);

    int roll();
    int getValue() const;

    void reseed(uint32_t seed);
};
