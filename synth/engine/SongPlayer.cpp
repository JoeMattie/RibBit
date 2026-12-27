#include "synth/engine/SongPlayer.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <span>
#include <utility>

namespace iconsequence {

// An export keeps a player on the stack of its thread. A Mac gives that 512 KB, and Windows gives a program 1 MB.
static_assert(sizeof(SongPlayer) <= 16 * 1024);

namespace {

constexpr int longestSlice = 512;
constexpr double shortestTapSeconds = 0.01; // A key that goes down and up between two blocks is still heard.

void keepLoudest(Levels& loudest, const Levels& levels)
{
    for (std::size_t track = 0; track < levels.tracks.size(); ++track)
        loudest.tracks[track] = std::max(loudest.tracks[track], levels.tracks[track]);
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

Layer layerOf(const Touch& touch)
{
    return touch.kind == Touch::Kind::preview ? Layer::preview : Layer::main;
}

} // namespace

PlayableSong::PlayableSong(std::shared_ptr<const Song> songToPlay)
    : source(std::move(songToPlay)), sounds(source->instruments.begin(), source->instruments.end())
{
}

SongPlayer::SongPlayer(double sampleRateToUse, PlayOptions options)
    : sampleRate(sampleRateToUse)
    , sequencer(sampleRateToUse)
    , synth(sampleRateToUse)
    , mixer(sampleRateToUse)
    , buffers(longestSlice)
    , earlierBuffers(longestSlice)
    , metronome(sampleRateToUse, longestSlice)
    , sliceFrames(std::clamp(static_cast<int>(Sequencer::shortestStep(sampleRateToUse)), 1, longestSlice))
{
    sequencer.setOptions(options);
    waiting.reserve(mostWaiting);
    // A command sends at most three events for each track. A play cuts off both layers and starts the song's note.
    // A stop releases both and ends a short tap. The start that carryOnFrom() asks for counts as one more command.
    constexpr std::size_t mostEventsOfCommands = (mostWaiting + 1) * 3 * trackCount;
    constexpr std::size_t mostReleases = 2 * trackCount; // One on each layer.
    events.reserve(mostEventsOfCommands + Sequencer::mostEvents(longestSlice, sampleRate) + mostReleases);
}

void SongPlayer::carryOnFrom(const SongPlayer& old)
{
    sequencer.carryOnFrom(old.sequencer);
    metronome.setOn(old.metronome.isOn());
    waiting = old.waiting;
}

bool SongPlayer::takeRefusal()
{
    const bool jumpWasRefused = sequencer.takeRefusedJump();
    return std::exchange(playWasRefused, false) || jumpWasRefused;
}

Levels SongPlayer::render(const PlayableSong& song, StereoBlock out, StepTimes* times, std::uint64_t lastCommand)
{
    Levels loudest;
    for (int start = 0; start < out.frames(); start += sliceFrames) {
        const StereoBlock slice = out.part(start, std::min(sliceFrames, out.frames() - start));
        keepLoudest(loudest, renderSlice(song, slice, times, lastCommand));
    }
    return loudest;
}

Levels SongPlayer::renderSlice(
    const PlayableSong& song, StereoBlock out, StepTimes* times, std::uint64_t lastCommand)
{
    events.clear();
    noticeOtherSong(song.song());
    carryOutWaiting(song.song());
    const std::size_t firstSongEvent = events.size();
    if (times)
        times->beforePart(sequencer, song.song(), lastCommand);
    metronome.beforePart(sequencer, song.song());
    sequencer.render(song.song(), out.frames(), events);
    if (times)
        times->afterPart(sequencer, song.song(), out.frames());
    const std::span<const float> click = metronome.afterPart(sequencer, out.frames());
    releaseSounded(firstSongEvent, out.frames());
    const TrackBlocks tracks = buffers.blocks(out.frames());
    const TrackBlocks earlier = earlierBuffers.blocks(out.frames());
    synth.render(events, song.instruments(), sequencer.stepLength(song.song()), tracks, earlier);
    return mixer.mix(song.song().tracks, song.song().masterVolume, tracks, earlier, out, click);
}

/// What still sounds belongs to the song before, and must not change to the sounds and faders of this one.
void SongPlayer::noticeOtherSong(const Song& song)
{
    if (playedSong && *playedSong != song.identity.value) {
        synth.leaveSong(mixer.faders());
        mixer.leaveSong();
    }
    playedSong = song.identity.value;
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
    sequencer.play(*from, RingingNotes::leaveAlone);
    letSequencerAct(song);
}

void SongPlayer::carryOut(const StopPlaying&, const Song& song)
{
    sequencer.stop();
    letSequencerAct(song);
    endPreviews(NoteRelease{});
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

void SongPlayer::carryOut(const SetMetronome& command, const Song&)
{
    metronome.setOn(command.isOn);
}

void SongPlayer::carryOut(const SetHalfSpeed& command, const Song&)
{
    sequencer.setHalfSpeed(command.isOn);
}

void SongPlayer::carryOut(const LeaveOutStep& command, const Song&)
{
    sequencer.leaveOut(command.track, command.visit);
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
    if (startOrStopFollows) {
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
