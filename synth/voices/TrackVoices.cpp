#include "synth/voices/TrackVoices.h"

#include <algorithm>
#include <cstdint>
#include <limits>

namespace iconsequence {

namespace {

const InstrumentSound* findSound(std::span<const InstrumentSound> instruments, InstrumentNumber number)
{
    const auto index = static_cast<std::size_t>(number.value() - 1);
    return index < instruments.size() ? &instruments[index] : nullptr;
}

} // namespace

void TrackVoices::prepare(double newSampleRate, int trackNumber)
{
    track = trackNumber;
    for (Voice& voice : voices)
        voice.prepare(newSampleRate);
    leftovers.prepare(Envelope::longestCut(newSampleRate));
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
    const InstrumentSound* sound = findSound(instruments, start.note.instrument);
    if (!sound)
        return;
    limitFading();
    // Each slot of the grid has its own noise, which is the same every time.
    const auto seed = static_cast<std::uint64_t>(track * stepCount + start.step);
    freeVoice(start.framesPerStep).start(start.note, *sound, seed);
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
    leftovers.addTo(out);
}

bool TrackVoices::isSilent() const
{
    return activeVoices() == 0 && leftovers.isEmpty();
}

int TrackVoices::activeVoices() const
{
    return static_cast<int>(std::ranges::count_if(voices, &Voice::isActive));
}

void TrackVoices::limitFading()
{
    if (std::ranges::count_if(voices, &Voice::isFading) < mostWholeVoices)
        return;
    constexpr double loudest = std::numeric_limits<double>::max();
    const auto loudness = [](const Voice& voice) { return voice.isFading() ? voice.loudness() : loudest; };
    std::ranges::min_element(voices, {}, loudness)->cutOff();
}

Voice& TrackVoices::freeVoice(double framesPerStep)
{
    const auto unused = std::ranges::find_if_not(voices, &Voice::isActive);
    if (unused != voices.end())
        return *unused;

    const auto heard = [](const Voice& voice) {
        return voice.isCut() ? voice.lastOutput() : std::numeric_limits<float>::max();
    };
    Voice& voice = *std::ranges::min_element(voices, {}, heard);
    voice.addTo(leftovers.roomForAnother(), nullptr, framesPerStep);
    return voice;
}

} // namespace iconsequence
