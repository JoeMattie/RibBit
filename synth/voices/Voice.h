#pragma once

#include "core/model/Pattern.h"
#include "synth/instruments/ControlTable.h"
#include "synth/mix/StereoBlock.h"
#include "synth/voices/Envelope.h"
#include "synth/voices/Filter.h"
#include "synth/voices/HeldTime.h"
#include "synth/voices/Motion.h"
#include "synth/voices/Ramp.h"
#include "synth/voices/Tone.h"

#include <array>
#include <cstdint>
#include <memory>
#include <optional>

namespace iconsequence {

/// The sound of one note with its chord, from its start until it has died away. Glide notes carry it on. It is let
/// go by release(), or by itself when the time of its Length control is over.
class Voice {
public:
    void prepare(double newSampleRate);

    /// The same seed gives the same noise. For stepsLate, see NoteStart.
    void start(const Note& note, const InstrumentSound& sound, std::uint64_t seed, double stepsLate = 0);

    /// Slides to a new note without starting again. The voice keeps its own instrument, and its time starts again.
    void glideTo(const Note& note, double stepsLate = 0);

    /// Begins the fade-out. A voice that has not been heard yet ends at once.
    void release();

    /// Ends the sound within 5 ms, without a click.
    void cutOff();

    /// Takes in what is in the voice's slot now, and the length of a step. So a knob and the tempo are heard
    /// at once, held or fading. When the slot has another sound, or none, the voice keeps its last settings.
    void follow(const InstrumentSound* inSlot, double framesPerStep);

    /// Another song is opened. The voice follows nothing any more, and has its track's fader of now for good.
    void leaveSong(float faderOfTrack);
    bool hasLeftSong() const { return leftSong; }

    /// Adds this voice to the block.
    void addTo(StereoBlock out);

    bool isActive() const { return active; }
    bool isHeld() const { return active && !envelope.isReleased(); }
    bool isFading() const { return active && envelope.isReleased() && !envelope.isCut(); }
    bool isCut() const { return active && envelope.isCut(); }

    /// How loud the note is now, whatever the controls make of it.
    double loudness() const { return envelope.level() * now.velocity(); }

    /// The size of the last sample that it played, on both sides together.
    float lastOutput() const { return output; }

    InstrumentNumber instrument() const { return playing; }

private:
    void beginTick();

    /// It has died away. It holds no wave table any more, so that those can be let go.
    void end();

    /// Holds the tables that sound now, until the settings change again.
    void holdSoundingTables();

    /// Ends the tick here, before its time, because the notes, the settings or the tempo have changed.
    void endTick();

    InstrumentNumber playing{1};
    std::optional<InstrumentSound> settings;                         ///< Only while it is active.
    std::array<std::shared_ptr<const WaveTable>, 2> tablesOfBefore; ///< Of older settings, which may still fade out.
    bool active = false;
    bool leftSong = false;
    float fader = 1;       ///< Stays 1 until the voice has left its song.
    double stepLength = 0; ///< In samples.
    float output = 0;
    HeldTime held;

    int framesInTick = 0;
    int framesLeftInTick = 0;
    Motion now; ///< At the end of the tick.
    Motion atTickStart;

    Tone tone;
    Filter filter;
    Envelope envelope;
    Ramp leftGain;
    Ramp rightGain;
};

} // namespace iconsequence
