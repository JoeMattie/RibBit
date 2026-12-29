#include "synth/mix/FilterEffect.h"

#include "synth/mix/Headroom.h"
#include "synth/voices/Filter.h"
#include "tests/support/AllocationCount.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <numbers>
#include <random>
#include <span>
#include <vector>

using namespace iconsequence;

namespace {

using Type = TrackFilter::Type;
using Slope = TrackFilter::Slope;
using Amounts = FilterEffect::Amounts;

constexpr double sampleRate = 48000;
constexpr std::array types{Type::low, Type::band, Type::high};
constexpr std::array slopes{Slope::of12, Slope::of24};

Amounts allTracks(float amount)
{
    Amounts amounts;
    amounts.fill({amount});
    return amounts;
}

Amounts onlyTrack(std::size_t track, float amount = 1)
{
    Amounts amounts{};
    amounts[track] = {amount};
    return amounts;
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
    std::span<float> right(std::size_t track) { return blocks()[track].right; }

    TrackBlocks part(int start, int count)
    {
        TrackBlocks result = blocks();
        for (StereoBlock& block : result)
            block = block.part(start, count);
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

void fillWithTone(const StereoBlock& track, double hertz, double rate = sampleRate)
{
    for (std::size_t frame = 0; frame < track.left.size(); ++frame)
        track.left[frame] = track.right[frame]
            = static_cast<float>(std::sin(2 * std::numbers::pi * hertz * static_cast<double>(frame) / rate));
}

std::vector<float> copyOf(std::span<const float> sound)
{
    return {sound.begin(), sound.end()};
}

/// Lets everything through in blocks. `follow` gets the first frame of each.
void run(FilterEffect& effect,
    Tracks& tracks,
    const std::function<void(int)>& follow,
    int block = 480,
    WatchedSound* screen = nullptr)
{
    for (int done = 0; done < tracks.frames; done += block) {
        follow(done);
        effect.letThrough(tracks.part(done, std::min(block, tracks.frames - done)), screen);
    }
}

void run(FilterEffect& effect, Tracks& tracks, const TrackFilter& filter, const Amounts& amounts)
{
    run(effect, tracks, [&](int) { effect.follow(asHeard(filter), amounts); });
}

float loudest(std::span<const float> sound)
{
    float most = 0;
    for (const float sample : sound)
        most = std::max(most, std::abs(sample));
    return most;
}

float steepest(std::span<const float> sound)
{
    float most = 0;
    for (std::size_t frame = 1; frame < sound.size(); ++frame)
        most = std::max(most, std::abs(sound[frame] - sound[frame - 1]));
    return most;
}

/// How loud the last tenth of a second is. A tone that reaches 1 has 0 dB.
double levelAtTheEnd(std::span<const float> sound, double rate = sampleRate)
{
    double sum = 0;
    const std::span<const float> end = sound.last(static_cast<std::size_t>(rate / 10));
    for (const float sample : end)
        sum += static_cast<double>(sample) * sample;
    return 10 * std::log10(2 * sum / static_cast<double>(end.size()));
}

/// How loud these tones are after the filter, each on a track of its own.
std::vector<double> levelsOf(const TrackFilter& filter, const std::vector<double>& tones, double rate = sampleRate)
{
    FilterEffect effect(rate);
    Tracks tracks(0.5, rate);
    for (std::size_t track = 0; track < tones.size(); ++track)
        fillWithTone(tracks.blocks()[track], tones[track], rate);
    run(effect, tracks, filter, allTracks(1));
    std::vector<double> levels;
    for (std::size_t track = 0; track < tones.size(); ++track)
        levels.push_back(levelAtTheEnd(tracks.left(track), rate));
    return levels;
}

constexpr double inFull = -10.103; ///< The level that counts as 0 dB, fullLevel.

/// `decibels` is how far the tone is from fullLevel.
void fillWithTone(const StereoBlock& track, double hertz, float decibels)
{
    fillWithTone(track, hertz);
    for (const std::span<float> side : {track.left, track.right})
        for (float& sample : side)
            sample *= fullLevel * std::pow(10.0f, decibels / 20);
}

/// One of 2 kHz on the first track.
Tracks tone(float decibels)
{
    Tracks tracks(0.5);
    fillWithTone(tracks.blocks()[0], 2000, decibels);
    return tracks;
}

TrackFilter following(int percent, int sidechain = 0)
{
    return {.cutoff = Cutoff{500},
        .resonance = Resonance{0},
        .follow = Follow{percent},
        .sidechain = Sidechain{sidechain}};
}

/// The same as levelsOf() from the formula of such a filter.
double levelByFormula(const TrackFilter& filter, double hertz, double rate = sampleRate)
{
    const double q = 0.7071 * std::pow(28.28, filter.resonance.value() / 100.0);
    const double cutoff = std::min<double>(filter.cutoff.value(), 0.45 * rate);
    const std::complex<double> s(
        0, std::tan(std::numbers::pi * hertz / rate) / std::tan(std::numbers::pi * cutoff / rate));
    const std::array<std::complex<double>, 3> above{1, s, s * s};
    const auto answer = [&](double damping) {
        return std::abs(above[static_cast<std::size_t>(filter.type)] / (s * s + s * damping + 1.0));
    };
    const DampingOfTwo both(static_cast<float>(1 / q));
    const bool isSteep = filter.slope == Slope::of24;
    return 20
        * std::log10(std::sqrt(0.7071 / q)
            * (isSteep ? answer(static_cast<double>(both.first)) * answer(static_cast<double>(both.second))
                       : answer(1 / q)));
}

} // namespace

TEST_CASE("a track that does not go through the filter keeps its exact samples")
{
    FilterEffect effect(sampleRate);
    Tracks tracks(0.2);
    Tracks before(0.2);
    fillWithNoise(tracks);
    fillWithNoise(before);

    SUBCASE("because its amount is 0") { run(effect, tracks, TrackFilter{}, onlyTrack(4)); }
    SUBCASE("because the filter is gone") { run(effect, tracks, [&](int) { effect.leave(); }); }

    CHECK(std::ranges::equal(tracks.left(3), before.left(3)));
    CHECK(std::ranges::equal(tracks.right(3), before.right(3)));
    CHECK(std::ranges::equal(tracks.left(5), before.left(5)));
}

TEST_CASE("Low takes the high tones away, High the low ones, and Band both")
{
    const auto hasLevels = [](Type type, const std::vector<double>& expected) {
        const TrackFilter filter{.type = type, .cutoff = Cutoff{1000}, .resonance = Resonance{0}};
        return std::ranges::equal(levelsOf(filter, {100, 1000, 8000}), expected,
            [](double level, double wanted) { return std::abs(level - wanted) < 0.5; });
    };
    CHECK(hasLevels(Type::low, {0, -3, -38}));
    CHECK(hasLevels(Type::high, {-40, -3, 0}));
    CHECK(hasLevels(Type::band, {-20, -3, -19}));
}

TEST_CASE("with 24 dB, Low and High cut twice as steeply, Band on both sides, and the peak is as high as with 12 dB")
{
    const std::vector<double> tones{100, 200, 1000, 5000, 10000}; // The cutoff is in the middle.
    for (const Type type : types)
        for (const int resonance : {0, 20, 60, 100}) {
            CAPTURE(static_cast<int>(type));
            CAPTURE(resonance);
            const auto levelsWith = [&](Slope slope) {
                return levelsOf(
                    {.type = type, .cutoff = Cutoff{1000}, .resonance = Resonance{resonance}, .slope = slope}, tones);
            };
            const std::vector<double> gentle = levelsWith(Slope::of12), steep = levelsWith(Slope::of24);
            CHECK(std::abs(steep[2] - gentle[2]) < 0.1);
            const auto octave = [](const std::vector<double>& levels, std::size_t from, std::size_t to) {
                return std::abs(levels[to] - levels[from]);
            };
            if (type != Type::low)
                CHECK(octave(steep, 0, 1) == doctest::Approx(2 * octave(gentle, 0, 1)).epsilon(0.05));
            if (type != Type::high)
                CHECK(octave(steep, 3, 4) == doctest::Approx(2 * octave(gentle, 3, 4)).epsilon(0.05));
        }
}

TEST_CASE("every tone is as loud as the formula of the filter says")
{
    const auto checkAll = [](const TrackFilter& filter, double rate) {
        const std::vector<double> tones{100, 1000, 3000};
        const std::vector<double> levels = levelsOf(filter, tones, rate);
        for (std::size_t n = 0; n < tones.size(); ++n) {
            CAPTURE(static_cast<int>(filter.type));
            CAPTURE(filter.cutoff.value());
            CAPTURE(filter.resonance.value());
            CAPTURE(decibelsPerOctave(filter.slope));
            CAPTURE(tones[n]);
            CAPTURE(rate);
            const double expected = levelByFormula(filter, tones[n], rate);
            if (expected < -120) // Below what single floats can hold, and far below anything audible.
                CHECK(levels[n] < -120);
            else
                CHECK(std::abs(levels[n] - expected) < 0.2);
        }
    };
    for (const Slope slope : slopes)
        for (const Type type : types)
            for (const int cutoff : {200, 9000})
                for (const int resonance : {0, 100})
                    checkAll({.type = type,
                                 .cutoff = Cutoff{cutoff},
                                 .resonance = Resonance{resonance},
                                 .slope = slope},
                        sampleRate);
    for (const double rate : {8000.0, 22050.0}) // These are too low for the highest Cutoff.
        checkAll({.cutoff = Cutoff{Cutoff::highest}, .resonance = Resonance{0}}, rate);
}

TEST_CASE("it sounds like the filter of an instrument with the same settings")
{
    for (const Type type : types) {
        const TrackFilter filter{.type = type, .cutoff = Cutoff{700}, .resonance = Resonance{60}};
        FilterEffect effect(sampleRate);
        Tracks tracks(0.2);
        fillWithNoise(tracks);
        const std::array before{copyOf(tracks.left(0)), copyOf(tracks.right(0))};
        run(effect, tracks, filter, allTracks(1));

        const std::array after{tracks.left(0), tracks.right(0)};
        for (std::size_t side = 0; side < after.size(); ++side) {
            Filter ofInstrument;
            ofInstrument.prepare(sampleRate);
            std::array<double, 3> shares{};
            shares[static_cast<std::size_t>(type)] = 1;
            ofInstrument.start(shares, 700, 0.6);
            double furthest = 0;
            for (std::size_t frame = 0; frame < before[side].size(); ++frame)
                furthest = std::max(furthest, std::abs(ofInstrument.next(before[side][frame]) - after[side][frame]));
            CHECK(furthest < 0.0001);
        }
    }
}

TEST_CASE("Wobble opens and closes the filter around its cutoff, and below 0% the other way round")
{
    constexpr double stepFrames = 6000; // So a wave of two steps is high for one of them.
    const auto levels = [&](int percent) {
        FilterEffect effect(sampleRate);
        Tracks tracks(0.25);
        fillWithTone(tracks.blocks()[0], 1000);
        const TrackFilter filter{.cutoff = Cutoff{1000},
            .resonance = Resonance{0},
            .wobble = Wobble{percent},
            .shape = TrackFilter::Shape::square,
            .steps = WobbleSteps{2}};
        run(effect, tracks, [&](int) { effect.follow(asHeard(filter), onlyTrack(0), stepFrames); });
        const std::span<const float> sound = tracks.left(0);
        return std::pair{levelAtTheEnd(sound.first(5700)), levelAtTheEnd(sound.first(11700))};
    };
    const auto [high, low] = levels(50); // By two octaves.
    CHECK(high == doctest::Approx(0).epsilon(0.1));
    CHECK(low == doctest::Approx(-24).epsilon(0.05));
    const auto [lowFirst, highThen] = levels(-50);
    CHECK(lowFirst == doctest::Approx(low).epsilon(0.02));
    CHECK(highThen == doctest::Approx(high).epsilon(0.1));
}

TEST_CASE("Wobble takes the cutoff no further than 20 Hz and 18 kHz")
{
    for (const auto [cutoff, percent] : {std::pair{Cutoff::highest, 100}, {Cutoff::lowest, -100}}) {
        CAPTURE(cutoff);
        const auto sound = [&](int wobble) {
            FilterEffect effect(sampleRate);
            Tracks tracks(0.1);
            fillWithNoise(tracks);
            const TrackFilter filter{
                .cutoff = Cutoff{cutoff}, .wobble = Wobble{wobble}, .shape = TrackFilter::Shape::square};
            run(effect, tracks, [&](int) { effect.follow(asHeard(filter), onlyTrack(0), 6000); });
            return copyOf(tracks.left(0));
        };
        const std::vector<float> still = sound(0), wobbling = sound(percent);
        for (std::size_t frame = 0; frame < still.size(); ++frame)
            REQUIRE(wobbling[frame] == doctest::Approx(still[frame]).epsilon(0.001));
    }
}

TEST_CASE("Follow opens the filter for a loud sound, not for a quiet one, and below 0% it closes it")
{
    const auto levels = [](int percent, float decibels) {
        FilterEffect effect(sampleRate);
        Tracks tracks = tone(decibels);
        run(effect, tracks, following(percent), onlyTrack(0));
        return std::pair{levelAtTheEnd(tracks.left(0)) - inFull - static_cast<double>(decibels), effect.cutoffNow()};
    };
    const auto [without, cutoff] = levels(0, 0);
    CHECK(without == doctest::Approx(-24.1).epsilon(0.02)); // Two octaves above the cutoff.
    CHECK(cutoff == doctest::Approx(500).epsilon(0.001));
    CHECK(levels(100, 0).first == doctest::Approx(0).epsilon(0.1));
    CHECK(levels(100, 0).second == doctest::Approx(16000).epsilon(0.001));
    CHECK(levels(100, -23).second == doctest::Approx(500 * std::exp2(2.5)).epsilon(0.01));
    CHECK(levels(-40, 0).first < without - 20);
    CHECK(levels(-40, 0).second == doctest::Approx(125).epsilon(0.001));
    CHECK(levels(100, -46) == levels(0, -46));
}

TEST_CASE("Follow listens to all that goes in together, each track by its amount")
{
    const auto cutoffWith = [](float amount) {
        FilterEffect effect(sampleRate);
        Tracks tracks = tone(-60);
        fillWithTone(tracks.blocks()[1], 300, 0.0f);
        Amounts amounts = onlyTrack(0);
        amounts[1] = {amount};
        run(effect, tracks, following(100), amounts);
        return effect.cutoffNow();
    };
    CHECK(cutoffWith(0) == doctest::Approx(500).epsilon(0.001));
    CHECK(cutoffWith(0.1f) == doctest::Approx(500 * std::exp2(5 * 20.0 / 34)).epsilon(0.02));
    CHECK(cutoffWith(1) == doctest::Approx(16000).epsilon(0.001));
}

TEST_CASE("with a Sidechain, only that track opens the filter, and it does nothing without Follow")
{
    const auto sound = [](int percent, int track, float decibels, float ofKick) {
        FilterEffect effect(sampleRate);
        Tracks tracks = tone(decibels);
        const std::vector<float> kick(static_cast<std::size_t>(tracks.frames), ofKick);
        Sidechains sidechains;
        sidechains.sounds[9] = {kick, kick};
        effect.follow(asHeard(following(percent, track)), onlyTrack(0));
        effect.letThrough(tracks.blocks(), {}, std::nullopt, sidechains);
        return copyOf(tracks.left(0));
    };
    const std::vector<float> closed = sound(0, 0, 0, 0);
    CHECK(sound(0, 10, 0, 1) == closed);
    CHECK(sound(100, 10, 0, 0) == closed);
    CHECK(sound(100, 11, 0, 1) == closed); // Nobody listens to the kick.
    CHECK(levelAtTheEnd(sound(100, 10, -46, 1)) == doctest::Approx(inFull - 46).epsilon(0.01));
}

TEST_CASE("each track goes through by its own amount, and that part is no longer heard as it was")
{
    Tracks dry(0.2);
    Tracks wet(0.2);
    Tracks mixed(0.2);
    for (Tracks* tracks : {&dry, &wet, &mixed})
        fillWithNoise(*tracks);
    FilterEffect all(sampleRate);
    run(all, wet, TrackFilter{}, allTracks(1));
    FilterEffect some(sampleRate);
    Amounts amounts{};
    amounts[1] = {0.25f};
    amounts[15] = {1};
    run(some, mixed, TrackFilter{}, amounts);

    float furthest = 0;
    for (std::size_t frame = 0; frame < dry.left(0).size(); ++frame)
        for (std::size_t track = 0; track < amounts.size(); ++track) {
            const float share = amounts[track].now;
            const auto expected = [&](float before, float after) { return (1 - share) * before + share * after; };
            const float left = expected(dry.left(track)[frame], wet.left(track)[frame]);
            const float right = expected(dry.right(track)[frame], wet.right(track)[frame]);
            furthest = std::max({furthest, std::abs(mixed.left(track)[frame] - left),
                std::abs(mixed.right(track)[frame] - right)});
        }
    CHECK(furthest < 0.000001f);
}

TEST_CASE("Gain makes what comes out of the filter louder, by as much as it says, and only the share that goes through")
{
    for (const auto& [gain, times] : {std::pair{0, 1.0f}, {12, 1.9953f}, {48, 15.8489f}}) { // 0, 6 and 24 dB.
        CAPTURE(gain);
        for (const Type type : types) {
            Tracks dry(0.2), plain(0.2), louder(0.2);
            for (Tracks* tracks : {&dry, &plain, &louder})
                fillWithNoise(*tracks);
            TrackFilter filter{.type = type, .cutoff = Cutoff{300}, .resonance = Resonance{60}};
            FilterEffect without(sampleRate), with(sampleRate);
            run(without, plain, filter, allTracks(1));
            filter.gain = FilterGain{gain};
            Amounts amounts{};
            amounts[1] = {1};
            amounts[2] = {0.5f};
            run(with, louder, filter, amounts);
            float furthest = 0;
            for (const std::size_t track : {1u, 2u})
                for (std::size_t frame = 0; frame < dry.left(0).size(); ++frame) {
                    const float share = amounts[track].now;
                    const float expected =
                        (1 - share) * dry.left(track)[frame] + share * times * plain.left(track)[frame];
                    furthest = std::max(furthest, std::abs(louder.left(track)[frame] - expected));
                }
            CHECK(furthest < 0.0001f * times);
            if (gain == 0)
                CHECK(copyOf(louder.left(1)) == copyOf(plain.left(1)));
            CHECK(copyOf(louder.left(0)) == copyOf(dry.left(0)));
        }
    }
}

TEST_CASE("the screen gets what comes out of the filter, each track by its amount, and nothing heard changes")
{
    constexpr int frames = 4000; // More than one step, and no more than can be copied.
    constexpr double seconds = frames / sampleRate;
    Tracks all(seconds), unwatched(seconds), watched(seconds);
    for (Tracks* tracks : {&all, &unwatched, &watched})
        fillWithNoise(*tracks);
    const TrackFilter filter{
        .type = Type::high, .cutoff = Cutoff{40}, .resonance = Resonance{60}, .gain = FilterGain{12}};
    Amounts amounts{};
    amounts[1] = {0.25f};
    amounts[15] = {1};
    FilterEffect first(sampleRate), second(sampleRate), third(sampleRate);
    run(first, all, filter, allTracks(1));
    run(second, unwatched, filter, amounts);
    WatchedSound screen;
    for (int done = 0; done < frames; done += 250) {
        third.follow(asHeard(filter), amounts);
        third.letThrough(watched.part(done, 250), &screen);
    }
    for (std::size_t track = 0; track < amounts.size(); ++track) {
        CHECK(copyOf(watched.left(track)) == copyOf(unwatched.left(track)));
        CHECK(copyOf(watched.right(track)) == copyOf(unwatched.right(track)));
    }

    CHECK(screen.framesHeard() == frames);
    std::vector<float> left(frames), right(left);
    screen.copyNewest({left, right});
    float furthest = 0;
    for (std::size_t frame = 0; frame < left.size(); ++frame)
        furthest = std::max({furthest,
            std::abs(left[frame] - 0.25f * all.left(1)[frame] - all.left(15)[frame]),
            std::abs(right[frame] - 0.25f * all.right(1)[frame] - all.right(15)[frame])});
    CHECK(furthest < 0.00001f);
    CHECK(loudest(left) > 0.1f);
}

TEST_CASE("while the amount of a track glides, the screen gets as much of it as comes out of the filter at that moment")
{
    constexpr int frames = 4000;
    constexpr double seconds = frames / sampleRate;
    Tracks dry(seconds), all(seconds), unwatched(seconds), watched(seconds);
    for (Tracks* tracks : {&dry, &all, &unwatched, &watched})
        fillWithNoise(*tracks);
    const TrackFilter filter{};
    FilterEffect first(sampleRate), second(sampleRate), third(sampleRate);
    const auto glide = [&](FilterEffect& effect) {
        return [&](int frame) {
            Amounts amounts{};
            amounts[1] = {frame < 1000 ? 0.25f : 1.0f};
            amounts[15] = {1};
            effect.follow(asHeard(filter), amounts);
        };
    };
    run(first, all, filter, allTracks(1));
    run(second, unwatched, glide(second), 250);
    WatchedSound screen;
    run(third, watched, glide(third), 250, &screen);
    for (const std::size_t track : {1u, 15u}) {
        CHECK(copyOf(watched.left(track)) == copyOf(unwatched.left(track)));
        CHECK(copyOf(watched.right(track)) == copyOf(unwatched.right(track)));
    }

    REQUIRE(screen.framesHeard() == frames);
    std::vector<float> left(frames), right(left);
    screen.copyNewest({left, right});
    float furthest = 0;
    int framesOnTheWay = 0;
    for (std::size_t frame = 0; frame < left.size(); ++frame) {
        const float before = dry.left(1)[frame];
        const float wet = all.left(1)[frame];
        if (std::abs(wet - before) < 0.1f)
            continue; // Its share cannot be told from this one.
        const float share = (watched.left(1)[frame] - before) / (wet - before);
        framesOnTheWay += share > 0.4f && share < 0.9f ? 1 : 0;
        furthest = std::max({furthest,
            std::abs(left[frame] - share * wet - all.left(15)[frame]),
            std::abs(right[frame] - share * all.right(1)[frame] - all.right(15)[frame])});
    }
    CHECK(framesOnTheWay > 100);
    CHECK(furthest < 0.0001f);
}

TEST_CASE("the screen gets just what is heard while Type, Cutoff and Resonance of the filter change")
{
    constexpr int frames = 4000;
    constexpr double seconds = frames / sampleRate;
    Tracks still(seconds), unwatched(seconds), watched(seconds);
    for (Tracks* tracks : {&still, &unwatched, &watched})
        fillWithNoise(*tracks);
    Amounts amounts{};
    amounts[1] = amounts[15] = {1};
    const auto change = [&](FilterEffect& effect) {
        return [&](int frame) {
            effect.follow(asHeard(TrackFilter{.type = frame < 1000 ? Type::low : Type::band,
                              .cutoff = Cutoff{frame < 2000 ? 1000 : 4000},
                              .resonance = Resonance{frame < 3000 ? 20 : 80}}),
                amounts);
        };
    };
    FilterEffect first(sampleRate), second(sampleRate), third(sampleRate);
    run(first, still, TrackFilter{.type = Type::low, .cutoff = Cutoff{1000}, .resonance = Resonance{20}}, amounts);
    run(second, unwatched, change(second), 250);
    WatchedSound screen;
    run(third, watched, change(third), 250, &screen);
    for (const std::size_t track : {1u, 15u}) {
        CHECK(copyOf(watched.left(track)) == copyOf(unwatched.left(track)));
        CHECK(copyOf(watched.right(track)) == copyOf(unwatched.right(track)));
        CHECK(copyOf(watched.left(track)) != copyOf(still.left(track)));
    }

    REQUIRE(screen.framesHeard() == frames);
    std::vector<float> left(frames), right(left);
    screen.copyNewest({left, right});
    float furthest = 0;
    for (std::size_t frame = 0; frame < left.size(); ++frame)
        furthest = std::max({furthest,
            std::abs(left[frame] - watched.left(1)[frame] - watched.left(15)[frame]),
            std::abs(right[frame] - watched.right(1)[frame] - watched.right(15)[frame])});
    CHECK(furthest < 0.00001f);
}

TEST_CASE("the screen gets silence from a filter in a pause, and nothing from one that no track goes through")
{
    FilterEffect effect(sampleRate);
    Tracks tracks(0.05);
    WatchedSound screen;
    effect.follow(asHeard(TrackFilter{}), {});
    effect.letThrough(tracks.blocks(), &screen);
    CHECK(screen.framesHeard() == 0);

    FilterEffect other(sampleRate);
    other.follow(asHeard(TrackFilter{}), onlyTrack(3));
    other.letThrough(tracks.blocks(), &screen);
    CHECK(screen.framesHeard() == static_cast<std::uint64_t>(tracks.frames));
    std::vector<float> left(100, 1), right(left);
    screen.copyNewest({left, right});
    CHECK(loudest(left) == 0);
    CHECK(loudest(right) == 0);
}

TEST_CASE("two filters one after the other leave what both let through")
{
    const TrackFilter low{.type = Type::low, .cutoff = Cutoff{2000}, .resonance = Resonance{0}};
    const TrackFilter high{.type = Type::high, .cutoff = Cutoff{500}, .resonance = Resonance{0}};
    const std::vector<double> tones{100, 1000, 9000};
    FilterEffect one(sampleRate);
    FilterEffect other(sampleRate);
    Tracks tracks(0.5);
    for (std::size_t track = 0; track < tones.size(); ++track)
        fillWithTone(tracks.blocks()[track], tones[track]);
    run(one, tracks, low, allTracks(1));
    run(other, tracks, high, allTracks(1));
    for (std::size_t track = 0; track < tones.size(); ++track) {
        const double expected = levelByFormula(low, tones[track]) + levelByFormula(high, tones[track]);
        CHECK(std::abs(levelAtTheEnd(tracks.left(track)) - expected) < 0.2);
    }
}

TEST_CASE("a new filter starts with its settings and does not move there")
{
    const TrackFilter filter{.type = Type::high, .cutoff = Cutoff{3000}, .resonance = Resonance{70}};
    Tracks tracks(0.01);
    fillWithNoise(tracks);
    const std::vector<float> before = copyOf(tracks.left(0));
    FilterEffect effect(sampleRate);
    run(effect, tracks, filter, allTracks(1));

    const double q = 0.7071 * std::pow(28.28, 0.7);
    const double g = std::tan(std::numbers::pi * 3000 / sampleRate);
    const double firstSample = before[0] * std::sqrt(0.7071 / q) / (1 + g * (g + 1 / q));
    CHECK(tracks.left(0)[0] == doctest::Approx(firstSample).epsilon(0.0001));
}

TEST_CASE("settings that change while no track goes through count at once")
{
    const TrackFilter before{.type = Type::high, .cutoff = Cutoff{5000}, .resonance = Resonance{90}};
    const TrackFilter after{.type = Type::low, .cutoff = Cutoff{300}, .resonance = Resonance{0}};
    const auto soundAfter = [&](const TrackFilter& start) {
        FilterEffect effect(sampleRate);
        Tracks tracks(0.1);
        fillWithNoise(tracks);
        run(effect, tracks, [&](int frame) {
            effect.follow(asHeard(frame < 480 ? start : after), frame < 960 ? Amounts{} : allTracks(1));
        });
        return copyOf(tracks.left(0));
    };
    CHECK(soundAfter(before) == soundAfter(after));
}

TEST_CASE("back at 12 dB, the filter gives the exact samples of one that never had 24 dB, after the next pause")
{
    const auto soundAfter = [](Slope before) {
        FilterEffect effect(sampleRate);
        Tracks tracks(0.6);
        fillWithNoise(tracks);
        for (const StereoBlock& block : tracks.blocks())
            block.part(4800, 9600).clear();
        run(effect, tracks, [&](int frame) {
            effect.follow(asHeard(TrackFilter{.slope = frame < 2400 ? before : Slope::of12}), allTracks(1));
        });
        return copyOf(tracks.left(2).subspan(14400));
    };
    CHECK((soundAfter(Slope::of24) == soundAfter(Slope::of12)));
}

TEST_CASE("nothing jumps when an amount or a setting changes, or when the filter is put in or taken out")
{
    TrackFilter usual{.cutoff = Cutoff{150}, .resonance = Resonance{0}};
    TrackFilter changed = usual;
    std::function<void(FilterEffect&, bool)> change
        = [&](FilterEffect& effect, bool isAfter) { effect.follow(asHeard(isAfter ? changed : usual), allTracks(1)); };

    SUBCASE("Type") { changed.type = Type::high; }
    SUBCASE("Type, to Band") { changed.type = Type::band; }
    SUBCASE("Cutoff") { changed.cutoff = Cutoff{Cutoff::highest}; }
    SUBCASE("Resonance") { changed.resonance = Resonance{100}; }
    SUBCASE("Resonance of High")
    {
        usual = {.type = Type::high, .cutoff = Cutoff{50}, .resonance = Resonance{0}};
        changed = {.type = Type::high, .cutoff = Cutoff{50}, .resonance = Resonance{100}};
    }
    SUBCASE("everything")
    {
        changed = {.type = Type::high, .cutoff = Cutoff{4000}, .resonance = Resonance{100}};
    }
    SUBCASE("24 dB") { changed.slope = Slope::of24; }
    SUBCASE("24 dB of High, with Resonance")
    {
        usual = {.type = Type::high, .cutoff = Cutoff{50}, .resonance = Resonance{80}};
        changed = {.type = Type::high, .cutoff = Cutoff{50}, .resonance = Resonance{80}, .slope = Slope::of24};
    }
    SUBCASE("back to 12 dB")
    {
        usual = {.cutoff = Cutoff{150}, .resonance = Resonance{60}, .slope = Slope::of24};
        changed = {.cutoff = Cutoff{150}, .resonance = Resonance{60}};
    }
    SUBCASE("the amount up")
    {
        change = [&](FilterEffect& effect, bool isAfter) {
            effect.follow(asHeard(usual), allTracks(isAfter ? 1.0f : 0.0f));
        };
    }
    SUBCASE("the amount down")
    {
        change = [&](FilterEffect& effect, bool isAfter) {
            effect.follow(asHeard(usual), allTracks(isAfter ? 0.0f : 1.0f));
        };
    }
    SUBCASE("put in")
    {
        change = [&](FilterEffect& effect, bool isAfter) {
            if (isAfter)
                effect.follow(asHeard(usual), allTracks(1));
            else
                effect.leave();
        };
    }
    SUBCASE("taken out")
    {
        change = [&](FilterEffect& effect, bool isAfter) {
            if (isAfter)
                effect.leave();
            else
                effect.follow(asHeard(usual), allTracks(1));
        };
    }

    // The change comes at different moments of the wave.
    for (const int when : {4800, 4920, 5040, 5160}) {
        FilterEffect effect(sampleRate);
        Tracks tracks(0.15);
        fillWithTone(tracks.blocks()[0], 100);
        const float steepestOfTone = steepest(tracks.left(0));
        run(effect, tracks, [&](int frame) { change(effect, frame >= when); }, 120);
        CHECK(steepest(tracks.left(0)) < 2 * steepestOfTone);
    }
}

TEST_CASE("what automation slides has arrived soon after its last value, and what a person moves takes longer")
{
    const auto soundAfter = [](int pieces, bool slides) {
        FilterEffect effect(sampleRate);
        HeardFilter filter;
        Amounts amounts{};
        for (int piece = 0; piece <= pieces; ++piece) { // In silence, so that only where it has got to is heard later.
            const float way = pieces == 0 ? 1 : static_cast<float>(piece) / static_cast<float>(pieces);
            filter = {.cutoff = {200 + 7800 * way, slides}, .resonance = {80 * way, slides}};
            amounts.fill({0.2f + 0.7f * way, slides});
            Tracks nothing(framesPerSlide / sampleRate);
            run(effect, nothing, [&](int) { effect.follow(filter, amounts); });
        }
        Tracks tracks(0.05);
        fillWithNoise(tracks);
        run(effect, tracks, [&](int) { effect.follow(filter, amounts); });
        return copyOf(tracks.left(0));
    };
    const std::vector<float> atRest = soundAfter(0, false);
    CHECK(soundAfter(100, true) == atRest);
    CHECK(soundAfter(100, false) != atRest);
}

TEST_CASE("a filter that is put in while a send slides comes in as slowly as at any other time")
{
    const auto soundWith = [](bool slides) {
        FilterEffect effect(sampleRate);
        Tracks tracks(0.1);
        fillWithNoise(tracks);
        Amounts amounts;
        amounts.fill({0.8f, slides});
        run(effect, tracks, [&](int frame) {
            if (frame >= 960 && (frame < 1920 || frame >= 2880)) // The second time, too.
                effect.follow(asHeard(TrackFilter{.cutoff = Cutoff{300}}), amounts);
            else
                effect.leave();
        });
        return copyOf(tracks.left(0));
    };
    CHECK((soundWith(true) == soundWith(false)));
}

TEST_CASE("the highest Resonance never grows, however fast Cutoff moves")
{
    for (const double rate : {8000.0, 44100.0, 192000.0}) {
        CAPTURE(rate);
        std::mt19937 dice(1);
        FilterEffect effect(rate);
        Tracks tracks(0.6, rate);
        fillWithNoise(tracks);
        for (const StereoBlock& block : tracks.blocks())
            block.part(tracks.frames / 2, tracks.frames - tracks.frames / 2).clear();
        const auto somewhere = [&](int) {
            const int cutoff = dice() % 2 == 0 ? Cutoff::lowest : Cutoff::highest;
            const auto type = types[dice() % types.size()];
            const auto slope = slopes[dice() % slopes.size()];
            effect.follow(
                asHeard(TrackFilter{
                    .type = type, .cutoff = Cutoff{cutoff}, .resonance = Resonance{100}, .slope = slope}),
                allTracks(1));
        };
        run(effect, tracks, somewhere, static_cast<int>(rate / 200));
        const std::span<const float> sound = tracks.left(0);
        const std::size_t half = sound.size() / 2;
        CHECK(loudest(sound) < 4);
        CHECK(loudest(sound.last(half / 2)) <= loudest(sound.subspan(half, half / 2)));
    }
}

TEST_CASE("it is silent soon after the last sound, and also after the longest ringing")
{
    FilterEffect effect(sampleRate);
    CHECK(effect.isSilent());
    const auto secondsToRing = [&](const TrackFilter& filter) {
        Tracks sound(0.5);
        fillWithNoise(sound);
        run(effect, sound, filter, allTracks(1));
        CHECK_FALSE(effect.isSilent());
        double seconds = 0;
        while (!effect.isSilent() && seconds < 10) {
            Tracks nothing(0.01);
            run(effect, nothing, filter, allTracks(1));
            seconds += 0.01;
        }
        Tracks nothing(0.1);
        run(effect, nothing, filter, allTracks(1));
        CHECK(loudest(nothing.left(0)) == 0.0f);
        return seconds;
    };
    CHECK(secondsToRing(TrackFilter{}) < 0.05);
    for (const Slope slope : slopes)
        CHECK(secondsToRing({.cutoff = Cutoff{Cutoff::lowest}, .resonance = Resonance{100}, .slope = slope}) < 5);
}

TEST_CASE("nothing rings on in a filter that all tracks have left")
{
    FilterEffect effect(sampleRate);
    Tracks tracks(0.1);
    fillWithNoise(tracks);
    const TrackFilter ringing{.cutoff = Cutoff{Cutoff::lowest}, .resonance = Resonance{100}};
    run(effect, tracks, ringing, allTracks(1));
    Tracks more(0.03);
    fillWithNoise(more);
    run(effect, more, [&](int) { effect.leave(); });
    CHECK(effect.isSilent());
}

TEST_CASE("blocks of any size give the same sound, also while everything changes")
{
    const auto soundIn = [](const std::function<int()>& blockSize) {
        std::mt19937 dice(3);
        FilterEffect effect(sampleRate);
        Tracks tracks(2);
        fillWithNoise(tracks);
        const std::vector<float> kick = copyOf(tracks.left(9)); // Half of it is no level, and counts as silence.
        for (const StereoBlock& block : tracks.blocks()) // With pauses, so that tracks fall silent between.
            for (int start = 9000; start < tracks.frames; start += 24000)
                block.part(start, 12000).clear();
        int done = 0;
        while (done < tracks.frames) {
            const TrackFilter filter{.type = types[dice() % types.size()],
                .cutoff = Cutoff{20 + static_cast<int>(dice() % 17000)},
                .resonance = Resonance{static_cast<int>(dice() % 101)},
                .wobble = Wobble{static_cast<int>(dice() % 3) * 40},
                .shape = static_cast<TrackFilter::Shape>(dice() % 4),
                .steps = WobbleSteps::at(static_cast<int>(dice() % WobbleSteps::count)),
                .follow = Follow{static_cast<int>(dice() % 3) * 50 - 50},
                .sidechain = Sidechain{static_cast<int>(dice() % 2) * 10}};
            Amounts amounts{};
            const bool isUsed = dice() % 3 != 0;
            for (HeardValue& amount : amounts)
                amount.now = isUsed && dice() % 2 == 0 ? static_cast<float>(dice() % 101) / 100 : 0.0f;
            const bool leaves = dice() % 4 == 0;
            const int next = std::min(tracks.frames, done + 1 + static_cast<int>(dice() % 3000));
            while (done < next) {
                const int frames = std::min(blockSize(), next - done);
                if (leaves)
                    effect.leave();
                else
                    effect.follow(asHeard(filter), amounts, 1500);
                Sidechains sidechains;
                const auto kickSlice = std::span(kick).first(static_cast<std::size_t>(done + frames));
                sidechains.sounds[9] = {kickSlice, kickSlice};
                effect.letThrough(tracks.part(done, frames), {}, std::nullopt, sidechains);
                done += frames;
            }
        }
        std::vector<float> all;
        for (const StereoBlock& block : tracks.blocks())
            for (const std::span<float> side : {block.left, block.right})
                all.insert(all.end(), side.begin(), side.end());
        return all;
    };
    const std::vector<float> inLargeBlocks = soundIn([] { return 4096; });
    CHECK(inLargeBlocks == soundIn([] { return 1; }));
    CHECK(inLargeBlocks == soundIn([dice = std::mt19937(5)]() mutable { return 1 + static_cast<int>(dice() % 700); }));
}

TEST_CASE("the filter takes no memory on the sound thread")
{
    FilterEffect effect(sampleRate);
    Tracks tracks(0.1);
    fillWithNoise(tracks);
    const TrackBlocks blocks = tracks.blocks();
    WatchedSound screen;
    const std::size_t before = allocationsOnThisThread();
    effect.follow(asHeard(TrackFilter{}), allTracks(0.5f));
    effect.letThrough(blocks);
    effect.letThrough(blocks, &screen);
    effect.follow(asHeard(TrackFilter{.type = Type::high, .cutoff = Cutoff{50}, .follow = Follow{50}}), allTracks(1));
    effect.letThrough(blocks);
    effect.leave();
    effect.letThrough(blocks);
    CHECK(effect.isSilent());
    CHECK(allocationsOnThisThread() == before);
}
