#include "synth/voices/TrackVoices.h"

#include <algorithm>
#include <cmath>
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
    constexpr double remainderSeconds = 0.001;
    remainderFactor = static_cast<float>(std::exp(-1 / (remainderSeconds * newSampleRate)));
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
    makeRoom();
    // Each slot of the grid has its own noise, which is the same every time.
    freeVoice().start(start.note, *sound, static_cast<std::uint64_t>(track * stepCount + start.step));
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
    addRemainder(out);
}

bool TrackVoices::isSilent() const
{
    return activeVoices() == 0 && remainder.left == 0 && remainder.right == 0;
}

int TrackVoices::activeVoices() const
{
    return static_cast<int>(std::ranges::count_if(voices, &Voice::isActive));
}

void TrackVoices::makeRoom()
{
    if (std::ranges::count_if(voices, &Voice::isWhole) < mostWholeVoices)
        return;
    constexpr double loudest = std::numeric_limits<double>::max();
    const auto loudness = [](const Voice& voice) { return voice.isWhole() ? voice.loudness() : loudest; };
    std::ranges::min_element(voices, {}, loudness)->cutOff();
}

Voice& TrackVoices::freeVoice()
{
    const auto unused = std::ranges::find_if_not(voices, &Voice::isActive);
    if (unused != voices.end())
        return *unused;

    const auto heard = [](const Voice& voice) {
        constexpr float loudest = std::numeric_limits<float>::max();
        const StereoSample output = voice.lastOutput();
        return voice.isWhole() ? loudest : std::abs(output.left) + std::abs(output.right);
    };
    Voice& voice = *std::ranges::min_element(voices, {}, heard);
    remainder.left += voice.lastOutput().left;
    remainder.right += voice.lastOutput().right;
    return voice;
}

void TrackVoices::addRemainder(StereoBlock out)
{
    constexpr float silence = 0.00001f; // 100 dB down.
    for (int frame = 0; frame < out.frames(); ++frame) {
        if (remainder.left == 0 && remainder.right == 0)
            return;
        remainder.left *= remainderFactor;
        remainder.right *= remainderFactor;
        if (std::max(std::abs(remainder.left), std::abs(remainder.right)) < silence)
            remainder = {};
        out.left[frame] += remainder.left;
        out.right[frame] += remainder.right;
    }
}

} // namespace iconsequence
