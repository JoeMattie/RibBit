#pragma once

#include "core/model/Pattern.h"
#include "synth/instruments/ControlTable.h"
#include "synth/mix/SmoothGain.h"
#include "synth/mix/StereoBlock.h"
#include "synth/voices/Envelope.h"
#include "synth/voices/Filter.h"
#include "synth/voices/HeldTime.h"
#include "synth/voices/Motion.h"
#include "synth/voices/PlayedNote.h"
#include "synth/voices/Ramp.h"
#include "synth/voices/Tone.h"

#include <array>
#include <cstdint>
#include <memory>
#include <optional>

namespace iconsequence {

/// What one oscillator of a sound makes of one note, from its start until it has died away. Glide notes carry it on. It
/// is let go by release(), or by itself when the time of its Length control is over.
class OscillatorVoice {
public:
    void prepare(double newSampleRate);

    /// The same seed gives the same noise. For stepsLate, see NoteStart.
    void start(const PlayedNote& note, const OscillatorSound& sound, std::uint64_t seed, double stepsLate = 0);

    /// Slides to a new note without starting again. The voice keeps its own instrument, and its time starts again.
    void glideTo(const Note& note, double stepsLate = 0);

    /// Plays these pitches from now on, as an arp note does. Nothing starts again.
    void changeChord(const ArpPitches& pitches);

    /// Begins the fade-out. A voice that has not been heard yet ends at once. A pitch of a run stays where it is then.
    void release();

    /// Ends the sound within 5 ms, without a click.
    void cutOff();

    /// Takes in what is in the voice's slot now, and the length of a step. So a knob and the tempo are heard
    /// at once, held or fading. When the slot has another sound, or none, the voice keeps its last settings. The same
    /// when this oscillator is off there. A pitch that takes turns with others keeps the envelope and the Length with
    /// which it began.
    void follow(const OscillatorSound* inSlot, double framesPerStep);

    /// Whether it can be heard, while it goes on all the same. A voice that sounds already fades in or out. Each start()
    /// makes it heard again.
    void setHeard(bool isHeard);

    /// Another song is opened. The voice follows nothing any more, and has its track's fader of now for good.
    void leaveSong(float faderOfTrack);
    bool hasLeftSong() const { return leftSong; }

    /// Adds this voice to the block.
    void addTo(StereoBlock out);

    bool isActive() const { return active; }
    bool isHeld() const { return active && !envelope.isReleased(); }
    bool isCut() const { return active && envelope.isCut(); }
    bool plays(Identity sound) const { return active && settings->identity() == sound; }
    bool playsTag(std::uint32_t sound) const { return active && settings->identity().tag() == sound; }

    /// How loud the note is now, whatever the controls make of it.
    double loudness() const { return envelope.level() * now.velocity(); }

    /// The size of the last sample that it played, on both sides together.
    float lastOutput() const { return output; }

private:
    /// What has changed counts from here on.
    void takeInChanges();
    void beginTick();

    /// The next samples, all within one tick.
    void addPart(StereoBlock out);

    /// It has died away. It holds no wave table any more, so that those can be let go.
    void end();

    /// Holds the tables that sound now, until the settings change again.
    void holdSoundingTables();

    /// Ends the tick here, before its time, because the notes, the settings or the tempo have changed. The next one takes
    /// them in.
    void endTick();

    std::optional<OscillatorSound> settings;                         ///< Only while it is active.
    std::array<std::shared_ptr<const WaveTable>, 2> tablesOfBefore; ///< Of older settings, which may still fade out.
    bool active = false;
    bool leftSong = false;
    float fader = 1;       ///< Stays 1 until the voice has left its song.
    SmoothGain heard;
    int framesToHear = 1; ///< How long that takes from 0 to 1.
    double stepLength = 0; ///< In samples.
    bool isAimed = false;  ///< Whether `now` knows the notes, the settings and the tempo.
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
