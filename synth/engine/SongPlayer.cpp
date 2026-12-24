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

SongPlayer::SongPlayer(double sampleRateToUse)
    : sampleRate(sampleRateToUse)
    , sequencer(sampleRateToUse)
    , synth(sampleRateToUse)
    , mixer(sampleRateToUse)
    , buffers(longestSlice)
{
    waiting.reserve(mostWaiting);
    events.reserve(Sequencer::mostEvents(longestSlice, sampleRate) + trackCount); // Each track may let one note go.
}

Levels SongPlayer::render(const PlayableSong& song, StereoBlock out)
{
    if (out.frames() > 0)
        carryOutWaiting(song);
    Levels loudest;
    for (int start = 0; start < out.frames(); start += longestSlice)
        keepLoudest(loudest, renderSlice(song, out.part(start, std::min(longestSlice, out.frames() - start))));
    return loudest;
}

void SongPlayer::carryOutWaiting(const PlayableSong& song)
{
    const double stepFrames = framesPerStep(song.song().tempo, sampleRate);
    for (const PlayerCommand& waitingCommand : waiting) {
        std::visit([&](const auto& command) { carryOut(command, song.song()); }, waitingCommand);
        synth.render(events, song.instruments(), stepFrames, buffers.blocks(0));
        events.clear();
    }
    waiting.clear();
}

void SongPlayer::carryOut(const PlayFromStep& command, const Song& song)
{
    if (!synth.isSilent())
        for (int track = 0; track < trackCount; ++track)
            events.push_back({0, track, NoteCut{}});
    sequencer.play(command.from);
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
    const double stepFrames = framesPerStep(song.tempo, sampleRate);
    events.push_back({0, command.track, NoteStart{command.note, stepFrames}});
    SoundedNote& note = sounded.at(command.track);
    note = {.isHeld = true, .isNew = true, .framesLeft = {}};
    if (command.steps)
        note.framesLeft = static_cast<int>(std::lround(*command.steps * stepFrames));
}

void SongPlayer::carryOut(const LetGoOfNote& command, const Song&)
{
    SoundedNote& note = sounded.at(command.track);
    if (note.isHeld)
        note.framesLeft = note.isNew ? static_cast<int>(std::lround(shortestTapSeconds * sampleRate)) : 0;
}

void SongPlayer::letSequencerAct(const Song& song)
{
    sequencer.carryOutRequests(song, events);
    for (const NoteEvent& event : events)
        sounded[event.track] = {}; // The song has taken the track over.
}

Levels SongPlayer::renderSlice(const PlayableSong& song, StereoBlock out)
{
    events.clear();
    sequencer.render(song.song(), out.frames(), events);
    followSounded(out.frames());
    const TrackBlocks tracks = buffers.blocks(out.frames());
    synth.render(events, song.instruments(), framesPerStep(song.song().tempo, sampleRate), tracks);
    return mixer.mix(song.song().tracks, tracks, out);
}

void SongPlayer::followSounded(int frameCount)
{
    for (int track = 0; track < trackCount; ++track) {
        SoundedNote& note = sounded[track];
        const auto takeover = std::ranges::find(events, track, &NoteEvent::track);
        const int heldUntil = takeover == events.end() ? frameCount : takeover->frame;

        if (note.framesLeft && *note.framesLeft < heldUntil) {
            const auto place = std::ranges::lower_bound(events, *note.framesLeft, {}, &NoteEvent::frame);
            events.insert(place, {*note.framesLeft, track, NoteRelease{}});
            note = {};
        } else if (takeover != events.end()) {
            note = {}; // The song has taken the track over.
        } else if (note.framesLeft) {
            *note.framesLeft -= frameCount;
        }
        note.isNew = false;
    }
}

} // namespace iconsequence
