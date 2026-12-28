#pragma once

#include "core/model/Song.h"
#include "synth/engine/LiveEngine.h"

#include <memory>
#include <random>

namespace iconsequence {

/// A song with something on every track: notes, glides, stops, breaks, and instruments and effects with random
/// settings.
Song randomSong(std::mt19937& dice);

/// Somebody who edits, plays and touches everything at random. All of it happens on the screen's thread.
class Performer {
public:
    /// Turns a song into what goes to the engine, so that a test can see who frees it.
    using Wrap = std::shared_ptr<const Song> (*)(Song);

    Performer(LiveEngine& engineToUse, unsigned seed, Wrap wrapToUse);

    /// Does one thing. False when the engine had no room for it.
    bool act();

    /// Lets go of everything, stops, and puts the options back.
    bool finish();

    const Song& song() const { return current; }

private:
    int between(int low, int high);
    void editSong();

    LiveEngine& engine;
    std::mt19937 dice;
    Wrap wrap;
    Song current;
};

} // namespace iconsequence
