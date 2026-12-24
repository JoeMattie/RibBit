#pragma once

#include <random>

namespace iconsequence {

/// The same numbers for the same seed on every computer.
class Dice {
public:
    explicit Dice(unsigned seed) : engine(seed) {}

    // Not std::uniform_int_distribution, whose results differ between standard libraries.
    int between(int low, int high) { return low + static_cast<int>(engine() % static_cast<unsigned>(high - low + 1)); }
    bool oneIn(int chances) { return between(1, chances) == 1; }

private:
    std::mt19937 engine;
};

} // namespace iconsequence
