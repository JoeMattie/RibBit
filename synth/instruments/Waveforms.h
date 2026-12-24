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
    square,
    pulse25,
    pulse12,
    pulse6,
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
        crunch, ///< A new random high or low, 16 times per cycle of the note.
        hiss,   ///< A new random value for every sample.
        clap    ///< Hiss in quick bursts.
    };

    Kind kind;
    std::optional<WaveTable> table = std::nullopt; ///< Only for Kind::table.
    double loopsPerCycle = 1;                      ///< How much of the loop plays in one cycle of the note.
};

/// Built the first time it is asked for, which allocates memory. So ask away from the sound thread.
/// Any thread may ask, and the wave lasts as long as the program.
const Wave& waveOf(Waveform waveform);

} // namespace iconsequence
