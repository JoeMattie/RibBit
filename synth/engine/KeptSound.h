#pragma once

#include "synth/engine/ColumnShelf.h"
#include "synth/engine/SoundRecording.h"
#include "synth/mix/StereoBlock.h"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>

namespace iconsequence {

/// Remembers what the song sounded like lately while it played forwards, and plays that backwards, as from a tape.
///
/// It knows nothing of notes. It is told how the playhead goes through the steps, and finds the sound of each one. When
/// the song turns round, the newest sample comes again and then the ones before it, so nothing jumps. Where the
/// playhead goes on in another step than the one that was heard before, the sound changes over with a short fade. What
/// was never heard, or too long ago, comes from a shelf of columns that somebody else works out. Until it is there, it
/// is silent.
///
/// Going back erases nothing. What plays forwards after that is newer, and counts from then on. When the sound of the
/// song changes while it runs backwards, the old one goes on until the new one is worked out.
///
/// Safe on the sound thread, apart from the constructor.
class KeptSound {
public:
    /// 46 MB, which is two minutes at 48 kHz.
    static constexpr std::size_t usualFrames = 120 * 48000;

    static constexpr std::size_t usualPieces = 8192;

    explicit KeptSound(std::size_t mostFrames, std::size_t mostPieces = usualPieces);

    /// It lasts as long as this. Before the first part.
    void alsoPlayFrom(ColumnShelf* worked) { shelf = worked; }

    /// Forgets everything. Frames count from 0 again.
    void prepare(double sampleRate);

    enum class Use {
        nothing,      ///< The sound passes, and is not kept.
        keep,         ///< It passes and is kept.
        playBackwards ///< What was kept plays, together with what passes.
    };

    /// The playhead goes through a step at an even speed, until the next stretch begins.
    struct Stretch {
        Use use = Use::nothing;
        /// Its frames count from prepare(). The end is where it comes to `to`, if nothing changes on the way.
        SoundRecording::Piece way;
        int song = 0; ///< Which of the open ones plays, 0 or 1.
        bool startsAnew = false; ///< The step does not simply follow the one before it.
    };

    /// They come in order. One that begins at the same frame as the one before takes its place.
    void begin(const Stretch& stretch) noexcept;
    /// Does nothing when another song plays by now.
    void stop(int song, std::int64_t frame) noexcept;

    /// Another number means that the song sounds different from now on.
    void setSound(int song, std::uint64_t number) noexcept { sounds[static_cast<std::size_t>(song)] = number; }

    /// The next part of the sound. Every stretch that begins in it has to be known. The sound comes `framesLate` after
    /// the frame that it belongs to. Gives back the loudest sample of what it has added.
    float process(StereoBlock out, int framesLate) noexcept;

    /// The first step backwards from here whose sound is not kept. Its number is -1 for the end of the column before.
    struct Missing {
        int song = 0;
        SoundRecording::Step step;
    };
    /// Any thread. Empty while nothing plays.
    std::optional<Missing> missing() const noexcept;

    SoundRecording takeRecording() && { return std::move(recording); }

private:
    /// Reads a recording from the newest sample to the oldest.
    struct Head {
        const SoundRecording* from;
        std::int64_t piece;
        double next; ///< Which frame it reads next. Between two of them when it goes at another speed.
        double speed = 1;
        std::int64_t firstFrame;
        float gain = 0;
        float gainPerFrame = 0;
    };

    static constexpr std::size_t mostStretches = 64; ///< That have begun, but are not heard yet.

    Stretch& stretchAt(std::size_t index) { return stretches[(firstStretch + index) % mostStretches]; }
    void keep(const Stretch& stretch, std::int64_t frame, StereoBlock sound) noexcept;
    void playBackwards(const Stretch& stretch, std::int64_t frame, StereoBlock out) noexcept;
    void choose(const SoundRecording::Step& step, double place) noexcept;
    bool isInPlace(const Head& head, const SoundRecording::Step& step, double place) const;
    std::optional<Head> headFor(const SoundRecording::Step& step, double place) const;
    std::optional<Head> lastHeard(const SoundRecording::Step& step, double place) const;
    static Head headAt(const SoundRecording& from, std::int64_t piece, double place);
    void giveBack() noexcept;
    void tellMissing(const Stretch& now) noexcept;
    void changeTo(const std::optional<Head>& next) noexcept;
    void addHeads(StereoBlock out) noexcept;
    SoundRecording::Sample read(Head& head) const;

    SoundRecording recording;
    ColumnShelf* shelf = nullptr;
    std::array<std::uint64_t, 2> sounds{};
    std::uint64_t soundAtTurn = 0; ///< What was heard until then stays as it was heard.
    std::atomic<std::uint64_t> packedMissing{0};

    std::array<Stretch, mostStretches> stretches;
    std::size_t firstStretch = 0;
    std::size_t stretchCount = 0;
    std::int64_t stretchesPassed = 0;
    std::int64_t keptStretch = 0; ///< The one that the newest piece belongs to. They count from 1.

    int fadeFrames = 1;
    int edgeFrames = 1;
    int quietFrames = 0;
    std::int64_t framesMade = 0;
    std::int64_t frameHeard = 0;
    Use lastUse = Use::nothing;
    std::optional<Head> playing;
    std::array<std::optional<Head>, 3> leaving;
    int framesOfQuiet = 0; ///< So long the end of what sounded before the turn is still in what passes.
    float loudest = 0;
};

} // namespace iconsequence
