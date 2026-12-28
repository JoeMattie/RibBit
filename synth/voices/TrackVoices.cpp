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
    if (start.note.glide && glideTo(start, instruments))
        return;
    release();
    const InstrumentSound* sound = findSound(instruments, start.note.instrument);
    if (!sound)
        return;
    // Each slot of the grid has its own noise, which is the same every time.
    const auto seed = static_cast<std::uint64_t>(track * stepCount + start.step);
    held.start(start, *sound, seed);
    startVoice(start.framesPerStep);
}

bool TrackVoices::glideTo(const NoteStart& start, std::span<const InstrumentSound> instruments)
{
    bool runGoesOn = false; // Also in a gap, where no voice is held.
    if (!held.hasLeftSong()) {
        // A pitch that begins on this very sample comes first, so that the one before it does not slide as well.
        held.follow(findSound(instruments, held.instrument()), start.framesPerStep);
        startPitchWhenDue(start.framesPerStep);
        runGoesOn = held.takesTurns();
        held.glideTo(start.note);
        held.takeInChanges();
        runGoesOn = runGoesOn && held.takesTurns();
    }
    const auto canGlide = [&](const Voice& voice) {
        return voice.isHeld() && !voice.hasLeftSong() && findSound(instruments, voice.instrument());
    };
    const auto voice = std::ranges::find_if(voices, canGlide);
    if (voice != voices.end())
        voice->glideTo(start.note, start.stepsLate);
    return voice != voices.end() || runGoesOn;
}

void TrackVoices::release()
{
    held.end();
    releaseVoices();
}

void TrackVoices::releaseVoices()
{
    for (Voice& voice : voices)
        voice.release();
}

void TrackVoices::startVoice(double framesPerStep)
{
    limitFading();
    held.startOn(freeVoice(framesPerStep));
}

void TrackVoices::changeChord(const ArpPitches& pitches)
{
    if (!held.hasLeftSong())
        held.changeChord(pitches);
    for (Voice& voice : voices)
        if (voice.isHeld() && !voice.hasLeftSong())
            voice.changeChord(pitches);
}

void TrackVoices::cutOff()
{
    held.end();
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
    held.follow(findSound(instruments, held.instrument()), framesPerStep);
    addVoicesTo(out, false, framesPerStep, [&](Voice& voice) {
        const InstrumentSound* sound = findSound(instruments, voice.instrument());
        if (!sound)
            voice.cutOff();
        voice.follow(sound, framesPerStep);
        voice.hearOnly(solo);
    });
}

template <typename Follow>
void TrackVoices::addVoicesTo(StereoBlock out, bool ofEarlierSong, double framesPerStep, Follow follow)
{
    const bool hasHeldNote = held.hasLeftSong() == ofEarlierSong;
    for (int frame = 0; frame < out.frames();) {
        int frames = out.frames() - frame;
        if (hasHeldNote)
            startPitchWhenDue(framesPerStep);
        if (hasHeldNote && held.takesTurns())
            frames = static_cast<int>(std::min<std::int64_t>(frames, held.framesUntilNextPitch()));
        const StereoBlock part = out.part(frame, frames);
        for (Voice& voice : voices) {
            if (!voice.isActive() || voice.hasLeftSong() != ofEarlierSong)
                continue;
            follow(voice);
            voice.addTo(part);
        }
        (ofEarlierSong ? earlierLeftovers : leftovers).addTo(part);
        if (hasHeldNote)
            held.moveOn(frames);
        frame += frames;
    }
}

/// The pitch before it is let go, as at a new note. When pitches begin to take turns, the voice that is held already
/// goes on as the first of them. Without one, they begin at once.
void TrackVoices::startPitchWhenDue(double framesPerStep)
{
    const bool tookTurns = held.takesTurns();
    held.takeInChanges();
    if (!held.takesTurns())
        return;
    const bool isDue = held.framesUntilNextPitch() == 0;
    if (isDue)
        held.nextTurn();
    else if (tookTurns || std::ranges::any_of(voices, &Voice::isHeld))
        return;
    releaseVoices();
    startVoice(framesPerStep);
}

void TrackVoices::leaveSong(float fader)
{
    for (Voice& voice : voices)
        voice.leaveSong(fader);
    held.leaveSong(fader);
    if (!leftovers.isEmpty())
        leftovers.addTo(earlierLeftovers.roomForAnother(), fader);
}

void TrackVoices::addEarlierSongTo(StereoBlock out)
{
    addVoicesTo(out, true, held.framesPerStep(), [](Voice&) {});
}

bool TrackVoices::isSilent() const
{
    return activeVoices() == 0 && !held.takesTurns() && leftovers.isEmpty() && earlierLeftovers.isEmpty();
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
