#include "synth/mix/Mixer.h"

#include "core/playback/SilentTracks.h"
#include "synth/mix/Headroom.h"
#include "synth/mix/ShortFade.h"

#include <algorithm>
#include <cmath>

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

float loudestSample(std::span<const float> samples)
{
    float loudest = 0;
    for (const float sample : samples)
        loudest = std::max(loudest, std::abs(sample));
    return loudest;
}

std::array<float, rowCount> levelsOfGroups(const TrackBlocks& tracks, const TrackBlocks& earlier)
{
    std::array<float, rowCount> levels{};
    for (std::size_t group = 0; group < levels.size(); ++group)
        for (int frame = 0; frame < tracks[0].frames(); ++frame) {
            float left = 0, right = 0;
            for (std::size_t track = group * tracksInPattern; track < (group + 1) * tracksInPattern; ++track) {
                left += tracks[track].left[frame] + earlier[track].left[frame];
                right += tracks[track].right[frame] + earlier[track].right[frame];
            }
            levels[group] = std::max({levels[group], std::abs(left), std::abs(right)});
        }
    return levels;
}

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
    , effects(sampleRate, mostFrames)
    , masterEffects(sampleRate, mostFrames, Limiter::ceiling)
    , ending(2 * static_cast<std::size_t>(shortFadeFrames(sampleRate)))
    , clickDelay(sampleRate, EffectChain::mostDelayFrames(sampleRate))
    , clicks(2 * static_cast<std::size_t>(mostFrames))
{
    ends.prepare(shortFadeFrames(sampleRate));
    if (limiting == Limiting::byMixer)
        limiter.emplace(sampleRate);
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
    if (masterEffects.end(last, effects.end(last)))
        add(ends.roomForAnother(), last, masterGain.now());
}

void Mixer::leaveSong()
{
    std::array<float, rowCount> groups{};
    std::ranges::transform(groupGains, groups.begin(), &SmoothGain::now);
    const StereoBlock last = roomForEnd();
    const float gain = masterGain.now();
    if (masterEffects.leaveSong(last, effects.leaveSong(last, gain, groups), gain))
        add(ends.roomForAnother(), last, gain);
    startAfresh();
}

void Mixer::startAfresh()
{
    isFirstMix = true;
    groupsJump = !effects.isRingingInTracks();
    masterJumps = !effects.isRinging() && !masterEffects.isRinging();
    masterEffects.startAfresh(effects.isRinging());
    effects.startAfresh();
}

std::array<float, trackCount> Mixer::faders() const
{
    std::array<float, trackCount> now{};
    for (std::size_t track = 0; track < now.size(); ++track)
        now[track] = gains[track].now() * groupGains[track / tracksInPattern].now() * masterGain.now();
    return now;
}

void Mixer::turnDownGroups(const TrackBlocks& tracks)
{
    for (std::size_t group = 0; group < groupGains.size(); ++group) {
        const auto four = std::span(tracks).subspan(group * tracksInPattern, tracksInPattern);
        for (int frame = 0; frame < tracks[0].frames(); ++frame) {
            const float now = groupGains[group].next();
            for (const StereoBlock& track : four) {
                track.left[frame] *= now;
                track.right[frame] *= now;
            }
        }
    }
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
        settings.onScreen.sound,
        settings.onScreen.compressors,
        settings.onScreen.compressor,
        settings.onScreen.reverbs);
    for (std::size_t group = 0; group < groupGains.size(); ++group)
        follow(groupGains[group], faders.groups[group], isFirstMix && groupsJump);
    turnDownGroups(tracks);

    out.clear();
    Levels levels{.groups = levelsOfGroups(tracks, earlier)};
    for (std::size_t track = 0; track < tracks.size(); ++track) {
        for (std::size_t frame = 0; frame < out.left.size(); ++frame) {
            const float left = tracks[track].left[frame];
            const float right = tracks[track].right[frame];
            out.left[frame] += left;
            out.right[frame] += right;
            levels.tracks[track] = std::max({levels.tracks[track],
                std::abs(left + earlier[track].left[frame]),
                std::abs(right + earlier[track].right[frame])});
        }
    }
    effects.addTo(out, tracks, settings.rack, settings.stepFrames, settings.onScreen.reverbs, settings.onScreen.sends);
    masterEffects.letThrough(
        out, settings.masterEffects, settings.stepFrames, settings.place, settings.onScreen);
    follow(masterGain, faders.master, isFirstMix && masterJumps);
    for (std::size_t frame = 0; frame < out.left.size(); ++frame) {
        const float now = masterGain.next();
        out.left[frame] *= now;
        out.right[frame] *= now;
    }
    const StereoBlock& songBefore = earlier.front();
    for (std::size_t track = 1; track < earlier.size(); ++track)
        add(songBefore, earlier[track]);
    masterEffects.letThroughOfSongBefore(songBefore);
    add(out, songBefore);
    ends.addTo(out);
    levels.song = std::max(loudestSample(out.left), loudestSample(out.right));
    follow(clickGain, placeOf(click.volume), isFirstMix);
    clickDelay.waitFor(masterEffects.delayFrames(settings.masterEffects));
    addClick(out, click.samples);
    isFirstMix = false;

    if (!limiter)
        return levels;
    limiter->process(out);
    levels.left = loudestSample(out.left);
    levels.right = loudestSample(out.right);
    return levels;
}

} // namespace iconsequence
