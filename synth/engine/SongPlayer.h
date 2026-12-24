#pragma once

#include "core/playback/Sequencer.h"
#include "synth/engine/Synth.h"
#include "synth/mix/Mixer.h"

#include <array>
#include <memory>
#include <optional>
#include <vector>

namespace iconsequence {

/// A song with its instruments worked out for the sound thread. It never changes, so threads can share it.
class PlayableSong {
public:
    /// Allocates memory, so call it away from the sound thread.
    explicit PlayableSong(std::shared_ptr<const Song> songToPlay);

    const Song& song() const { return *source; }
    std::span<const InstrumentSound> instruments() const { return sounds; }

private:
    std::shared_ptr<const Song> source;
    std::vector<InstrumentSound> sounds;
};

/// Plays a song into memory: sequencer, synth and mixer together. The live engine and the exporters
/// both use it, so an exported song sounds like the one in the app.
///
/// It uses no threads or locks. After the constructor, every function is safe on the sound thread.
class SongPlayer {
public:
    explicit SongPlayer(double sampleRate);

    /// Starts at this step. Notes that still ring from before are cut off.
    void play(const PlayPosition& from);
    void stop() { sequencer.stop(); }

    /// See Sequencer::jumpTo().
    void jumpTo(const PlayPosition& to) { sequencer.jumpTo(to); }

    void setOptions(PlayOptions options) { sequencer.setOptions(options); }

    /// Sounds a note outside the pattern, on this track, from the beginning of the next block. It sounds
    /// until letGo(), until the song starts or stops a note on the track, or for this many steps if a
    /// number is given.
    void sound(int track, const Note& note, std::optional<int> steps = std::nullopt);

    /// Lets go of the note that sound() started. Does nothing once the song has taken the track over.
    void letGo(int track);

    /// Replaces what is in `out`, which may be of any length.
    Levels render(const PlayableSong& song, StereoBlock out);

    PlayState state() const { return sequencer.state(); }
    const PlayPosition& position() const { return sequencer.position(); }
    bool isSilent() const { return synth.isSilent(); }

private:
    struct SoundedNote {
        std::optional<Note> toStart;
        std::optional<int> steps;
        bool isHeld = false;
        bool toLetGo = false;
        std::optional<int> framesLeft; ///< Until it is let go by itself, from the start of the slice.
    };

    Levels renderSlice(const PlayableSong& song, StereoBlock out);
    void startAndLetGoOfSounded(double stepFrames);
    void followSounded(std::size_t firstSongEvent, int frameCount);

    double sampleRate;
    Sequencer sequencer;
    Synth synth;
    Mixer mixer;
    TrackBuffers buffers;
    std::vector<NoteEvent> events;
    std::array<SoundedNote, trackCount> sounded;
    bool cutRequested = false;
};

} // namespace iconsequence
