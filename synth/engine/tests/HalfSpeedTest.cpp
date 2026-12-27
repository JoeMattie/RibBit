// Half speed. A song at half speed must be the same, to the sample, as one whose tempo is half as high.

#include "synth/engine/LiveEngine.h"
#include "synth/instruments/ControlTable.h"
#include "tests/support/AllocationCount.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <functional>
#include <memory>
#include <random>
#include <string>
#include <vector>

using namespace iconsequence;

namespace {

constexpr double sampleRate = 48000;
constexpr int framesInStep = 6000; // At 120 beats per minute.

using Dice = std::mt19937;

int pick(Dice& dice, int count)
{
    return static_cast<int>(dice() % static_cast<unsigned>(count));
}

/// Every control has a random value, so also those that count in steps: Glide, Length, Roll and the speed of the LFO.
Instrument randomInstrument(Dice& dice)
{
    Instrument instrument{.name = "Random", .controls = {}};
    for (const ControlInfo& info : controlTable())
        instrument.controls[std::string(info.id)] = toStore(info, valueAt(info, pick(dice, 101) / 100.0));
    return instrument;
}

Note randomNote(Dice& dice)
{
    return {Pitch{36 + pick(dice, 40)}, InstrumentNumber{1 + pick(dice, 4)}, Velocity{1 + pick(dice, 127)},
        pick(dice, 3) == 0};
}

/// Two columns with notes, glides, stops and a break, and a delay that every track sends to.
Song randomSong(Dice& dice)
{
    Song song = makeNewSong();
    song.tempo = Tempo{80 + 2 * pick(dice, 101)}; // Half of it is a tempo too.
    song.shuffle = Shuffle{pick(dice, 101)};
    song.instruments.clear();
    for (int number = 0; number < 4; ++number)
        song.instruments.push_back(randomInstrument(dice));
    song.patterns.push_back({.id = PatternId{5}});
    song.order.push_back(Column::with(PatternId{5}));
    for (Pattern& pattern : song.patterns)
        for (int track = 0; track < tracksInPattern; ++track)
            for (int step = 0; step < stepCount; ++step)
                if (const int kind = pick(dice, 8); kind < 2)
                    pattern.at({track, step}) = kind == 0 ? Slot{Stop{}} : Slot{randomNote(dice)};
    song.patterns.back().at({0, 20}) = PatternBreak{};
    song.effects[0] = Delay{.left = EchoSteps{1 + pick(dice, EchoSteps::highest)},
        .right = EchoSteps{1 + pick(dice, EchoSteps::highest)},
        .repeats = Repeats{pick(dice, Repeats::highest + 1)}};
    for (int track = 0; track < trackCount; ++track)
        song.tracks[static_cast<std::size_t>(track)].sends[0] = Volume{pick(dice, 101)};
    return song;
}

Song atHalfTheTempo(Song song)
{
    song.tempo = Tempo{song.tempo.value() / 2};
    return song;
}

struct Rig {
    explicit Rig(const Song& song)
    {
        engine.prepare(sampleRate, 480);
        send(song);
    }

    void send(const Song& song) { engine.setSong(std::make_shared<const Song>(song)); }

    std::vector<float> hear(int frames)
    {
        std::vector<float> left(static_cast<std::size_t>(frames)), right(left.size());
        engine.process(left.data(), right.data(), frames);
        left.insert(left.end(), right.begin(), right.end());
        return left;
    }

    /// Where the playhead is and how fast it goes on, for every step and every change in one.
    std::vector<StepCrossing> crossings()
    {
        std::vector<StepCrossing> all;
        while (const auto crossing = engine.nextStepCrossing())
            all.push_back(*crossing);
        return all;
    }

    LiveEngine engine;
};

bool areSameWay(const StepCrossing& one, const StepCrossing& other)
{
    return one.position == other.position && one.from == other.from && one.start == other.start
        && one.end == other.end;
}

/// Something that somebody does while the song plays.
std::function<void(LiveEngine&)> randomAction(Dice& dice)
{
    const int track = pick(dice, trackCount), other = pick(dice, trackCount), step = pick(dice, stepCount);
    const PlayPosition place{pick(dice, 2), step};
    const Note note = randomNote(dice);
    const bool isLooping = pick(dice, 2) == 0;
    switch (pick(dice, 12)) {
    case 0: return [=](LiveEngine& engine) { engine.play(place); };
    case 1: return [=](LiveEngine& engine) { engine.jumpTo(place); };
    case 2: return [=](LiveEngine& engine) { engine.jumpToPlace(*place.place); };
    case 3: return [=](LiveEngine& engine) { engine.setOptions({.loopPattern = isLooping}); };
    case 4: return [=](LiveEngine& engine) { engine.keyDown(track, note); };
    case 5: return [=](LiveEngine& engine) { engine.keyUp(other); };
    case 6: return [=](LiveEngine& engine) { engine.previewDown(track, note); };
    case 7: return [=](LiveEngine& engine) { engine.previewUp(other); };
    case 8: return [=](LiveEngine& engine) { engine.stop(); };
    case 9: return [=](LiveEngine& engine) { engine.soundSlot(*place.place, {track, step}); };
    default: return [](LiveEngine&) {};
    }
}

} // namespace

TEST_CASE("half speed sounds exactly like half the tempo, also when it is switched again and again")
{
    for (unsigned seed = 1; seed <= 12; ++seed) {
        CAPTURE(seed);
        Dice dice(seed);
        const Song song = randomSong(dice);
        const Song slowSong = atHalfTheTempo(song);
        Rig halfSpeed(song), halfTempo(song);
        float loudest = 0;
        bool isSame = true, isSlow = false;
        for (Rig* rig : {&halfSpeed, &halfTempo})
            rig->engine.play(startOfSong(song));
        for (int block = 0; block < 400; ++block) {
            if (pick(dice, 6) == 0) {
                isSlow = !isSlow;
                halfSpeed.engine.setHalfSpeed(isSlow);
                halfTempo.send(isSlow ? slowSong : song);
            }
            const auto act = randomAction(dice);
            act(halfSpeed.engine);
            act(halfTempo.engine);
            const int frames = 1 + pick(dice, 2400);
            const auto sound = halfSpeed.hear(frames);
            isSame = isSame && sound == halfTempo.hear(frames)
                && std::ranges::equal(halfSpeed.crossings(), halfTempo.crossings(), areSameWay);
            loudest = std::max(loudest, std::ranges::max(sound));
        }
        CHECK(isSame);
        CHECK(loudest > 0.01f);
    }
}

TEST_CASE("half speed leaves times alone that are set in seconds, and the pitch")
{
    Song song = makeNewSong();
    song.instruments.resize(1);
    song.instruments[0].controls = {
        {"attack", 30.0}, {"decay", 90.0}, {"sustain", 40.0}, {"lfo_amount", 60.0}, {"length_ms", 120.0}};
    song.patterns[0].at({0, 0}) = Note{};
    Rig fast(song), slow(song);
    slow.engine.setHalfSpeed(true);
    for (Rig* rig : {&fast, &slow})
        rig->engine.play({0, 0});
    const auto sound = fast.hear(8 * framesInStep);
    CHECK(sound == slow.hear(8 * framesInStep));
    CHECK(std::ranges::max(sound) > 0.01f);
}

TEST_CASE("while the song is stopped, a step that sounds for one beat sounds twice as long at half speed")
{
    Song song = makeNewSong();
    song.patterns[0].at({0, 9}) = Note{};
    Rig rig(song);
    rig.engine.setHalfSpeed(true);
    rig.engine.soundSlot(0, {0, 9});
    rig.hear(7 * framesInStep);
    CHECK(std::ranges::max(rig.hear(framesInStep)) > 0.01f);
    rig.hear(framesInStep); // The fade-out.
    CHECK(std::ranges::max(rig.hear(framesInStep)) == 0.0f);
}

TEST_CASE("half speed goes on after a change of sample rate")
{
    Rig rig(makeNewSong());
    rig.engine.setHalfSpeed(true);
    rig.engine.play({0, 0});
    rig.hear(480);
    rig.crossings();
    rig.engine.prepare(44100, 480);
    rig.hear(480);
    const auto crossings = rig.crossings();
    REQUIRE(crossings.size() == 1);
    CHECK(crossings[0].end - crossings[0].start == doctest::Approx(0.25));
}

TEST_CASE("half speed asks for no memory on the sound thread")
{
    Dice dice(1);
    const Song song = randomSong(dice);
    LiveEngine engine;
    engine.prepare(sampleRate, 480);
    engine.setSong(std::make_shared<const Song>(song));
    engine.play({0, 0});
    std::vector<float> left(4800), right(4800);
    std::size_t allocations = 0;
    for (int block = 0; block < 200; ++block) {
        engine.setHalfSpeed(block % 2 == 0);
        const std::size_t before = allocationsOnThisThread();
        engine.process(left.data(), right.data(), 1 + block * 37 % 4800);
        allocations += allocationsOnThisThread() - before;
    }
    CHECK(allocations == 0);
}
