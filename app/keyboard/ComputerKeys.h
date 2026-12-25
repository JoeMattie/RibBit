#pragma once

#include "KeyLayout.h"

#include <vector>

namespace iconsequence {

/// A key of the computer and what it does while Computer is on.
struct ComputerKey {
    int keyCode = 0;    ///< What juce::KeyPress calls it.
    juce::String label; ///< What is printed on it.
    std::optional<Key> plays{};
    int octaves = 0; ///< How far it moves the view.

    /// JUCE reports a letter as a capital or not, depending on the system.
    bool isPressedBy(const juce::KeyPress&) const;

    friend bool operator==(const ComputerKey&, const ComputerKey&) = default;
};

/// Goes by the letter: two rows of the computer's keyboard laid out like the keys of a piano, with Z and X for the
/// octaves.
std::vector<ComputerKey> computerKeysLikeAPiano(Pitch firstC);

/// Goes by the place, so that both rows run without gaps on every keyboard: the lowest row of letters plays the bottom
/// row from the C on, and the one above it the top row from the key on the left edge of that C. The places of Q and W
/// change the octave. `letterAt` says what stands at a place, such as systemLetterAt.
std::vector<ComputerKey> computerKeysForTwoRows(Pitch firstC, const std::function<char32_t(char place)>& letterAt);

} // namespace iconsequence
