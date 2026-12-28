// The same song played live, in blocks of any size, and rendered faster than real time must give the
// same samples. The start of a note is also checked in the sound itself, not only in the note events.

#include "export/render/SongRender.h"
#include "synth/engine/LiveEngine.h"
#include "tests/support/Songs.h"
#include "tests/timing/SequencerRun.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <vector>

using namespace iconsequence;

namespace {

struct Sound {
    std::vector<float> left;
    std::vector<float> right;
};

Sound renderWhole(const Song& song, int sampleRate)
{
    Sound sound;
    const Status status = renderSong(song, {.sampleRate = double(sampleRate), .longestTailSeconds = 0}, [&](StereoBlock block) -> Status {
        sound.left.insert(sound.left.end(), block.left.begin(), block.left.end());
        sound.right.insert(sound.right.end(), block.right.begin(), block.right.end());
        return Done{};
    });
    REQUIRE(status.ok());
    return sound;
}

/// Leaves out the silence at the start that comes from the delay of the limiter.
Sound playLive(const Song& song, int sampleRate, std::size_t frames, std::span<const int> blockSizes)
{
    LiveEngine engine;
    engine.prepare(sampleRate, 512);
    engine.setSong(std::make_shared<const Song>(song));
    engine.play(placeInSong(song, 0));
    const auto delay = static_cast<std::size_t>(engine.delayFrames());
    frames += delay;
    Sound sound{std::vector<float>(frames), std::vector<float>(frames)};
    std::size_t done = 0;
    for (std::size_t turn = 0; done < frames; ++turn) {
        const auto count = std::min(static_cast<std::size_t>(blockSizes[turn % blockSizes.size()]), frames - done);
        engine.process(&sound.left[done], &sound.right[done], static_cast<int>(count));
        done += count;
    }
    for (std::vector<float>* side : {&sound.left, &sound.right})
        side->erase(side->begin(), side->begin() + static_cast<std::ptrdiff_t>(delay));
    return sound;
}

/// Notes on all tracks, stops, glides, breaks, several instruments and two effects.
Song busySong(int tempo, int shuffle)
{
    Song song = songWithFourPatterns();
    song.tempo = Tempo{tempo};
    song.shuffle = Shuffle{shuffle};
    song.instruments.push_back({.name = "Second", .controls = {}});
    const PatternId second = addTo(song).id;
    const PatternId third = addTo(song).id;
    song.order[1].patterns = {third, std::nullopt, second};
    int number = 0;
    for (Pattern& pattern : song.patterns)
        for (int track = 0; track < tracksInPattern; ++track)
            for (int step = track % 3; step < stepCount; step += 1 + (track + step) % 4) {
                ++number;
                pattern.at({track, step}) = number % 7 == 0 ? Slot{Stop{}}
                                                            : Slot{Note{
                                                                  .pitch = Pitch{36 + number * 5 % 60},
                                                                  .instrument = InstrumentNumber{1 + number % 2},
                                                                  .velocity = Velocity{40 + number % 80},
                                                                  .glide = number % 5 == 0}};
            }
    slotIn(song, 1, {2 * tracksInPattern, 11}) = PatternBreak{};
    song.tracks[2].volume = Volume{35};
    song.effects[5] = Delay{
        .left = EchoSteps{1}, .right = EchoSteps{5}, .repeats = Repeats{60}, .highCut = HighCut{1500}};
    song.tracks[0].sends[0] = Volume{70};
    song.tracks[3].sends[0] = Volume{20};
    song.tracks[3].sends[5] = Volume{90};
    song.order.push_back(again(song.order[1]));
    return song;
}

std::size_t firstDifference(const std::vector<float>& a, const std::vector<float>& b)
{
    return static_cast<std::size_t>(std::ranges::mismatch(a, b).in1 - a.begin());
}

} // namespace

TEST_CASE("live playing and rendering give exactly the same samples")
{
    struct Device {
        int sampleRate;
        std::vector<int> blockSizes;
    };
    const Song song = busySong(277, 41);
    for (const Device& device :
        {Device{44100, {64}}, Device{48000, {441}}, Device{96000, {1, 2047, 480, 3, 1024, 777}}}) {
        CAPTURE(device.sampleRate);
        const Sound rendered = renderWhole(song, device.sampleRate);
        REQUIRE(std::ranges::max(rendered.left) > 0.05f); // Two silent sounds would also be the same.
        const Sound live = playLive(song, device.sampleRate, rendered.left.size(), device.blockSizes);
        CHECK(firstDifference(live.left, rendered.left) == rendered.left.size());
        CHECK(firstDifference(live.right, rendered.right) == rendered.right.size());
    }
}

TEST_CASE("a rendered song is exactly as long as its steps")
{
    // 32 steps, 11 steps and 32 steps, then the 11 again. An odd number of steps ends on the late even one.
    for (const int shuffle : {0, 41, 100}) {
        constexpr int tempo = 277;
        const std::size_t frames = renderWhole(busySong(tempo, shuffle), 44100).left.size();
        CHECK(frames == static_cast<std::size_t>(reference::frameAt(86, 2 * shuffle, tempo, 44100)));
    }
}

TEST_CASE("the sound itself changes on the exact sample where a note is due")
{
    constexpr std::array sizes{333, 2048, 1, 64};
    for (const int tempo : {40, 133, 280})
        for (const int shuffle : {0, 67, 100})
            for (const int sampleRate : {44100, 48000, 96000})
                for (const int step : {1, 2}) {
                    CAPTURE(tempo);
                    CAPTURE(shuffle);
                    CAPTURE(sampleRate);
                    CAPTURE(step);
                    Song song = songWithFourPatterns();
                    song.tempo = Tempo{tempo};
                    song.shuffle = Shuffle{shuffle};
                    slotIn(song, 0, {4, step}) = Note{};
                    const auto due = static_cast<std::size_t>(reference::frameAt(step, step % 2 == 1 ? shuffle : 0, tempo, sampleRate));
                    const Sound live = playLive(song, sampleRate, due + 200, sizes);
                    const auto heard = static_cast<std::size_t>(
                        std::ranges::find_if(live.left, [](float sample) { return sample != 0.0f; }) - live.left.begin());
                    // A wave may begin with one sample of silence, at the point where it crosses zero.
                    CHECK(heard >= due);
                    CHECK(heard <= due + 1);
                }
}
