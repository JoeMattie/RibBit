#pragma once

#include "core/model/StepLength.h"
#include "core/support/Bounded.h"

#include <cstdint>

namespace iconsequence {

/// Semitones, numbered as in MIDI. C-0 is 36, C-2 (middle C) is 60 and C-7 is 120.
using Pitch = Bounded<struct PitchTag, 36, 120>;

/// The number shown on a note. The first instrument is 1.
using InstrumentNumber = Bounded<struct InstrumentNumberTag, 1, 99>;

/// How hard a note is played, as in MIDI, where 0 would mean a release. Loudness follows it in a straight line.
using Velocity = Bounded<struct VelocityTag, 1, 127>;

/// Beats per minute.
using Tempo = Bounded<struct TempoTag, 40, 280>;

/// How late every second step plays, in percent. At 100 it is late by half a step.
using Shuffle = Bounded<struct ShuffleTag, 0, 100>;

/// How much of the sound gets through, in percent. At 50 the sound is half as strong.
using Volume = Bounded<struct VolumeTag, 0, 100>;

/// How much of the effected sound is heard, in percent. The rest is the dry sound as it came in.
using EffectMix = Bounded<struct EffectMixTag, 0, 100>;

/// How long after a sound its echo comes. A step here is always a plain one, without shuffle.
using EchoSteps = StepLength;

/// How strong each echo is compared with the one before it, in percent. Less than 100, so that echoes always die away.
using Repeats = Bounded<struct RepeatsTag, 0, 90>;

/// In hertz. An effect makes the sound above this quieter.
using HighCut = Bounded<struct HighCutTag, 200, 20000>;

/// In percent. So much of what a delay or a reverb adds goes away while somebody plays into it. It comes up in gaps.
using DuckAmount = Bounded<struct DuckAmountTag, 0, 100>;

/// In percent. How worn the tape is that the echoes of a delay come from.
using TapeAmount = Bounded<struct TapeAmountTag, 0, 100>;

/// Which version of the synth's rules an instrument was made with, so that a later change to the synth
/// leaves old songs alone.
using SynthVersion = Bounded<struct SynthVersionTag, 1, 999'999>;

/// A colour that somebody gave to a pattern or an instrument.
struct OwnColour {
    std::uint8_t red = 0;
    std::uint8_t green = 0;
    std::uint8_t blue = 0;

    friend bool operator==(const OwnColour&, const OwnColour&) = default;
};

/// Names one pattern. No two patterns in a song have the same. When a pattern is gone, a new one may get
/// its id. Pattern::identity tells the two apart.
enum class PatternId : std::uint32_t {};

inline constexpr PatternId lowestPatternId{1};

/// The number that the person sees for a pattern, which is also the one in the song file: 0 for the first.
constexpr int shownNumber(PatternId pattern)
{
    return static_cast<int>(pattern) - static_cast<int>(lowestPatternId);
}

/// The way back from shownNumber(). The number must not be negative.
constexpr PatternId patternWithNumber(int shown)
{
    return static_cast<PatternId>(shown + static_cast<int>(lowestPatternId));
}

} // namespace iconsequence
