#pragma once

#include "core/model/Song.h"
#include "synth/engine/SongPlayer.h"

#include <map>
#include <memory>
#include <random>
#include <span>
#include <string>
#include <vector>

namespace iconsequence {

/// Control names and values, as a song stores them.
using Settings = std::map<std::string, ControlValue>;

/// The same settings with a sine wave, which is the easiest to measure.
Settings sine(Settings others = {});

/// Turns a control. The wave can also be a pulse of some width, such as "pulse 12.5".
void put(Settings& settings, const std::string& control, const ControlValue& value);
Settings withWave(const std::string& wave, Settings others = {});

/// Every control somewhere, quite often at one of its ends.
Settings anySettings(std::mt19937& dice);

/// A new song in which these are the instruments, starting with number 1. All faders are at 80%, where a
/// full note comes out at -18 dBFS.
Song songWith(const std::vector<Settings>& instruments);

/// Writes a slot in the first column.
void write(Song& song, SlotPosition position, const Slot& slot);

/// Records what comes out of the whole player: sequencer, voices, faders and limiter. The limiter looks ahead, so
/// all sound comes out a little late. The tape leaves that delay out: what happens at sample n is heard from
/// sample n on. The last few samples come out only with the next recording.
class Tape {
public:
    explicit Tape(Song firstSong, double framesPerSecond = 44100);

    /// The changed song counts from the next sample on.
    void change(const Song& changed);

    void record(int count, int blockFrames = 512);
    void recordSeconds(double seconds) { record(framesIn(seconds)); }

    /// Records until nothing sounds, or for 20 seconds.
    void recordToTheEnd();

    int framesIn(double seconds) const;
    int length() const { return frames; } ///< Up to now, so also the samples that are still to come out.

    /// A part of the left side. It ends where the sound ends that has come out, and must not start later.
    std::span<const float> part(int start, int count) const;

private:
    std::unique_ptr<SongPlayer> ownPlayer; ///< It is large, and a stack on Windows is small.

public:
    double sampleRate;
    Song song;
    SongPlayer& player;
    std::vector<float> left;
    std::vector<float> right;
    double loudestTrack = 0; ///< The highest peak of one track by itself, before the limiter.

private:
    int frames = 0;
    std::unique_ptr<const PlayableSong> playable;
};

} // namespace iconsequence
