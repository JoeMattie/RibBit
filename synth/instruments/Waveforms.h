#pragma once

#include "synth/instruments/WaveTable.h"

#include <optional>

namespace iconsequence {

/// The waveforms an instrument can choose from, in the order of the choices in the control table.
/// To add one, give it a line there and a recipe in Waveforms.cpp. The compiler asks for the recipe.
enum class Waveform {
    sine,
    triangle,
    stairTriangle,
    saw,
    stairSaw,
    pulse,
    bump,
    organ,
    chime,
    voice,
    tear,
    metal,
    crunch,
    hiss,
    clap,
    count
};

/// What a voice needs to play a waveform.
struct Wave {
    enum class Kind {
        table,  ///< One loop, read at the pitch of the note.
        pulse,  ///< The same, but the control Width decides which loop. See pulseOf().
        crunch, ///< A new random high or low, 16 times per cycle of the note.
        hiss,   ///< A new random value for every sample.
        clap    ///< Hiss in quick bursts.
    };

    Kind kind;
    std::optional<WaveTable> table = std::nullopt; ///< For Kind::table. For Kind::pulse, the square wave.
    double loopsPerCycle = 1;                      ///< How much of the loop plays in one cycle of the note.
};

/// Built the first time it is asked for, which allocates memory. So ask away from the sound thread.
/// Any thread may ask, and the wave lasts as long as the program.
const Wave& waveOf(Waveform waveform);

/// The wave Pulse, high for this many percent of its cycle, from 5 to 50. The same rules hold as for waveOf().
///
/// Until it got its control Width, there were four waves in its place, with 50, 25, 12.5 and 6.25%. These have kept
/// their own tables, so that older songs sound the same to the last bit. Every other pulse is made of the saw.
WaveSource pulseOf(double percent);

} // namespace iconsequence
