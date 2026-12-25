// Every note must start on the frame nearest to its exact time. The expected frames are worked out in
// whole numbers, from the step and shuffle formulas in section 6 of docs/spec/feature-spec.md.

#include "tests/timing/SequencerRun.h"

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <vector>

using namespace iconsequence;

namespace {

constexpr std::array tempos{40, 97, 120, 133, 171, 280};
constexpr std::array shuffles{0, 33, 67, 100};
constexpr std::array sampleRates{44100, 48000, 96000};

/// Where a looped column of 32 steps starts its steps, counted from 0 without end.
std::int64_t dueFrame(std::int64_t step, const Song& song, int sampleRate)
{
    const int delay = step % 2 == 1 ? song.shuffle.value() : 0;
    return reference::frameAt(step, delay, song.tempo.value(), sampleRate);
}

/// Checks every note on every track of a looped full column.
void checkEveryStart(const Song& song, int sampleRate, std::int64_t steps, std::span<const int> blockSizes)
{
    SequencerRun run(sampleRate);
    run.sequencer.play(placeInSong(song, 0));
    run.frames(song, dueFrame(steps, song, sampleRate), blockSizes);

    REQUIRE(run.events.size() == static_cast<std::size_t>(steps * trackCount));
    const reference::Tracks tracks = reference::tracksAt(song, 0);
    std::int64_t wrong = 0;
    for (std::int64_t index = 0; index < steps * trackCount; ++index) {
        const std::int64_t step = index / trackCount;
        const int track = static_cast<int>(index % trackCount);
        const reference::Expected expected{
            dueFrame(step, song, sampleRate), track, tracks.at(track).at(step % stepCount)};
        if (run.events[index] != expected && wrong++ == 0)
            CHECK_MESSAGE(false, "step " << step << " started at " << run.events[index].frame << ", not at " << expected.frame);
    }
    CHECK(wrong == 0);
}

} // namespace

TEST_CASE("the reference agrees with the times measured in the spec")
{
    // Section 6 of the spec, "Step length, shuffle at zero", at 44,100 samples per second.
    CHECK(reference::frameAt(1, 0, 60, 44100) == 11025);
    CHECK(reference::frameAt(1, 0, 75, 44100) == 8820);
    // At maximum an even step is late by half a step: 75% of 250 ms is 187.5 ms.
    CHECK(reference::frameAt(1, 100, 120, 48000) == 9000);
    CHECK(reference::frameAt(2, 0, 120, 48000) == 12000);
    // 5512.5 lies exactly between two samples, and the later one counts.
    CHECK(reference::frameAt(1, 0, 120, 44100) == 5513);
}

TEST_CASE("every note starts on its exact sample at every tempo, shuffle, sample rate and buffer size")
{
    const std::vector<std::vector<int>> smallBlocks{{1}, {2}, {3}, {7}, {13, 1, 32}};
    const std::vector<std::vector<int>> largeBlocks{
        {64}, {127}, {128}, {441}, {512}, {513}, {1000}, {1024}, {2047}, {2048}, {1, 2048, 3, 480, 511, 977}};
    for (const int tempo : tempos)
        for (const int shuffle : shuffles)
            for (const int sampleRate : sampleRates) {
                CAPTURE(tempo);
                CAPTURE(shuffle);
                CAPTURE(sampleRate);
                const Song song = fullSong(tempo, shuffle);
                for (const auto& blockSizes : smallBlocks) {
                    CAPTURE(blockSizes[0]);
                    checkEveryStart(song, sampleRate, 5, blockSizes);
                }
                for (const auto& blockSizes : largeBlocks) {
                    CAPTURE(blockSizes[0]);
                    checkEveryStart(song, sampleRate, stepCount + 1, blockSizes);
                }
            }
}

TEST_CASE("every buffer size from 1 to 2,048 gives the same starts")
{
    const Song song = fullSong(133, 37);
    for (int blockSize = 1; blockSize <= 2048; ++blockSize) {
        CAPTURE(blockSize);
        checkEveryStart(song, 44100, stepCount + 1, std::array{blockSize});
    }
}

TEST_CASE("every tempo from 40 to 280 and every shuffle from 0 to 100 keeps exact time")
{
    for (int tempo = Tempo::lowest; tempo <= Tempo::highest; ++tempo) {
        CAPTURE(tempo);
        checkEveryStart(fullSong(tempo, tempo % 101), 44100, 2 * stepCount, std::array{480});
    }
    for (int shuffle = Shuffle::lowest; shuffle <= Shuffle::highest; ++shuffle) {
        CAPTURE(shuffle);
        checkEveryStart(fullSong(127, shuffle), 48000, 2 * stepCount, std::array{480});
    }
}

TEST_CASE("three hours of looping do not drift by a single sample")
{
    for (const int tempo : {40, 131, 280}) {
        CAPTURE(tempo);
        Song song = makeNewSong();
        song.tempo = Tempo{tempo};
        song.shuffle = Shuffle{61};
        for (int step = 0; step < stepCount; ++step)
            song.patterns[0].at({0, step}) = Note{};

        SequencerRun run(44100);
        run.sequencer.play(placeInSong(song, 0));
        run.frames(song, std::int64_t{3} * 3600 * 44100, std::array{1024, 1023, 2048});

        const auto starts = startsOnTrack(run.events, 0);
        REQUIRE(starts.size() >= static_cast<std::size_t>(3 * 60 * 4 * tempo));
        std::int64_t wrong = 0;
        for (std::size_t step = 0; step < starts.size(); ++step)
            wrong += starts[step] != dueFrame(static_cast<std::int64_t>(step), song, 44100);
        CHECK(wrong == 0);
    }
}

TEST_CASE("playing can start at any step, and that step starts at once")
{
    const Song song = fullSong(97, 58);
    for (int first = 0; first < stepCount; ++first) {
        CAPTURE(first);
        SequencerRun run(48000);
        run.sequencer.play(placeInSong(song, 0, first));
        run.frames(song, 200000, std::array{480});

        reference::Player player(48000, {});
        std::vector<reference::Expected> expected;
        player.play(0, first);
        player.render(song, 200000, expected);
        CHECK(expected.front().frame == 0);
        CHECK(run.events == expected);
    }
}
