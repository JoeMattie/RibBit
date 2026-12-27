#pragma once

#include "core/model/Song.h"
#include "synth/engine/SongAutomation.h"
#include "synth/instruments/ControlTable.h"

#include <memory>
#include <span>
#include <vector>

namespace iconsequence {

/// A song with its instruments and its automation worked out for the sound thread. It never changes, so threads can
/// share it.
class PlayableSong {
public:
    /// Allocates memory, so call it away from the sound thread. When this is the end of a longer song, `playedBefore` is
    /// what that one has played before, because its automation still holds here.
    explicit PlayableSong(std::shared_ptr<const Song> songToPlay, std::span<const Column> playedBefore = {});

    const Song& song() const { return *source; }
    std::span<const InstrumentSound> instruments() const { return sounds; }
    const SongAutomation& automation() const { return automationOfSong; }

    /// Another one for each that was made, also when both have the same song.
    Identity identity() const { return own; }

private:
    std::shared_ptr<const Song> source;
    std::vector<InstrumentSound> sounds;
    SongAutomation automationOfSong;
    Identity own;
};

} // namespace iconsequence
