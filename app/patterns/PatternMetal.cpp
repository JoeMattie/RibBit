#include "PatternMetal.h"

#include "synth/voices/Tails.h"

#include <algorithm>
#include <cmath>
#include <numeric>

namespace iconsequence::patterns {

namespace {
// What the note plays in turn, in semitones from its own pitch. Nothing for a note that only plays that pitch.
std::vector<int> chordOf(const Note& note, const look::InstrumentArps& arps)
{
    if (!note.arp)
        return arps.at(static_cast<size_t>(note.instrument.value() - InstrumentNumber::lowest));
    std::vector<int> pitches;
    for (size_t place = 0; place < ArpPitches::count; ++place)
        if (const auto semitones = note.arp->at(place))
            pitches.push_back(*semitones);
    return pitches.empty() ? std::vector{0} : pitches;
}

float averageOf(const std::vector<int>& pitches)
{
    return static_cast<float>(std::accumulate(pitches.begin(), pitches.end(), 0)) / static_cast<float>(pitches.size());
}
} // namespace

float metalStrengthWith(float share)
{
    return std::pow(share, 0.6f);
}

PatternMetal metalOf(const Pattern& pattern, const SongSounds& sounds)
{
    int filled = 0, metallic = 0;
    float heights = 0;
    const auto ends = endSteps(pattern.slots);
    for (const auto& slots : pattern.slots)
        for (const auto noteStep : filledSlotsOn(slots, ends, sounds.instruments, sounds.tempo, sounds.shuffle)) {
            if (!noteStep)
                continue;
            ++filled;
            const auto chord = chordOf(std::get<Note>(slots[static_cast<size_t>(*noteStep)]), sounds.arps);
            if (chord.empty())
                continue;
            ++metallic;
            heights += averageOf(chord);
        }
    if (metallic == 0)
        return {};
    constexpr int octave = 12; // With higher ones, the lights would be too close together to be seen.
    const auto count = static_cast<float>(metallic);
    return {metalStrengthWith(count / static_cast<float>(filled)),
            std::clamp(juce::roundToInt(heights / count), 0, octave)};
}

} // namespace iconsequence::patterns
