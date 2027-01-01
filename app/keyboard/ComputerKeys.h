#pragma once

#include "KeyLayout.h"

#include <vector>

namespace iconsequence {

class TwoRowLayout;

/// A key of the computer and what it does. Notes only while Computer is on, octaves always.
struct ComputerKey {
    int keyCode = 0;    ///< What juce::KeyPress calls it.
    juce::String label; ///< What is printed on it.
    std::optional<Key> plays{};
    int octaves = 0; ///< How far it moves the view.

    /// JUCE reports a letter as a capital or not, depending on the system.
    bool isPressedBy(const juce::KeyPress&) const;

    friend bool operator==(const ComputerKey&, const ComputerKey&) = default;
};

/// The key at a place of the keyboard. `letterAt` says what stands there, such as systemLetterAt.
ComputerKey keyAtPlace(char place, const std::function<char32_t(char place)>& letterAt);

// Both go by the place of a key and not by its letter, so that the rows run without gaps on every keyboard. They play
// from the C on, and the places of [ and ] change the octave.

/// The lowest row of letters plays the white keys of a piano, and the row above it the black ones between them.
std::vector<ComputerKey> computerKeysLikeAPiano(Pitch firstC, const std::function<char32_t(char place)>& letterAt);

/// The top row starts on the left edge of the first bottom key of the octave.
std::vector<ComputerKey> computerKeysForTwoRows(Pitch firstC, const std::function<char32_t(char place)>& letterAt,
                                                const TwoRowLayout& layout);
std::vector<ComputerKey> computerKeysForTwoRows(Pitch firstC, const std::function<char32_t(char place)>& letterAt);

} // namespace iconsequence
