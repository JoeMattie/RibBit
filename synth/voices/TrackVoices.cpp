#include "synth/voices/TrackVoices.h"

#include <algorithm>
#include <limits>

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
    const auto canGlide = [&](const Voice& voice) {
        return voice.isHeld() && findSound(instruments, voice.instrument());
    };
    const auto held = std::ranges::find_if(voices, canGlide);
    if (start.note.glide && held != voices.end())
        return held->glideTo(start.note);

    release();
    limitFading();
    if (const InstrumentSound* sound = findSound(instruments, start.note.instrument))
        freeVoice().start(start.note, *sound);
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

void TrackVoices::cutOffFading()
{
    for (Voice& voice : voices)
        if (voice.isFading())
            voice.cutOff();
}

void TrackVoices::addTo(StereoBlock out, std::span<const InstrumentSound> instruments, double framesPerStep)
{
    for (Voice& voice : voices) {
        if (!voice.isActive())
            continue;
        const InstrumentSound* sound = findSound(instruments, voice.instrument());
        if (!sound)
            voice.cutOff();
        voice.addTo(out, sound, framesPerStep);
    }
}

bool TrackVoices::isSilent() const
{
    return std::ranges::none_of(voices, &Voice::isActive);
}

void TrackVoices::limitFading()
{
    while (std::ranges::count_if(voices, &Voice::isFading) > mostFading) {
        constexpr double loudest = std::numeric_limits<double>::max();
        const auto loudness = [](const Voice& voice) { return voice.isFading() ? voice.loudness() : loudest; };
        std::ranges::min_element(voices, {}, loudness)->cutOff();
    }
}

Voice& TrackVoices::freeVoice()
{
    // The voices being cut off end within 5 ms, so there is a free one unless notes come faster than that.
    const auto loudness = [](const Voice& voice) { return voice.isActive() ? voice.loudness() : -1.0; };
    return *std::ranges::min_element(voices, {}, loudness);
}

} // namespace iconsequence
