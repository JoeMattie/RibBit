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
    for (Leftovers* ends : {&leftovers, &earlierLeftovers})
        ends->prepare(Envelope::longestCut(newSampleRate));
}

void TrackVoices::start(const NoteStart& start, std::span<const InstrumentSound> instruments)
{
    const auto canGlide = [&](const Voice& voice) {
        return voice.isHeld() && !voice.hasLeftSong() && findSound(instruments, voice.instrument());
    };
    const auto held = std::ranges::find_if(voices, canGlide);
    if (start.note.glide && held != voices.end())
        return held->glideTo(start.note, start.stepsLate);

    release();
    const InstrumentSound* sound = findSound(instruments, start.note.instrument);
    if (!sound)
        return;
    limitFading();
    // Each slot of the grid has its own noise, which is the same every time.
    const auto seed = static_cast<std::uint64_t>(track * stepCount + start.step);
    freeVoice(start.framesPerStep).start(start.note, *sound, seed, start.stepsLate);
}

void TrackVoices::release()
{
    for (Voice& voice : voices)
        voice.release();
}

void TrackVoices::changeChord(const ArpPitches& pitches)
{
    for (Voice& voice : voices)
        if (voice.isHeld() && !voice.hasLeftSong())
            voice.changeChord(pitches);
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

void TrackVoices::addTo(StereoBlock out,
    std::span<const InstrumentSound> instruments,
    double framesPerStep,
    const std::optional<OscillatorSolo>& solo)
{
    for (Voice& voice : voices) {
        if (!voice.isActive() || voice.hasLeftSong())
            continue;
        const InstrumentSound* sound = findSound(instruments, voice.instrument());
        if (!sound)
            voice.cutOff();
        voice.follow(sound, framesPerStep);
        voice.hearOnly(solo);
        voice.addTo(out);
    }
    leftovers.addTo(out);
}

void TrackVoices::leaveSong(float fader)
{
    for (Voice& voice : voices)
        voice.leaveSong(fader);
    if (!leftovers.isEmpty())
        leftovers.addTo(earlierLeftovers.roomForAnother(), fader);
}

void TrackVoices::addEarlierSongTo(StereoBlock out)
{
    for (Voice& voice : voices)
        if (voice.isActive() && voice.hasLeftSong())
            voice.addTo(out);
    earlierLeftovers.addTo(out);
}

bool TrackVoices::isSilent() const
{
    return activeVoices() == 0 && leftovers.isEmpty() && earlierLeftovers.isEmpty();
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
    voice.follow(nullptr, framesPerStep);
    voice.addTo((voice.hasLeftSong() ? earlierLeftovers : leftovers).roomForAnother());
    return voice;
}

} // namespace iconsequence
