#include "synth/engine/SongPlayer.h"

#include "synth/mix/ShortFade.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <span>
#include <utility>

namespace iconsequence {

// An export keeps a player on the stack of its thread. A Mac gives that 512 KB, and Windows gives a program 1 MB.
static_assert(sizeof(SongPlayer) <= 24 * 1024);

namespace {

constexpr int longestSlice = 512;
constexpr double shortestTapSeconds = 0.01; // A key that goes down and up between two blocks is still heard.
constexpr double secondsAhead = 0.022; // Effects take 20 ms to a new setting, and some of them go in pieces.

void keepLoudest(Levels& loudest, const Levels& levels)
{
    for (std::size_t track = 0; track < levels.tracks.size(); ++track)
        loudest.tracks[track] = std::max(loudest.tracks[track], levels.tracks[track]);
    for (std::size_t group = 0; group < levels.groups.size(); ++group)
        loudest.groups[group] = std::max(loudest.groups[group], levels.groups[group]);
    loudest.song = std::max(loudest.song, levels.song);
    loudest.left = std::max(loudest.left, levels.left);
    loudest.right = std::max(loudest.right, levels.right);
}

bool isStartOrStop(const PlayerCommand& command)
{
    return std::holds_alternative<PlayFromStep>(command) || std::holds_alternative<StopPlaying>(command);
}

bool isNoteStart(const NoteEvent& event)
{
    return std::holds_alternative<NoteStart>(event.action);
}

bool isGlide(const NoteEvent& event)
{
    const auto* start = std::get_if<NoteStart>(&event.action);
    return start && start->note.glide;
}

/// Whether it follows the place in the song.
bool goesByPlace(const Effect& effect)
{
    const auto* filter = std::get_if<TrackFilter>(&effect);
    const auto* distortion = std::get_if<Distortion>(&effect);
    const auto* ringMod = std::get_if<RingMod>(&effect);
    return isSwitchedOn(effect) && (std::holds_alternative<Pumper>(effect) || std::holds_alternative<Tremolo>(effect)
        || std::holds_alternative<Chorus>(effect)
        || std::holds_alternative<Stutter>(effect)
        || std::holds_alternative<Flanger>(effect)
        || (filter != nullptr && filter->wobble != Wobble{0})
        || (distortion != nullptr && distortion->magic != DistortionMagic{0})
        || (ringMod != nullptr && (ringMod->wobble != RingModWobble{0} || ringMod->followNotes)));
}

bool hasEffectByPlace(const Song& song)
{
    const auto isIn = [](const auto& effects) { return std::ranges::any_of(effects, goesByPlace); };
    return isIn(song.effects) || std::ranges::any_of(song.trackGroups, isIn, &TrackGroupSettings::effects)
        || isIn(song.masterEffects);
}

Layer layerOf(const Touch& touch)
{
    return touch.kind == Touch::Kind::preview ? Layer::preview : Layer::main;
}

/// Null while nobody looks.
template <typename Watched>
Watched* ifOnScreen(Watched* watched)
{
    return watched != nullptr && watched->areWatched() ? watched : nullptr;
}

} // namespace

SongPlayer::SongPlayer(double sampleRateToUse, PlayOptions options, Limiting limiting)
    : sampleRate(sampleRateToUse)
    , sequencer(sampleRateToUse)
    , synth(sampleRateToUse)
    , mixer(sampleRateToUse, longestSlice, limiting)
    , buffers(longestSlice)
    , earlierBuffers(longestSlice)
    , framesAhead(static_cast<int>(secondsAhead * sampleRateToUse))
    , metronome(sampleRateToUse, longestSlice)
    , sliceFrames(std::clamp(static_cast<int>(Sequencer::shortestStep(sampleRateToUse)), 1, longestSlice))
{
    sequencer.setOptions(options);
    // Beside its own ones, another song sends a Stop when it takes over, or up to two when a Stop is for both.
    constexpr std::size_t mostCommands = mostWaiting + 2;
    waiting.reserve(mostCommands);
    // A command sends at most three events for each track. A play cuts off both layers and starts the song's note.
    // A stop releases both and ends a short tap. The start that carryOnFrom() asks for counts as one more command.
    constexpr std::size_t mostEventsOfCommands = (mostCommands + 1) * 3 * trackCount;
    constexpr std::size_t mostReleases = 2 * trackCount; // One on each layer.
    events.reserve(mostEventsOfCommands + Sequencer::mostEvents(longestSlice, sampleRate) + mostReleases);
}

void SongPlayer::carryOnFrom(const SongPlayer& old)
{
    sequencer.carryOnFrom(old.sequencer);
    eqSolo = old.eqSolo;
    maximizerCompare = old.maximizerCompare;
    heard = old.heard;
    stepSeen = old.stepSeen;
    metronome.setOn(old.metronome.isOn());
    hasKeptSound = old.hasKeptSound;
    returnsTo = old.returnsTo;
    waiting = old.waiting;
}

bool SongPlayer::isAtRest() const
{
    const auto sounds = [](const SoundedNote& note) { return note.state != Sounding::nothing; };
    const bool isBusy = sequencer.state() == PlayState::playing || !waiting.empty() || heard.hasChanges();
    return !isBusy && synth.isSilent() && mixer.isAtRest() && metronome.isSilent()
        && std::ranges::none_of(sounded, sounds) && std::ranges::none_of(previews, sounds);
}

bool SongPlayer::takeRefusal()
{
    const bool jumpWasRefused = sequencer.takeRefusedJump();
    return std::exchange(playWasRefused, false) || jumpWasRefused;
}

Levels SongPlayer::render(const PlayableSong& song,
    StereoBlock out,
    StepTimes* times,
    std::uint64_t lastCommand,
    const std::optional<ClicksApart>& clicks)
{
    Levels loudest;
    for (int start = 0; start < out.frames();) {
        beginSlice(song.song());
        const StereoBlock slice = out.part(start, framesOfSlice(song, out.frames() - start));
        std::optional<ClicksApart> clicksOfSlice = clicks;
        if (clicksOfSlice)
            clicksOfSlice->block = clicks->block.part(start, slice.frames());
        keepLoudest(loudest, renderSlice(song, slice, times, lastCommand, clicksOfSlice));
        sliceHasBegun = false;
        start += slice.frames();
        if (framesOfCut > 0 && (framesOfCut -= slice.frames()) == 0)
            mixer.endEffects();
    }
    return loudest;
}

std::optional<std::int64_t> SongPlayer::framesUntilNextStep(const PlayableSong& song)
{
    beginSlice(song.song());
    if (sequencer.state() != PlayState::playing)
        return std::nullopt;
    return sequencer.framesLeftInStep(song.song());
}

/// It may be called more than once for a slice.
void SongPlayer::beginSlice(const Song& song)
{
    if (!std::exchange(sliceHasBegun, true))
        events.clear();
    noticeOtherSong(song);
    carryOutWaiting(song);
    returnToNotes(song);
}

/// With automation, a pumper, a tremolo or a filter with Wobble, every step begins with a slice, so that everything
/// comes exactly on time. An effect that has just been switched off or taken out needs that until no track goes through
/// it any more. The mix also sets out for the next step at the beginning of a slice, and never in the first few frames
/// of a step.
int SongPlayer::framesOfSlice(const PlayableSong& song, int framesLeft) const
{
    std::int64_t most = std::min(sliceFrames, framesLeft);
    if (framesOfCut > 0)
        most = std::min<std::int64_t>(most, framesOfCut);
    const bool goesBySteps = !song.automation().isEmpty() || hasEffectByPlace(song.song()) || mixer.goesBySteps()
        || returnsTo;
    if (!goesBySteps || sequencer.state() != PlayState::playing)
        return static_cast<int>(most);
    const std::int64_t untilNextStep = sequencer.framesLeftInStep(song.song());
    if (untilNextStep == 0)
        return static_cast<int>(std::min<std::int64_t>(most, framesPerSlide));
    const auto& place = sequencer.position().place;
    const int framesBefore = stepSeen == sequencer.stepsStarted() ? framesInStep : 0; // A new Play has just begun it.
    const bool isInPieces = framesBefore < framesPerSlide || (place && !song.automation().slidesIn(*place).empty());
    if (isInPieces)
        most = std::min<std::int64_t>(most, framesPerSlide - framesBefore % framesPerSlide);
    for (const int ahead : {framesAhead, mixer.framesOfQuickMoves(), 0})
        if (untilNextStep > ahead)
            most = std::min(most, untilNextStep - ahead);
    return static_cast<int>(most);
}

Levels SongPlayer::renderSlice(const PlayableSong& song,
    StereoBlock out,
    StepTimes* times,
    std::uint64_t lastCommand,
    const std::optional<ClicksApart>& clicks)
{
    const std::size_t firstSongEvent = events.size();
    if (times)
        times->beforePart(sequencer, song.song(), lastCommand, hasKeptSound);
    metronome.beforePart(sequencer, song.song());
    sequencer.render(song.song(), out.frames(), events);
    if (hasKeptSound)
        events.erase(events.begin() + static_cast<std::ptrdiff_t>(firstSongEvent), events.end());
    if (times)
        times->afterPart(sequencer, song.song(), out.frames());
    const std::span<const float> click = metronome.afterPart(sequencer, out.frames());
    releaseSounded(firstSongEvent, out.frames());
    const bool stepHasBegun = std::exchange(stepSeen, sequencer.stepsStarted()) != sequencer.stepsStarted();
    const bool isAutomated = followAutomation(song, out.frames(), stepHasBegun);
    if (stepHasBegun && sequencer.startedAnew() && synth.isSilent())
        mixer.startAfresh(); // The first note must not begin while faders and effects are still on their way.
    const TrackBlocks tracks = buffers.blocks(out.frames());
    const TrackBlocks earlier = earlierBuffers.blocks(out.frames());
    const double stepFrames = sequencer.stepLength(song.song());
    synth.render(events, isAutomated ? heard.instruments() : song.instruments(), stepFrames, tracks, earlier);
    MixSettings settings = mixToHear(song, out.frames(), isAutomated);
    if (eqSolo && eqSolo->band < Eq::bandCount) {
        const auto& ids = song.song().effectIdentities.value;
        const auto found = std::ranges::find_if(ids, [&](Identity id) { return id.tag() == eqSolo->effect; });
        if (found != ids.end()) {
            const int place = static_cast<int>(found - ids.begin());
            const Rack rack = rackOf(place);
            const auto index = static_cast<std::size_t>(numberInRack(place) - 1);
            HeardEffect& effect = rack == Rack::tracks ? settings.rack.effects[index]
                : rack == Rack::master                 ? settings.masterEffects[index]
                                                       : settings.groupEffects[static_cast<std::size_t>(*rowOfGroup(rack))][index];
            if (auto* eq = std::get_if<HeardEq>(&effect))
                eq->soloBand = static_cast<std::uint8_t>(eqSolo->band);
        }
    }
    if (maximizerCompare) {
        const auto& ids = song.song().effectIdentities.value;
        const auto found =
            std::ranges::find_if(ids, [&](Identity id) { return id.tag() == maximizerCompare->effect; });
        if (found != ids.end()) {
            const int place = static_cast<int>(found - ids.begin());
            const Rack rack = rackOf(place);
            const auto index = static_cast<std::size_t>(numberInRack(place) - 1);
            HeardEffect& effect = rack == Rack::tracks ? settings.rack.effects[index]
                : rack == Rack::master                 ? settings.masterEffects[index]
                                                       : settings.groupEffects[static_cast<std::size_t>(*rowOfGroup(rack))][index];
            if (auto* maximizer = std::get_if<HeardMaximizer>(&effect))
                maximizer->compare = true;
        }
    }
    settings.place = placeSince(song, out.frames());
    settings.notes = notesFor(settings, song.song(), out.frames());
    settings.onScreen = {.sounds = watchedSounds,
        .compressors = compressorsToShow(),
        .compressor = hasNotes() ? watchedCompressor : nullptr,
        .reverbs = ifOnScreen(watchedReverbs),
        .gates = ifOnScreen(watchedGates),
        .loudnessIn = ifOnScreen(watchedLoudnessIn),
        .cutoffs = ifOnScreen(watchedCutoffs),
        .flangerSweeps = ifOnScreen(watchedFlangerSweeps),
        .delays = ifOnScreen(watchedDelays),
        .sends = watchedSends,
        .stutters = watchedStutters,
        .rounds = watchedRounds,
        .eqs = ifOnScreen(watchedEqs),
        .lufs = ifOnScreen(watchedLufs),
        .bumperHits = ifOnScreen(watchedBumperHits),
        .tremoloSteps = ifOnScreen(watchedTremoloSteps)};
    return mixer.mix(settings, tracks, earlier, out,
                     {click, song.song().masterVolume, clicks}); // So that automation never hides the click.
}

/// Empty when the song stands still, or when it has ended in the slice that began so many frames ago.
std::optional<PlaceInPattern> SongPlayer::placeSince(const PlayableSong& song, int framesAgo) const
{
    if (sequencer.state() != PlayState::playing)
        return std::nullopt;
    return sequencer.placeSince(song.song(), framesAgo, song.starts());
}

/// Of the slice that has just been played. When a pumper or distortion is wanted, no step begins later in it, and a key
/// never does.
SidechainNotes SongPlayer::notesFor(const MixSettings& settings, const Song& song, int frameCount)
{
    bool isNeeded = false, comesEarlier = false;
    forEachEffect(settings, [&](const HeardEffect& effect) {
        if (const auto* pumper = std::get_if<HeardPumper>(&effect)) {
            if (!pumper->isOn || pumper->sidechain.value() == 0)
                return;
            isNeeded = true;
            comesEarlier = comesEarlier || pumper->shift.now < 0;
        } else if (const auto* distortion = std::get_if<HeardDistortion>(&effect)) {
            if (distortion->isOn && distortion->ball == Distortion::Ball::shoot)
                isNeeded = true;
        } else if (const auto* ringMod = std::get_if<HeardRingMod>(&effect)) {
            if (ringMod->isOn && ringMod->followNotes)
                isNeeded = true;
        }
    });
    // After a new Play, no step counts as one that a pumper has seen coming.
    constexpr std::uint32_t outOfSight = 1000;
    SidechainNotes notes{.step = sequencer.stepsStarted() + outOfSight * playsBegun};
    if (!isNeeded)
        return notes;
    for (const NoteEvent& event : events) {
        const auto* start = std::get_if<NoteStart>(&event.action);
        if (start == nullptr)
            continue;
        const auto track = static_cast<std::size_t>(event.track);
        notes.begin.set(track);
        notes.frame[track] = event.frame;
        const auto vel = static_cast<std::uint8_t>(std::clamp(start->note.velocity.value(), 1, 127));
        notes.pitch[track] = static_cast<std::uint8_t>(start->note.pitch.value());
        notes.pitchVelocity[track] = vel;
        if (!start->note.glide)
            notes.velocity[track] = std::max(notes.velocity[track], vel);
    }
    if (comesEarlier && !hasKeptSound)
        notes.ahead = sequencer.stepsAhead(song, frameCount, stepsAhead);
    return notes;
}

/// Null while nobody looks. After Stop, one with a long Release lets go for many seconds. Nobody hears that, so the
/// screen shows none as soon as the last note is over.
WatchedPlaces* SongPlayer::compressorsToShow() const
{
    if (ifOnScreen(watchedCompressors) == nullptr)
        return nullptr;
    if (hasNotes())
        return watchedCompressors;
    watchedCompressors->clear();
    return nullptr;
}

/// Makes the changes of a step that has begun, before its notes are heard. False when the song sounds as it is.
bool SongPlayer::followAutomation(const PlayableSong& song, int frameCount, bool stepHasBegun)
{
    const bool isPlaying = sequencer.state() == PlayState::playing;
    if (std::exchange(wasPlaying, isPlaying) && !isPlaying) {
        heard.endFreezes(); // Or a song that has ended would sound on for ever.
        maximizerCompare.reset();
    }
    const int framesBefore = stepHasBegun ? 0 : framesInStep;
    framesInStep = isPlaying ? framesBefore + frameCount : 0;
    if (!isPlaying)
        heard.endWrites();
    if (song.automation().isEmpty() && !heard.hasChanges())
        return false;
    heard.follow(song);
    if (stepHasBegun)
        heard.beginStep(song, sequencer);
    if (isPlaying && framesBefore % framesPerSlide == 0)
        heard.slide(song, sequencer, sequencer.ticksInColumn(song.song(), frameCount));
    heard.hearWrites(song);
    return true;
}

/// For the slice that has just been played. A note must not begin while faders and effects are still on their way to
/// what its own step changes, so they get there before it. What they open lets old notes through too. That is easy to
/// hear with the faders, and with all that lets sound into a delay or a reverb, which plays it again. So these set out
/// last.
MixSettings SongPlayer::mixToHear(const PlayableSong& song, int frameCount, bool isAutomated)
{
    const Song& saved = song.song();
    const double stepFrames = sequencer.stepLength(saved);
    if (!isAutomated)
        return {.faders = fadersOf(saved),
            .rack = rackOf(saved),
            .stepFrames = stepFrames,
            .masterEffects = chainOf(saved.masterEffects),
            .groupEffects = groupEffectsOf(saved)};
    MixSettings settings{.faders = heard.mix().faders,
        .rack = heard.mix().rack,
        .stepFrames = stepFrames,
        .masterEffects = heard.mix().masterEffects,
        .groupEffects = heard.mix().groupEffects};
    const bool canSetOut = sequencer.state() == PlayState::playing && !song.automation().isEmpty()
        && framesInStep - frameCount >= framesPerSlide;
    const std::int64_t untilNextStep = canSetOut ? sequencer.framesLeftInStep(saved) + frameCount : framesAhead + 1;
    if (untilNextStep > framesAhead)
        return settings;
    const HeardSettings::Mix& now = heard.mix();
    const HeardSettings::Mix& next = heard.mixOfNextStep(song, sequencer);
    settings.rack = next.rack;
    settings.masterEffects = next.masterEffects;
    settings.groupEffects = next.groupEffects;
    // Capturing a stutter or starting a brake early would change the sound before the step.
    const auto keepUntilStep = [](auto& effects, const auto& current) {
        for (std::size_t i = 0; i < effects.size(); ++i)
            if (std::holds_alternative<HeardStutter>(current[i]))
                effects[i] = current[i];
            else if (auto* vinyl = std::get_if<HeardVinyl>(&effects[i]))
                vinyl->stop = std::get<HeardVinyl>(current[i]).stop;
    };
    keepUntilStep(settings.rack.effects, now.rack.effects);
    keepUntilStep(settings.masterEffects, now.masterEffects);
    for (std::size_t group = 0; group < settings.groupEffects.size(); ++group)
        keepUntilStep(settings.groupEffects[group], now.groupEffects[group]);
    if (untilNextStep > mixer.framesOfQuickMoves()) {
        takeWaysIn(settings.rack, now.rack);
        takeWaysIn(settings.masterEffects, now.masterEffects);
        takeWaysIn(settings.groupEffects, now.groupEffects);
        return settings;
    }
    settings.rack.sendsAreQuick =
        next.rack.sends != now.rack.sends || next.rack.mutedGroups != now.rack.mutedGroups;
    settings.fadersAreQuick = next.faders != now.faders;
    settings.faders = next.faders;
    return settings;
}

/// What still sounds belongs to the song before, and must not change to the sounds and faders of this one.
void SongPlayer::noticeOtherSong(const Song& song)
{
    if (playedSong && *playedSong != song.identity.value) {
        heard.endFreezes();
        beginWithSavedSettings();
        maximizerCompare.reset();
        for (WatchedPlaces* watched :
            {watchedCompressors, watchedReverbs, watchedGates, watchedLoudnessIn, watchedCutoffs, watchedFlangerSweeps})
            if (watched != nullptr)
                watched->clear(); // Or the next picture would still show the song before.
        if (watchedDelays != nullptr)
            watchedDelays->clear();
        if (watchedRounds != nullptr)
            watchedRounds->clear();
        if (watchedEqs != nullptr)
            watchedEqs->clear();
        if (watchedLufs != nullptr)
            watchedLufs->clear();
        if (watchedBumperHits != nullptr)
            watchedBumperHits->clear();
    }
    playedSong = song.identity.value;
}

/// The first key after Stop uses saved settings, but a hand may have frozen the ringing sound since Stop.
void SongPlayer::beginWithSavedSettings()
{
    synth.leaveSong(mixer.faders());
    heard.forgetChangesOfNotes();
    if (heard.hasChanges())
        mixer.startAfresh();
    else
        mixer.leaveSong();
}

void SongPlayer::carryOutWaiting(const Song& song)
{
    giveGroupsTheirNewestEnds(song);
    auto startsAndStops = std::ranges::count_if(waiting, isStartOrStop);
    startOrStopFollows = startsAndStops > 0;
    letSequencerAct(song); // After carryOnFrom(), the step starts again before anything that came later.
    for (const PlayerCommand& waitingCommand : waiting) {
        if (isStartOrStop(waitingCommand))
            startOrStopFollows = --startsAndStops > 0;
        std::visit([&](const auto& command) { carryOut(command, song); }, waitingCommand);
    }
    waiting.clear();
}

/// The song already has the edits that changed a group, but a play may stand before the command that tells.
void SongPlayer::giveGroupsTheirNewestEnds(const Song& song)
{
    const SetPlayOptions* oldest = nullptr;
    std::optional<GroupName> newest;
    for (auto command = waiting.rbegin(); command != waiting.rend(); ++command) {
        auto* set = std::get_if<SetPlayOptions>(&*command);
        if (!set)
            continue;
        if (newest)
            set->group = newest;
        newest = set->isSameGroup ? set->group : std::nullopt;
        oldest = set;
    }
    if (oldest && oldest->isSameGroup)
        carryOut(*oldest, song); // It is about the group that loops already.
}

void SongPlayer::carryOut(const PlayFromStep& command, const Song& song)
{
    const auto from = command.name ? findStep(song, *command.name) : command.from;
    if (!from) {
        playWasRefused = !startOrStopFollows;
        return;
    }
    for (int track = 0; track < trackCount; ++track) {
        const bool keyIsHeld = sounded[track].isHeldKey();
        events.push_back({0, track, NoteCut{.sparesHeldNote = keyIsHeld}});
        if (!keyIsHeld)
            sounded[track] = {};
    }
    endPreviews(NoteCut{});
    mixer.endEffects();
    heard.endFreezes();
    ++playsBegun;
    sequencer.play(*from, RingingNotes::leaveAlone, command.ticksLate);
    letSequencerAct(song);
}

void SongPlayer::carryOut(const StopPlaying&, const Song& song)
{
    sequencer.stop();
    letSequencerAct(song);
    endPreviews(NoteRelease{});
    heard.endFreezes();
    maximizerCompare.reset();
}

// A jump to something that is gone still waits for its time, and is refused then.
void SongPlayer::carryOut(const JumpToStep& command, const Song& song)
{
    constexpr PlayPosition nowhere;
    const auto to = command.name ? findStep(song, *command.name) : command.to;
    sequencer.jumpTo(to.value_or(nowhere));
}

void SongPlayer::carryOut(const JumpToPlace& command, const Song& song)
{
    constexpr int nowhere = -1;
    const auto place = command.name ? findPlace(song.order, *command.name) : command.place;
    sequencer.jumpToPlace(place.value_or(nowhere));
}

void SongPlayer::carryOut(const SetPlayOptions& command, const Song& song)
{
    PlayOptions options = command.options;
    if (command.group)
        options.group = findGroup(song, *command.group);
    sequencer.setOptions(options);
}

void SongPlayer::carryOut(const SoundNote& command, const Song& song)
{
    const bool isForStoppedSong = command.by.kind == Touch::Kind::slot || command.by.kind == Touch::Kind::stepButton;
    if (isForStoppedSong && sequencer.state() == PlayState::playing)
        return;

    if (sequencer.state() != PlayState::playing && heard.hasChangesOfNotes())
        beginWithSavedSettings();
    const Layer layer = layerOf(command.by);
    SoundedNote& note = soundedOn(layer, command.track);
    if (note.state == Sounding::shortTap)
        events.push_back({0, command.track, NoteRelease{}, layer});

    const double stepFrames = sequencer.stepLength(song);
    events.push_back({0, command.track, NoteStart{command.note, stepFrames}, layer});
    note = {.state = Sounding::newNote, .by = command.by};
    if (command.steps)
        note.framesLeft = static_cast<int>(std::lround(*command.steps * stepFrames));
    if (layer != Layer::main)
        return;
    sequencer.keepHolding(command.track);
    note.isRecorded = command.visit.has_value();
    if (command.visit)
        sequencer.leaveOut(command.track, *command.visit);
}

void SongPlayer::carryOut(const LetGoOfNote& command, const Song&)
{
    const Layer layer = layerOf(command.by);
    SoundedNote& note = soundedOn(layer, command.track);
    if (note.by != command.by || note.state == Sounding::nothing)
        return;
    const bool waits = command.visit && *command.visit > sequencer.stepsStarted();
    if (waits && sequencer.state() == PlayState::playing) {
        sequencer.letGoAt(command.track, *command.visit);
        note.isLetGo = true;
        return;
    }
    if (note.state == Sounding::newNote) {
        note = {Sounding::shortTap, static_cast<int>(std::lround(shortestTapSeconds * sampleRate))};
    } else if (note.state == Sounding::heldNote) {
        events.push_back({0, command.track, NoteRelease{}, layer});
        note = {};
    }
}

void SongPlayer::carryOut(const ChangeChordOfKey& command, const Song&)
{
    const SoundedNote& note = soundedOn(Layer::main, command.track);
    const bool isHeld = note.state == Sounding::newNote || note.state == Sounding::heldNote;
    if (isHeld && note.by == Touch{})
        events.push_back({0, command.track, NoteChord{command.chord}});
}

void SongPlayer::carryOut(const SetMetronome& command, const Song&)
{
    metronome.setOn(command.isOn);
}

void SongPlayer::carryOut(const SetHalfSpeed& command, const Song&)
{
    sequencer.setHalfSpeed(command.isOn);
}

void SongPlayer::carryOut(const SetDirection& command, const Song&)
{
    returnsTo.reset();
    if (command.hasKeptSound)
        leaveNotes();
    else if (hasKeptSound)
        returnsTo = command.direction;
    else
        sequencer.setDirection(command.direction);
}

/// What the song and the keys play ends, because the same comes again from what was kept.
void SongPlayer::leaveNotes()
{
    sequencer.setDirection(PlayDirection::backwards);
    if (std::exchange(hasKeptSound, true) || sequencer.state() != PlayState::playing)
        return;
    for (int track = 0; track < trackCount; ++track)
        events.push_back({0, track, NoteCut{}});
    sounded.fill({});
    endPreviews(NoteCut{});
    framesOfCut = shortFadeFrames(sampleRate);
}

/// They come back in time, as after a jump. Forwards, the step begins to whose left edge the playhead has come, and
/// backwards the one before it.
void SongPlayer::returnToNotes(const Song& song)
{
    const bool isPlaying = sequencer.state() == PlayState::playing;
    if (!returnsTo || (isPlaying && sequencer.framesLeftInStep(song) > 0))
        return;
    hasKeptSound = false;
    sequencer.setDirection(*returnsTo);
    if (std::exchange(returnsTo, std::nullopt) == PlayDirection::backwards)
        return;
    sequencer.beginStepAgain();
    letSequencerAct(song);
}

void SongPlayer::carryOut(const LeaveOutStep& command, const Song&)
{
    sequencer.leaveOut(command.track, command.visit);
}

void SongPlayer::carryOut(const KeepByHand& command, const Song&)
{
    heard.keepByHand(command.control);
}

void SongPlayer::carryOut(const SetFreeze& command, const Song& song)
{
    if (command.isOn)
        heard.freezeByHand(command.place, song, command.isStutter);
    else
        heard.keepByHand(command.isStutter ? automated::holdOf(command.place) : automated::freezeOf(command.place));
}

SongPlayer::SoundedNote& SongPlayer::soundedOn(Layer layer, int track)
{
    return (layer == Layer::preview ? previews : sounded).at(track);
}

void SongPlayer::endPreviews(const decltype(NoteEvent::action)& how)
{
    for (int track = 0; track < trackCount; ++track)
        events.push_back({0, track, how, Layer::preview});
    previews.fill({});
}

void SongPlayer::letSequencerAct(const Song& song)
{
    const std::size_t firstSongEvent = events.size();
    sequencer.carryOutRequests(song, events);
    releaseSounded(firstSongEvent, 0);
    // What starts and stops at the same moment must not click. It may also have been meant for the song
    // before this one: Play, then Stop, then another song.
    if (startOrStopFollows || hasKeptSound) {
        const auto added = events.begin() + static_cast<std::ptrdiff_t>(firstSongEvent);
        events.erase(std::remove_if(added, events.end(), isNoteStart), events.end());
    }
}

/// Releases sounded notes whose time is up, and forgets those on tracks that the song has taken over.
void SongPlayer::releaseSounded(std::size_t firstSongEvent, int frameCount)
{
    for (int track = 0; track < trackCount; ++track)
        for (const Layer layer : {Layer::main, Layer::preview})
            releaseSounded(layer, track, firstSongEvent, frameCount);
}

void SongPlayer::releaseSounded(Layer layer, int track, std::size_t firstSongEvent, int frameCount)
{
    SoundedNote& note = soundedOn(layer, track);
    if (note.state == Sounding::nothing)
        return;

    const std::ranges::subrange songEvents(
        events.begin() + static_cast<std::ptrdiff_t>(firstSongEvent), events.end());
    const auto takeover = std::ranges::find_if(songEvents, [&](const NoteEvent& event) {
        return event.track == track && event.layer == layer && !(note.isRecorded && isGlide(event));
    });
    const bool isTakenOver = takeover != songEvents.end();
    const int end = isTakenOver ? takeover->frame : frameCount;

    const bool timeIsUp = note.framesLeft && *note.framesLeft < end;
    // The song's note must not glide from a tap that was let go.
    if (timeIsUp || (isTakenOver && note.state == Sounding::shortTap)) {
        const int frame = std::min(*note.framesLeft, end);
        const auto place = std::ranges::lower_bound(songEvents, frame, {}, &NoteEvent::frame);
        events.insert(place, {frame, track, NoteRelease{}, layer});
    }
    if (timeIsUp || isTakenOver) {
        note = {};
    } else if (frameCount > 0) {
        if (note.framesLeft)
            *note.framesLeft -= frameCount;
        if (note.state == Sounding::newNote)
            note.state = Sounding::heldNote;
    }
}

} // namespace iconsequence
