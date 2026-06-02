#include "Dice.h"

using namespace std;

static uint32_t defaultSeed()
{
    random_device rd;
    return rd();
}

Dice::Dice() : value(1), rng(defaultSeed()), dist(1, 6) {}

Dice::Dice(uint32_t seed) : value(1), rng(seed == 0 ? defaultSeed() : seed), dist(1, 6) {}

int Dice::roll()
{
    value = dist(rng);
    return value;
}

int Dice::getValue() const
{
    return value;
}

void Dice::reseed(uint32_t seed)
{
    rng.seed(seed == 0 ? defaultSeed() : seed);
}
