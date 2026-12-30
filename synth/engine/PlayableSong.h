#pragma once

#include "core/model/Song.h"
#include "core/playback/PlaceInPattern.h"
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
    /// Allocates memory, so call it away from the sound thread.
    explicit PlayableSong(std::shared_ptr<const Song> songToPlay, const Surroundings& surroundings = {});

    const Song& song() const { return *source; }
    std::span<const InstrumentSound> instruments() const { return sounds; }
    const SongAutomation& automation() const { return automationOfSong; }
    /// See startsOfPatterns(). With surroundings, they count from the start of the whole song.
    std::span<const PatternStart> starts() const { return startsInSong; }

    /// Another one for each that was made, also when both have the same song.
    Identity identity() const { return own; }

private:
    std::shared_ptr<const Song> source;
    std::vector<InstrumentSound> sounds;
    SongAutomation automationOfSong;
    std::vector<PatternStart> startsInSong;
    Identity own;
};

} // namespace iconsequence
