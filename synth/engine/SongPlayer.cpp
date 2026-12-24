#include "synth/engine/SongPlayer.h"

#include "core/playback/Timing.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>

namespace iconsequence {

namespace {

constexpr int longestSlice = 512;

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
    constexpr std::size_t otherEvents = 3 * trackCount; // Each track may be cut off, start a note and let it go.
    events.reserve(Sequencer::mostEvents(longestSlice, sampleRate) + otherEvents);
}

void SongPlayer::play(const PlayPosition& from)
{
    cutRequested = true;
    sequencer.play(from);
}

void SongPlayer::sound(int track, const Note& note, std::optional<int> steps)
{
    sounded.at(track) = {.toStart = note, .steps = steps};
}

void SongPlayer::letGo(int track)
{
    SoundedNote& note = sounded.at(track);
    note.toLetGo = note.toStart || note.isHeld;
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
    const double stepFrames = framesPerStep(song.song().tempo, sampleRate);
    events.clear();
    if (std::exchange(cutRequested, false) && !synth.isSilent())
        for (int track = 0; track < trackCount; ++track)
            events.push_back({0, track, NoteCut{}});
    startAndLetGoOfSounded(stepFrames);
    const std::size_t firstSongEvent = events.size();
    sequencer.render(song.song(), out.frames(), events);
    followSounded(firstSongEvent, out.frames());
    const TrackBlocks tracks = buffers.blocks(out.frames());
    synth.render(events, song.instruments(), stepFrames, tracks);
    return mixer.mix(song.song().tracks, tracks, out);
}

void SongPlayer::startAndLetGoOfSounded(double stepFrames)
{
    for (int track = 0; track < trackCount; ++track) {
        SoundedNote& note = sounded[track];
        if (note.toStart) {
            events.push_back({0, track, NoteStart{*note.toStart, stepFrames}});
            if (note.steps)
                note.framesLeft = static_cast<int>(std::lround(*note.steps * stepFrames));
            note.toStart.reset();
            note.isHeld = true; // When it is to be let go already, that waits a slice, so that a quick tap is heard.
        } else if (note.toLetGo) {
            events.push_back({0, track, NoteRelease{}});
            note = {};
        }
    }
}

void SongPlayer::followSounded(std::size_t firstSongEvent, int frameCount)
{
    for (int track = 0; track < trackCount; ++track) {
        SoundedNote& note = sounded[track];
        const std::ranges::subrange songEvents(
            events.begin() + static_cast<std::ptrdiff_t>(firstSongEvent), events.end());
        const auto takeover = std::ranges::find(songEvents, track, &NoteEvent::track);
        const int heldUntil = takeover == songEvents.end() ? frameCount : takeover->frame;

        if (note.framesLeft && *note.framesLeft < heldUntil) {
            const auto place = std::ranges::lower_bound(songEvents, *note.framesLeft, {}, &NoteEvent::frame);
            events.insert(place, {*note.framesLeft, track, NoteRelease{}});
            note = {};
        } else if (takeover != songEvents.end()) {
            note = {}; // The song has taken the track over.
        } else if (note.framesLeft) {
            *note.framesLeft -= frameCount;
        }
    }
}

} // namespace iconsequence
