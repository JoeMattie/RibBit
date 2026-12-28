#pragma once

#include "core/model/Pattern.h"
#include "synth/instruments/ControlTable.h"
#include "synth/voices/Arpeggio.h"
#include "synth/voices/Glide.h"

namespace iconsequence {

/// What the notes ask a sound to play now: pitch, loudness and arpeggio, also on the way from one note to a glide note.
class PlayedNote {
public:
    PlayedNote() = default;
    PlayedNote(const Note& note, const OscillatorSound& sound)
    {
        slide.jumpTo(note);
        chord.start(note, sound);
    }

    void glideTo(const Note& note)
    {
        slide.slideTo(note);
        chord.slideTo(note);
    }

    void changeChord(const ArpPitches& pitches) { chord.changeChord(pitches); }

    void aimAt(const OscillatorSound& sound, double framesPerStep)
    {
        slide.setSpeed(1 / (static_cast<double>(sound[Control::glideTime]) * framesPerStep));
        chord.aimAt(sound);
    }

    void moveOn(int frames)
    {
        slide.move(frames);
        chord.setSlid(slide.progress());
    }

    void nextTurn() { chord.nextTurn(); }
    void stayOnPitch() { chord.stay(); }

    const Glide& glide() const { return slide; }
    const Arpeggio& arpeggio() const { return chord; }

private:
    Glide slide;
    Arpeggio chord;
};

} // namespace iconsequence
