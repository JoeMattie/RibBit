#pragma once

#include "core/playback/Sequencer.h"
#include "synth/engine/PlayableSong.h"

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <vector>

namespace iconsequence {

/// The sounds and faders that are heard: the ones of the song, and over them what automation notes have changed. The
/// song itself never changes through this.
///
/// A change holds until another automation note changes the same control, or until a person does, also by putting another
/// sound into the slot. A step that does not
/// simply follow the one before it begins with everything as if the song had played from its beginning up to there.
///
/// After the constructor, every function is safe on the sound thread.
class HeardSettings {
public:
    HeardSettings();

    /// Whether any change holds. If not, everything is as the song has it.
    bool hasChanges() const { return changesThatHold > 0; }

    /// Takes in the song that plays now, whenever it is another one than before.
    void follow(const PlayableSong& song);

    /// Makes the changes of the step that has just begun. Call follow() first.
    void beginStep(const PlayableSong& song, const Sequencer& sequencer);

    /// Ends all changes. Call follow() before anything is played.
    void forgetChanges();

    std::span<const InstrumentSound> instruments() const { return sounds; }
    const std::array<TrackSettings, trackCount>& tracks() const { return trackSettings; }
    Volume masterVolume() const { return master; }

private:
    struct Change {
        bool holds = false;
        float value = 0;
        float inSong = 0; ///< To notice when a person changes it.
    };

    void takeOver(const PlayableSong& song);
    void changeOnStep(const PlayableSong& song, const Sequencer& sequencer, int step);
    void change(std::size_t control, float value, const PlayableSong& song);
    void write(std::size_t control, float value);
    void writeToTrack(std::size_t control, float value);
    void writeWave(std::size_t instrument, const PlayableSong& song);

    std::vector<Change> changes; ///< By the numbers in SongAutomation.h.
    std::size_t changesThatHold = 0;
    std::optional<Identity> followed;

    std::vector<InstrumentSound> sounds;
    std::array<TrackSettings, trackCount> trackSettings{};
    Volume master{Volume::highest};
};

} // namespace iconsequence
