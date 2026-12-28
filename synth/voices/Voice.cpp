#include "synth/voices/Voice.h"

#include <algorithm>
#include <cstddef>

namespace iconsequence {

void Voice::prepare(double newSampleRate)
{
    for (OscillatorVoice& part : parts)
        part.prepare(newSampleRate);
}

void Voice::start(const Note& note, const InstrumentSound& sound, std::uint64_t seed, double stepsLate)
{
    start(PlayedNote(note, sound), note.instrument, sound, seed, stepsLate);
}

void Voice::start(const PlayedNote& note, InstrumentNumber instrument, const InstrumentSound& sound, std::uint64_t seed,
    double stepsLate)
{
    playing = instrument;
    for (std::size_t index = 0; index < parts.size(); ++index)
        if (const OscillatorSound* oscillator = sound.oscillator(index))
            parts[index].start(note, *oscillator, seed, stepsLate);
}

void Voice::glideTo(const Note& note, double stepsLate)
{
    for (OscillatorVoice& part : parts)
        if (part.isHeld())
            part.glideTo(note, stepsLate);
}

void Voice::changeChord(const ArpPitches& pitches)
{
    for (OscillatorVoice& part : parts)
        if (part.isHeld())
            part.changeChord(pitches);
}

void Voice::release()
{
    for (OscillatorVoice& part : parts)
        part.release();
}

void Voice::cutOff()
{
    for (OscillatorVoice& part : parts)
        part.cutOff();
}

void Voice::follow(const InstrumentSound* inSlot, double framesPerStep)
{
    for (std::size_t index = 0; index < parts.size(); ++index) {
        const OscillatorSound* oscillator = inSlot ? inSlot->oscillator(index) : nullptr;
        if (inSlot && !oscillator && parts[index].plays(inSlot->identity()))
            parts[index].cutOff();
        parts[index].follow(oscillator, framesPerStep);
    }
}

void Voice::hearOnly(const std::optional<OscillatorSolo>& solo)
{
    for (std::size_t index = 0; index < parts.size(); ++index)
        parts[index].setHeard(!solo || solo->oscillator == index || !parts[index].playsTag(solo->sound));
}

void Voice::leaveSong(float faderOfTrack)
{
    for (OscillatorVoice& part : parts)
        part.leaveSong(faderOfTrack);
}

void Voice::addTo(StereoBlock out)
{
    for (OscillatorVoice& part : parts)
        if (part.isActive())
            part.addTo(out);
}

bool Voice::isActive() const
{
    return std::ranges::any_of(parts, &OscillatorVoice::isActive);
}

bool Voice::isHeld() const
{
    return std::ranges::any_of(parts, &OscillatorVoice::isHeld);
}

bool Voice::isCut() const
{
    return isActive()
        && std::ranges::all_of(parts, [](const OscillatorVoice& part) { return !part.isActive() || part.isCut(); });
}

double Voice::loudness() const
{
    double loudest = 0;
    for (const OscillatorVoice& part : parts)
        if (part.isActive())
            loudest = std::max(loudest, part.loudness());
    return loudest;
}

float Voice::lastOutput() const
{
    float together = 0;
    for (const OscillatorVoice& part : parts)
        if (part.isActive())
            together += part.lastOutput();
    return together;
}

} // namespace iconsequence
