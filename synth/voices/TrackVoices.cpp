// STUB: each note uses one voice. When all are busy, the one started longest ago is cut off.

#include "synth/voices/TrackVoices.h"

#include <algorithm>

namespace iconsequence {

namespace {

const InstrumentSound* findSound(std::span<const InstrumentSound> instruments, InstrumentNumber number)
{
    const auto index = static_cast<std::size_t>(number.value() - 1);
    return index < instruments.size() ? &instruments[index] : nullptr;
}

} // namespace

void TrackVoices::prepare(double sampleRate, int)
{
    for (Voice& voice : voices)
        voice.prepare(sampleRate);
}

void TrackVoices::start(const NoteStart& start, std::span<const InstrumentSound> instruments)
{
    const InstrumentSound* sound = findSound(instruments, start.note.instrument);
    const auto held = std::ranges::find_if(voices, &Voice::isHeld);
    if (start.note.glide && held != voices.end())
        return held->glideTo(start.note);
    release();
    if (sound)
        freeVoice().start(start.note, *sound, start.framesPerStep);
}

void TrackVoices::release()
{
    for (Voice& voice : voices)
        voice.release();
}

void TrackVoices::cutOff()
{
    for (Voice& voice : voices)
        voice.cutOff();
}

void TrackVoices::addTo(StereoBlock out, std::span<const InstrumentSound> instruments, double)
{
    for (Voice& voice : voices) {
        if (!voice.isActive())
            continue;
        if (const InstrumentSound* sound = findSound(instruments, voice.instrument()))
            voice.addTo(out, *sound);
        else
            voice.end();
    }
}

bool TrackVoices::isSilent() const
{
    return std::ranges::none_of(voices, &Voice::isActive);
}

Voice& TrackVoices::freeVoice()
{
    for (int tried = 0; tried < voiceCount; ++tried) {
        Voice& voice = voices[(nextVoice + tried) % voiceCount];
        if (!voice.isActive()) {
            nextVoice = (nextVoice + tried + 1) % voiceCount;
            return voice;
        }
    }
    Voice& oldest = voices[nextVoice];
    nextVoice = (nextVoice + 1) % voiceCount;
    return oldest;
}

} // namespace iconsequence
