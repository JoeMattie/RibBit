#include "synth/engine/SongPlayer.h"

#include "core/playback/Timing.h"

#include <algorithm>
#include <cmath>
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
    events.reserve(Sequencer::mostEvents(longestSlice, sampleRate) + trackCount);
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
    events.clear();
    addSoundedNotes(song.song(), out.frames());
    const std::size_t soundedEvents = events.size();
    sequencer.render(song.song(), out.frames(), events);
    for (std::size_t index = soundedEvents; index < events.size(); ++index)
        sounded[events[index].track] = {}; // The song has taken the track over.
    const TrackBlocks tracks = buffers.blocks(out.frames());
    synth.render(events, song.instruments(), tracks);
    return mixer.mix(song.song().tracks, tracks, out);
}

void SongPlayer::addSoundedNotes(const Song& song, int frameCount)
{
    const double stepFrames = framesPerStep(song.tempo, sampleRate);
    for (int track = 0; track < trackCount; ++track) {
        SoundedNote& note = sounded[track];
        if (note.toStart) {
            events.push_back({0, track, NoteStart{*note.toStart, stepFrames}});
            if (note.steps)
                note.framesLeft = static_cast<int>(std::lround(*note.steps * stepFrames));
            note.toStart.reset();
            note.isHeld = true;
            continue; // Even the shortest tap sounds for one slice.
        }
        if (note.framesLeft)
            *note.framesLeft -= frameCount;
        if (note.toLetGo || (note.framesLeft && *note.framesLeft <= 0)) {
            events.push_back({0, track, NoteRelease{}});
            note = {};
        }
    }
}

} // namespace iconsequence
