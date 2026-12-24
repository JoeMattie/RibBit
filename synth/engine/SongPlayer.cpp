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

Levels SongPlayer::render(const PlayableSong& song, StereoBlock out, StepTimes* times, std::uint64_t lastCommand)
{
    Levels loudest;
    for (int start = 0; start < out.frames(); start += longestSlice) {
        const StereoBlock slice = out.part(start, std::min(longestSlice, out.frames() - start));
        keepLoudest(loudest, renderSlice(song, slice, times, lastCommand));
    }
    return loudest;
}

Levels SongPlayer::renderSlice(
    const PlayableSong& song, StereoBlock out, StepTimes* times, std::uint64_t lastCommand)
{
    events.clear();
    carryOutWaiting(song.song());
    const std::size_t firstSongEvent = events.size();
    if (times)
        times->beforePart(sequencer, song.song(), lastCommand);
    sequencer.render(song.song(), out.frames(), events);
    if (times)
        times->afterPart(sequencer, song.song(), out.frames());
    releaseSounded(firstSongEvent, out.frames());
    const TrackBlocks tracks = buffers.blocks(out.frames());
    synth.render(events, song.instruments(), framesPerStep(song.song().tempo, sampleRate), tracks);
    return mixer.mix(song.song().tracks, tracks, out);
}

void SongPlayer::carryOutWaiting(const Song& song)
{
    letSequencerAct(song); // After carryOnFrom(), the step starts again before anything that came later.
    for (const PlayerCommand& waitingCommand : waiting)
        std::visit([&](const auto& command) { carryOut(command, song); }, waitingCommand);
    waiting.clear();
}

void SongPlayer::carryOut(const PlayFromStep& command, const Song& song)
{
    for (int track = 0; track < trackCount; ++track) {
        const bool keyIsHeld = sounded[track].isHeldKey();
        events.push_back({0, track, NoteCut{.sparesHeldNote = keyIsHeld}});
        if (!keyIsHeld)
            sounded[track] = {};
    }
    sequencer.play(command.from, RingingNotes::leaveAlone);
    letSequencerAct(song);
}

void SongPlayer::carryOut(const StopPlaying&, const Song& song)
{
    sequencer.stop();
    letSequencerAct(song);
}

void SongPlayer::carryOut(const JumpToStep& command, const Song&)
{
    sequencer.jumpTo(command.to);
}

void SongPlayer::carryOut(const SetPlayOptions& command, const Song&)
{
    sequencer.setOptions(command.options);
}

void SongPlayer::carryOut(const SoundNote& command, const Song& song)
{
    SoundedNote& note = sounded.at(command.track);
    if (note.state == Sounding::shortTap)
        events.push_back({0, command.track, NoteRelease{}});

    const double stepFrames = framesPerStep(song.tempo, sampleRate);
    events.push_back({0, command.track, NoteStart{command.note, stepFrames}});
    note = {.state = Sounding::newNote};
    if (command.steps)
        note.framesLeft = static_cast<int>(std::lround(*command.steps * stepFrames));
}

void SongPlayer::carryOut(const LetGoOfNote& command, const Song&)
{
    SoundedNote& note = sounded.at(command.track);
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
}

/// Releases sounded notes whose time is up, and forgets those on tracks that the song has taken over.
void SongPlayer::releaseSounded(std::size_t firstSongEvent, int frameCount)
{
    for (int track = 0; track < trackCount; ++track) {
        SoundedNote& note = sounded[track];
        if (note.state == Sounding::nothing)
            continue;

        const std::ranges::subrange songEvents(
            events.begin() + static_cast<std::ptrdiff_t>(firstSongEvent), events.end());
        const auto takeover = std::ranges::find(songEvents, track, &NoteEvent::track);
        const bool isTakenOver = takeover != songEvents.end();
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
