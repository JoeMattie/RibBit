#include "synth/mix/Mixer.h"

#include "core/playback/SilentTracks.h"
#include "synth/mix/Headroom.h"
#include "synth/mix/ShortFade.h"

#include <algorithm>
#include <cmath>
#include <variant>

namespace iconsequence {

namespace {

constexpr double gainSeconds = 0.02;

/// Half a number. A person moves a fader by a whole one at least, so only a slide of automation makes smaller moves.
constexpr float smallMove = placeOfFader(0.5f);

float placeOf(Volume volume)
{
    return placeOfFader(static_cast<float>(volume.value()));
}

StereoBlock twoSides(std::span<float> samples)
{
    return {samples.first(samples.size() / 2), samples.last(samples.size() / 2)};
}

} // namespace

FaderPlaces fadersOf(const Song& song)
{
    FaderPlaces places{.isSilent = silentTracks(song), .master = placeOf(song.masterVolume)};
    const auto placeOfVolume = [](const auto& settings) { return placeOf(settings.volume); };
    std::ranges::transform(song.tracks, places.tracks.begin(), placeOfVolume);
    std::ranges::transform(song.trackGroups, places.groups.begin(), placeOfVolume);
    return places;
}

/// A track is full at about one loud note with its fader at 100%, and the song where the limiter begins. One number cannot
/// do both: a song reaches the level of one note with its first track.
MeterPlaces metersOf(const Levels& levels)
{
    const auto placeOfLevel = [](float level, float full) { return std::min(level / full, 1.0f); };
    MeterPlaces places{.master = placeOfLevel(levels.song, Limiter::ceiling)};
    std::ranges::transform(levels.tracks, places.tracks.begin(),
                           [&](float level) { return placeOfLevel(level, fullLevel); });
    std::ranges::transform(levels.groups, places.groups.begin(),
                           [&](float level) { return placeOfLevel(level, Limiter::ceiling); });
    return places;
}

Mixer::Mixer(double sampleRate, int mostFrames, Limiting limiting)
    : gainFrames(static_cast<int>(gainSeconds * sampleRate))
    , quickFrames(shortFadeFrames(sampleRate))
    , sidechains(trackCount * static_cast<std::size_t>(mostFrames))
    , effects(sampleRate, mostFrames)
    , groups(sampleRate, mostFrames)
    , masterEffects(sampleRate, mostFrames, Limiter::ceiling)
    , ending(2 * static_cast<std::size_t>(shortFadeFrames(sampleRate)))
    , clickDelay(sampleRate, mostDelayFrames(sampleRate))
    , clicks(2 * static_cast<std::size_t>(mostFrames))
{
    ends.prepare(shortFadeFrames(sampleRate));
    if (limiting == Limiting::byMixer)
        limiter.emplace(sampleRate);
}

void Mixer::makeRoomFor(const Song& song)
{
    groups.makeRoomFor(song);
    masterEffects.makeRoomFor(song.masterEffects);
}

StereoBlock Mixer::roomForEnd()
{
    const StereoBlock room = twoSides(ending);
    room.clear();
    return room;
}

void Mixer::endEffects()
{
    const StereoBlock last = roomForEnd();
    const bool isAnything = groups.end(last, effects.end(last), volumesOfGroups());
    if (masterEffects.end(last, isAnything))
        add(ends.roomForAnother(), last, masterGain.now());
}

void Mixer::leaveSong()
{
    const GroupEffects::Gains volumes = volumesOfGroups();
    const StereoBlock last = roomForEnd();
    const float gain = masterGain.now();
    const bool isAnything = groups.leaveSong(last, effects.leaveSong(last, gain, volumes), volumes, gain);
    if (masterEffects.leaveSong(last, isAnything, gain))
        add(ends.roomForAnother(), last, gain);
    startAfresh();
}

void Mixer::startAfresh()
{
    isFirstMix = true;
    const bool ringsInTracks = effects.isRingingInTracks();
    for (std::size_t group = 0; group < groupsJump.size(); ++group)
        groupsJump[group] = !ringsInTracks && !groups.isRinging(group);
    const bool rings = effects.isRinging() || groups.isRinging();
    masterJumps = !rings && !masterEffects.isRinging();
    masterEffects.startAfresh(rings);
    groups.startAfresh(ringsInTracks);
    effects.startAfresh();
}

GroupEffects::Gains Mixer::volumesOfGroups() const
{
    GroupEffects::Gains volumes{};
    std::ranges::transform(groupGains, volumes.begin(), &SmoothGain::now);
    return volumes;
}

std::array<float, trackCount> Mixer::faders() const
{
    std::array<float, trackCount> now{};
    for (std::size_t track = 0; track < now.size(); ++track)
        now[track] = gains[track].now() * groupGains[track / tracksInPattern].now() * masterGain.now();
    return now;
}

SidechainLevels Mixer::listenTo(const TrackBlocks& tracks, const MixSettings& settings)
{
    SidechainLevels levels;
    const auto listen = [&](const HeardEffect& effect) {
        const auto* compressor = std::get_if<HeardCompressor>(&effect);
        if (compressor == nullptr || !compressor->isOn || compressor->sidechain.value() == 0)
            return;
        const auto track = static_cast<std::size_t>(compressor->sidechain.value() - 1);
        if (!levels[track].empty())
            return;
        const auto& [left, right] = tracks[track];
        const std::size_t mostFrames = sidechains.size() / trackCount;
        const std::span<float> loudness = std::span(sidechains).subspan(track * mostFrames, left.size());
        for (std::size_t frame = 0; frame < loudness.size(); ++frame)
            loudness[frame] = headroom / fullLevel * std::max(std::abs(left[frame]), std::abs(right[frame]));
        levels[track] = loudness;
    };
    std::ranges::for_each(settings.rack.effects, listen);
    for (const HeardGroup& group : settings.groupEffects)
        std::ranges::for_each(group, listen);
    std::ranges::for_each(settings.masterEffects, listen);
    return levels;
}

void Mixer::turnDownGroups(const TrackBlocks& tracks)
{
    for (std::size_t group = 0; group < groupGains.size(); ++group) {
        const auto four = std::span(tracks).subspan(group * tracksInPattern, tracksInPattern);
        const StereoBlock sound = groups.soundOf(group);
        for (int frame = 0; frame < tracks[0].frames(); ++frame) {
            const float now = groupGains[group].next();
            for (const StereoBlock& track : four) {
                track.left[frame] *= now;
                track.right[frame] *= now;
            }
            if (groups.isInUse()) {
                sound.left[frame] *= now;
                sound.right[frame] *= now;
            }
        }
    }
}

/// Each as it goes into the mix, but for the time that it still waits there.
std::array<float, rowCount> Mixer::levelsOfGroups(const TrackBlocks& tracks, const TrackBlocks& earlier)
{
    std::array<float, rowCount> levels{};
    const bool haveEffects = groups.isInUse();
    for (std::size_t group = 0; group < levels.size(); ++group) {
        const StereoBlock sound = groups.soundOf(group);
        for (int frame = 0; frame < tracks[0].frames(); ++frame) {
            float left = haveEffects ? sound.left[frame] : 0;
            float right = haveEffects ? sound.right[frame] : 0;
            for (std::size_t track = group * tracksInPattern; track < (group + 1) * tracksInPattern; ++track) {
                left += (haveEffects ? 0 : tracks[track].left[frame]) + earlier[track].left[frame];
                right += (haveEffects ? 0 : tracks[track].right[frame]) + earlier[track].right[frame];
            }
            levels[group] = std::max({levels[group], std::abs(left), std::abs(right)});
        }
    }
    return levels;
}

void Mixer::addClick(StereoBlock out, std::span<const float> samples)
{
    const StereoBlock click = twoSides(clicks).part(0, out.frames());
    for (std::size_t frame = 0; frame < out.left.size(); ++frame) {
        const float now = clickGain.next(); // Also without a click, so that the next one has the right volume.
        click.left[frame] = click.right[frame] = samples.empty() ? 0 : now * samples[frame];
    }
    if (samples.empty() && clickDelay.isSilent())
        return;
    clickDelay.letThrough(click);
    add(out, click);
}

Levels Mixer::mix(const MixSettings& settings,
    const TrackBlocks& tracks,
    const TrackBlocks& earlier,
    StereoBlock out,
    const MetronomeClick& click)
{
    const int framesOfFaders = settings.fadersAreQuick ? quickFrames : gainFrames;
    const auto follow = [framesOfFaders](SmoothGain& gain, float target, bool jumps, float open = 1) {
        if (jumps)
            gain.jumpTo(target);
        else if (std::abs(target - gain.target()) < open * smallMove)
            gain.followTo(target, framesPerSlide);
        else
            gain.moveTo(target, framesOfFaders);
    };

    const SidechainLevels listenedTo = listenTo(tracks, settings);
    const FaderPlaces& faders = settings.faders;
    for (std::size_t track = 0; track < tracks.size(); ++track) {
        SmoothGain& gain = gains[track];
        follow(gain, faders.isSilent[track] ? 0.0f : headroom * faders.tracks[track], isFirstMix, headroom);
        for (std::size_t frame = 0; frame < out.left.size(); ++frame) {
            const float now = gain.next();
            tracks[track].left[frame] *= now;
            tracks[track].right[frame] *= now;
        }
    }
    effects.filter(tracks,
        earlier,
        settings.rack,
        settings.place,
        settings.stepFrames,
        settings.onScreen.sounds,
        settings.onScreen.compressors,
        settings.onScreen.compressor,
        settings.onScreen.gates,
        settings.onScreen.reverbs,
        settings.onScreen.loudnessIn,
        listenedTo);
    groups.letThrough(
        tracks, settings.groupEffects, settings.stepFrames, settings.place, settings.onScreen, listenedTo);
    for (std::size_t group = 0; group < groupGains.size(); ++group)
        follow(groupGains[group], faders.groups[group], isFirstMix && groupsJump[group]);
    turnDownGroups(tracks);

    out.clear();
    Levels levels{.groups = levelsOfGroups(tracks, earlier)};
    for (std::size_t track = 0; track < tracks.size(); ++track) {
        if (!groups.isInUse())
            add(out, tracks[track]);
        for (std::size_t frame = 0; frame < out.left.size(); ++frame) {
            const float left = tracks[track].left[frame];
            const float right = tracks[track].right[frame];
            levels.tracks[track] = std::max({levels.tracks[track],
                std::abs(left + earlier[track].left[frame]),
                std::abs(right + earlier[track].right[frame])});
        }
    }
    effects.addTo(out,
        tracks,
        settings.rack,
        settings.stepFrames,
        settings.onScreen.reverbs,
        settings.onScreen.sends,
        settings.onScreen.delays);
    groups.addTo(out);
    masterEffects.letThrough(
        out, settings.masterEffects, settings.stepFrames, settings.place, settings.onScreen, listenedTo);
    follow(masterGain, faders.master, isFirstMix && masterJumps);
    for (std::size_t frame = 0; frame < out.left.size(); ++frame) {
        const float now = masterGain.next();
        out.left[frame] *= now;
        out.right[frame] *= now;
    }
    groups.addUpSongBefore(earlier);
    const StereoBlock& songBefore = earlier.front();
    masterEffects.letThroughOfSongBefore(songBefore);
    add(out, songBefore);
    ends.addTo(out);
    levels.song = out.loudest();
    follow(clickGain, placeOf(click.volume), isFirstMix);
    const ClicksApart place = click.apart.value_or(ClicksApart{out});
    clickDelay.waitFor(delayOfEffects(settings.groupEffects, settings.masterEffects) + place.framesLater);
    addClick(place.block, click.samples);
    isFirstMix = false;

    if (!limiter)
        return levels;
    limiter->process(out);
    levels.left = loudestSample(out.left);
    levels.right = loudestSample(out.right);
    return levels;
}

} // namespace iconsequence
