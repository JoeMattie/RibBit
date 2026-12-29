#include "synth/mix/EchoesOnInsert.h"

#include "core/model/EffectGoals.h"
#include "core/model/SendsInUse.h"
#include "synth/mix/Headroom.h"
#include "synth/mix/ShortFade.h"

#include <algorithm>
#include <cmath>
#include <span>
#include <variant>

namespace iconsequence {

namespace {

StereoBlock twoSides(std::vector<float>& samples, int frames)
{
    const std::span<float> all(samples);
    const std::size_t half = all.size() / 2;
    return StereoBlock{all.first(half), all.last(half)}.part(0, frames);
}

bool isNothing(const SmoothGain& gain)
{
    return gain.isStill() && gain.now() == 0;
}

} // namespace

EchoesOnInsert::EchoesOnInsert(double sampleRateToUse, int mostFrames)
    : sampleRate(sampleRateToUse)
    , fadeFrames(shortFadeFrames(sampleRateToUse))
    , places(effectPlaceCount)
    , incoming(2 * static_cast<std::size_t>(mostFrames))
    , played(static_cast<std::size_t>(mostFrames))
    , together(2 * static_cast<std::size_t>(mostFrames))
    , ending(2 * static_cast<std::size_t>(fadeFrames))
    , silence(static_cast<std::size_t>(fadeFrames))
{
    for (Place& place : places)
        for (Track& track : place.tracks) {
            track.ends.prepare(fadeFrames);
            track.endsOfSongBefore.prepare(fadeFrames);
        }
}

void EchoesOnInsert::makeRoomFor(const Song& song)
{
    for (int number = 0; number < effectPlaceCount; ++number) {
        const Effect& effect = song.effects[static_cast<std::size_t>(number)];
        if (!isUsuallyOnSend(effect) || isOnSend(song, number))
            continue;
        const auto isUsed = tracksThatUse(song, number);
        for (std::size_t each = 0; each < isUsed.size(); ++each) {
            Track& track = places[static_cast<std::size_t>(number)].tracks[each];
            if (isUsed[each] && std::holds_alternative<Delay>(effect))
                track.delay.make(sampleRate);
            else if (isUsed[each])
                track.reverb.make(sampleRate);
        }
    }
}

EchoesOnInsert::Kind EchoesOnInsert::kindOf(const HeardEffect& effect)
{
    if (std::holds_alternative<HeardDelay>(effect))
        return Kind::delay;
    return std::holds_alternative<HeardReverb>(effect) ? Kind::reverb : Kind::none;
}

bool EchoesOnInsert::Track::hasRoomFor(Kind kind) const
{
    return (kind == Kind::delay && delay.get() != nullptr) || (kind == Kind::reverb && reverb.get() != nullptr);
}

void EchoesOnInsert::follow(std::size_t number,
    const HeardEffect& wanted,
    const Amounts& amounts,
    double stepFrames,
    int moveFrames,
    bool isFirstBlock,
    bool startsInSilence)
{
    Place& place = places[number];
    const Kind kind = kindOf(wanted);
    if (kind == Kind::none && !place.isInUse)
        return;
    const float opening = kind != Kind::none && isSwitchedOn(wanted) ? 1.0f : 0.0f;
    if (isFirstBlock) {
        place.entrance.jumpTo(opening);
    } else if (kind != place.kind) {
        end(place);
        place.entrance.jumpTo(0);
    }
    place.kind = kind;
    place.isInUse = true;
    for (std::size_t each = 0; each < amounts.size(); ++each) {
        Track& track = place.tracks[each];
        if (startsInSilence && !track.hasEchoes()) {
            track.delay.clear();
            track.reverb.clear();
        }
        const bool hasRoom = track.hasRoomFor(kind);
        const HeardValue amount = hasRoom ? amounts[each] : HeardValue{};
        if (isFirstBlock || place.isClosed()) // Nobody hears a jump then.
            track.amount.jumpTo(amount.now);
        else
            track.amount.follow(amount, moveFrames);
        if (!hasRoom || (isNothing(track.amount) && !track.hasEchoes() && !track.needsPlayed() && duckOf(wanted).now == 0))
            continue;
        if (const auto* delay = std::get_if<HeardDelay>(&wanted))
            track.delay.get()->follow(*delay, stepFrames);
        else
            track.reverb.get()->follow(std::get<HeardReverb>(wanted), stepFrames);
    }
    place.entrance.moveTo(opening, fadeFrames);
}

bool EchoesOnInsert::arriveInSilence(std::size_t number, bool isQuiet)
{
    Place& place = places[number];
    if (!isQuiet || !place.isInUse)
        return isQuiet;
    place.entrance.arrive();
    for (Track& track : place.tracks)
        track.amount.arrive();
    return std::ranges::none_of(place.tracks, &Track::isRinging);
}

void EchoesOnInsert::letThrough(
    std::size_t number, const TrackBlocks& tracks, double stepFrames, const EffectsOnScreen& onScreen)
{
    Place& place = places[number];
    if (!place.isInUse)
        return;
    const int frames = tracks.front().frames();
    const StereoBlock in = twoSides(incoming, frames);
    const StereoBlock all = twoSides(together, frames);
    const bool isOnScreen = onScreen.sends != nullptr && onScreen.sends->isWatched(number);
    if (isOnScreen)
        all.clear();
    LoudnessOfSides intoDelay;
    float loudest = 0;
    float heldBack = 0;
    for (std::size_t each = 0; each < tracks.size(); ++each) {
        Track& track = place.tracks[each];
        const bool isListening = track.hasRoomFor(place.kind) && track.needsPlayed();
        const std::span<float> playedHere = isListening ? std::span(played).first(static_cast<std::size_t>(frames))
                                                        : std::span<float>{};
        const bool isUsed = goInto(track, place.entrance, tracks[each], in, playedHere);
        track.ends.addTo(tracks[each]);
        if (!isUsed && !track.hasEchoes() && !isListening)
            continue;
        if (!isUsed)
            in.clear();
        if (isOnScreen)
            add(all, in);
        if (place.kind == Kind::delay) {
            const LoudnessOfSides here = in.loudestOfSides();
            intoDelay = {std::max(intoDelay.left, here.left), std::max(intoDelay.right, here.right)};
            track.delay.get()->addTo(tracks[each], in, playedHere);
            heldBack = std::max(heldBack, track.delay.get()->heldBack());
        } else {
            track.reverb.get()->addTo(tracks[each], in, playedHere, &loudest);
        }
    }
    for (int frame = 0; frame < frames; ++frame)
        place.entrance.next();
    place.isInUse = standIn(number) || std::ranges::any_of(place.tracks, &Track::isRinging);
    if (!standIn(number))
        return;
    if (isOnScreen)
        showWhatGoesIn(*onScreen.sends, all, fullLevel, stepFrames / sampleRate);
    if (onScreen.reverbs != nullptr) { // One that is switched off rings out, but its picture shows that it is off.
        const float shown = place.entrance.target() > 0 ? loudest / fullLevel : 0;
        onScreen.reverbs->show(number, shown, shown);
    }
    if (onScreen.delays != nullptr)
        onScreen.delays->show(number, intoDelay / fullLevel, heldBack);
}

/// What the track gives to its echoes. False when that is nothing, and then `in` stays as it is. The entrance is the
/// same one for every track. `playedHere` gets what the track sends without `entrance`, when a Duck listens.
bool EchoesOnInsert::goInto(
    Track& track, SmoothGain entrance, StereoBlock sound, StereoBlock in, std::span<float> playedHere)
{
    const bool isListening = !playedHere.empty();
    if (isListening)
        std::ranges::fill(playedHere, 0.0f);
    if (isNothing(track.amount))
        return false;
    const bool isClosed = entrance.isStill() && entrance.now() == 0;
    if (isClosed && !isListening)
        return false;
    for (std::size_t frame = 0; frame < in.left.size(); ++frame) {
        const float amount = track.amount.next();
        const float left = amount * sound.left[frame];
        const float right = amount * sound.right[frame];
        if (isListening)
            playedHere[frame] = std::max(std::abs(left), std::abs(right));
        const float open = entrance.next();
        in.left[frame] = open * left;
        in.right[frame] = open * right;
    }
    return !isClosed;
}

/// Works out at once how the echoes go on without any new sound, and fades that.
void EchoesOnInsert::end(Place& place)
{
    const StereoBlock last = twoSides(ending, fadeFrames);
    for (Track& track : place.tracks) {
        if (!track.hasEchoes()) {
            track.delay.clear();
            track.reverb.clear();
            continue;
        }
        last.clear();
        const auto endOne = [&](auto* echoes) {
            if (echoes == nullptr)
                return;
            echoes->addTo(last, {silence, silence});
            echoes->clear();
        };
        endOne(track.delay.get());
        endOne(track.reverb.get());
        fadeOut(last);
        add(track.ends.roomForAnother(), last);
        place.entrance.jumpTo(0); // What sounds at this moment must not come in with a jump.
    }
}

void EchoesOnInsert::end()
{
    for (Place& place : places)
        if (place.isInUse)
            end(place);
}

void EchoesOnInsert::leaveSong(const std::array<float, trackCount>& gains)
{
    end();
    const StereoBlock last = twoSides(ending, fadeFrames);
    for (Place& place : places) {
        for (std::size_t each = 0; each < gains.size(); ++each) {
            Track& track = place.tracks[each];
            if (track.ends.isEmpty())
                continue;
            last.clear();
            track.ends.addTo(last, gains[each]);
            add(track.endsOfSongBefore.roomForAnother(), last);
        }
        place.kind = Kind::none;
        place.isInUse = false;
    }
}

void EchoesOnInsert::addEndsOfSongBefore(std::size_t number, const TrackBlocks& earlier)
{
    for (std::size_t each = 0; each < earlier.size(); ++each)
        places[number].tracks[each].endsOfSongBefore.addTo(earlier[each]);
}

bool EchoesOnInsert::isRinging() const
{
    return std::ranges::any_of(places, [](const Place& place) {
        return place.isInUse && std::ranges::any_of(place.tracks, &Track::isRinging);
    });
}

bool EchoesOnInsert::isSilent() const
{
    return !isRinging() && std::ranges::all_of(places, [](const Place& place) {
        return std::ranges::all_of(
            place.tracks, [](const Track& track) { return track.endsOfSongBefore.isEmpty(); });
    });
}

bool EchoesOnInsert::isAtRest() const
{
    return isSilent() && std::ranges::all_of(places, [](const Place& place) {
        return std::ranges::all_of(place.tracks, &Track::isAtRest);
    });
}

} // namespace iconsequence
