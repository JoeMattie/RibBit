#pragma once

#include "PedalDesign.h"

namespace iconsequence::mixer {

// A circuit board with a small orange screen, which shows how much louder or quieter the EQ makes each tone.
inline constexpr int boardEqWidth = 494;
inline const juce::Rectangle<int> boardEqName{208, 114, 168, 15}; // On the long chip.
std::shared_ptr<const PedalDesign> boardEq();

// How much of the screen is lit for each column of dots, from 0 at the bottom, 18 dB down, to 1 at the top, 18 dB up.
// The low tones are at the left, as in the large view. It ends early where a sound device cannot play higher ones.
std::vector<float> litOnBoard(const Eq&, double sampleRate, int columns);

} // namespace iconsequence::mixer
