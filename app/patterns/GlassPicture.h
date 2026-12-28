#pragma once

#include <vector>

namespace iconsequence::patterns {

// One picture in the folder glass, as numbers from 0 to 1. All of them show a whole chip.
struct GlassPicture {
    static constexpr size_t width = 444, height = 252;
    static constexpr float perUnit = 12; // A chip is 37 x 21 units.
    static constexpr size_t points = width * height;

    using Field = std::vector<float>; // One number for each point, line by line
    Field red, green, blue;

    static GlassPicture read(const char* png, int size);
};

} // namespace iconsequence::patterns
