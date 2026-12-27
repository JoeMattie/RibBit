#include "synth/mix/EffectRack.h"

#include <algorithm>
#include <cmath>
#include <span>
#include <variant>

namespace iconsequence {

namespace {

constexpr double fadeSeconds = 0.005; // As for a note that is cut off.
constexpr double moveSeconds = 0.02;  // As for a fader.

StereoBlock twoSides(std::vector<float>& samples, int frames)
{
    const std::span<float> all(samples);
    const std::size_t half = all.size() / 2;
    return StereoBlock{all.first(half), all.last(half)}.part(0, frames);
}

float shareOf(Volume amount)
{
    return static_cast<float>(amount.value()) / static_cast<float>(Volume::highest);
}

} // namespace

EffectRack::EffectRack(double sampleRate, int mostFrames)
    : fadeFrames(static_cast<int>(std::ceil(fadeSeconds * sampleRate)))
    , moveFrames(static_cast<int>(moveSeconds * sampleRate))
    , incoming(2 * static_cast<std::size_t>(mostFrames))
    , ending(2 * static_cast<std::size_t>(fadeFrames))
    , silence(static_cast<std::size_t>(fadeFrames))
{
    places.reserve(effectPlaceCount);
    for (int number = 0; number < effectPlaceCount; ++number)
        places.emplace_back(sampleRate);
    leftovers.prepare(fadeFrames);
    earlierLeftovers.prepare(fadeFrames);
}

void EffectRack::addTo(StereoBlock out, const TrackBlocks& heard, const Song& song, double stepFrames)
{
    for (std::size_t number = 0; number < places.size(); ++number) {
        Place& place = places[number];
        follow(place, song, number);
        const auto* delay = std::get_if<Delay>(&place.effect);
        if (!delay)
            continue;
        const StereoBlock in = twoSides(incoming, out.frames());
        if (!collect(place, heard, in) && place.delay.isSilent())
            continue;
        place.delay.follow(*delay, stepFrames);
        place.delay.addTo(out, in);
    }
    leftovers.addTo(out);
    isFirstBlock = false;
}

void EffectRack::follow(Place& place, const Song& song, std::size_t number)
{
    const Effect effect = isSwitchedOn(song.effects[number]) ? song.effects[number] : NoEffect{};
    if (isFirstBlock) {
        place.entrance.jumpTo(1);
    } else if (effect.index() != place.effect.index()) {
        end(place);
        place.entrance.jumpTo(0);
    }
    place.effect = effect;
    place.entrance.moveTo(1, fadeFrames);
    for (std::size_t track = 0; track < place.sends.size(); ++track) {
        const float amount = shareOf(song.tracks[track].sends[number]);
        if (isFirstBlock || !isSwitchedOn(effect)) // Nobody hears it, and later nothing may be left of the way there.
            place.sends[track].jumpTo(amount);
        else
            place.sends[track].moveTo(amount, moveFrames);
    }
}

/// Adds up what the tracks send to this place. False when none of them sends anything.
bool EffectRack::collect(Place& place, const TrackBlocks& heard, StereoBlock in)
{
    in.clear();
    bool isUsed = false;
    for (std::size_t track = 0; track < heard.size(); ++track) {
        SmoothGain& send = place.sends[track];
        if (send.isStill() && send.now() == 0)
            continue;
        isUsed = true;
        for (std::size_t frame = 0; frame < in.left.size(); ++frame) {
            const float now = send.next();
            in.left[frame] += now * heard[track].left[frame];
            in.right[frame] += now * heard[track].right[frame];
        }
    }
    if (place.entrance.isStill())
        return isUsed;
    for (std::size_t frame = 0; frame < in.left.size(); ++frame) {
        const float now = place.entrance.next();
        in.left[frame] *= now;
        in.right[frame] *= now;
    }
    return isUsed;
}

void EffectRack::end()
{
    for (Place& place : places)
        end(place);
}

void EffectRack::leaveSong(float masterGain)
{
    end();
    if (!leftovers.isEmpty())
        leftovers.addTo(earlierLeftovers.roomForAnother(), masterGain);
    isFirstBlock = true;
}

/// Works out at once how the place goes on without any new sound, and fades that.
void EffectRack::end(Place& place)
{
    if (place.delay.isSilent())
        return;
    const StereoBlock last = twoSides(ending, fadeFrames);
    last.clear();
    place.delay.addTo(last, {silence, silence});
    place.delay.clear();
    place.entrance.jumpTo(0);

    const StereoBlock room = leftovers.roomForAnother();
    for (std::size_t frame = 0; frame < last.left.size(); ++frame) {
        const float share = 1 - static_cast<float>(frame + 1) / static_cast<float>(fadeFrames);
        room.left[frame] += share * last.left[frame];
        room.right[frame] += share * last.right[frame];
    }
}

bool EffectRack::isSilent() const
{
    return leftovers.isEmpty() && earlierLeftovers.isEmpty()
        && std::ranges::all_of(places, [](const Place& place) { return place.delay.isSilent(); });
}

} // namespace iconsequence
