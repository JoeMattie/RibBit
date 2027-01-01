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

/// By the compressors, gates and filters in all racks.
RecentLevels::Wanted tracksListenedTo(const MixSettings& settings)
{
    RecentLevels::Wanted wanted{};
    const auto look = [&wanted](const HeardEffect& effect) {
        Sidechain sidechain{0};
        if (const auto* compressor = std::get_if<HeardCompressor>(&effect))
            sidechain = compressor->sidechain;
        else if (const auto* gate = std::get_if<HeardGate>(&effect))
            sidechain = gate->sidechain;
        else if (const auto* filter = std::get_if<HeardFilter>(&effect))
            sidechain = filter->sidechain;
        if (sidechain.value() > 0 && isSwitchedOn(effect))
            wanted[static_cast<std::size_t>(sidechain.value() - 1)] = true;
    };
    forEachEffect(settings, look);
    return wanted;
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
    , levelsOfTracks(mostFrames, mostDelayFrames(sampleRate))
    , effects(sampleRate, mostFrames)
    , groups(sampleRate, mostFrames)
    , beforeGroups(mostFrames)
    , masterEffects(sampleRate, mostFrames, Limiter::ceiling)
    , ending(2 * static_cast<std::size_t>(shortFadeFrames(sampleRate)) * (1 + rowCount))
    , clickDelay(sampleRate, mostDelayFrames(sampleRate))
    , clicks(2 * static_cast<std::size_t>(mostFrames))
{
    ends.prepare(shortFadeFrames(sampleRate));
    if (limiting == Limiting::byMixer)
        limiter.emplace(sampleRate);
}

void Mixer::makeRoomFor(const Song& song)
{
    effects.makeRoomFor(song);
    groups.makeRoomFor(song);
    masterEffects.makeRoomFor(song.masterEffects);
}

Mixer::Ends Mixer::roomForEnds()
{
    std::ranges::fill(ending, 0.0f);
    const std::size_t each = ending.size() / (1 + rowCount);
    const auto roomAt = [&](std::size_t number) { return twoSides(std::span(ending).subspan(number * each, each)); };
    Ends room{.master = roomAt(0)};
    for (std::size_t group = 0; group < room.groups.size(); ++group)
        room.groups[group] = roomAt(1 + group);
    return room;
}

void Mixer::endEffects()
{
    const auto [last, lastOfGroups] = roomForEnds();
    const bool isAnything = groups.end(last, effects.end(last, lastOfGroups), lastOfGroups, volumesOfGroups());
    if (masterEffects.end(last, isAnything))
        add(ends.roomForAnother(), last, masterGain.now());
}

void Mixer::leaveSong()
{
    const GroupEffects::Gains volumes = volumesOfGroups();
    const auto [last, lastOfGroups] = roomForEnds();
    const float gain = masterGain.now();
    const bool rackEnds = effects.leaveSong(last, gain, volumes, lastOfGroups);
    const bool isAnything = groups.leaveSong(last, rackEnds, lastOfGroups, volumes, gain);
    if (masterEffects.leaveSong(last, isAnything, gain))
        add(ends.roomForAnother(), last, gain);
    startAfresh();
}

void Mixer::startAfresh()
{
    isFirstMix = true;
    levelsOfTracks.forget();
    std::array<bool, rowCount> ringBefore{};
    for (std::size_t group = 0; group < ringBefore.size(); ++group) {
        ringBefore[group] = effects.isRingingInTracks() || effects.ringsIntoGroup(group);
        groupsJump[group] = !ringBefore[group] && !groups.isRinging(group);
    }
    const bool rings = effects.isRinging() || groups.isRinging();
    masterJumps = !rings && !masterEffects.isRinging();
    masterEffects.startAfresh(rings);
    groups.startAfresh(ringBefore);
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

TrackBlocks Mixer::copyOf(const TrackBlocks& tracks)
{
    const TrackBlocks copy = beforeGroups.blocks(tracks.front().frames());
    for (std::size_t track = 0; track < tracks.size(); ++track) {
        std::ranges::copy(tracks[track].left, copy[track].left.begin());
        std::ranges::copy(tracks[track].right, copy[track].right.begin());
    }
    return copy;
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

    const Sidechains sidechains{
        .sounds = levelsOfTracks.listenTo(tracks, tracksListenedTo(settings)), .notes = settings.notes};
    const FaderPlaces& faders = settings.faders;
    const auto weightedVelocity = [](std::uint8_t velocity, float gain) -> std::uint8_t {
        if (velocity == 0 || gain <= 0.0f)
            return 0;
        const int scaled = static_cast<int>(std::lround(static_cast<float>(velocity) * gain));
        return static_cast<std::uint8_t>(std::clamp(scaled, 1, 127));
    };
    Sidechains trackSidechains = sidechains;
    Sidechains masterSidechains = sidechains;
    for (std::size_t track = 0; track < tracks.size(); ++track) {
        const std::uint8_t rawVel = sidechains.notes.velocity[track];
        const std::uint8_t rawPitchVel = sidechains.notes.pitchVelocity[track];
        const std::uint8_t rawPitch = sidechains.notes.pitch[track];
        const float trackFader = faders.isSilent[track] ? 0.0f : faders.tracks[track];
        const float masterFader = trackFader * faders.groups[track / tracksInPattern];
        trackSidechains.notes.velocity[track] = weightedVelocity(rawVel, trackFader);
        masterSidechains.notes.velocity[track] = weightedVelocity(rawVel, masterFader);
        const std::uint8_t trackPVel = weightedVelocity(rawPitchVel, trackFader);
        trackSidechains.notes.pitchVelocity[track] = trackPVel;
        trackSidechains.notes.pitch[track] = trackPVel > 0 ? rawPitch : 0;
        const std::uint8_t masterPVel = weightedVelocity(rawPitchVel, masterFader);
        masterSidechains.notes.pitchVelocity[track] = masterPVel;
        masterSidechains.notes.pitch[track] = masterPVel > 0 ? rawPitch : 0;
    }
    for (std::size_t track = 0; track < tracks.size(); ++track) {
        SmoothGain& gain = gains[track];
        follow(gain, faders.isSilent[track] ? 0.0f : headroom * faders.tracks[track], isFirstMix, headroom);
        turnDown(tracks[track], gain);
    }
    effects.filter(tracks,
        earlier,
        settings.rack,
        settings.place,
        settings.stepFrames,
        settings.onScreen,
        trackSidechains);
    const int rackDelay = effects.framesLateOf(settings.rack);
    groups.begin(tracks, settings.groupEffects, effects.goesToGroups(settings.rack.goals), rackDelay);
    GroupsInMix groupsInMix;
    if (groups.isInUse()) { // Also a little longer than anything goes there, for the sends that still turn down.
        groupsInMix.tracks = copyOf(tracks);
        for (std::size_t group = 0; group < groupsInMix.into.size(); ++group)
            groupsInMix.into[group] = groups.soundOf(group);
    }
    for (std::size_t group = 0; group < groupGains.size(); ++group)
        follow(groupGains[group], faders.groups[group], isFirstMix && groupsJump[group]);
    auto gainsOfSums = groupGains; // Each group as one sound gets the same as its tracks, but later.
    for (std::size_t group = 0; group < groupGains.size(); ++group)
        for (const StereoBlock& track : std::span(tracks).subspan(group * tracksInPattern, tracksInPattern)) {
            groupGains[group] = gainsOfSums[group];
            turnDown(track, groupGains[group]);
        }

    out.clear();
    Levels levels;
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
        settings.onScreen,
        groupsInMix,
        settings.place,
        trackSidechains);
    groups.letThrough(settings.groupEffects, settings.stepFrames, settings.place, settings.onScreen, trackSidechains);
    if (groups.isInUse())
        for (std::size_t group = 0; group < gainsOfSums.size(); ++group)
            turnDown(groups.soundOf(group), gainsOfSums[group]);
    levels.groups = levelsOfGroups(tracks, earlier);
    groups.addTo(out);
    masterEffects.letThrough(out,
        settings.masterEffects,
        settings.stepFrames,
        settings.place,
        settings.onScreen,
        masterSidechains.later(groups.delayFrames(settings.groupEffects)));
    follow(masterGain, faders.master, isFirstMix && masterJumps);
    turnDown(out, masterGain);
    groups.addUpSongBefore(earlier);
    const StereoBlock& songBefore = earlier.front();
    masterEffects.letThroughOfSongBefore(songBefore);
    add(out, songBefore);
    ends.addTo(out);
    levels.song = out.loudest();
    follow(clickGain, placeOf(click.volume), isFirstMix);
    const ClicksApart place = click.apart.value_or(ClicksApart{out});
    const int delay = delayOfEffects(rackDelay, settings.groupEffects, settings.masterEffects);
    clickDelay.waitFor(delay + place.framesLater);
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
