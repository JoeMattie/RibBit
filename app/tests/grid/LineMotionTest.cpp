#include "app.h"
#include "core/edit/SongCommands.h"
#include "grid/LineMotion.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <utility>
#include <vector>

using namespace iconsequence;

namespace {
constexpr double sampleRate = 24000;  // Half the usual, because working out the sound takes nearly all the time.
constexpr double stepSeconds = 0.125; // At 120 beats per minute, without shuffle.
constexpr double momentLater = 1e-6;  // Rounding may put the very start of a step a nanosecond too early.
constexpr int first = 0, second = 1;  // Places in the song.

PlayPosition at(int place, int step)
{
    return {place, step};
}

// A step that was played, and when its note started.
struct Visit {
    PlayPosition position;
    double start;
};

// A sound device, a listener and a screen, all in made-up time. Every step has a note on the first track.
class Session {
public:
    explicit Session(int blockFramesToUse, double delayToUse = 0) : delay(delayToUse), blockFrames(blockFramesToUse)
    {
        auto song = editor.song();
        song.patterns = {Pattern{.id = PatternId{1}}, Pattern{.id = PatternId{2}}};
        song.order = {Column::with(PatternId{1}), Column::with(PatternId{2})};
        for (int step = 0; step < stepCount; ++step) {
            song.patterns[0].at({0, step}) = Note{.pitch = Pitch{Pitch::lowest + step}};
            song.patterns[1].at({0, step}) = Note{.pitch = Pitch{Pitch::lowest + stepCount + step}};
        }
        REQUIRE(editor.open(song).ok());
        engine.prepare(sampleRate, blockFrames);
        engine.setSong(editor.snapshot());
    }

    // These count from the next block on, as they do in the app.
    void play(const PlayPosition& from)
    {
        engine.play(from);
        sequencer.play(from);
    }
    void stop()
    {
        engine.stop();
        sequencer.stop();
    }
    void jumpTo(const PlayPosition& to)
    {
        engine.jumpTo(to);
        sequencer.jumpTo(to);
    }
    void loop()
    {
        engine.setOptions({.loopPattern = true});
        sequencer.setOptions({.loopPattern = true});
    }
    void turn(PlayDirection direction)
    {
        engine.setDirection(direction);
        sequencer.setDirection(direction);
    }
    void change(const Command& command)
    {
        REQUIRE(editor.apply(command).ok());
        engine.setSong(editor.snapshot());
    }
    void undo()
    {
        REQUIRE(editor.undo());
        engine.setSong(editor.snapshot());
    }

    // Lets the device ask for its blocks and the screen refresh, each at its own time.
    void runTo(double time)
    {
        while (nextBlock <= time || nextRefresh <= time) {
            if (nextBlock <= nextRefresh)
                playBlock();
            else
                refresh(nextRefresh);
        }
    }

    // Where the line is at this moment, in steps from the start of this pattern.
    double lineAt(double time, const PlayPosition& pattern)
    {
        runTo(time);
        refresh(time);
        return motion.stepsFromStart(
            {.state = PlayState::playing, .position = pattern, .command = engine.commandsSent()});
    }

    // The same as the app shows it.
    double line() const { return motion.stepsFromStart(heard.heard()); }
    LineMotion::Step step() const { return motion.stepNow(heard.heard()); }

    double delay;
    double refreshTime = 1.0 / 60;
    std::function<double()> lateness = [] { return 0.0; }; // Of the next block, in seconds.
    std::function<void()> gridChanged = [] {};             // The app draws the line here too, before it moves on.
    bool deviceRuns = true;
    std::vector<Visit> visits;
    Editor editor;
    LiveEngine engine;
    HeardPlayhead heard;

private:
    static LiveEngine::Clock::time_point clockAt(double time)
    {
        const std::chrono::duration<double> sinceStart{1000 + time};
        return LiveEngine::Clock::time_point{std::chrono::duration_cast<LiveEngine::Clock::duration>(sinceStart)};
    }

    void playBlock()
    {
        if (deviceRuns) {
            std::vector<float> left(static_cast<std::size_t>(blockFrames)), right(left);
            engine.process(left.data(), right.data(), blockFrames, clockAt(nextBlock));
            noteVisits();
            framesPlayed += blockFrames;
        } else {
            pause += blockFrames / sampleRate;
        }
        const auto onTime = static_cast<double>(framesPlayed) / sampleRate + pause;
        nextBlock = std::max(nextBlock, onTime + lateness());
    }

    void noteVisits()
    {
        std::vector<NoteEvent> events;
        sequencer.render(editor.song(), blockFrames, events);
        for (const auto& event : events)
            if (const auto* note = std::get_if<NoteStart>(&event.action)) {
                const auto number = note->note.pitch.value() - Pitch::lowest;
                visits.push_back({at(number < stepCount ? first : second, number % stepCount),
                                  static_cast<double>(framesPlayed + event.frame) / sampleRate});
            }
    }

    void refresh(double time)
    {
        if (heard.update(engine.playhead(), clockAt(time), delay))
            gridChanged();
        motion.update(engine, clockAt(time), heard.delaySeconds());
        nextRefresh = std::max(nextRefresh, time) + (time >= nextRefresh ? refreshTime : 0);
    }

    int blockFrames;
    Sequencer sequencer{sampleRate};
    LineMotion motion;
    std::int64_t framesPlayed = 0;
    double pause = 0;
    double nextBlock = 0;
    double nextRefresh = 0;
};

struct Scenario {
    const char* name;
    std::function<void(Session&)> begin;
    std::function<void(Session&)> halfASecondLater = [](Session&) {};
    bool changesSpeed = false;
};

const std::vector<Scenario> scenarios{
    {"straight", [](Session& s) { s.play(at(first, 0)); }},
    {"with shuffle",
     [](Session& s) {
         s.change(setShuffle(Shuffle{67}));
         s.play(at(first, 0));
     }},
    {"as fast and uneven as it gets",
     [](Session& s) {
         s.change(setShuffle(Shuffle{100}));
         s.change(setTempo(Tempo{280}));
         s.play(at(first, 3));
     }},
    {"slower on the way", [](Session& s) { s.play(at(first, 0)); }, [](Session& s) { s.change(setTempo(Tempo{71})); },
     true},
    {"faster on the way", [](Session& s) { s.play(at(first, 0)); }, [](Session& s) { s.change(setTempo(Tempo{213})); },
     true},
    {"shuffle on the way", [](Session& s) { s.play(at(first, 0)); },
     [](Session& s) { s.change(setShuffle(Shuffle{90})); }, true},
    {"a loop with a pattern break",
     [](Session& s) {
         s.change(setSlot(first, {1, 5}, PatternBreak{}));
         s.loop();
         s.play(at(first, 0));
     }},
    {"on to the next pattern", [](Session& s) { s.play(at(first, 28)); }},
    {"a jump", [](Session& s) { s.play(at(first, 0)); }, [](Session& s) { s.jumpTo(at(first, 21)); }},
    {"a jump to another pattern", [](Session& s) { s.play(at(first, 0)); },
     [](Session& s) { s.jumpTo(at(second, 9)); }},
};

struct Device {
    int blockFrames;
    std::vector<double> delays; // In seconds.
};

// The smallest and the largest blocks, usual ones, and wireless headphones.
const std::vector<Device> devices{{32, {0.0, 0.5}}, {240, {0.011}}, {4096, {0.0, 0.5}}};

constexpr double changeTime = 0.5;
constexpr double scenarioSeconds = 1.6;

void runScenario(Session& session, const Scenario& scenario, const std::function<void()>& andThen)
{
    scenario.begin(session);
    session.runTo(changeTime);
    scenario.halfASecondLater(session);
    andThen();
}

// What is played depends on the size of the blocks, because changes count from the next block.
std::vector<Visit> visitsOf(const Scenario& scenario, int blockFrames)
{
    Session session{blockFrames};
    runScenario(session, scenario, [&] { session.runTo(scenarioSeconds); });
    return session.visits;
}
} // namespace

TEST_CASE("the line is at the left edge of a step exactly when its note is heard, and crosses it in its time")
{
    for (const auto& scenario : scenarios)
        for (const auto& [blockFrames, delays] : devices) {
            const auto visits = visitsOf(scenario, blockFrames);
            REQUIRE(visits.size() > 8);
            for (const double delay : delays) {
                CAPTURE(scenario.name);
                CAPTURE(blockFrames);
                CAPTURE(delay);
                Session session{blockFrames, delay};
                const auto check = [&](double from, double until) {
                    for (std::size_t index = 0; index + 1 < visits.size(); ++index) {
                        const auto& [position, start] = visits[index];
                        const auto length = visits[index + 1].start - start;
                        const auto isEven = !scenario.changesSpeed || start + length <= changeTime ||
                                            start > changeTime + blockFrames / sampleRate;
                        for (const double part : {0.0, 0.25, 0.5, 0.9}) {
                            const auto time = start + part * length + delay + momentLater;
                            if (time < from || time >= until || (part > 0 && !isEven))
                                continue;
                            CAPTURE(index);
                            CAPTURE(part);
                            CHECK(session.lineAt(time, position) ==
                                  doctest::Approx(position.step + part).epsilon(1e-3));
                        }
                    }
                };
                scenario.begin(session);
                check(0, changeTime);
                session.runTo(changeTime);
                scenario.halfASecondLater(session);
                check(changeTime, scenarioSeconds);
            }
        }
}

TEST_CASE("backwards, the line is at the right edge of a step exactly when its note is heard, and goes to the left")
{
    for (const int shuffle : {0, 67})
        for (const auto& [blockFrames, delays] : devices)
            for (const double delay : delays) {
                CAPTURE(shuffle);
                CAPTURE(blockFrames);
                CAPTURE(delay);
                const auto begin = [](Session& session, int amount) {
                    session.change(setShuffle(Shuffle{amount}));
                    session.turn(PlayDirection::backwards);
                    session.play(at(second, 5)); // Over the edge between the two patterns.
                };
                Session known{blockFrames};
                begin(known, shuffle);
                known.runTo(scenarioSeconds);
                const auto& visits = known.visits;
                REQUIRE(visits.size() > 8);
                CHECK(visits[6].position == at(first, stepCount - 1));

                Session session{blockFrames, delay};
                begin(session, shuffle);
                for (std::size_t index = 0; index + 1 < visits.size(); ++index) {
                    const auto& [position, start] = visits[index];
                    for (const double part : {0.0, 0.25, 0.5, 0.9}) {
                        const auto time = start + part * (visits[index + 1].start - start) + delay + momentLater;
                        if (time >= scenarioSeconds)
                            continue;
                        CAPTURE(index);
                        CAPTURE(part);
                        CHECK(session.lineAt(time, position) ==
                              doctest::Approx(position.step + 1 - part).epsilon(1e-3));
                    }
                }
            }
}

TEST_CASE("after a turn, the line goes the other way from where it is, without a jump")
{
    constexpr double turnTime = 0.55, laterTurn = 1.0;
    for (const int blockFrames : {32, 1200, 4096})
        for (const double late : {0.0, 0.03}) {
            CAPTURE(blockFrames);
            CAPTURE(late);
            const double delay = blockFrames / sampleRate + late; // As much as a device needs, or it would stop.
            Session session{blockFrames, delay};
            session.refreshTime = 0.002;
            session.lateness = [&] { return late; };
            session.play(at(first, 4));
            session.runTo(delay + 0.1);
            auto before = session.line();
            double furthest = before, nearest = stepCount;
            for (double time = delay + 0.1; time < 1.5; time += session.refreshTime) {
                if (std::abs(time - turnTime) < session.refreshTime / 2)
                    session.turn(PlayDirection::backwards);
                if (std::abs(time - laterTurn) < session.refreshTime / 2)
                    session.turn(PlayDirection::forwards);
                session.runTo(time);
                const auto now = session.line();
                CHECK(std::abs(now - before) <= 2.1 * session.refreshTime / stepSeconds);
                furthest = std::max(furthest, now);
                nearest = time > turnTime + delay ? std::min(nearest, now) : nearest;
                before = now;
            }
            CHECK(furthest > 8);
            CHECK(furthest < 10);
            CHECK(nearest < furthest - 2);
            CHECK(before > nearest + 1);
        }
}

TEST_CASE("the line never goes back within a step while the tempo or the shuffle changes")
{
    for (const auto& scenario : scenarios) {
        if (!scenario.changesSpeed)
            continue;
        for (const int blockFrames : {32, 1200, 4096})
            for (const double late : {0.0, 0.03, 0.09}) {
                CAPTURE(scenario.name);
                CAPTURE(blockFrames);
                CAPTURE(late);
                Session session{blockFrames};
                session.refreshTime = 0.002;
                scenario.begin(session);
                session.runTo(changeTime - 0.2);
                session.lateness = [&] { return late; };
                session.runTo(changeTime);
                scenario.halfASecondLater(session);
                auto before = session.line();
                for (double time = changeTime; time < scenarioSeconds; time += session.refreshTime) {
                    session.runTo(time);
                    CHECK(session.line() >= before - 1e-9);
                    before = session.line();
                }
                CHECK(before > 6);
            }
    }
}

TEST_CASE("blocks that come late or early neither push the line back nor make it jump")
{
    constexpr double seconds = 7;
    for (const int blockFrames : {32, 256, 2048})
        for (const double delay : {0.0, 0.1})
            for (const int seed : {1, 2}) {
                CAPTURE(blockFrames);
                CAPTURE(delay);
                CAPTURE(seed);
                juce::Random dice{seed};
                Session session{blockFrames, delay};
                session.lateness = [&] {
                    const auto isVeryLate =
                        dice.nextInt(static_cast<int>(sampleRate) / blockFrames) == 0; // About once a second.
                    return isVeryLate ? 0.06 : dice.nextDouble() * 0.006 - 0.003;
                };
                session.change(setTempo(Tempo{240}));
                session.loop();
                session.play(at(first, 0));
                session.runTo(delay + 0.05);

                constexpr double shortStep = stepSeconds / 2;
                double time = delay + 0.05, before = session.line(), rounds = 0;
                while (time < seconds) {
                    const auto passed = 0.003 + dice.nextDouble() * 0.025; // The screen is not regular either.
                    session.refreshTime = passed;
                    session.runTo(time += passed);
                    session.lineAt(time, at(first, 0));
                    auto now = session.line() + rounds;
                    if (now < before - stepCount / 2) {
                        rounds += stepCount;
                        now += stepCount;
                    }
                    CHECK(now >= before);
                    CHECK((now - before) * shortStep <= 2 * passed + 0.0001);
                    if (time > 2)
                        CHECK(std::abs(now * shortStep - (time - delay)) < 0.075); // A late block, with no delay.
                    before = now;
                }
                CHECK(rounds >= 2 * stepCount);
            }
}

TEST_CASE("the line stops soon when no more sound is made, and goes on without a jump when it is")
{
    for (const double delay : {0.0, 0.2}) {
        CAPTURE(delay);
        Session session{240, delay};
        session.change(setTempo(Tempo{40})); // Steps of 0.375 seconds.
        session.play(at(first, 0));
        session.runTo(1);
        session.deviceRuns = false;
        session.runTo(1 + delay + 0.15);
        const auto stoppedAt = session.line();
        CHECK(stoppedAt >= 1 / 0.375 - 0.05);
        CHECK(stoppedAt <= 1.1 / 0.375 + 0.05);
        session.runTo(4);
        CHECK(session.line() == stoppedAt);

        session.deviceRuns = true;
        auto before = stoppedAt;
        for (double time = 4; time < 6; time += session.refreshTime) {
            session.runTo(time);
            CHECK(session.line() >= before);
            CHECK(session.line() - before <= 2.1 * session.refreshTime / 0.375);
            before = session.line();
        }
        CHECK(before == doctest::Approx((3 - delay) / 0.375).epsilon(0.01));
    }
}

TEST_CASE("another device with another delay does not make the line jump or go back")
{
    Session session{256, 0.25};
    session.play(at(first, 0));
    session.runTo(1);
    auto before = session.line();
    const auto runWithoutJumps = [&](double from, double until) {
        for (double time = from; time < until; time += session.refreshTime) {
            session.runTo(time);
            CHECK(session.line() >= before);
            CHECK((session.line() - before) * stepSeconds <= 2.1 * session.refreshTime);
            before = session.line();
        }
        CHECK(before * stepSeconds == doctest::Approx(until - session.delay).epsilon(0.02));
    };
    session.delay = 0.01;
    runWithoutJumps(1, 2);
    session.delay = 0.25;
    runWithoutJumps(2, 3);
}

TEST_CASE("when two patterns of one step take turns, the line enters each at its left edge")
{
    // In seconds, 1024 frames at 48,000 and at 44,100 Hz, 512 at 8,000 or 1024 at 16,000 Hz, and 4096 at 44,100 Hz.
    for (const double block : {0.0013, 0.0213, 0.0232, 0.064, 0.0929})
        for (const int buffersOfDelay : {0, 1, 2})
            for (const int tempo : {120, 160, 280})
                for (const double unevenness : {0.0, 0.003}) {
                    if (block > 60.0 / tempo / 4) // Then the grid misses some of the steps.
                        continue;
                    CAPTURE(block);
                    CAPTURE(buffersOfDelay);
                    CAPTURE(tempo);
                    CAPTURE(unevenness);
                    juce::Random dice{1};
                    Session session{juce::roundToInt(block * sampleRate), buffersOfDelay * block};
                    session.lateness = [&] { return (2 * dice.nextDouble() - 1) * unevenness; };
                    session.change(setTempo(Tempo{tempo}));
                    session.change(setSlot(first, {1, 1}, PatternBreak{}));
                    session.change(setSlot(second, {1, 1}, PatternBreak{}));
                    session.play(at(first, 0));
                    session.runTo(session.delay + 0.05);
                    const auto placeOnGrid = [&] { return session.heard.heard().position.place; };
                    auto shown = placeOnGrid();
                    auto before = session.line();
                    // A sound device always has a delay, so the line knows of a step before the grid gets to it.
                    if (buffersOfDelay > 0)
                        session.gridChanged = [&] { CHECK((session.line() < 0.8 || shown == placeOnGrid())); };
                    int entered = 0;
                    for (double time = session.delay + 0.05; time < session.delay + 3; time += session.refreshTime) {
                        session.runTo(time);
                        CAPTURE(time);
                        const auto hasEntered = placeOnGrid() != std::exchange(shown, placeOnGrid());
                        if (hasEntered)
                            CHECK(session.line() < 0.8); // The grid can be up to two refreshes late.
                        else
                            CHECK(session.line() >= before);
                        entered += hasEntered ? 1 : 0;
                        before = session.line();
                    }
                    CHECK(entered >= 20);
                }
}

TEST_CASE("the line does not hop when the place that plays is moved or deleted, also with large blocks")
{
    const std::vector<std::vector<std::function<void(Session&)>>> edits{
        {[](Session& s) { s.change(moveInOrder(0, 1)); }},
        {[](Session& s) { s.change(moveInOrder(0, 1)); }, [](Session& s) { s.undo(); }},
        {[](Session& s) { s.change(removeFromOrder(0)); }},
        {[](Session& s) { s.change(removeFromOrder(0)); }, [](Session& s) { s.undo(); }},
    };
    for (std::size_t scenario = 0; scenario < edits.size(); ++scenario)
        for (const int blockFrames : {32, 256, 2048, 4096})
            for (const double delay : {0.0, 0.17}) {
                CAPTURE(scenario);
                CAPTURE(blockFrames);
                CAPTURE(delay);
                Session session{blockFrames, delay};
                session.play(at(first, 0));
                session.runTo(0.5);
                auto before = session.line();
                auto time = 0.5;
                const auto runWithoutHops = [&](double until) {
                    for (; time < until; time += session.refreshTime) {
                        session.runTo(time);
                        CAPTURE(time);
                        CHECK(session.line() >= before);
                        CHECK((session.line() - before) * stepSeconds <= 1.1 * session.refreshTime);
                        before = session.line();
                    }
                };
                for (const auto& edit : edits[scenario]) {
                    edit(session);
                    runWithoutHops(time + 0.3);
                }
                runWithoutHops(1.5);
            }
}

TEST_CASE("the line and the grid change patterns together, although the heard step comes from whole blocks")
{
    constexpr int playedSteps = 4;
    for (const int blockFrames : {32, 256, 4096})
        for (const double delay : {0.0, 0.02, 0.3}) {
            CAPTURE(blockFrames);
            CAPTURE(delay);
            Session session{blockFrames, delay};
            session.refreshTime = 0.011;
            session.change(setSlot(first, {1, playedSteps}, PatternBreak{}));
            session.play(at(first, 0));
            const auto change = playedSteps * stepSeconds + delay;
            for (double time = delay + 0.03; time < delay + 1; time += session.refreshTime) {
                session.runTo(time);
                const auto shown = session.heard.heard().position.place;
                const auto really = (time - change) / stepSeconds; // Steps since the second pattern began.
                CAPTURE(time);
                CAPTURE(really);
                if (shown == first)
                    CHECK(session.line() <= playedSteps);
                if (shown == first && really > 0.1)
                    CHECK(session.line() == playedSteps); // The right edge of the last step.
                if (shown == second && really < 0)
                    CHECK(session.line() == 0); // The left edge of the first step.
                if (shown == second && really > 0.1)
                    CHECK(std::abs(session.line() - really) < 0.1);
            }
        }
}

TEST_CASE("when a pattern comes back after a short one, the line does not show the end of its last round")
{
    for (const int blockFrames : {32, 256, 2048}) // The last is as long as 4096 at 48,000 Hz.
        for (const double delay : {0.0, 0.17, 0.5}) {
            CAPTURE(blockFrames);
            CAPTURE(delay);
            Session session{blockFrames, delay};
            session.refreshTime = 0.011;
            session.change(setSlot(first, {1, 4}, PatternBreak{}));
            session.change(setSlot(second, {1, 1}, PatternBreak{}));
            session.play(at(first, 0));
            std::optional<int> shown = first;
            auto before = 0.0;
            int rounds = 0;
            for (double time = delay + 0.1; time < delay + 4; time += session.refreshTime) {
                session.runTo(time);
                CAPTURE(time);
                const auto now = session.heard.heard().position.place;
                if (now == std::exchange(shown, now))
                    CHECK(session.line() >= before);
                else if (now == first)
                    ++rounds;
                before = session.line();
            }
            CHECK(rounds >= 5);
        }
}

TEST_CASE("after a new Play in the same pattern, the line does not come back to the old place")
{
    for (const int blockFrames : {32, 256, 4096})
        for (const double delay : {0.0, 0.2}) {
            CAPTURE(blockFrames);
            CAPTURE(delay);
            Session session{blockFrames, delay};
            session.play(at(first, 0));
            session.runTo(1);
            session.play(at(first, 0));
            const auto newRun = session.engine.commandsSent();
            int refreshes = 0;
            for (double time = 1; time < 1.7; time += session.refreshTime) {
                session.runTo(time);
                if (session.heard.heard().command < newRun)
                    continue;
                ++refreshes;
                CHECK(session.line() < (time - delay - 1) / stepSeconds + 0.1);
            }
            CHECK(refreshes > 20);
        }
}

TEST_CASE("the line is right again soon after the screen was away for a long time")
{
    Session session{4096, 0.02};
    session.change(setTempo(Tempo{280}));
    session.loop();
    session.play(at(first, 0));
    session.runTo(1);
    session.refreshTime = 60;
    session.runTo(62);
    session.refreshTime = 1.0 / 60;
    session.runTo(62.5);
    const auto steps = std::fmod((62.5 - session.delay) * 280 * 4 / 60, stepCount);
    CHECK(session.lineAt(62.5, at(first, 0)) == doctest::Approx(steps).epsilon(0.02));
}

TEST_CASE("the step that is heard is as far as the line, and as long as it is at the speed of now")
{
    Session session{240, 0.011};
    CHECK(session.step().seconds == 0); // Nothing is known yet.
    session.play(at(first, 0));
    double time = 0.05;
    const auto hear = [&](double until, double evenLength, double oddLength) {
        for (; time < until; time += session.refreshTime) {
            session.runTo(time);
            CAPTURE(time);
            const auto step = session.step();
            CHECK(step.number + step.over == session.line());
            CHECK(step.seconds == doctest::Approx(step.number % 2 == 0 ? evenLength : oddLength).epsilon(0.001));
        }
    };
    hear(0.55, stepSeconds, stepSeconds);
    session.change(setTempo(Tempo{60})); // In the middle of a step.
    session.runTo(time = 0.6);
    hear(1.1, 0.25, 0.25);
    session.change(setTempo(Tempo{120}));
    session.change(setShuffle(Shuffle{40}));
    session.runTo(time = 1.5);
    hear(3, 1.2 * stepSeconds, 0.8 * stepSeconds);
}
