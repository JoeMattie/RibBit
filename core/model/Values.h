#pragma once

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

/// A fader position, in percent.
using Volume = Bounded<struct VolumeTag, 0, 100>;

/// Names one pattern for as long as the song exists. Never reused within a song.
enum class PatternId : std::uint32_t {};

} // namespace iconsequence
