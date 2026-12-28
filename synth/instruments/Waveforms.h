#pragma once

#include "core/model/DrawnWave.h"
#include "synth/instruments/WaveTable.h"

#include <memory>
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
    drawn, ///< By a person. The sound holds its points, so waveOf() has only a sine for it.
    count
};

/// What a voice needs to play a waveform.
struct Wave {
    enum class Kind {
        table,  ///< One loop, read at the pitch of the note.
        pulse,  ///< The same, but its widths are made of the saw. See pulseOf().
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

/// Whether the control Width changes this wave. The sound, the song file and the screen all go by this. One more case in
/// it takes the width from a wave again. A file that has one is then played at 50%, without a message.
bool hasWidth(Waveform waveform);

/// What Width does: the first half of the wave takes this part of the cycle, and the second half takes the rest.
/// Gives the place in the wave as it is for a place in the cycle. All of them run from 0 to 1.
double bent(double phase, double width);

/// A source, and its table when that does not last as long as the program. It lasts for as long as anybody holds it.
struct HeldSource {
    WaveSource source;
    std::shared_ptr<const WaveTable> table = nullptr;

    friend bool operator==(const HeldSource&, const HeldSource&) = default;
};

/// A wave whose first half takes this many percent of its cycle, from 5 to 50. At 50 it is the wave as it is.
///
/// Every other width has a table of its own, made when it is asked for. That takes some milliseconds. So ask away from
/// the sound thread. Any thread may ask. A few tables that nobody holds are kept for the next time, and the others are
/// let go here. So the sound thread may drop its hold on a table: it never frees one.
HeldSource sourceOf(Waveform waveform, double percent);

/// The same for a drawn wave, which has a table of its own at 50%, too. It comes out as loud as the other waves, however
/// low it is, and without its constant part. A flat one is silent.
HeldSource sourceOf(const DrawnWave& wave, double percent);

/// How many tables that nobody holds are kept.
inline constexpr std::size_t unusedTablesKept = 8;

/// The wave Pulse, high for this many percent of its cycle, from 5 to 50. The same rules hold as for waveOf().
///
/// Until it got its control Width, there were four waves in its place, with 50, 25, 12.5 and 6.25%. These have kept
/// their own tables, so that older songs sound the same to the last bit. Every other pulse is made of the saw.
WaveSource pulseOf(double percent);

} // namespace iconsequence
