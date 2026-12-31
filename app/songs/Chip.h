#pragma once

#include "../patterns/PatternMetal.h"
#include "../patterns/PatternGlass.h"
#include "ChipMetal.h"
#include "Digits.h"
#include "FinishedChips.h"

#include <optional>

namespace iconsequence::songs {

// The size of a chip in the Pattern Grid. Chips of other sizes have the same shape.
inline constexpr float chipWidth = look::size::slotWidth - 2, chipHeight = look::size::slotHeight - 2;
inline constexpr float chipCorner = 3.5f;

// The thin line of light along the lower edge of a chip: how white it is.
namespace chipline {
inline constexpr float usual = 0.5f, onEmptyPlace = 0.18f;
}

// What a chip is made of: its colours, how much metal lies over them, and how much it is of glass.
struct ChipLook {
    juce::FillType fill;
    patterns::PatternMetal metal{};
    patterns::PatternGlass glass{};
    juce::Colour behind{};       // The empty place, which shows through the glass of a pattern without notes
    std::optional<int> number{}; // Glass is darker under it. Whoever draws the chip writes it.
    float numberToLeft = 0;      // How far it moves aside for a sign

    friend bool operator==(const ChipLook&, const ChipLook&) = default;
};

// What all chips of a page or of a song picture share.
struct ChipTools {
    ChipMetals metals;
    FinishedChips finished;
    DigitShapes digits;

    template <typename ImageType>
    static ChipTools with(DigitShapes shapes)
    {
        return {ChipMetals{std::make_unique<ImageType>()}, FinishedChips{std::make_unique<ImageType>()},
                std::move(shapes)};
    }
};

// Draws the chip of a pattern, in the Pattern Grid and in the picture of a song.
// The line of light and the dark lower edge can be weaker than usual.
void paintChip(juce::Graphics&, juce::Rectangle<float> area, const ChipLook&, ChipTools&, float line = chipline::usual,
               float lowerEdge = 1);

// Chips that are too small for that and for a number. They are softer, so that each can still be told from the next,
// also when a whole slot has only 5 x 3 pixels. All lengths are in real pixels.
class SmallChips {
public:
    SmallChips(float slotWidth, float slotHeight);

    // Without the dark gap at the right and at the bottom, which can be less than a pixel.
    juce::Rectangle<float> chipIn(juce::Rectangle<int> slot) const;
    void paint(juce::Graphics&, juce::Rectangle<float> area, const ChipLook&, ChipTools&, float lowerEdge = 1) const;

private:
    float gap, corner;
    float top = 0, bottom = 0; // How much lighter and darker the chip is there
};

} // namespace iconsequence::songs
