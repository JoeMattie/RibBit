#pragma once

#include "PedalDesign.h"

namespace iconsequence::mixer {

// "8-Bit Hero": a gray console with red stripes. The picture on its small screen is crushed as the sound is.
inline constexpr int eightBitHeroWidth = 482;
std::shared_ptr<const PedalDesign> eightBitHero();

// Rate makes the squares of the picture larger, and Bits takes colours away.
struct CrushedScreen {
    int square = 1;   // How many units it is wide.
    int shades = 256; // Of red, of green and of blue.

    bool operator==(const CrushedScreen&) const = default;
};
std::optional<CrushedScreen> crushedScreenOf(const Effect&); // Empty where the glass is dark: it is off, or no crusher.

} // namespace iconsequence::mixer
