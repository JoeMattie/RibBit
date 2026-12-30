#pragma once

#include "core/model/Song.h"
#include "core/playback/PlayOrder.h"
#include "synth/engine/ColumnShelf.h"
#include "synth/engine/KeptSound.h"
#include "synth/engine/PlayableSong.h"
#include "synth/mix/HeardEffects.h"
#include "synth/voices/OscillatorSolo.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <vector>

namespace iconsequence {

/// Works out the sound that comes next while a song runs backwards, one column at a time, for all that was not heard
/// before. Each column is played forwards, with the one before it, so that echoes and held notes are right.
///
/// The screen's thread says what is played. Another thread calls workOutNext() again and again. The sound thread only
/// looks at the shelf. The first two can wait for each other for a moment.
class SoundAhead {
public:
    // The screen's thread. A song that sounds different has another number.

    void setSong(int song, std::shared_ptr<const Song> newest, std::uint64_t sound);
    void setOptions(int song, const PlayOptions& options);
    void setSolo(const std::optional<OscillatorSolo>& solo);
    void setEqSolo(const std::optional<EqBandSolo>& solo);
    void setMaximizerCompare(const std::optional<MaximizerCompare>& compare);
    /// There is something to do from now on. What is worked out has this speed until end().
    void begin(bool isAtHalfSpeed);
    void end();

    /// Forgets what is worked out. While the sound thread does not run.
    void prepare(double sampleRate);

    /// Works out one column, which can take seconds, and gives up as soon as nobody needs it any more. `from` is the
    /// first step that is missing. False when there was nothing to do.
    bool workOutNext(const std::optional<KeptSound::Missing>& from);

    ColumnShelf& shelf() { return columns; }

private:
    struct PlayedSong {
        std::shared_ptr<const Song> song;
        PlayOptions options;
        std::uint64_t sound = 0;
    };
    struct Part {
        int place;
        SoundRecording::Step lastStep;
    };
    struct Work {
        std::shared_ptr<const Song> song;
        PlayOptions options;
        std::optional<OscillatorSolo> solo;
        std::optional<EqBandSolo> eqSolo;
        std::optional<MaximizerCompare> maximizerCompare;
        double sampleRate;
        bool isAtHalfSpeed;
        Part part;
        std::uint64_t change;
    };

    void noteChange() { changes.fetch_add(1, std::memory_order_relaxed); }
    bool isStillNeeded(const Work& work) const { return changes.load(std::memory_order_relaxed) == work.change; }
    std::vector<Part> partsAhead(const KeptSound::Missing& from) const;
    std::optional<Work> nextWork(const std::optional<KeptSound::Missing>& from);
    std::unique_ptr<const WorkedOutColumn> workOut(const Work& work);

    mutable std::mutex shared; ///< For all up to `changes`.
    std::array<PlayedSong, 2> songs;
    std::optional<OscillatorSolo> onlyOscillator;
    std::optional<EqBandSolo> onlyEqBand;
    std::optional<MaximizerCompare> compareMaximizer;
    double rate = 48000;
    bool isOn = false;
    bool hasHalfSpeed = false;
    std::atomic<std::uint64_t> changes{0};

    // Only for the one who works out.
    std::optional<PlayableSong> playable; ///< Of the last work.

    ColumnShelf columns;
};

/// Whether nobody could hear a difference between the two songs. Names and texts do not count.
bool soundTheSame(const Song& one, const Song& other);

} // namespace iconsequence
