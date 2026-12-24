#include "synth/engine/SongPlayer.h"

#include "core/playback/Timing.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>

namespace iconsequence {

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

auto noteStartOn(int track)
{
    return [track](const NoteEvent& event) { return event.track == track && isNoteStart(event); };
}

auto releaseOn(int track)
{
    return [track](const NoteEvent& event) {
        return event.track == track && std::holds_alternative<NoteRelease>(event.action);
    };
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
{
    sequencer.setOptions(options);
    waiting.reserve(mostWaiting);
    // On each track, a command may cut off or release what sounded, let the song's note go and start another one.
    // The start that carryOnFrom() asks for counts as one more.
    constexpr std::size_t mostEventsOfCommands = (mostWaiting + 1) * 3 * trackCount;
    constexpr std::size_t mostReleases = trackCount;
    events.reserve(mostEventsOfCommands + Sequencer::mostEvents(longestSlice, sampleRate) + mostReleases);
}

void SongPlayer::carryOnFrom(const SongPlayer& old)
{
    sequencer.carryOnFrom(old.sequencer);
    waiting = old.waiting;
}

bool SongPlayer::takeRefusal()
{
    const bool jumpWasRefused = sequencer.takeRefusedJump();
    return std::exchange(playWasRefused, false) || jumpWasRefused;
}

Levels SongPlayer::render(const PlayableSong& song, StereoBlock out)
{
    Levels loudest;
    for (int start = 0; start < out.frames(); start += longestSlice)
        keepLoudest(loudest, renderSlice(song, out.part(start, std::min(longestSlice, out.frames() - start))));
    return loudest;
}

Levels SongPlayer::renderSlice(const PlayableSong& song, StereoBlock out)
{
    events.clear();
    noticeOtherSong(song.song());
    carryOutWaiting(song.song());
    const std::size_t firstSongEvent = events.size();
    sequencer.render(song.song(), out.frames(), events);
    releaseSounded(firstSongEvent, out.frames());
    const TrackBlocks tracks = buffers.blocks(out.frames());
    const TrackBlocks earlier = earlierBuffers.blocks(out.frames());
    synth.render(events, song.instruments(), framesPerStep(song.song().tempo, sampleRate), tracks, earlier);
    return mixer.mix(song.song().tracks, tracks, earlier, out);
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

void SongPlayer::carryOut(const PlayFromStep& command, const Song& song)
{
    const auto from = command.name ? findStep(song, *command.name) : command.from;
    if (!from) {
        playWasRefused = !startOrStopFollows;
        return;
    }
    if (command.cuts) {
        for (int track = 0; track < trackCount; ++track) {
            const bool keyIsHeld = sounded[track].isHeldKey();
            events.push_back({0, track, NoteCut{.sparesHeldNote = keyIsHeld}});
            if (!keyIsHeld)
                sounded[track] = {};
        }
    }
    sequencer.play(*from, RingingNotes::leaveAlone);
    letSequencerAct(song);
    if (!command.cuts && sequencer.state() == PlayState::nothingToPlay) {
        for (int track = 0; track < trackCount; ++track) {
            events.push_back({0, track, NoteRelease{}});
            sounded[track] = {};
        }
    }
}

void SongPlayer::carryOut(const StopPlaying&, const Song& song)
{
    if (sequencer.state() == PlayState::playing)
        sounded.fill({}); // Stop ends the keys too.
    sequencer.stop();
    letSequencerAct(song);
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
    const auto place = command.name ? findPlace(song.order, *command.name) : command.orderIndex;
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
    if (command.by.kind != Touch::Kind::key && sequencer.state() == PlayState::playing)
        return;

    SoundedNote& note = sounded.at(command.track);
    if (note.state == Sounding::shortTap)
        events.push_back({0, command.track, NoteRelease{}});

    const double stepFrames = framesPerStep(song.tempo, sampleRate);
    events.push_back({0, command.track, NoteStart{command.note, stepFrames}});
    note = {.state = Sounding::newNote, .by = command.by};
    if (command.steps)
        note.framesLeft = static_cast<int>(std::lround(*command.steps * stepFrames));
}

void SongPlayer::carryOut(const LetGoOfNote& command, const Song&)
{
    SoundedNote& note = sounded.at(command.track);
    if (note.by != command.by)
        return;
    if (note.state == Sounding::newNote) {
        note = {Sounding::shortTap, static_cast<int>(std::lround(shortestTapSeconds * sampleRate))};
    } else if (note.state == Sounding::heldNote) {
        events.push_back({0, command.track, NoteRelease{}});
        note = {};
    }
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

/// Releases sounded notes whose time is up, and forgets those on tracks where the song starts a note.
/// Until then, the empty slots of the song leave them alone.
void SongPlayer::releaseSounded(std::size_t firstSongEvent, int frameCount)
{
    for (int track = 0; track < trackCount; ++track) {
        SoundedNote& note = sounded[track];
        if (note.state == Sounding::nothing)
            continue;

        const auto songStart = events.begin() + static_cast<std::ptrdiff_t>(firstSongEvent);
        const auto oldTakeover = std::find_if(songStart, events.end(), noteStartOn(track));
        const auto takeover = events.erase(std::remove_if(songStart, oldTakeover, releaseOn(track)), oldTakeover);
        const std::ranges::subrange songEvents(songStart, events.end());
        const bool isTakenOver = takeover != events.end();
        const int end = isTakenOver ? takeover->frame : frameCount;

        const bool timeIsUp = note.framesLeft && *note.framesLeft < end;
        // The song's note must not glide from a tap that was let go.
        if (timeIsUp || (isTakenOver && note.state == Sounding::shortTap)) {
            const int frame = std::min(*note.framesLeft, end);
            const auto place = std::ranges::lower_bound(songEvents, frame, {}, &NoteEvent::frame);
            events.insert(place, {frame, track, NoteRelease{}});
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
}

} // namespace iconsequence
