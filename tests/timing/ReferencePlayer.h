#pragma once

#include "core/model/Song.h"

#include <cstdint>
#include <vector>

namespace iconsequence::reference {

/// A note that should start, or a stop that should let go, counted in frames since playback started.
struct Expected {
    std::int64_t frame;
    int track;
    Slot slot; ///< A Note or a Stop.

    friend bool operator==(const Expected&, const Expected&) = default;
};

struct Options {
    bool loopPattern = false;
    bool repeatSong = true;
};

/// Plays a song by the rules in docs/spec/feature-spec.md, one frame at a time and in whole numbers
/// only. It shares no code with the real sequencer beyond the song itself.
///
/// A step lasts rate x 60 / (tempo x 4) frames, and an even step is late by shuffle/200 of that. So
/// that every quantity is whole, the place in the music is counted in units of which one step has
/// rate x 60 x 200. Each frame then moves it on by tempo x 4 x 200.
///
/// A step starts on the frame nearest to its exact time, and on the later one when two are as near.
class Player {
public:
    Player(int sampleRate, Options options) : unitsPerTick(std::int64_t{sampleRate} * 60), options(options) {}

    void play(const Song& song, int orderIndex, int step);
    void setOptions(Options newOptions) { options = newOptions; }

    /// Moves on by this many frames. The song may differ from the last call.
    void render(const Song& song, int frameCount, std::vector<Expected>& events);

    /// The frames of all steps that were due exactly halfway between that frame and the one before.
    const std::vector<std::int64_t>& halfwayFrames() const { return halfway; }

    bool isPlaying() const { return playing; }
    int orderIndex() const { return place; }
    int step() const { return currentStep; }

private:
    void startStep(const Song& song, std::vector<Expected>& events) const;
    void letGoOfEveryTrack(std::vector<Expected>& events) const;
    void moveOn(const Song& song);

    std::int64_t unitsPerTick;
    Options options;
    bool playing = false;
    bool startDue = false;
    int place = 0;
    int currentStep = 0;
    std::int64_t frame = 0;
    std::int64_t music = 0;        ///< The place in the music, in units.
    std::int64_t patternStart = 0; ///< Where this round of the pattern began, in units.
    std::vector<std::int64_t> halfway;
};

/// The steps that play before the first break on any track.
int stepsBeforeBreak(const Pattern& pattern);

/// The frame of a point that lies this many whole steps, and this many hundredths of the greatest
/// delay, after the start of playback. The tempo must be steady.
std::int64_t frameAt(std::int64_t steps, int shuffle, int tempo, int sampleRate);

} // namespace iconsequence::reference
