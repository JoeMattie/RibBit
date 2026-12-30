#pragma once

#include "PedalDesign.h"

namespace iconsequence::mixer {

// A circuit board with a small orange screen, which shows how much louder or quieter the EQ makes each tone.
inline constexpr int boardEqWidth = 576;
inline const juce::Rectangle<int> boardEqName{162, 114, 168, 15}; // On the long chip.
std::shared_ptr<const PedalDesign> boardEq();

// Whether any band of the EQ reacts to a Threshold.
bool hasReactingBand(const Eq&);
// As the EQ sounds right now, with each reacting band scaled by its reaction from 0 to 1.
HeardEq reactingHeard(const Eq&, const EqBandReactions&);

// How much of the screen is lit for each column of dots, from 0 at the bottom, 18 dB down, to 1 at the top, 18 dB up.
// The low tones are at the left, as in the large view. It ends early where a sound device cannot play higher ones.
std::vector<float> litOnBoard(const Eq&, double sampleRate, int columns);
std::vector<float> litOnBoard(const HeardEq&, double sampleRate, int columns);

// The dots of that screen, from its top left corner. They cover whole pixels, or some of the thin lines between them
// would be darker than others. So it depends on the pixels how many there are.
struct DotsOnBoard {
    explicit DotsOnBoard(float unitsOfPixel);
    explicit DotsOnBoard(juce::Graphics&);

    float pixel, size; // In page units.
    int columns, rows;

    juce::Rectangle<float> area() const;
    int rowOf(float share) const; // For one of litOnBoard(), where the line has its dot. The top row is 0.
    void drawRound(juce::Graphics&, juce::Point<int> middle, int across, juce::Colour) const;
};
inline const juce::Colour darkDot{0xff331603}, lineDot{0xffffe48c};

} // namespace iconsequence::mixer
