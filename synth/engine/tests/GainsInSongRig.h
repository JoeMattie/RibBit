#pragma once

#include "synth/engine/SongPlayer.h"
#include "tests/support/AllocationCount.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

/// For effects that go by the place in the song: how much they leave of a steady note, however the song comes there.
namespace iconsequence::test {

using Sound = std::vector<float>;

inline constexpr double sampleRate = 48000;
inline constexpr int step = 6000; // At 120 beats per minute.
inline constexpr int beat = 4 * step;
inline constexpr int pattern = stepCount * step;

/// Track 1 has the same steady note on every step, and goes through this effect.
inline Song notesThrough(const Effect& effect)
{
    Song song = songWithFourPatterns();
    song.instruments[0].controls = {{"waveform", std::string("square")}, {"attack", 1.0}, {"sustain", 100.0},
        {"release", 10.0}};
    for (int each = 0; each < stepCount; ++each)
        slotIn(song, 0, {0, each}) = Note{};
    song.effects.fill(NoEffect{});
    song.effects[1] = effect;
    song.tracks[0].sends[1] = Volume{100};
    return song;
}

class Playing {
public:
    explicit Playing(Song songToPlay, PlayOptions options = {})
        : song(std::move(songToPlay)), player(sampleRate, options)
    {
        change(song);
    }

    void change(const Song& changed)
    {
        song = changed;
        player.makeRoomFor(song);
        playable = std::make_unique<PlayableSong>(std::make_shared<const Song>(changed));
    }

    void play() { player.play(startOfSong(song)); }

    Sound record(int frames, int mostFrames = 512)
    {
        Sound left(static_cast<std::size_t>(frames));
        Sound right(left.size());
        const StereoBlock all{left, right};
        const std::size_t before = allocationsOnThisThread();
        for (int done = 0; done < frames; done += mostFrames)
            player.render(*playable, all.part(done, std::min(mostFrames, frames - done)));
        CHECK(allocationsOnThisThread() == before);
        return left;
    }

    Song song;
    SongPlayer player;

private:
    std::unique_ptr<PlayableSong> playable;
};

inline Sound soundOf(const Song& song, int frames, int mostFrames = 512)
{
    Playing playing(song);
    playing.play();
    return playing.record(frames, mostFrames);
}

using Course = std::function<Sound(Playing&)>;

/// What the effect leaves of each sample when a song goes like this. For that, the song plays with it and without.
/// Where the note itself is too quiet to tell, it is that of the sample before. The delay of the limiter is left out.
inline std::vector<float> gainsOf(const Song& song, const Course& course, PlayOptions options = {})
{
    Song dry = song;
    dry.effects.fill(NoEffect{});
    Playing playing(song, options), playingDry(dry, options);
    const Sound sound = course(playing);
    const Sound drySound = course(playingDry);
    REQUIRE(sound.size() == drySound.size());
    std::vector<float> gains;
    float gain = 1;
    for (std::size_t frame = static_cast<std::size_t>(playing.player.delayFrames()); frame < sound.size(); ++frame) {
        if (std::abs(drySound[frame]) > 0.02f)
            gain = sound[frame] / drySound[frame];
        gains.push_back(gain);
    }
    return gains;
}

inline Course playsFor(int frames)
{
    return [=](Playing& playing) {
        playing.play();
        return playing.record(frames);
    };
}

inline float at(const std::vector<float>& gains, int frame)
{
    return gains.at(static_cast<std::size_t>(frame));
}

/// How far two stretches of gains are apart at most.
inline float furthestApart(
    const std::vector<float>& one, int from, const std::vector<float>& other, int fromOther, int count)
{
    float furthest = 0;
    for (int frame = 0; frame < count; ++frame)
        furthest = std::max(furthest, std::abs(at(one, from + frame) - at(other, fromOther + frame)));
    return furthest;
}

/// After a jump, the gain moves there within 4 ms, and the new note takes a moment to be loud enough.
inline constexpr int untilItIsThere = 400;

} // namespace iconsequence::test
