#include "core/edit/Editor.h"
#include "core/edit/SlotCommands.h"
#include "core/edit/SongCommands.h"
#include "synth/engine/LiveEngine.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <vector>

using namespace iconsequence;

namespace {

constexpr double sampleRate = 48000;
constexpr double stepSeconds = 0.125; // At 120 beats per minute.
constexpr double halfASample = 0.51 / sampleRate;
/// The engine, played by hand. It collects what the screen would be told.
struct Rig {
    explicit Rig(int blockFramesToUse = 480, double rate = sampleRate) : blockFrames(blockFramesToUse)
    {
        engine.prepare(rate, blockFrames);
        send();
    }

    void send() { engine.setSong(editor.snapshot()); }

    void change(const Command& command)
    {
        REQUIRE(editor.apply(command).ok());
        send();
    }

    void hear(double seconds, double rate = sampleRate)
    {
        const auto frames = static_cast<int>(std::lround(seconds * rate));
        for (int done = 0; done < frames; done += blockFrames)
            process(std::min(blockFrames, frames - done));
        while (const auto crossing = engine.nextStepCrossing())
            crossings.push_back(*crossing);
    }

    void process(int frames, LiveEngine::Clock::time_point now = {})
    {
        std::vector<float> left(static_cast<std::size_t>(frames)), right(left);
        engine.process(left.data(), right.data(), frames, now);
    }

    int blockFrames;
    Editor editor;
    LiveEngine engine;
    std::vector<StepCrossing> crossings;
};

/// The rule from the spec: every second step is late by up to half a step.
double startOf(int step, int shuffle)
{
    return stepSeconds * (step + (step % 2 == 0 ? 0 : shuffle / 200.0));
}

} // namespace

TEST_CASE("the screen is told when each step starts and ends, for blocks of any size")
{
    for (const int blockFrames : {64, 441, 512, 8192, 60000})
        for (const int shuffle : {0, 33, 100}) {
            CAPTURE(blockFrames);
            CAPTURE(shuffle);
            Rig rig(blockFrames);
            rig.change(setShuffle(Shuffle{shuffle}));
            rig.engine.play({0, 0});
            rig.hear(4.5); // One time round is 4 seconds.
            REQUIRE(rig.crossings.size() >= 36);
            for (int index = 0; index < 36; ++index) {
                const StepCrossing& crossing = rig.crossings[static_cast<std::size_t>(index)];
                CHECK(crossing.position == PlayPosition{0, index % stepCount});
                CHECK(crossing.from == 0);
                CHECK(std::abs(crossing.start - startOf(index, shuffle)) < halfASample);
                CHECK(std::abs(crossing.end - startOf(index + 1, shuffle)) < halfASample);
            }
        }
}

TEST_CASE("the screen is told of every step at the low sample rates of a headset, also at the highest tempo")
{
    constexpr double shortStep = 60.0 / 280 / 4;
    for (const double rate : {8000.0, 16000.0})
        for (const int blockFrames : {512, 3000})
            for (const int shuffle : {0, 100}) {
                CAPTURE(rate);
                CAPTURE(blockFrames);
                CAPTURE(shuffle);
                Rig rig(blockFrames, rate);
                rig.change(setTempo(Tempo{280}));
                rig.change(setShuffle(Shuffle{shuffle}));
                rig.engine.play({0, 0});
                rig.hear(3.5, rate);
                REQUIRE(rig.crossings.size() >= 60);
                for (int index = 0; index < 60; ++index) {
                    const StepCrossing& crossing = rig.crossings[static_cast<std::size_t>(index)];
                    CHECK(crossing.position.step == index % stepCount);
                    CHECK(std::abs(crossing.start - startOf(index, shuffle) * shortStep / stepSeconds) < 1 / rate);
                    CHECK(std::abs(crossing.end - startOf(index + 1, shuffle) * shortStep / stepSeconds) < 1 / rate);
                }
            }
}

TEST_CASE("a crossing without any length has a place at every time")
{
    const StepCrossing noTimeLeft{.position = {}, .from = 0.5, .start = 2, .end = 2};
    CHECK(noTimeLeft.placeAt(1) == 0.5);
    CHECK(noTimeLeft.placeAt(2) == 1);
    CHECK(noTimeLeft.placeAt(3) == 1);
}

TEST_CASE("a new tempo in the middle of a step changes only the speed of the rest")
{
    Rig rig;
    rig.engine.play({0, 0});
    rig.hear(2.5 * stepSeconds);
    rig.change(setTempo(Tempo{60}));
    rig.hear(2 * stepSeconds);

    REQUIRE(rig.crossings.size() == 5); // Steps 1 to 3, the rest of step 3, and step 4.
    const StepCrossing &before = rig.crossings[2], &after = rig.crossings[3], &next = rig.crossings[4];
    CHECK(after.position == before.position);
    CHECK(after.start == doctest::Approx(2.5 * stepSeconds));
    CHECK(after.from == doctest::Approx(0.5));
    CHECK(after.end == doctest::Approx(3.5 * stepSeconds)); // The other half takes twice as long.
    CHECK(next.position.step == before.position.step + 1);
    CHECK(next.start == after.end);
    CHECK(next.end - next.start == doctest::Approx(2 * stepSeconds));
    CHECK(after.visit == before.visit); // It is still the same step.
    CHECK(next.visit == before.visit + 1);
}

TEST_CASE("every visit to a step has a number of its own, and says in which column it is")
{
    Rig rig;
    rig.change(setSlot(0, {5, 2}, PatternBreak{}));
    rig.change(addColumn(1));
    rig.engine.play({0, 0});
    rig.hear(6.5 * stepSeconds);
    rig.engine.stop();
    rig.hear(stepSeconds);
    rig.engine.play({0, 0});
    rig.hear(0.5 * stepSeconds);

    REQUIRE(rig.crossings.size() == 8);
    const auto columnAt = [&](int place) { return rig.editor.song().order.at(place).identity.tag(); };
    for (std::size_t index = 0; index < 8; ++index) {
        const StepCrossing& crossing = rig.crossings[index];
        CHECK(crossing.visit == index + 1);
        CHECK(crossing.column == columnAt(crossing.position.place.value()));
    }
}

TEST_CASE("the line and live recording each get every step, and the latest ones after a long time")
{
    Rig rig(8192);
    rig.change(setTempo(Tempo{280}));
    rig.engine.play({0, 0});
    rig.hear(5);
    std::vector<StepCrossing> recorded;
    const auto record = [&] {
        recorded.clear();
        while (const auto crossing = rig.engine.nextStepCrossing(StepReader::recording))
            recorded.push_back(*crossing);
    };
    record();
    REQUIRE(recorded.size() == rig.crossings.size());
    for (std::size_t index = 0; index < recorded.size(); ++index)
        CHECK(recorded[index].visit == rig.crossings[index].visit);

    for (int second = 0; second < 40; ++second)
        rig.hear(1); // Only the line looks.
    record();
    CHECK(recorded.size() == 512);
    CHECK(recorded.back().visit == rig.crossings.back().visit);
}

TEST_CASE("half speed in the middle of a step changes only the speed of the rest")
{
    Rig rig;
    rig.engine.play({0, 0});
    rig.hear(2.5 * stepSeconds);
    rig.engine.setHalfSpeed(true);
    rig.hear(2 * stepSeconds);
    rig.engine.setHalfSpeed(false); // After half of step 4.
    rig.hear(stepSeconds);

    REQUIRE(rig.crossings.size() == 7); // Steps 1 to 3, the rest of step 3, step 4, the rest of it, and step 5.
    const auto check = [&](std::size_t index, int step, double from, double start, double end) {
        CAPTURE(index);
        const StepCrossing& crossing = rig.crossings[index];
        CHECK(crossing.position.step == step);
        CHECK(crossing.from == doctest::Approx(from));
        CHECK(crossing.start == doctest::Approx(start * stepSeconds));
        CHECK(crossing.end == doctest::Approx(end * stepSeconds));
    };
    check(2, 2, 0, 2, 3);
    check(3, 2, 0.5, 2.5, 3.5);
    check(4, 3, 0, 3.5, 5.5);
    check(5, 3, 0.5, 4.5, 5);
    check(6, 4, 0, 5, 6);
}

TEST_CASE("backwards, the playhead crosses each step from its right edge to its left one")
{
    for (const int blockFrames : {64, 441, 8192, 60000})
        for (const int shuffle : {0, 33, 100}) {
            CAPTURE(blockFrames);
            CAPTURE(shuffle);
            Rig rig(blockFrames);
            rig.change(setShuffle(Shuffle{shuffle}));
            CHECK(rig.engine.setDirection(PlayDirection::backwards));
            rig.engine.play({0, stepCount - 1});
            rig.hear(4.5);
            REQUIRE(rig.crossings.size() >= 35);
            for (int index = 0; index < 35; ++index) {
                CAPTURE(index);
                const StepCrossing& crossing = rig.crossings[static_cast<std::size_t>(index)];
                const int step = stepCount - 1 - index % stepCount;
                const double endOfRound = startOf(stepCount, shuffle) * (1 + index / stepCount);
                CHECK(crossing.position == PlayPosition{0, step});
                CHECK(crossing.from == 1);
                CHECK(crossing.to() == 0);
                CHECK(std::abs(crossing.start - (endOfRound - startOf(step + 1, shuffle))) < halfASample);
                CHECK(std::abs(crossing.end - (endOfRound - startOf(step, shuffle))) < halfASample);
                CHECK(crossing.placeAt((crossing.start + 3 * crossing.end) / 4) == doctest::Approx(0.25));
            }
        }
}

TEST_CASE("a turn in the middle of a step goes back the way that it came, as a part of the same visit")
{
    Rig rig;
    rig.engine.play({0, 3});
    rig.hear(0.05);
    rig.engine.setDirection(PlayDirection::backwards);
    rig.hear(0.2);
    REQUIRE(rig.crossings.size() == 4);
    const StepCrossing& there = rig.crossings[0];
    const StepCrossing& back = rig.crossings[1];
    const StepCrossing& before = rig.crossings[2];
    CHECK(there.direction == PlayDirection::forwards);
    CHECK(back.direction == PlayDirection::backwards);
    CHECK(back.position == there.position);
    CHECK(back.visit == there.visit);
    CHECK(back.from == doctest::Approx(0.4));
    CHECK(std::abs(back.start - 0.05) < halfASample);
    CHECK(std::abs(back.end - 0.1) < halfASample);
    CHECK(before.position == PlayPosition{0, 2});
    CHECK(before.visit == there.visit + 1);
    CHECK(before.from == 1);
    CHECK(std::abs(before.end - 0.225) < halfASample);
}

TEST_CASE("a new shuffle in the middle of a step moves its end, and the playhead goes on from where it is")
{
    Rig rig;
    rig.engine.play({0, 0});
    rig.hear(0.5 * stepSeconds);
    rig.change(setShuffle(Shuffle{100}));
    rig.hear(1.5 * stepSeconds);

    REQUIRE(rig.crossings.size() == 3);
    CHECK(rig.crossings[1].from == doctest::Approx(0.5));
    CHECK(rig.crossings[1].end == doctest::Approx(1.5 * stepSeconds));
    CHECK(rig.crossings[2].position.step == 1);
    CHECK(rig.crossings[2].end == doctest::Approx(2 * stepSeconds));
}

TEST_CASE("an edit that leaves tempo and shuffle alone tells the screen nothing new")
{
    Rig rig;
    rig.engine.play({0, 0});
    rig.hear(0.5 * stepSeconds);
    rig.change(setSlot(0, {3, 9}, Note{}));
    rig.engine.keyDown(2, Note{});
    rig.hear(0.4 * stepSeconds);
    CHECK(rig.crossings.size() == 1);
}

TEST_CASE("after a pattern break or a jump the next step follows without a gap")
{
    Rig rig(8192);
    rig.change(setSlot(0, {5, 3}, PatternBreak{}));
    rig.change(setTempo(Tempo{280}));
    rig.engine.play({0, 1});
    rig.hear(0.2);
    rig.engine.jumpTo({0, 2});
    rig.hear(1);

    REQUIRE(rig.crossings.size() > 15);
    bool hasJumped = false;
    for (std::size_t index = 1; index < rig.crossings.size(); ++index) {
        const StepCrossing &before = rig.crossings[index - 1], &now = rig.crossings[index];
        CHECK(now.start == doctest::Approx(before.end));
        CHECK(now.run == before.run);
        const bool isInOrder = now.position.step == (before.position.step + 1) % 3;
        CHECK((isInOrder || !hasJumped));
        hasJumped = hasJumped || !isInOrder;
    }
}

TEST_CASE("every Play begins a run of its own, also on the step that plays already")
{
    Rig rig;
    rig.engine.keyDown(1, Note{});
    rig.engine.play({0, 6});
    const auto firstPlay = rig.engine.commandsSent();
    rig.hear(0.4 * stepSeconds);
    rig.engine.play({0, 6});
    rig.hear(0.4 * stepSeconds);
    rig.engine.stop();
    rig.hear(3 * stepSeconds);
    rig.engine.play({0, 6});
    rig.hear(0.4 * stepSeconds);

    REQUIRE(rig.crossings.size() == 3); // Nothing comes while playback is stopped.
    const double starts[] = {0, 0.4 * stepSeconds, 3.8 * stepSeconds};
    for (std::size_t index = 0; index < 3; ++index) {
        CHECK(rig.crossings[index].run == firstPlay + index * (index + 1) / 2);
        CHECK(rig.crossings[index].from == 0);
        CHECK(rig.crossings[index].start == doctest::Approx(starts[index]));
        CHECK(rig.crossings[index].end == doctest::Approx(starts[index] + stepSeconds));
    }
}

TEST_CASE("the time of the sound goes on when the sample rate changes, and the step starts again")
{
    Rig rig;
    rig.engine.play({0, 0});
    rig.hear(1.5 * stepSeconds);
    rig.engine.prepare(44100, 480);
    rig.hear(1.5 * stepSeconds, 44100);

    REQUIRE(rig.crossings.size() == 4);
    CHECK(rig.crossings[2].position.step == 1);
    CHECK(rig.crossings[2].from == 0);
    CHECK(rig.crossings[2].start == doctest::Approx(1.5 * stepSeconds));
    CHECK(rig.crossings[2].end == doctest::Approx(2.5 * stepSeconds).epsilon(1e-4));
    CHECK(rig.engine.soundClock().secondsMade == doctest::Approx(3 * stepSeconds).epsilon(1e-4));
}

TEST_CASE("the sound clock tells which moment the last block belongs to")
{
    using namespace std::chrono_literals;
    const LiveEngine::Clock::time_point start{100s};
    Rig rig;
    CHECK(rig.engine.soundClock().secondsMade == 0);

    rig.process(4800, start);
    CHECK(rig.engine.soundClock().began == start);
    CHECK(rig.engine.soundClock().secondsMade == doctest::Approx(0.1));
    rig.process(9600, start + 100ms);
    CHECK(rig.engine.soundClock().began == start);
    CHECK(rig.engine.soundClock().secondsMade == doctest::Approx(0.3));
    rig.process(4800, start + 307ms); // 7 ms late.
    CHECK(rig.engine.soundClock().began == start + 7ms);
}

TEST_CASE("steps that nobody looked at do not get in the way of new ones for long")
{
    Rig rig(8192);
    rig.change(setTempo(Tempo{280}));
    rig.engine.play({0, 0});
    for (int block = 0; block < 600; ++block) // Well over a thousand steps.
        rig.process(8192);
    rig.hear(0);
    const std::size_t old = rig.crossings.size();
    CHECK(old > 100);

    const double lookedAt = rig.engine.soundClock().secondsMade;
    rig.hear(0.001); // The rest of the step that plays now comes at once, and not only the step after it.
    REQUIRE(rig.crossings.size() == old + 1);
    CHECK(rig.crossings[old].start == lookedAt);
    CHECK(rig.crossings[old].from > 0);
    rig.hear(1);
    CHECK(rig.crossings.back().end > rig.engine.soundClock().secondsMade);
}
