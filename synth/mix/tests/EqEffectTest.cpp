#include "synth/mix/EqEffect.h"
#include "synth/mix/Headroom.h"

#include "tests/support/AllocationCount.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <limits>
#include <numbers>
#include <random>
#include <span>
#include <vector>

using namespace iconsequence;

namespace {

using Type = EqBand::Type;
using Slope = EqBand::Slope;
using Part = EqBand::Part;
using Amounts = EqEffect::Amounts;

constexpr double sampleRate = 48000;
constexpr float full = 1;

constexpr std::array allTypes{Type::off, Type::bell, Type::lowPass, Type::highPass, Type::bandPass, Type::lowShelf,
    Type::highShelf};
constexpr std::array allSlopes{Slope::of12, Slope::of24, Slope::of36, Slope::of48};
constexpr std::array allParts{Part::stereo, Part::middle, Part::sides};

Amounts allTracks(float amount)
{
    Amounts amounts;
    amounts.fill({amount});
    return amounts;
}

HeardEqBand band(Type type, float hertz, float decibels, float q, Slope slope = Slope::of12)
{
    return {.type = type, .frequency = {hertz}, .gain = {decibels}, .q = {q}, .slope = slope};
}

HeardEqBand shelf(Type type, float hertz, float decibels, float q, float shift)
{
    HeardEqBand result = band(type, hertz, decibels, q);
    result.shift = {shift};
    return result;
}

HeardEq withBand(std::size_t number, const HeardEqBand& wanted, HeardEq eq = asHeard(Eq{}))
{
    eq.bands[number] = wanted;
    return eq;
}

/// Sixteen tracks that stay when a block is over.
class Tracks {
public:
    explicit Tracks(double seconds, double rate = sampleRate)
        : frames(static_cast<int>(std::lround(seconds * rate))), buffers(frames)
    {
    }

    TrackBlocks blocks() { return buffers.blocks(frames); }
    std::span<float> left(std::size_t track) { return blocks()[track].left; }

    TrackBlocks part(int start, int count)
    {
        TrackBlocks result = blocks();
        for (StereoBlock& block : result)
            block = block.part(start, count);
        return result;
    }

    std::vector<float> all()
    {
        std::vector<float> result;
        for (const StereoBlock& block : blocks())
            for (const std::span<float> side : {block.left, block.right})
                result.insert(result.end(), side.begin(), side.end());
        return result;
    }

    const int frames;

private:
    TrackBuffers buffers;
};

/// Each side of each track has a noise of its own, between -0.5 and 0.5.
void fillWithNoise(Tracks& tracks)
{
    std::mt19937 dice(1);
    for (const StereoBlock& block : tracks.blocks())
        for (const std::span<float> side : {block.left, block.right})
            for (float& sample : side)
                sample = static_cast<float>(dice() % 2001) / 2000 - 0.5f;
}

void fillWithTone(const StereoBlock& track, double hertz, double rate = sampleRate, double level = 1)
{
    for (std::size_t frame = 0; frame < track.left.size(); ++frame)
        track.left[frame] = track.right[frame]
            = static_cast<float>(level * std::sin(2 * std::numbers::pi * hertz * static_cast<double>(frame) / rate));
}

/// Lets everything through in blocks. `follow` gets the first frame of each.
void run(EqEffect& effect, Tracks& tracks, const std::function<void(int)>& follow, int block = 480)
{
    for (int done = 0; done < tracks.frames; done += block) {
        follow(done);
        effect.letThrough(tracks.part(done, std::min(block, tracks.frames - done)));
    }
}

void run(EqEffect& effect, Tracks& tracks, const HeardEq& eq, const Amounts& amounts = allTracks(full))
{
    run(effect, tracks, [&](int) { effect.follow(eq, amounts); });
}

float loudest(std::span<const float> sound)
{
    float most = 0;
    for (const float sample : sound)
        most = std::max(most, std::abs(sample));
    return most;
}

/// A tone that reaches 1 has 0 dB.
double level(std::span<const float> sound)
{
    double sum = 0;
    for (const float sample : sound)
        sum += static_cast<double>(sample) * sample;
    return 10 * std::log10(2 * sum / static_cast<double>(sound.size()) + 1e-30);
}

/// How loud what lies above 4 kHz is.
double levelOfHighs(Tracks& tracks)
{
    const HeardEq onlyHighs = withBand(0, band(Type::highPass, 4000, 0, 0.7f));
    for (int time = 0; time < 4; ++time) {
        EqEffect cut(sampleRate);
        run(cut, tracks, onlyHighs);
    }
    return level(tracks.left(0).subspan(4800));
}

} // namespace

TEST_CASE("with all bands at 0 dB, every sample stays as it is")
{
    EqEffect effect(sampleRate);
    Tracks tracks(0.5);
    fillWithNoise(tracks);
    const std::vector<float> before = tracks.all();
    SUBCASE("as in a new EQ") { run(effect, tracks, asHeard(Eq{})); }
    SUBCASE("because a band is off, whatever its settings are")
    {
        run(effect, tracks, [&](int frame) {
            const float hertz = 100 + static_cast<float>(frame) / 10;
            HeardEq eq = withBand(1, band(Type::off, hertz, 18, 10));
            effect.follow(withBand(3, band(Type::off, 300, hertz / 1000 - 12, 1), eq), allTracks(full));
        });
    }
    SUBCASE("while the bands move about")
    {
        run(effect, tracks, [&](int frame) {
            const float hertz = 100 + static_cast<float>(frame) / 10;
            effect.follow(withBand(1, band(Type::bell, hertz, 0, 1 + hertz / 1000)), allTracks(full));
        });
    }
    CHECK(tracks.all() == before);
    CHECK(effect.isSilent());
}

TEST_CASE("a track that does not go through the EQ keeps its exact samples")
{
    EqEffect effect(sampleRate);
    Tracks tracks(0.2), before(0.2);
    fillWithNoise(tracks);
    fillWithNoise(before);
    const HeardEq eq = withBand(2, band(Type::bell, 1000, 12, 1));
    Amounts amounts{};
    SUBCASE("because its amount is 0")
    {
        amounts[4] = {full};
        run(effect, tracks, eq, amounts);
        CHECK_FALSE(std::ranges::equal(tracks.left(4), before.left(4)));
    }
    SUBCASE("because the EQ is gone") { run(effect, tracks, [&](int) { effect.leave(); }); }
    CHECK(std::ranges::equal(tracks.left(3), before.left(3)));
    CHECK(std::ranges::equal(tracks.left(5), before.left(5)));
}

TEST_CASE("every tone gets exactly as loud as the curve says")
{
    HeardEq everything = withBand(0, band(Type::highPass, 60, 0, 1.5f));
    everything.bands[1] = band(Type::bell, 250, -7.5f, 3);
    everything.bands[2] = band(Type::bell, 1100, 18, 10);
    everything.bands[3] = band(Type::bell, 5000, -18, 0.3f);
    everything.bands[4] = band(Type::highShelf, 12000, 9, 0.7f);
    HeardEq inTheMiddle = withBand(1, band(Type::highPass, 90, 0, 0.7f));
    inTheMiddle.bands[2] = band(Type::highShelf, 3000, -9, 2);
    inTheMiddle.bands[3] = band(Type::off, 1000, 18, 1);
    const std::array eqs{everything, inTheMiddle, withBand(0, band(Type::lowShelf, 90, 12, 0.7f)),
        withBand(4, band(Type::lowPass, 7000, 0, 0.7f)), withBand(2, band(Type::bell, 16000, 12, 2)),
        withBand(3, band(Type::bandPass, 900, 0, 0.4f)), withBand(1, band(Type::bandPass, 1100, 0, 6)),
        withBand(2, band(Type::highPass, 100, 0, 0.7f, Slope::of48)),
        withBand(1, band(Type::lowPass, 9000, 0, 2, Slope::of36)),
        withBand(4, band(Type::bandPass, 900, 0, 0.4f, Slope::of24)),
        withBand(0, band(Type::bandPass, 1100, 0, 0.3f, Slope::of48)),
        withBand(3, shelf(Type::lowShelf, 700, 12, 0.7f, 1)), withBand(0, shelf(Type::highShelf, 1100, 9, 2, -0.6f)),
        withBand(4, shelf(Type::highShelf, 5000, -18, 1, 1))};
    const std::array tones{40.0, 60.0, 110.0, 250.0, 700.0, 1100.0, 1300.0, 3000.0, 5000.0, 9000.0, 14000.0, 17000.0};
    for (const double rate : {44100.0, 48000.0, 96000.0})
        for (std::size_t number = 0; number < eqs.size(); ++number) {
            EqEffect effect(rate);
            Tracks tracks(0.6, rate);
            for (std::size_t track = 0; track < tones.size(); ++track)
                fillWithTone(tracks.blocks()[track], tones[track], rate);
            run(effect, tracks, eqs[number]);
            for (std::size_t track = 0; track < tones.size(); ++track) {
                CAPTURE(rate);
                CAPTURE(number);
                CAPTURE(tones[track]);
                const auto lastTenth = tracks.left(track).last(static_cast<std::size_t>(rate / 10));
                const double wanted = EqResponse(eqs[number], rate).gainAt(tones[track]);
                if (wanted > -65)
                    CHECK(std::abs(level(lastTenth) - wanted) < 0.05);
                else
                    CHECK(level(lastTenth) < -64);
            }
        }
}

TEST_CASE("each track goes through by its own amount, and that part is no longer heard as it was")
{
    const HeardEq eq = withBand(2, band(Type::bell, 1000, 12, 1));
    Tracks dry(0.2), wet(0.2), mixed(0.2);
    for (Tracks* tracks : {&dry, &wet, &mixed})
        fillWithNoise(*tracks);
    EqEffect all(sampleRate), some(sampleRate);
    run(all, wet, eq);
    Amounts amounts{};
    amounts[1] = {0.25f};
    amounts[15] = {full};
    run(some, mixed, eq, amounts);
    float furthest = 0;
    for (std::size_t track = 0; track < amounts.size(); ++track)
        for (std::size_t frame = 0; frame < dry.left(0).size(); ++frame) {
            const float before = dry.left(track)[frame], after = wet.left(track)[frame];
            const float expected = before + amounts[track].now * (after - before);
            furthest = std::max(furthest, std::abs(mixed.left(track)[frame] - expected));
        }
    CHECK(furthest < 0.00001f);
}

TEST_CASE("the screen gets all tracks together, each by its amount, and that changes nothing of what is heard")
{
    HeardEq eq = asHeard(Eq{});
    SUBCASE("through a band") { eq = withBand(2, band(Type::bell, 1000, 12, 1)); }
    SUBCASE("with all bands at 0 dB") {}
    constexpr int frames = 4000; // Not a whole number of steps, and no more than can be copied.
    constexpr double seconds = frames / sampleRate;
    Tracks all(seconds), unwatched(seconds), watched(seconds);
    for (Tracks* tracks : {&all, &unwatched, &watched})
        fillWithNoise(*tracks);
    Amounts amounts{};
    amounts[1] = {0.25f};
    amounts[15] = {full};
    EqEffect first(sampleRate), second(sampleRate), third(sampleRate);
    run(first, all, eq);
    run(second, unwatched, eq, amounts);
    WatchedSound screen;
    for (int done = 0; done < frames; done += 250) {
        third.follow(eq, amounts);
        third.letThrough(watched.part(done, 250), &screen);
    }
    CHECK(watched.all() == unwatched.all());

    CHECK(screen.framesHeard() == frames);
    std::vector<float> left(frames), right(left);
    screen.copyNewest({left, right});
    float furthest = 0;
    const TrackBlocks wet = all.blocks();
    for (std::size_t frame = 0; frame < left.size(); ++frame)
        furthest = std::max({furthest,
            std::abs(left[frame] - 0.25f * wet[1].left[frame] - wet[15].left[frame]),
            std::abs(right[frame] - 0.25f * wet[1].right[frame] - wet[15].right[frame])});
    CHECK(furthest < 0.00001f);
    CHECK(loudest(left) > 0.3f);
}

TEST_CASE("the screen gets nothing from an EQ that no track goes through")
{
    EqEffect effect(sampleRate);
    Tracks tracks(0.1);
    fillWithNoise(tracks);
    WatchedSound screen;
    effect.follow(withBand(2, band(Type::bell, 1000, 12, 1)), {});
    effect.letThrough(tracks.blocks(), &screen);
    CHECK(screen.framesHeard() == 0);
}

TEST_CASE("nothing clicks while a hand throws a band about")
{
    std::mt19937 dice(7);
    const auto from = [&](double lowest, double highest) {
        return static_cast<float>(lowest * std::pow(highest / lowest, static_cast<double>(dice() % 1001) / 1000));
    };
    std::function<HeardEq()> somewhere;
    SUBCASE("in frequency")
    {
        somewhere = [&] { return withBand(1, band(Type::bell, from(60, 1200), 12, 1)); };
    }
    SUBCASE("in gain and Q")
    {
        somewhere = [&] {
            const float decibels = static_cast<float>(dice() % 73) / 2 - 18;
            const float q = from(0.5, 4); // Not in the call, where each compiler has an order of its own.
            return withBand(1, band(Type::bell, 110, decibels, q));
        };
    }
    SUBCASE("in shift")
    {
        somewhere = [&] {
            const float shift = static_cast<float>(dice() % 201) / 100 - 1;
            return withBand(1, shelf(Type::lowShelf, 150, 12, 1, shift));
        };
    }
    SUBCASE("in type and slope")
    {
        somewhere = [&] {
            const std::size_t number = dice() % 5;
            const Type type = allTypes[dice() % allTypes.size()];
            const float hertz = from(110, 440);
            return withBand(number, band(type, hertz, 9, 1, allSlopes[dice() % 4]));
        };
    }
    EqEffect effect(sampleRate);
    Tracks tracks(2);
    fillWithTone(tracks.blocks()[0], 110, sampleRate, 0.25);
    run(effect, tracks, [&](int) { effect.follow(somewhere(), allTracks(full)); });
    const double loudness = level(tracks.left(0));
    CHECK(loudness > -30);
    CHECK(levelOfHighs(tracks) < loudness - 75);
}

TEST_CASE("nothing clicks when an amount changes, or when the EQ is put in or taken out")
{
    const HeardEq eq = withBand(1, band(Type::bell, 110, 12, 1));
    std::function<void(EqEffect&, bool)> change;
    SUBCASE("the amount")
    {
        change = [&](EqEffect& effect, bool isAfter) { effect.follow(eq, allTracks(isAfter ? 0.2f : full)); };
    }
    SUBCASE("put in")
    {
        change = [&](EqEffect& effect, bool isAfter) {
            if (isAfter)
                effect.follow(eq, allTracks(full));
            else
                effect.leave();
        };
    }
    SUBCASE("put in while its amount slides")
    {
        change = [&](EqEffect& effect, bool isAfter) {
            Amounts sliding;
            sliding.fill({.now = full, .slides = true});
            if (isAfter)
                effect.follow(eq, sliding);
            else
                effect.leave();
        };
    }
    SUBCASE("taken out")
    {
        change = [&](EqEffect& effect, bool isAfter) {
            if (isAfter)
                effect.leave();
            else
                effect.follow(eq, allTracks(full));
        };
    }
    for (const int when : {24000, 24120, 24240, 24360}) { // At different moments of the wave.
        EqEffect effect(sampleRate);
        Tracks tracks(1);
        fillWithTone(tracks.blocks()[0], 110, sampleRate, 0.25);
        run(effect, tracks, [&](int frame) { change(effect, frame >= when); }, 120);
        CHECK(levelOfHighs(tracks) < -75);
    }
}

TEST_CASE("a band that automation slides is there in time, and one that a hand moves takes a moment")
{
    const auto levelSoonAfter = [](bool slides) {
        EqEffect effect(sampleRate);
        Tracks tracks(0.12);
        fillWithTone(tracks.blocks()[0], 1000, sampleRate, 0.1);
        run(effect, tracks, [&](int frame) {
            HeardEqBand wanted = band(Type::bell, 1000, frame < 4800 ? 0.0f : 12.0f, 0.3f);
            wanted.gain.slides = slides;
            effect.follow(withBand(2, wanted), allTracks(full));
        });
        return level(tracks.left(0).subspan(4800 + 96, 192)) + 20; // From 2 to 6 ms later.
    };
    CHECK(levelSoonAfter(true) > 11);
    CHECK(levelSoonAfter(false) < 5);
}

TEST_CASE("a shift that automation slides is there in time")
{
    // Another gain on the tone. It is there within a few milliseconds, and a hand would take 20.
    const HeardEqBand hill = shelf(Type::lowShelf, 1000, 12, 0.7f, 1);
    const double there = EqResponse(withBand(2, hill), sampleRate).gainAt(700);
    const double before
        = EqResponse(withBand(2, shelf(Type::lowShelf, 1000, 12, 0.7f, -1)), sampleRate).gainAt(700);
    REQUIRE(there > before + 6);
    for (const bool slides : {true, false}) {
        CAPTURE(slides);
        EqEffect effect(sampleRate);
        Tracks tracks(0.15);
        fillWithTone(tracks.blocks()[0], 700, sampleRate, 0.1);
        run(effect, tracks, [&](int frame) {
            HeardEqBand wanted = hill;
            wanted.shift = {frame < 4800 ? -1.0f : 1.0f, slides};
            effect.follow(withBand(2, wanted), allTracks(full));
        });
        const double soonAfter = level(tracks.left(0).subspan(4800 + 144, 206)) + 20; // From 3 to 7 ms later.
        CHECK((soonAfter > there - 1) == slides);
        CHECK(std::abs(level(tracks.left(0).last(480)) + 20 - there) < 0.3);
    }
}

TEST_CASE("settings that change while no track goes through count at once")
{
    const HeardEq before = withBand(0, band(Type::highPass, 5000, 0, 5));
    const HeardEq after = withBand(2, band(Type::bell, 300, -12, 2));
    const auto soundAfter = [&](const HeardEq& start) {
        EqEffect effect(sampleRate);
        Tracks tracks(0.1);
        fillWithNoise(tracks);
        run(effect, tracks, [&](int frame) {
            effect.follow(frame < 474 ? start : after, frame < 948 ? Amounts{} : allTracks(full));
        }, 237);
        return tracks.all();
    };
    CHECK(soundAfter(before) == soundAfter(after));
}

TEST_CASE("it is silent some time after the last sound, and also after the longest ringing")
{
    EqEffect effect(sampleRate);
    CHECK(effect.isSilent());
    const auto secondsToRing = [&](const HeardEq& eq) {
        Tracks sound(1);
        fillWithNoise(sound);
        run(effect, sound, eq);
        CHECK_FALSE(effect.isSilent());
        double seconds = 0;
        while (!effect.isSilent() && seconds < 20) {
            Tracks nothing(0.02);
            run(effect, nothing, eq);
            seconds += 0.02;
        }
        Tracks nothing(0.1);
        run(effect, nothing, eq);
        CHECK(loudest(nothing.left(0)) == 0.0f);
        return seconds;
    };
    CHECK(secondsToRing(withBand(2, band(Type::bell, 1000, 6, 1))) < 0.1);
    CHECK(secondsToRing(withBand(1, band(Type::bell, 20, 18, 10))) < 7.5);
    CHECK(secondsToRing(withBand(3, band(Type::bandPass, 1000, 0, 1))) < 0.1);
    CHECK(secondsToRing(withBand(3, band(Type::bandPass, 20, 0, 10))) < 7.5);
}

TEST_CASE("a broken sample is soon gone, and no other track hears of it")
{
    float broken = 0;
    SUBCASE("not a number") { broken = std::numeric_limits<float>::quiet_NaN(); }
    SUBCASE("without end") { broken = -std::numeric_limits<float>::infinity(); }
    HeardEq eq = withBand(1, band(Type::bell, 110, 12, 1));
    eq.bands[0] = band(Type::highPass, 40, 0, 2);
    eq.bands[3] = band(Type::bandPass, 1000, 0, 0.3f);
    Tracks usual(0.1), hurt(0.1);
    for (Tracks* tracks : {&usual, &hurt})
        fillWithNoise(*tracks);
    hurt.left(3)[1000] = broken;
    EqEffect first(sampleRate), second(sampleRate);
    run(first, usual, eq);
    run(second, hurt, eq);
    CHECK(std::ranges::equal(hurt.left(2), usual.left(2)));
    CHECK(std::ranges::equal(hurt.blocks()[3].right, usual.blocks()[3].right));
    CHECK(loudest(hurt.left(3).subspan(1100)) < 10);
    CHECK(std::ranges::all_of(hurt.left(3).subspan(1100), [](float sample) { return std::isfinite(sample); }));
}

TEST_CASE("a setting outside its range counts as the nearest one in it")
{
    const auto soundOf = [](float hertz, float decibels, float q) {
        EqEffect effect(sampleRate);
        Tracks tracks(0.1);
        fillWithNoise(tracks);
        run(effect, tracks, withBand(1, band(Type::bell, hertz, decibels, q)));
        return tracks.all();
    };
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float infinite = std::numeric_limits<float>::infinity();
    CHECK(soundOf(0, 12, 1) == soundOf(20, 12, 1));
    CHECK(soundOf(infinite, 12, 1) == soundOf(20000, 12, 1));
    CHECK(soundOf(1000, 40, 1) == soundOf(1000, 18, 1));
    CHECK(soundOf(1000, -infinite, 1) == soundOf(1000, -18, 1));
    CHECK(soundOf(1000, 12, 0) == soundOf(1000, 12, 0.3f));
    CHECK(soundOf(1000, 12, 1000) == soundOf(1000, 12, 10));
    CHECK(soundOf(nan, nan, nan) == soundOf(20, -18, 0.3f));
    const auto soundOfShelf = [](float shift) {
        EqEffect effect(sampleRate);
        Tracks tracks(0.1);
        fillWithNoise(tracks);
        run(effect, tracks, withBand(1, shelf(Type::highShelf, 1000, 12, 1, shift)));
        return tracks.all();
    };
    CHECK(soundOfShelf(infinite) == soundOfShelf(1));
    CHECK(soundOfShelf(-3) == soundOfShelf(-1));
    CHECK(soundOfShelf(nan) == soundOfShelf(-1));
}

TEST_CASE("what starts anew sounds the same, whatever came before")
{
    const HeardEq eq = withBand(1, band(Type::bell, 110, 12, 1));
    const auto soundAfter = [&](int framesOfNothing) {
        EqEffect effect(sampleRate);
        effect.follow(eq, allTracks(full));
        Tracks nothing(framesOfNothing / sampleRate), tracks(0.1);
        effect.letThrough(nothing.blocks());
        effect.beginSteps();
        fillWithTone(tracks.blocks()[0], 1, sampleRate, 0.0001); // So quiet at first that it counts as silence.
        run(effect, tracks, eq);
        return tracks.all();
    };
    CHECK(soundAfter(7) == soundAfter(0));
}

TEST_CASE("after a change of type, slope and shift, an EQ sounds exactly like one that always had it")
{
    std::mt19937 dice(5);
    for (const Type first : allTypes)
        for (const Type second : allTypes) {
            CAPTURE(static_cast<int>(first));
            CAPTURE(static_cast<int>(second));
            const float hertz = 100 + static_cast<float>(dice() % 5000);
            const float decibels = static_cast<float>(dice() % 37) - 18;
            const std::size_t number = dice() % 5;
            const Slope firstSlope = allSlopes[dice() % 4], secondSlope = allSlopes[dice() % 4];
            HeardEq before = withBand(number, band(first, hertz, decibels, 1, firstSlope));
            HeardEq after = withBand(number, band(second, hertz, decibels, 1, secondSlope));
            before.bands[number].shift = {static_cast<float>(dice() % 3) - 1};
            after.bands[number].shift = {static_cast<float>(dice() % 3) - 1};
            EqEffect changed(sampleRate), usual(sampleRate);
            Tracks nothing(0.05), one(0.02), other(0.02);
            changed.follow(before, allTracks(full));
            changed.letThrough(nothing.part(0, 480));
            run(changed, nothing, after);
            fillWithNoise(one);
            fillWithNoise(other);
            run(changed, one, after);
            run(usual, other, after);
            CHECK(one.all() == other.all());
        }
}

TEST_CASE("a change of type under a tone does not click and ends on the new filter, also when it changes again")
{
    constexpr int start = 12000, soon = start + 240; // Before the first change is over.
    const auto withType = [](Type type) { return withBand(3, band(type, 110, 9, 1)); };
    for (std::size_t last = 0; last < allTypes.size(); ++last) {
        EqEffect usual(sampleRate);
        Tracks other(0.6);
        fillWithTone(other.blocks()[0], 110, sampleRate, 0.25);
        run(usual, other, withType(allTypes[last]));
        for (std::size_t first = 0; first < allTypes.size(); ++first) {
            const Type between = allTypes[(first + last + 1) % allTypes.size()];
            CAPTURE(first);
            CAPTURE(static_cast<int>(between));
            CAPTURE(last);
            EqEffect changed(sampleRate);
            Tracks one(0.6);
            fillWithTone(one.blocks()[0], 110, sampleRate, 0.25);
            run(changed, one, [&](int frame) {
                const Type type = frame < start ? allTypes[first] : frame < soon ? between : allTypes[last];
                changed.follow(withType(type), allTracks(full));
            }, 120);
            float furthest = 0;
            for (std::size_t frame = 24000; frame < 28800; ++frame)
                furthest = std::max(furthest, std::abs(one.left(0)[frame] - other.left(0)[frame]));
            CHECK(furthest < 0.0001f);
            CHECK(levelOfHighs(one) < -75);
        }
    }
}

TEST_CASE("a change of slope under a tone does not click and ends on the new filters")
{
    for (const Type type : {Type::lowPass, Type::highPass, Type::bandPass})
        for (const Slope last : allSlopes) {
            const auto withSlope = [&](Slope slope) { return withBand(3, band(type, 110, 9, 1, slope)); };
            EqEffect usual(sampleRate);
            Tracks other(0.6);
            fillWithTone(other.blocks()[0], 110, sampleRate, 0.25);
            run(usual, other, withSlope(last));
            for (const Slope first : allSlopes) {
                CAPTURE(static_cast<int>(type));
                CAPTURE(decibelsPerOctave(first));
                CAPTURE(decibelsPerOctave(last));
                EqEffect changed(sampleRate);
                Tracks one(0.6);
                fillWithTone(one.blocks()[0], 110, sampleRate, 0.25);
                run(changed, one, [&](int frame) {
                    changed.follow(withSlope(frame < 12000 ? first : last), allTracks(full));
                }, 120);
                float furthest = 0;
                for (std::size_t frame = 24000; frame < 28800; ++frame)
                    furthest = std::max(furthest, std::abs(one.left(0)[frame] - other.left(0)[frame]));
                CHECK(furthest < 0.0001f);
                CHECK(levelOfHighs(one) < -75);
            }
        }
}

TEST_CASE("a band that is off for a while comes back with its settings, and without what it heard before")
{
    const HeardEqBand narrow = band(Type::bell, 60, 12, 10);
    HeardEqBand off = narrow;
    off.type = Type::off;
    EqEffect effect(sampleRate), usual(sampleRate);
    Tracks tone(0.5);
    fillWithTone(tone.blocks()[0], 60);
    run(effect, tone, withBand(2, narrow));
    CHECK_FALSE(effect.isSilent());

    Tracks more(0.1);
    fillWithTone(more.blocks()[0], 60);
    const std::vector<float> asItWas = more.all();
    run(effect, more, withBand(2, off));
    CHECK(effect.isSilent());
    CHECK(std::ranges::equal(more.left(0).subspan(1000), std::span(asItWas).subspan(1000, 3800))); // It took 960.

    Tracks nothing(0.1), one(0.1), other(0.1);
    run(effect, nothing, withBand(2, narrow));
    CHECK(loudest(nothing.left(0)) == 0.0f);
    fillWithNoise(one);
    fillWithNoise(other);
    run(effect, one, withBand(2, narrow));
    run(usual, other, withBand(2, narrow));
    CHECK(one.all() == other.all());
}

TEST_CASE("a band that was off does not slide from where it stood")
{
    // It moves while it is off. With a slide from 200 Hz, the tone would be louder on the way.
    EqEffect effect(sampleRate);
    Tracks tracks(0.2);
    fillWithTone(tracks.blocks()[0], 1500, sampleRate, 0.1);
    run(effect, tracks, [&](int frame) {
        const Slope slope = frame < 4320 ? Slope::of12 : Slope::of48; // Which says nothing about these two types.
        const HeardEqBand off = band(Type::off, 200, 18, 10, slope), bell = band(Type::bell, 12000, 18, 10, slope);
        effect.follow(withBand(2, frame < 4800 ? off : bell), allTracks(full));
    });
    CHECK(loudest(tracks.left(0)) < 0.105f);
}

TEST_CASE("while Frequency and Q of a band slide at once, each moment is as loud as the curve says, also at 8 kHz")
{
    constexpr double seconds = 2;
    constexpr double tone = 700;
    for (const double rate : {8000.0, 48000.0}) {
        CAPTURE(rate);
        const auto eqAt = [&](double frame) {
            const double way = frame / (seconds * rate);
            const auto hertz = static_cast<float>(200 * std::pow(10.0, way));
            const auto q = static_cast<float>(0.5 * std::pow(16.0, way));
            HeardEqBand moving = band(Type::bell, hertz, 12, q);
            moving.frequency.slides = moving.q.slides = true;
            return withBand(2, moving);
        };
        EqEffect effect(rate);
        Tracks tracks(seconds, rate);
        fillWithTone(tracks.blocks()[0], tone, rate, 0.1);
        const int block = static_cast<int>(rate / 500);
        run(effect, tracks, [&](int frame) { effect.follow(eqAt(frame + block), allTracks(full)); }, block);
        const int window = static_cast<int>(rate / 50);
        for (int start = window; start + window <= tracks.frames; start += window) {
            CAPTURE(start);
            const auto part = tracks.left(0).subspan(static_cast<std::size_t>(start), static_cast<std::size_t>(window));
            const double louder = level(part) + 20;
            CHECK(std::abs(louder - EqResponse(eqAt(start + window / 2.0), rate).gainAt(tone)) < 1);
        }
    }
}

TEST_CASE("a band that moves gets where it was going, also when the steps begin anew on the way")
{
    const auto lastOf = [](bool startsAnew) {
        EqEffect effect(sampleRate);
        Tracks tracks(0.2);
        fillWithTone(tracks.blocks()[0], 1000, sampleRate, 0.1);
        run(effect, tracks, [&](int frame) {
            effect.follow(withBand(2, band(Type::bell, 1000, frame < 1000 ? 0.0f : 12.0f, 1)), allTracks(full));
            if (startsAnew)
                effect.beginSteps();
        }, 25);
        return level(tracks.left(0).last(4800));
    };
    CHECK(lastOf(true) == doctest::Approx(lastOf(false)).epsilon(0.001));
}

TEST_CASE("the end of a sound does not click, also when all bands lift the same tone")
{
    HeardEq eq = asHeard(Eq{});
    eq.bands.fill(band(Type::bell, 80, 18, 1));
    EqEffect effect(sampleRate);
    Tracks tracks(3);
    fillWithTone(tracks.blocks()[0], 80, sampleRate, 0.0001);
    tracks.blocks()[0].part(24000, tracks.frames - 24000).clear();
    run(effect, tracks, eq);
    CHECK(effect.isSilent());
    const std::span<const float> sound = tracks.left(0);
    std::size_t last = sound.size() - 1;
    while (sound[last] == 0)
        --last;
    CHECK(last > 30000);
    CHECK(std::abs(sound[last]) < 0.00001f); // -100 dB
}

TEST_CASE("a band that goes to 0 dB forgets what it heard")
{
    const auto at = [](float decibels) { return withBand(1, band(Type::bell, 60, decibels, 10)); };
    EqEffect effect(sampleRate);
    Tracks tone(0.5);
    fillWithTone(tone.blocks()[0], 60);
    run(effect, tone, at(12));
    CHECK_FALSE(effect.isSilent());
    Tracks more(0.1);
    fillWithTone(more.blocks()[0], 60);
    run(effect, more, at(0));
    CHECK(effect.isSilent());
    Tracks nothing(0.2);
    run(effect, nothing, at(12));
    CHECK(loudest(nothing.left(0)) == 0.0f);
}

TEST_CASE("nothing rings on in an EQ that all tracks have left")
{
    EqEffect effect(sampleRate);
    Tracks tracks(0.1), more(0.03);
    fillWithNoise(tracks);
    fillWithNoise(more);
    run(effect, tracks, withBand(1, band(Type::bell, 30, 18, 10)));
    run(effect, more, [&](int) { effect.leave(); });
    CHECK(effect.isSilent());
}

TEST_CASE("what rings can be turned down")
{
    std::array<float, trackCount> half{};
    half.fill(0.5f);
    const HeardEq eq = withBand(1, band(Type::bell, 60, 12, 10));
    EqEffect usual(sampleRate);
    Tracks tone(0.5);
    fillWithTone(tone.blocks()[0], 60);
    run(usual, tone, eq);
    EqEffect quieter = usual;
    quieter.turnDown(half);
    Tracks one(0.1), other(0.1);
    run(usual, one, eq);
    run(quieter, other, eq);
    CHECK(loudest(one.left(0)) > 0.1f);
    CHECK(loudest(other.left(0)) == doctest::Approx(loudest(one.left(0)) / 2));
}

TEST_CASE("the narrowest and loudest bands never grow by themselves, however fast they move")
{
    for (const double rate : {8000.0, 44100.0, 192000.0}) {
        CAPTURE(rate);
        std::mt19937 dice(1);
        EqEffect effect(rate);
        Tracks tracks(1, rate);
        fillWithNoise(tracks);
        const int half = tracks.frames / 2;
        for (const StereoBlock& block : tracks.blocks())
            block.part(half, tracks.frames - half).clear();
        const auto somewhere = [&](int) {
            const float hertz = dice() % 2 == 0 ? 20.0f : 20000.0f;
            const std::size_t number = dice() % 5;
            const Type type = dice() % 2 == 0 ? Type::bell : allTypes[dice() % allTypes.size()];
            HeardEqBand wanted = band(type, hertz, 18, 10, allSlopes[dice() % 4]);
            wanted.shift = {static_cast<float>(dice() % 3) - 1};
            effect.follow(withBand(number, wanted), allTracks(full));
        };
        run(effect, tracks, somewhere, static_cast<int>(rate / 200));
        const std::span<const float> sound = tracks.left(0);
        const std::size_t quarter = sound.size() / 4;
        CHECK(loudest(sound) < 100);
        CHECK(loudest(sound.last(quarter)) < loudest(sound.subspan(2 * quarter, quarter)));
    }
}

TEST_CASE("blocks of any size give the same sound, also while everything changes")
{
    const auto soundIn = [](const std::function<int()>& blockSize) {
        std::mt19937 dice(3);
        EqEffect effect(sampleRate);
        Tracks tracks(2);
        fillWithNoise(tracks);
        for (const StereoBlock& block : tracks.blocks()) // With pauses, so that tracks fall silent between.
            for (int start = 9000; start < tracks.frames; start += 24000)
                block.part(start, 12000).clear();
        int done = 0;
        while (done < tracks.frames) {
            HeardEq eq = asHeard(Eq{});
            for (HeardEqBand& one : eq.bands) {
                const float decibels = dice() % 2 == 0 ? 0.0f : static_cast<float>(dice() % 37) - 18;
                const Type type = allTypes[dice() % allTypes.size()];
                const float hertz = 20 + static_cast<float>(dice() % 17000);
                const Slope slope = allSlopes[dice() % 4];
                one = band(type, hertz, decibels, 0.3f + static_cast<float>(dice() % 90) / 10, slope);
                one.frequency.slides = dice() % 2 == 0;
                one.shift = {static_cast<float>(dice() % 201) / 100 - 1};
                one.part = allParts[dice() % allParts.size()];
                one.threshold = {dice() % 3 == 0 ? static_cast<float>(eqThresholdOff)
                                                 : static_cast<float>(dice() % 61) - 60.0f};
            }
            if (dice() % 4 == 0)
                eq.soloBand = static_cast<std::uint8_t>(dice() % Eq::bandCount);
            Amounts amounts{};
            const bool isUsed = dice() % 3 != 0;
            for (HeardValue& amount : amounts)
                amount = {isUsed && dice() % 2 == 0 ? static_cast<float>(dice() % 101) / 100 : 0.0f};
            const bool leaves = dice() % 4 == 0;
            const int next = std::min(tracks.frames, done + 1 + static_cast<int>(dice() % 3000));
            while (done < next) {
                const int frames = std::min(blockSize(), next - done);
                if (leaves)
                    effect.leave();
                else
                    effect.follow(eq, amounts);
                effect.letThrough(tracks.part(done, frames));
                done += frames;
            }
        }
        return tracks.all();
    };
    const std::vector<float> inLargeBlocks = soundIn([] { return 4096; });
    for (const int size : {1, 77, 512}) {
        CAPTURE(size);
        CHECK((inLargeBlocks == soundIn([size] { return size; })));
    }
    CHECK((inLargeBlocks
        == soundIn([dice = std::mt19937(5)]() mutable { return 1 + static_cast<int>(dice() % 700); })));
}

TEST_CASE("a track sounds the same whichever others go through as well, also those that come and go")
{
    constexpr std::size_t alwaysIn = 0, comesAndGoes = 5, other = 15;
    HeardEq eq = withBand(0, band(Type::bandPass, 800, 0, 0.5f, Slope::of24));
    eq = withBand(3, band(Type::bell, 200, 12, 5), eq);
    const auto soundWith = [&](bool isOtherIn) {
        EqEffect effect(sampleRate);
        Tracks tracks(1);
        fillWithNoise(tracks);
        run(effect, tracks, [&](int frame) {
            Amounts amounts{};
            amounts[alwaysIn] = {full};
            amounts[comesAndGoes] = {frame / 9000 % 2 == 0 ? 0.0f : full};
            amounts[other] = {isOtherIn ? full : 0.0f};
            effect.follow(eq, amounts);
        }, 100);
        std::vector<float> both;
        for (const std::size_t track : {alwaysIn, comesAndGoes})
            both.insert(both.end(), tracks.left(track).begin(), tracks.left(track).end());
        return both;
    };
    CHECK((soundWith(true) == soundWith(false)));
}

TEST_CASE("the EQ takes no memory on the sound thread")
{
    EqEffect effect(sampleRate);
    Tracks tracks(0.1);
    fillWithNoise(tracks);
    const TrackBlocks blocks = tracks.blocks();
    const HeardEq usual = asHeard(Eq{}), other = withBand(0, band(Type::bandPass, 300, 0, 2, Slope::of48));
    std::array<float, trackCount> half{};
    half.fill(0.5f);
    const std::size_t before = allocationsOnThisThread();
    effect.follow(usual, allTracks(0.5f));
    effect.letThrough(blocks);
    effect.follow(other, allTracks(full));
    effect.letThrough(blocks);
    EqEffect ofSongBefore = effect;
    ofSongBefore.turnDown(half);
    effect.leave();
    effect.letThrough(blocks);
    CHECK(effect.isSilent());
    CHECK(allocationsOnThisThread() == before);
}

TEST_CASE("Sides leaves a mono sound untouched to the last bit, and Middle leaves a pure side sound untouched")
{
    Tracks mono(0.2);
    fillWithTone(mono.blocks()[0], 220, sampleRate, 0.5); // Left equals right.
    const std::vector<float> monoBefore = mono.all();
    HeardEqBand onSides = band(Type::highPass, 1000, 0, 1, Slope::of48);
    onSides.part = Part::sides;
    HeardEqBand bellSides = band(Type::bell, 220, 18, 2);
    bellSides.part = Part::sides;
    EqEffect sidesEffect(sampleRate);
    run(sidesEffect, mono, withBand(1, bellSides, withBand(0, onSides)));
    CHECK(mono.all() == monoBefore);

    Tracks pureSide(0.2);
    const StereoBlock side = pureSide.blocks()[0];
    fillWithTone(side, 220, sampleRate, 0.5);
    for (float& sample : side.right)
        sample = -sample; // Left + right is 0.
    const std::vector<float> sideBefore = pureSide.all();
    HeardEqBand onMiddle = band(Type::bell, 220, 18, 2);
    onMiddle.part = Part::middle;
    EqEffect middleEffect(sampleRate);
    run(middleEffect, pureSide, withBand(2, onMiddle));
    CHECK(pureSide.all() == sideBefore);
}

TEST_CASE("a High pass on Sides at 120 Hz makes the bass narrow and leaves the rest wide")
{
    HeardEqBand cutBassSides = band(Type::highPass, 120, 0, 0.7f, Slope::of24);
    cutBassSides.part = Part::sides;
    const HeardEq eq = withBand(0, cutBassSides);

    Tracks tracks(0.5);
    const StereoBlock bass = tracks.blocks()[0];
    const StereoBlock highs = tracks.blocks()[1];
    for (std::size_t frame = 0; frame < bass.left.size(); ++frame) {
        const double t = static_cast<double>(frame) / sampleRate;
        // Both have equal Middle and Sides (pure left channel: M = 0.5*x, S = 0.5*x).
        bass.left[frame] = static_cast<float>(0.5 * std::sin(2 * std::numbers::pi * 60 * t));
        bass.right[frame] = 0;
        highs.left[frame] = static_cast<float>(0.5 * std::sin(2 * std::numbers::pi * 2000 * t));
        highs.right[frame] = 0;
    }
    EqEffect effect(sampleRate);
    run(effect, tracks, eq);

    const auto sideAndMid = [](const StereoBlock& block) {
        std::vector<float> mid, side;
        for (std::size_t frame = 12000; frame < block.left.size(); ++frame) {
            mid.push_back(0.5f * (block.left[frame] + block.right[frame]));
            side.push_back(0.5f * (block.left[frame] - block.right[frame]));
        }
        return std::pair{level(mid), level(side)};
    };
    const auto [bassMid, bassSide] = sideAndMid(bass);
    const auto [highsMid, highsSide] = sideAndMid(highs);
    CHECK(bassSide < bassMid - 20);      // Bass sides are cut away: bass is narrow.
    CHECK(std::abs(bassMid - (-12)) < 0.2); // Bass middle stays untouched (-6 dB * 0.5 = -12 dB).
    CHECK(std::abs(highsSide - highsMid) < 0.2); // Highs stay wide.
}

TEST_CASE("Middle and Sides each change only their own part, and together match Stereo")
{
    Tracks middleOnly(0.3), sidesOnly(0.3), bothParts(0.3), stereo(0.3);
    for (Tracks* tracks : {&middleOnly, &sidesOnly, &bothParts, &stereo})
        fillWithNoise(*tracks);
    HeardEqBand bell = band(Type::bell, 800, 12, 1.5f);
    HeardEqBand midBell = bell;
    midBell.part = Part::middle;
    HeardEqBand sideBell = bell;
    sideBell.part = Part::sides;

    EqEffect eMid(sampleRate), eSide(sampleRate), eBoth(sampleRate), eStereo(sampleRate);
    run(eMid, middleOnly, withBand(2, midBell));
    run(eSide, sidesOnly, withBand(2, sideBell));
    run(eBoth, bothParts, withBand(3, sideBell, withBand(2, midBell)));
    run(eStereo, stereo, withBand(2, bell));

    float furthest = 0;
    for (std::size_t track = 0; track < trackCount; ++track)
        for (std::size_t frame = 0; frame < static_cast<std::size_t>(stereo.frames); ++frame) {
            furthest = std::max(furthest, std::abs(bothParts.blocks()[track].left[frame] - stereo.blocks()[track].left[frame]));
            furthest = std::max(furthest, std::abs(bothParts.blocks()[track].right[frame] - stereo.blocks()[track].right[frame]));
        }
    CHECK(furthest < 0.0001f);
}

TEST_CASE("switching between Stereo, Middle and Sides does not click and settles on the new part")
{
    constexpr int start = 12000;
    for (const Part first : allParts)
        for (const Part last : allParts) {
            CAPTURE(static_cast<int>(first));
            CAPTURE(static_cast<int>(last));
            const auto withPart = [](Part part) {
                HeardEqBand b = band(Type::bell, 110, 12, 1);
                b.part = part;
                return withBand(2, b);
            };
            EqEffect usual(sampleRate), changed(sampleRate);
            Tracks other(0.6), one(0.6);
            for (Tracks* tracks : {&other, &one})
                for (std::size_t frame = 0; frame < tracks->left(0).size(); ++frame) {
                    const double t = static_cast<double>(frame) / sampleRate;
                    tracks->blocks()[0].left[frame] = static_cast<float>(0.25 * std::sin(2 * std::numbers::pi * 110 * t));
                    tracks->blocks()[0].right[frame] = static_cast<float>(0.10 * std::cos(2 * std::numbers::pi * 110 * t));
                }
            run(usual, other, withPart(last));
            run(changed, one, [&](int frame) { changed.follow(withPart(frame < start ? first : last), allTracks(full)); }, 120);
            float furthest = 0;
            for (std::size_t frame = 24000; frame < 28800; ++frame) {
                furthest = std::max(furthest, std::abs(one.blocks()[0].left[frame] - other.blocks()[0].left[frame]));
                furthest = std::max(furthest, std::abs(one.blocks()[0].right[frame] - other.blocks()[0].right[frame]));
            }
            CHECK(furthest < 0.0001f);
            CHECK(levelOfHighs(one) < -75);
        }
}

TEST_CASE("a resting Threshold band adds no boost when switched off or to a pass")
{
    HeardEqBand shelf = band(Type::highShelf, 5000, 18, 0.7f);
    shelf.threshold = {-20.0f};
    for (const Type type : {Type::off, Type::lowPass}) {
        EqEffect effect(sampleRate);
        Tracks tracks(0.1);
        fillWithTone(tracks.blocks()[0], 10000, sampleRate, 0.001);
        run(effect, tracks, [&](int frame) {
            HeardEqBand current = shelf;
            if (frame >= 2400)
                current.type = type;
            effect.follow(withBand(4, current), allTracks(full));
        });
        CHECK(loudest(tracks.left(0).subspan(2400)) < 0.0011f);
    }
}

TEST_CASE("Threshold rests at 0 dB while quiet and reaches full Gain 12 dB above Threshold")
{
    HeardEqBand shelf = band(Type::highShelf, 5000, -6, 0.7f);
    shelf.threshold = {-30.0f};
    const HeardEq eq = withBand(4, shelf);

    const auto changeAtLevelDb = [&](double levelDb) {
        const double amp = fullLevel * std::pow(10.0, levelDb / 20.0);
        Tracks tracks(0.3);
        fillWithTone(tracks.blocks()[0], 10000, sampleRate, amp);
        const double before = level(tracks.left(0).last(4800));
        EqEffect effect(sampleRate);
        run(effect, tracks, eq);
        return level(tracks.left(0).last(4800)) - before;
    };
    const double fullGain = EqResponse(withBand(4, band(Type::highShelf, 5000, -6, 0.7f)), sampleRate).gainAt(10000);
    CHECK(std::abs(changeAtLevelDb(-40.0)) < 0.05);          // Quiet: rests at 0 dB.
    CHECK(changeAtLevelDb(-24.0) < -2.0);                    // 6 dB over Threshold: halfway.
    CHECK(changeAtLevelDb(-24.0) > -4.5);
    CHECK(std::abs(changeAtLevelDb(-12.0) - fullGain) < 0.2); // > 12 dB over Threshold: full Gain.
}

TEST_CASE("Threshold listens only to its own band, and all tracks in the place count together")
{
    HeardEqBand highBand = band(Type::highShelf, 6000, -12, 0.7f);
    highBand.threshold = {-30.0f};
    const HeardEq eq = withBand(4, highBand);

    // A loud low tone does NOT trigger a high-shelf Threshold, so a quiet high tone stays untouched.
    Tracks onlyLowLoud(0.3);
    for (std::size_t frame = 0; frame < onlyLowLoud.left(0).size(); ++frame) {
        const double t = static_cast<double>(frame) / sampleRate;
        const float low = static_cast<float>(fullLevel * std::sin(2 * std::numbers::pi * 100 * t));
        const float quietHigh = static_cast<float>(fullLevel * 0.005 * std::sin(2 * std::numbers::pi * 12000 * t));
        onlyLowLoud.blocks()[0].left[frame] = onlyLowLoud.blocks()[0].right[frame] = low;
        onlyLowLoud.blocks()[1].left[frame] = onlyLowLoud.blocks()[1].right[frame] = quietHigh;
    }
    const double quietHighBefore = level(onlyLowLoud.left(1).last(4800));
    EqEffect first(sampleRate);
    run(first, onlyLowLoud, eq);
    CHECK(std::abs(level(onlyLowLoud.left(1).last(4800)) - quietHighBefore) < 0.2);

    // A loud high tone on track 0 triggers the high-shelf Threshold and ducks the quiet high tone on track 1 too.
    Tracks highLoudOnOtherTrack(0.3);
    for (std::size_t frame = 0; frame < highLoudOnOtherTrack.left(0).size(); ++frame) {
        const double t = static_cast<double>(frame) / sampleRate;
        const float loudHigh = static_cast<float>(fullLevel * std::sin(2 * std::numbers::pi * 12000 * t));
        const float quietHigh = static_cast<float>(fullLevel * 0.005 * std::sin(2 * std::numbers::pi * 12000 * t));
        highLoudOnOtherTrack.blocks()[0].left[frame] = highLoudOnOtherTrack.blocks()[0].right[frame] = loudHigh;
        highLoudOnOtherTrack.blocks()[1].left[frame] = highLoudOnOtherTrack.blocks()[1].right[frame] = quietHigh;
    }
    EqEffect second(sampleRate);
    run(second, highLoudOnOtherTrack, eq);
    CHECK(level(highLoudOnOtherTrack.left(1).last(4800)) < quietHighBefore - 10.0);
}

TEST_CASE("Threshold on Sides listens to Sides, so a loud mono sound does not trigger it")
{
    HeardEqBand sidesBell = band(Type::bell, 1000, -12, 1.5f);
    sidesBell.part = Part::sides;
    sidesBell.threshold = {-30.0f};
    const HeardEq eq = withBand(2, sidesBell);

    // Loud mono + tiny side: Sides is below -30 dB, so the tiny side stays untouched.
    Tracks tracks(0.3);
    for (std::size_t frame = 0; frame < tracks.left(0).size(); ++frame) {
        const double t = static_cast<double>(frame) / sampleRate;
        const float mid = static_cast<float>(fullLevel * std::sin(2 * std::numbers::pi * 1000 * t));
        const float side = static_cast<float>(fullLevel * 0.005 * std::cos(2 * std::numbers::pi * 1000 * t));
        tracks.blocks()[0].left[frame] = mid + side;
        tracks.blocks()[0].right[frame] = mid - side;
    }
    const auto sideLevel = [](const StereoBlock& block) {
        std::vector<float> side;
        for (std::size_t frame = 9600; frame < block.left.size(); ++frame)
            side.push_back(0.5f * (block.left[frame] - block.right[frame]));
        return level(side);
    };
    const double before = sideLevel(tracks.blocks()[0]);
    EqEffect effect(sampleRate);
    run(effect, tracks, eq);
    CHECK(std::abs(sideLevel(tracks.blocks()[0]) - before) < 0.2);
}

TEST_CASE("Threshold goes down on a loud hit and comes back up when it ends, and does not click")
{
    HeardEqBand shelf = band(Type::highShelf, 5000, -6, 0.7f);
    shelf.threshold = {-30.0f};
    const HeardEq eq = withBand(4, shelf);

    Tracks tracks(1.2);
    // Quiet high tone throughout, with a loud burst in the middle (0.2s .. 0.35s).
    for (std::size_t frame = 0; frame < tracks.left(0).size(); ++frame) {
        const double t = static_cast<double>(frame) / sampleRate;
        const double amp = (frame >= 9600 && frame < 16800) ? fullLevel * 0.5 : fullLevel * 0.005;
        tracks.blocks()[0].left[frame] = tracks.blocks()[0].right[frame]
            = static_cast<float>(amp * std::sin(2 * std::numbers::pi * 10000 * t));
    }
    const double quietBefore = level(tracks.left(0).subspan(2400, 4800));
    const double loudBefore = level(tracks.left(0).subspan(12000, 3600));
    EqEffect effect(sampleRate);
    run(effect, tracks, eq);
    CHECK(std::abs(level(tracks.left(0).subspan(2400, 4800)) - quietBefore) < 0.1); // Before burst: 0 dB.
    CHECK(level(tracks.left(0).subspan(12000, 3600)) < loudBefore - 5.0);           // During burst: -6 dB.
    CHECK(std::abs(level(tracks.left(0).last(4800)) - quietBefore) < 0.2);          // After release: back to 0 dB.
}

TEST_CASE("a band with Threshold comes to rest after silence, and takes no memory on the sound thread")
{
    HeardEqBand bell = band(Type::bell, 1000, 12, 1.5f);
    bell.threshold = {-30.0f};
    const HeardEq eq = withBand(2, bell);
    const Amounts amounts = allTracks(full);
    EqEffect effect(sampleRate);
    Tracks sound(0.2), quiet(2.0);
    fillWithTone(sound.blocks()[0], 1000, sampleRate, fullLevel);
    const auto processAll = [&](Tracks& tracks) {
        for (int done = 0; done < tracks.frames; done += 480) {
            effect.follow(eq, amounts);
            effect.letThrough(tracks.part(done, std::min(480, tracks.frames - done)));
        }
    };
    const std::size_t before = allocationsOnThisThread();
    processAll(sound);
    const bool restingDuringSound = effect.isAtRest();
    processAll(quiet);
    const bool restingAfterSilence = effect.isAtRest();
    const std::size_t after = allocationsOnThisThread();
    CHECK_FALSE(restingDuringSound);
    CHECK(restingAfterSilence);
    CHECK(after == before);
}

TEST_CASE("Solo isolates the part of the sound each band type touches, before its Gain")
{
    const auto soloLevel = [](const HeardEqBand& chosen, double toneHz) {
        HeardEq eq = withBand(2, chosen);
        eq.soloBand = 2;
        Tracks tracks(0.3);
        fillWithTone(tracks.blocks()[0], toneHz, sampleRate, 0.5);
        const double before = level(tracks.left(0).last(4800));
        EqEffect effect(sampleRate);
        run(effect, tracks, eq);
        return level(tracks.left(0).last(4800)) - before;
    };

    // Bell: around Freq at 0 dB even when Gain is -18 dB and Threshold is set.
    HeardEqBand bell = band(Type::bell, 1000, -18, 2);
    bell.threshold = {-10.0f};
    CHECK(std::abs(soloLevel(bell, 1000)) < 0.2);
    CHECK(soloLevel(bell, 100) < -20);
    CHECK(soloLevel(bell, 10000) < -20);

    // High shelf: tones above Freq at 0 dB, cuts below (even with Gain = 0 dB!).
    const HeardEqBand highShelf = band(Type::highShelf, 2000, 0, 0.7f);
    CHECK(std::abs(soloLevel(highShelf, 10000)) < 0.5);
    CHECK(soloLevel(highShelf, 200) < -30);

    // Low shelf: tones below Freq at 0 dB, cuts above.
    const HeardEqBand lowShelf = band(Type::lowShelf, 500, -12, 0.7f);
    CHECK(std::abs(soloLevel(lowShelf, 80)) < 0.5);
    CHECK(soloLevel(lowShelf, 5000) < -30);

    // High pass (48 dB/oct): Solo hears what gets cut off (below Freq) at the same 48 dB/oct slope.
    const HeardEqBand highPass = band(Type::highPass, 1000, 0, 0.7f, Slope::of48);
    CHECK(std::abs(soloLevel(highPass, 200)) < 0.5);
    CHECK(soloLevel(highPass, 2000) < -40);

    // Low pass (48 dB/oct): Solo hears what gets cut off (above Freq) at the same 48 dB/oct slope.
    const HeardEqBand lowPass = band(Type::lowPass, 1000, 0, 0.7f, Slope::of48);
    CHECK(std::abs(soloLevel(lowPass, 4000)) < 0.5);
    CHECK(soloLevel(lowPass, 500) < -40);

    // Band pass: Solo removes the band and leaves below and above.
    const HeardEqBand bandPass = band(Type::bandPass, 1000, 0, 2);
    CHECK(soloLevel(bandPass, 1000) < -30);
    CHECK(std::abs(soloLevel(bandPass, 100)) < 0.5);
    CHECK(std::abs(soloLevel(bandPass, 10000)) < 0.5);
}

TEST_CASE("Solo on an Off band does nothing, and Solo respects Middle and Sides")
{
    HeardEq offEq = withBand(1, band(Type::bell, 500, 12, 1), withBand(2, band(Type::off, 1000, 0, 1)));
    HeardEq offSolo = offEq;
    offSolo.soloBand = 2;
    Tracks a(0.2), b(0.2);
    fillWithNoise(a);
    fillWithNoise(b);
    EqEffect e1(sampleRate), e2(sampleRate);
    run(e1, a, offEq);
    run(e2, b, offSolo);
    CHECK(a.all() == b.all());

    // Mono sound with Sides Solo is completely silent.
    HeardEqBand sidesBand = band(Type::highPass, 120, 0, 0.7f);
    sidesBand.part = Part::sides;
    HeardEq sidesSolo = withBand(0, sidesBand);
    sidesSolo.soloBand = 0;
    Tracks mono(0.2);
    fillWithTone(mono.blocks()[0], 60, sampleRate, 0.5);
    EqEffect e3(sampleRate);
    run(e3, mono, sidesSolo);
    CHECK(loudest(mono.left(0).last(4800)) < 1e-5f);
}

TEST_CASE("turning Solo on and off or switching bands does not click")
{
    HeardEq eq = withBand(1, band(Type::bell, 220, 12, 1));
    eq.bands[2] = band(Type::highShelf, 2000, -12, 0.7f);
    EqEffect effect(sampleRate);
    Tracks tracks(0.6);
    fillWithTone(tracks.blocks()[0], 220, sampleRate, 0.25);
    run(effect, tracks, [&](int frame) {
        HeardEq now = eq;
        if (frame >= 4800 && frame < 12000)
            now.soloBand = 1;
        else if (frame >= 12000 && frame < 19200)
            now.soloBand = 2;
        effect.follow(now, allTracks(full));
    }, 120);
    CHECK(levelOfHighs(tracks) < -75);
}
