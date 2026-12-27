#pragma once

#include "tests/sound/Tape.h"

#include <functional>
#include <string>

namespace iconsequence {

/// Something that happens to a sound.
using Change = std::function<void(Tape&)>;

/// A control goes from one value to the other.
struct Turn {
    std::string control;
    ControlValue from;
    ControlValue to;
    Settings others = {};
    double sampleRate = 44100;
};

/// Turns a control of the first instrument.
inline Change setControl(const std::string& control, const ControlValue& value)
{
    return [=](Tape& tape) {
        Song song = tape.song;
        put(song.instruments[0].controls, control, value);
        tape.change(song);
    };
}

} // namespace iconsequence
