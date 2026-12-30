#include "synth/mix/MaximizerEffect.h"

#include "synth/mix/Limiter.h"
#include "synth/mix/PeaksBetween.h"
#include "tests/support/AllocationCount.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <limits>
#include <numbers>
#include <random>
#include <span>
#include <vector>

using namespace iconsequence;

namespace {

constexpr double usualRate = 48000;
constexpr int usualDelay = 144; // 3 ms.

/// A test names only the settings that it is about.
struct Settings {
    HeardValue loudness{0};
    HeardValue ceiling{-1};
    HeardValue release{150};
    bool isOn = true;
    bool compare = false;

    operator HeardMaximizer() const
    {
        return {.loudness = loudness, .ceiling = ceiling, .release = release, .isOn = isOn, .compare = compare};
    }
};
constexpr Settings off{.isOn = false};

struct Stereo {
    std::vector<float> left;
    std::vector<float> right;

    explicit Stereo(int frameCount) : left(static_cast<std::size_t>(frameCount)), right(left) {}

    int frames() const { return static_cast<int>(left.size()); }
    StereoBlock part(int start, int count) { return StereoBlock{left, right}.part(start, count); }

    friend bool operator==(const Stereo&, const Stereo&) = default;
};

Stereo bothSides(int frames, const std::function<double(int)>& sample)
{
    Stereo sound(frames);
    for (int frame = 0; frame < frames; ++frame)
        sound.left[static_cast<std::size_t>(frame)] = static_cast<float>(sample(frame));
    sound.right = sound.left;
    return sound;
}

Stereo tone(double hertz, double level, int frames, double rate = usualRate)
{
    return bothSides(frames,
                     [&](int frame) { return level * std::sin(2 * std::numbers::pi * hertz * frame / rate + 0.1); });
}

/// Each side has a noise of its own.
Stereo noise(float level, int frames)
{
    std::mt19937 dice(1);
    Stereo sound(frames);
    for (std::vector<float>* side : {&sound.left, &sound.right})
        for (float& sample : *side)
            sample = level * (static_cast<float>(dice() % 2001) / 1000 - 1);
    return sound;
}

/// Lets everything through in blocks. `follow` gets the first frame of each.
void run(MaximizerEffect& effect, Stereo& sound, const std::function<void(int)>& follow, int block = 480)
{
    for (int done = 0; done < sound.frames(); done += block) {
        follow(done);
        effect.letThrough(sound.part(done, std::min(block, sound.frames() - done)));
    }
}

void run(MaximizerEffect& effect, Stereo& sound, const Settings& settings)
{
    run(effect, sound, [&](int) { effect.follow(settings); });
}

Stereo afterwards(Stereo sound, const Settings& settings, double rate = usualRate)
{
    MaximizerEffect effect(rate);
    run(effect, sound, settings);
    return sound;
}

/// The same sound as late as it comes out.
Stereo late(const Stereo& sound, int by = usualDelay)
{
    Stereo later(sound.frames());
    std::copy(sound.left.begin(), sound.left.end() - by, later.left.begin() + by);
    std::copy(sound.right.begin(), sound.right.end() - by, later.right.begin() + by);
    return later;
}

float loudest(std::span<const float> sound)
{
    float most = 0;
    for (const float sample : sound)
        most = std::max(most, std::abs(sample));
    return most;
}

float loudest(const Stereo& sound)
{
    return std::max(loudest(sound.left), loudest(sound.right));
}

double inDecibels(double level)
{
    return 20 * std::log10(level);
}

/// How high the swings of a tone go in its second half, and how much of that half is anything else, in decibels.
struct Swings {
    double level;
    double dirt;
};
Swings swingsOf(const std::vector<float>& sound, double hertz, double rate = usualRate)
{
    const std::size_t start = sound.size() / 2;
    const auto phase = [&](std::size_t frame) {
        return 2 * std::numbers::pi * hertz * static_cast<double>(frame) / rate;
    };
    // The two parts that fit best, although the half may not hold whole swings.
    double ss = 0, cc = 0, sc = 0, s = 0, c = 0;
    for (std::size_t frame = start; frame < sound.size(); ++frame) {
        const double sine = std::sin(phase(frame)), cosine = std::cos(phase(frame));
        ss += sine * sine, cc += cosine * cosine, sc += sine * cosine;
        s += sine * static_cast<double>(sound[frame]), c += cosine * static_cast<double>(sound[frame]);
    }
    const double a = (s * cc - c * sc) / (ss * cc - sc * sc), b = (c * ss - s * sc) / (ss * cc - sc * sc);
    double rest = 0;
    for (std::size_t frame = start; frame < sound.size(); ++frame)
        rest +=
            std::pow(static_cast<double>(sound[frame]) - a * std::sin(phase(frame)) - b * std::cos(phase(frame)), 2);
    const double level = std::hypot(a, b);
    return {level, 10 * std::log10(rest / static_cast<double>(sound.size() - start) / (level * level / 2))};
}

/// What each sample of a sound that stands still at 0.1 is multiplied by, when one sample in it is a peak of 2.
constexpr int peakFrame = 4800;
std::vector<double> gainsAround(const Settings& settings)
{
    const Stereo after =
        afterwards(bothSides(96000, [](int frame) { return frame == peakFrame ? 2.0 : 0.1; }), settings);
    std::vector<double> gains;
    for (const float sample : std::span(after.left).subspan(usualDelay))
        gains.push_back(static_cast<double>(sample) / static_cast<double>(0.1f));
    gains[peakFrame] /= 20;
    return gains;
}

} // namespace

TEST_CASE("all sound comes out 3 ms late")
{
    for (const double rate : {44100.0, 48000.0, 96000.0, 192000.0}) {
        CAPTURE(rate);
        const int delay = MaximizerEffect::delayFrames(rate);
        CHECK(std::abs(1000 * delay / rate - 3) < 0.02);
        const Stereo sound = noise(0.3f, 4800);
        CHECK(afterwards(sound, {}, rate) == late(sound, delay));
    }
}

TEST_CASE("at a very low rate, it looks ahead for a few samples more, and holds back all the same")
{
    for (const double rate : {1000.0, 2000.0, 8000.0}) {
        CAPTURE(rate);
        const int delay = MaximizerEffect::delayFrames(rate);
        CHECK(delay >= PeaksBetween::lateBy);
        const Stereo sound = noise(0.3f, 4800);
        CHECK(afterwards(sound, {}, rate) == late(sound, delay));
        const Stereo loud = afterwards(sound, {.loudness{24}}, rate);
        CHECK(loudest(loud) > 0.5f);
        CHECK(loudest(loud) <= Limiter::ceiling);
    }
}

TEST_CASE("the values of a song are heard in decibels and milliseconds")
{
    const HeardMaximizer heard = asHeard(Maximizer{.loudness = MaximizerLoudness{13},
        .ceiling = MaximizerCeiling{-5},
        .release = MaximizerRelease{320},
        .isOn = false});
    CHECK(heard == HeardMaximizer{.loudness = {6.5f}, .ceiling = {-2.5f}, .release = {320}, .isOn = false});
    CHECK(asHeard(Maximizer{}).isOn);
}

TEST_CASE("a sound keeps its exact samples")
{
    SUBCASE("below Ceiling with Loudness at 0 dB, also between the samples")
    {
        const Stereo sound = noise(0.35f, 48000);
        CHECK(afterwards(sound, {}) == late(sound));
    }
    SUBCASE("while it goes past, however loud it is")
    {
        const Stereo sound = noise(4, 48000);
        Stereo after = sound;
        MaximizerEffect effect(usualRate);
        run(effect, after, off);
        CHECK(after == late(sound));
    }
    SUBCASE("again after a peak, as soon as Release is over")
    {
        const std::vector<double> gains = gainsAround({.release{10}});
        CHECK(gains[peakFrame + 960] < 1);
        CHECK(std::ranges::all_of(std::span(gains).subspan(peakFrame + 9600), [](double gain) { return gain == 1; }));
    }
}

TEST_CASE("Loudness makes the sound louder by as much as it says")
{
    const Stereo sound = noise(0.01f, 48000);
    for (const float decibels : {0.5f, 6.0f, 24.0f}) {
        CAPTURE(decibels);
        const double louder = loudest(afterwards(sound, {.loudness{decibels}})) / loudest(sound);
        CHECK(std::abs(inDecibels(louder) - decibels) < 0.001);
    }
}

TEST_CASE("no sample is ever above Ceiling")
{
    const auto kicks = [](double rate) {
        return bothSides(static_cast<int>(rate), [rate](int frame) {
            const double seconds = std::fmod(frame / rate, 0.21);
            return 1.5 * std::exp(-seconds / 0.05) * std::sin(2 * std::numbers::pi * 60 * seconds + 1);
        });
    };
    const auto square = [](double rate) {
        return bothSides(static_cast<int>(rate),
                         [rate](int frame) { return std::fmod(frame * 90 / rate, 1) < 0.5 ? 1 : -1; });
    };
    for (const double rate : {8000.0, 44100.0, 192000.0})
        for (const float decibels : {-12.0f, -5.5f, -1.0f})
            for (const Stereo& sound : {noise(2, static_cast<int>(rate)), kicks(rate), square(rate)}) {
                CAPTURE(rate);
                CAPTURE(decibels);
                const float most = loudest(afterwards(sound, {.loudness{24}, .ceiling{decibels}, .release{10}}, rate));
                CHECK(inDecibels(most) < decibels + 0.0001);
                CHECK(inDecibels(most)
                      > decibels - 2.5); // With noise, the peaks between the samples are that much higher.
            }
}

TEST_CASE("no sample is above the highest Ceiling while everything moves")
{
    std::mt19937 dice(1);
    MaximizerEffect effect(usualRate);
    Stereo sound = noise(1, 96000);
    run(effect, sound, [&](int) {
        const auto any = [&](int most) { return static_cast<float>(dice() % static_cast<unsigned>(most + 1)); };
        effect.follow(Settings{.loudness{any(24)}, .ceiling{-1 - any(11)}, .release{10 + any(990)}});
    });
    CHECK(loudest(sound) <= Limiter::ceiling);

    // And as soon as a lower one has arrived, none is above that one.
    sound = noise(1, 4800);
    run(effect, sound, Settings{.loudness{24}, .ceiling{-12}});
    CHECK(inDecibels(loudest(std::span(sound.left).subspan(960 + usualDelay))) < -12 + 0.0001);
}

TEST_CASE("the limiter at the end finds nothing to do after it")
{
    Stereo sound = afterwards(noise(1, 48000), {.loudness{12}});
    const Stereo before = sound;
    Limiter limiter(usualRate);
    limiter.process(sound.part(0, sound.frames()));
    CHECK(sound == late(before, limiter.delayFrames()));
}

TEST_CASE("peaks between two samples hardly get above Ceiling")
{
    for (const double hertz : {1000.0, 5000.0, 12000.0, 15001.0, 18001.0}) {
        CAPTURE(hertz);
        const Stereo after = afterwards(tone(hertz, 1, 48000), {.loudness{12}});
        const double over = inDecibels(swingsOf(after.left, hertz).level) + 1;
        MESSAGE("values: a tone of ", hertz, " Hz gets ", over, " dB above Ceiling, its samples ",
                inDecibels(loudest(after)) + 1, " dB");
        CHECK(over < 0.2);
        CHECK(over > -0.1);
    }
}

TEST_CASE("the first peaks between two samples are held back as much as all after them")
{
    // Swings of four samples that all miss the peak. The right side is so quiet that it shows what both are multiplied
    // by, also where the left one is kept at Ceiling.
    constexpr int start = 4800;
    Stereo sound = bothSides(9600, [](int frame) {
        return frame < start ? 0 : 1.2 * std::sin(std::numbers::pi * (frame - start + 0.5) / 2);
    });
    for (float& sample : sound.right)
        sample /= 100;
    const Stereo after = afterwards(sound, {});
    const auto gainAt = [&](int frame) {
        const auto place = static_cast<std::size_t>(frame);
        return after.right[place + usualDelay] / sound.right[place];
    };
    const float later = gainAt(start + 2400);
    REQUIRE(later < 0.8f);
    for (int frame = start; frame < start + 2400; ++frame)
        if (gainAt(frame) > 1.001f * later)
            FAIL_CHECK("too little is held back " << frame - start << " frames after the start");
}

TEST_CASE("a bass is held back evenly, so it stays clean")
{
    for (const double hertz : {27.5, 41.2, 55.0, 110.0}) {
        CAPTURE(hertz);
        for (const float release : {10.0f, 150.0f}) {
            CAPTURE(release);
            const Stereo after = afterwards(tone(hertz, 1, 96000), {.loudness{6}, .release{release}});
            const Swings swings = swingsOf(after.left, hertz);
            CHECK(swings.dirt < -90);
            CHECK(std::abs(inDecibels(swings.level) + 1) < 0.01);
        }
    }
}

TEST_CASE("it turns the sound down smoothly before a peak, holds it, and lets go")
{
    const std::vector<double> gains = gainsAround({});
    const double lowest = std::ranges::min(gains);
    CHECK(lowest == doctest::Approx(Limiter::ceiling / 2).epsilon(0.001));
    CHECK(gains[peakFrame] == doctest::Approx(lowest).epsilon(0.001));
    CHECK(gains[peakFrame - usualDelay - 1] == 1); // It looks no further ahead.
    for (std::size_t frame = 1; frame <= peakFrame; ++frame)
        if (gains[frame] > gains[frame - 1] + 1e-6 || gains[frame] < gains[frame - 1] - 0.005)
            FAIL_CHECK("a jump " << peakFrame - frame << " frames before the peak");
    CHECK(gains[peakFrame + 816] == doctest::Approx(lowest).epsilon(0.001)); // 17 ms later.
    CHECK(gains[peakFrame + 1344] > lowest + 0.01);
}

TEST_CASE("after the time of Release, about two thirds have come back")
{
    for (const float release : {10.0f, 150.0f, 1000.0f}) {
        CAPTURE(release);
        const std::vector<double> gains = gainsAround({.release{release}});
        // It holds on for between 20 and 21 ms, and an average begins to change before that.
        const auto later = static_cast<std::size_t>(usualRate * (0.0194 + static_cast<double>(release) / 1000));
        const double left = (1 - gains[peakFrame + later]) / (1 - std::ranges::min(gains));
        CHECK(left == doctest::Approx(std::exp(-1)).epsilon(0.02));
    }
}

TEST_CASE("both sides are held back together")
{
    Stereo sound = tone(440, 1, 48000);
    for (float& sample : sound.right)
        sample *= 0.125f;
    const Stereo after = afterwards(sound, {.loudness{12}});
    CHECK(loudest(after.left) > 0.88f);
    for (std::size_t frame = 0; frame < after.left.size(); ++frame)
        if (std::abs(after.right[frame] - 0.125f * after.left[frame]) > 1e-6f)
            FAIL_CHECK("the sides differ at frame " << frame);
}

TEST_CASE("it says how many decibels it holds back, without Loudness")
{
    MaximizerEffect effect(usualRate);
    Squash shown;
    Stereo quiet = tone(440, 0.1, 9600);
    effect.follow(Settings{.loudness{12}});
    effect.letThrough(quiet.part(0, 9600), &shown);
    CHECK(shown.most == 0);
    CHECK(shown.last == 0);

    Stereo loud = tone(440, 1, 9600);
    effect.letThrough(loud.part(0, 9600), &shown);
    CHECK(std::abs(shown.most - 13) < 0.05f);
    CHECK(std::abs(shown.last - 13) < 0.05f);

    quiet = tone(440, 0.1, 9600);
    Squash later;
    effect.letThrough(quiet.part(0, 9600), &later);
    CHECK(std::abs(later.most - 13) < 0.05f); // Until it lets go.
    CHECK(later.last > 0);
    CHECK(later.last < 5);

    effect.follow(Settings{.loudness{12}, .isOn = false});
    loud = tone(440, 1, 9600);
    effect.letThrough(loud.part(0, 9600), &later);
    later.most = 0;
    effect.letThrough(loud.part(0, 9600), &later);
    CHECK(later.most == 0);
    CHECK(later.last == 0);
}

TEST_CASE("nothing comes out of silence, and it is silent again soon after the last sound")
{
    MaximizerEffect effect(usualRate);
    CHECK(effect.isSilent());
    Stereo nothing(4800);
    run(effect, nothing, Settings{.loudness{24}});
    CHECK(loudest(nothing) == 0);
    CHECK(effect.isSilent());

    Stereo sound = noise(1, 4800);
    run(effect, sound, Settings{.loudness{24}});
    CHECK_FALSE(effect.isSilent());
    run(effect, nothing, Settings{.loudness{24}});
    CHECK(effect.isSilent());
    CHECK(nothing.left[usualDelay - 1] != 0);
    CHECK(loudest(std::span(nothing.left).subspan(usualDelay)) == 0);
}

TEST_CASE("it is silent exactly when its last sample is out, and at rest later")
{
    MaximizerEffect effect(usualRate);
    Stereo sound = noise(1, 4800);
    std::ranges::fill(sound.left, 0.0f); // One side is enough.
    run(effect, sound, Settings{.loudness{24}});
    Stereo nothing(usualDelay - 1), one(1);
    run(effect, nothing, Settings{.loudness{24}});
    CHECK_FALSE(effect.isSilent());
    run(effect, one, Settings{.loudness{24}});
    CHECK(one.right[0] != 0);
    CHECK(effect.isSilent());
    CHECK_FALSE(effect.isAtRest());
    effect.clear();
    CHECK(effect.isAtRest());
}

TEST_CASE("after a silence and a fresh start, a sound comes out as from a new one")
{
    const Stereo sound = noise(1, 4800);
    const Settings settings{.loudness{12}, .release{1000}};
    const Stereo expected = afterwards(sound, settings);
    MaximizerEffect effect(usualRate);
    Stereo before = noise(4, 5000);
    Stereo pause(usualDelay); // As short as it can be.
    run(effect, before, Settings{.loudness{24}, .ceiling{-12}});
    run(effect, pause, settings);
    MaximizerEffect other = effect;

    effect.startAfresh();
    MaximizerEffect silent = effect;
    Squash shown;
    silent.letThrough(pause.part(0, usualDelay), &shown);
    CHECK(shown.most == 0); // The screen shows nothing of the time before.
    CHECK(shown.last == 0);
    Stereo after = sound;
    run(effect, after, settings);
    CHECK(after == expected);

    after = sound;
    run(other, after, settings);
    CHECK_FALSE(after == expected); // Otherwise it still lets go.
}

TEST_CASE("nothing jumps when a setting changes, or when the effect is put in or taken out")
{
    Settings usual;
    Settings changed;
    std::function<void(MaximizerEffect&, bool)> change = [&](MaximizerEffect& effect, bool isAfter) {
        effect.follow(isAfter ? changed : usual);
    };
    SUBCASE("Loudness up")
    {
        changed.loudness = {24};
    }
    SUBCASE("Loudness down")
    {
        usual.loudness = {24};
    }
    SUBCASE("Ceiling down")
    {
        usual.loudness = changed.loudness = {12};
        changed.ceiling = {-12};
    }
    SUBCASE("Ceiling up")
    {
        usual = {.loudness{12}, .ceiling{-12}};
        changed = {.loudness{12}};
    }
    SUBCASE("Release")
    {
        usual = {.loudness{12}, .release{1000}};
        changed = {.loudness{12}, .release{10}};
    }
    SUBCASE("put in, and taken out")
    {
        bool isPutIn = false;
        SUBCASE("in")
        {
            isPutIn = true;
        }
        SUBCASE("out")
        {
            isPutIn = false;
        }
        usual.loudness = {12};
        change = [&, isPutIn](MaximizerEffect& effect, bool isAfter) {
            usual.isOn = isAfter == isPutIn;
            effect.follow(usual);
        };
    }

    // A sound that stands still shows each jump of the gain, and the peaks beside it show what Ceiling does.
    for (const double level : {0.1, 0.5}) {
        CAPTURE(level);
        Stereo sound = bothSides(19200, [&](int) { return level; });
        MaximizerEffect effect(usualRate);
        run(effect, sound, [&](int frame) { change(effect, frame >= 9600); }, 120);
        float widest = 0;
        for (std::size_t frame = 1000; frame < sound.left.size(); ++frame)
            widest = std::max(widest, std::abs(sound.left[frame] - sound.left[frame - 1]));
        MESSAGE("values: the widest step is ", widest);
        CHECK(widest < 0.02f * loudest(std::span(sound.left).subspan(1000)));
    }
}

TEST_CASE("switched on, it is soon as if it had never been off, with the settings that came in the meantime")
{
    const Stereo sound = tone(220, 0.2, 28800);
    const auto afterChanges = [&](bool isOffAtFirst) {
        Stereo changed = sound;
        MaximizerEffect effect(usualRate);
        run(effect, changed, [&](int frame) {
            const HeardValue loudness{frame < 9600 ? 24.0f : 12.0f};
            effect.follow(Settings{.loudness = loudness, .isOn = !isOffAtFirst || frame >= 19200});
        });
        return changed;
    };
    const Stereo switchedOn = afterChanges(true), alwaysOn = afterChanges(false);
    constexpr int onItsWay = 960 + usualDelay; // On fades in for 20 ms.
    const auto after = [](const Stereo& all) { return std::span(all.left).subspan(19200 + onItsWay); };
    CHECK(std::ranges::equal(after(switchedOn), after(alwaysOn)));
}

TEST_CASE("what automation slides has arrived soon after its last value, and what a person moves takes longer")
{
    const auto soundAfter = [](int pieces, bool slides) {
        MaximizerEffect effect(usualRate);
        Stereo quiet = tone(440, 0.01, framesPerSlide);
        Settings settings;
        for (int piece = 0; piece <= pieces; ++piece) {
            const float way = pieces == 0 ? 1 : static_cast<float>(piece) / static_cast<float>(pieces);
            settings = {.loudness{12 * way, slides}, .ceiling{-1 - 5 * way, slides}};
            Stereo some = quiet;
            run(effect, some, settings);
        }
        for (int piece = 0; piece < (pieces == 0 ? 100 : 0); ++piece) {
            Stereo some = quiet;
            run(effect, some, settings);
        }
        Stereo sound = noise(1, 2400);
        run(effect, sound, settings);
        sound.left.erase(sound.left.begin(), sound.left.begin() + usualDelay);
        return sound.left;
    };
    const std::vector<float> atRest = soundAfter(0, false);
    CHECK(soundAfter(100, true) == atRest);
    CHECK(soundAfter(100, false) != atRest);
}

TEST_CASE("settings that change in silence count at once")
{
    const auto soundAfter = [](const Settings& start) {
        MaximizerEffect effect(usualRate);
        Stereo nothing(480);
        run(effect, nothing, start);
        Stereo sound = noise(1, 4800);
        run(effect, sound, Settings{.loudness{6}});
        return sound;
    };
    CHECK(soundAfter({.loudness{24}, .ceiling{-12}, .release{1000}}) == soundAfter({.loudness{6}}));
}

TEST_CASE("a broken sample leaves nothing behind")
{
    float broken = 0;
    SUBCASE("infinite")
    {
        broken = std::numeric_limits<float>::infinity();
    }
    SUBCASE("infinite below 0")
    {
        broken = -std::numeric_limits<float>::infinity();
    }
    SUBCASE("not a number")
    {
        broken = std::numeric_limits<float>::quiet_NaN();
    }
    SUBCASE("as large as a number can be")
    {
        broken = std::numeric_limits<float>::max();
    }

    Stereo sound = noise(0.3f, 4800);
    Stereo expected = sound;
    expected.left[1000] = 0;
    sound.left[1000] = broken;
    CHECK(afterwards(sound, {.loudness{12}}) == afterwards(expected, {.loudness{12}}));
}

TEST_CASE("the largest sample that is not broken is held back like any other")
{
    Stereo sound = noise(0.3f, 96000);
    sound.left[1000] = 0.9e12f;
    MaximizerEffect effect(usualRate);
    Squash shown;
    effect.follow(Settings{.loudness{24}, .release{10}});
    effect.letThrough(sound.part(0, sound.frames()), &shown);
    CHECK(loudest(sound) <= Limiter::ceiling);
    CHECK(loudest(std::span(sound.left).last(48000)) > 0.6f);
    CHECK(std::isfinite(shown.most));
}

TEST_CASE("a setting outside of its range counts as the end of the range")
{
    constexpr float notANumber = std::numeric_limits<float>::quiet_NaN();
    constexpr float infinite = std::numeric_limits<float>::infinity();
    const Stereo sound = noise(0.5f, 9600);
    const auto isTheSame = [&](const Settings& wrong, const Settings& right) {
        return afterwards(sound, wrong) == afterwards(sound, right);
    };
    for (const float low : {-100.0f, -infinite, notANumber}) {
        CAPTURE(low);
        CHECK(isTheSame({.loudness{low}}, {.loudness{0}}));
        CHECK(isTheSame({.loudness{6}, .ceiling{low}}, {.loudness{6}, .ceiling{-12}}));
        CHECK(isTheSame({.loudness{6}, .release{low}}, {.loudness{6}, .release{10}}));
    }
    for (const float high : {5000.0f, infinite}) {
        CAPTURE(high);
        CHECK(isTheSame({.loudness{high}}, {.loudness{24}}));
        CHECK(isTheSame({.loudness{6}, .ceiling{high}}, {.loudness{6}, .ceiling{-1}}));
        CHECK(isTheSame({.loudness{6}, .release{high}}, {.loudness{6}, .release{1000}}));
    }
}

TEST_CASE("blocks of any size give the same sound, also while everything changes")
{
    const auto soundIn = [](const std::function<int()>& blockSize) {
        std::mt19937 dice(3);
        MaximizerEffect effect(usualRate);
        Stereo sound = noise(0.8f, 96000);
        for (int start = 6000; start + 9000 < sound.frames(); start += 21000) // With pauses, so that it falls silent.
            sound.part(start, 9000).clear();
        int done = 0;
        while (done < sound.frames()) {
            const auto any = [&](int most) { return static_cast<float>(dice() % static_cast<unsigned>(most + 1)); };
            const Settings settings{
                .loudness{any(24)}, .ceiling{-1 - any(11)}, .release{10 + any(500)}, .isOn = dice() % 4 != 0};
            const int next = std::min(sound.frames(), done + 1 + static_cast<int>(dice() % 3000));
            while (done < next) {
                const int frames = std::min(blockSize(), next - done);
                effect.follow(settings);
                effect.letThrough(sound.part(done, frames));
                done += frames;
            }
        }
        return sound;
    };
    const Stereo inLargeBlocks = soundIn([] { return 4096; });
    CHECK(inLargeBlocks == soundIn([] { return 1; }));
    CHECK(inLargeBlocks == soundIn([dice = std::mt19937(5)]() mutable { return 1 + static_cast<int>(dice() % 700); }));
}

TEST_CASE("it takes no memory on the sound thread")
{
    MaximizerEffect effect(usualRate);
    Stereo sound = noise(1, 4800);
    const StereoBlock block = sound.part(0, 4800);
    Squash shown;
    float lufs = lufsSilent;
    const std::size_t before = allocationsOnThisThread();
    effect.follow(Settings{.loudness{12}});
    effect.letThrough(block, &shown, &lufs);
    effect.follow(Settings{.loudness{12}, .compare = true});
    effect.letThrough(block, &shown, &lufs);
    effect.follow(off);
    effect.letThrough(block, &shown, &lufs);
    effect.startAfresh();
    CHECK(allocationsOnThisThread() == before);
}

TEST_CASE("Chick measures accurate 3-second short-term K-weighted LUFS on its output")
{
    for (const double rate : {44100.0, 48000.0, 96000.0}) {
        CAPTURE(rate);
        MaximizerEffect effect(rate);
        // -20 dBFS stereo 997 Hz sine + +6 dB Loudness -> -14.0 LUFS output (below -1 dBFS ceiling).
        const double amp = std::pow(10.0, -20.0 / 20.0);
        Stereo sound = tone(997.0, amp, static_cast<int>(std::lround(rate * 3.2)), rate);
        float reportedLufs = lufsSilent;
        effect.follow(Settings{.loudness{6}});
        for (int done = 0; done < sound.frames(); done += 480)
            effect.letThrough(sound.part(done, std::min(480, sound.frames() - done)), nullptr, &reportedLufs);
        CHECK(std::abs(static_cast<double>(reportedLufs) - (-14.0)) <= 0.2);
        CHECK(reportedLufs == effect.shortTermLufs());

        // Switching Chick off clears the readout to silent sentinel.
        effect.follow(off);
        Stereo more = tone(997.0, amp, static_cast<int>(std::lround(rate * 0.2)), rate);
        effect.letThrough(more.part(0, more.frames()), nullptr, &reportedLufs);
        CHECK(reportedLufs == lufsSilent);
    }
}

TEST_CASE("Compare outputs latency-aligned dry input gain-matched to Chick smoothed loudness")
{
    // Dynamic stereo pulse train (quiet sustain + loud peaks) so Chick actually limits peaks while raising average loudness.
    const auto makeDynamic = [](int frames) {
        return bothSides(frames, [](int frame) {
            const double t = static_cast<double>(frame) / usualRate;
            const double beat = std::fmod(t, 0.25);
            const double env = 0.08 + 0.55 * std::exp(-beat / 0.015);
            return env * std::sin(2.0 * std::numbers::pi * 997.0 * t);
        });
    };
    const int frames = static_cast<int>(usualRate * 4.0);
    const Stereo input = makeDynamic(frames);
    const Settings wetSettings{.loudness{12}, .ceiling{-1}, .release{100}, .isOn = true, .compare = false};
    const Settings cmpSettings{.loudness{12}, .ceiling{-1}, .release{100}, .isOn = true, .compare = true};

    Stereo wet = input;
    Stereo compared = input;
    MaximizerEffect wetFx(usualRate);
    MaximizerEffect cmpFx(usualRate);
    run(wetFx, wet, wetSettings);
    // Run Compare after 1 s so both start matched, then measure over the last 2 seconds.
    run(cmpFx, compared, [&](int frame) { cmpFx.follow(frame >= 48000 ? cmpSettings : wetSettings); });

    const auto rmsOf = [](const Stereo& s, int start, int count) {
        double sum = 0;
        for (int i = start; i < start + count; ++i) {
            const double l = s.left[static_cast<std::size_t>(i)];
            const double r = s.right[static_cast<std::size_t>(i)];
            sum += l * l + r * r;
        }
        return std::sqrt(sum / static_cast<double>(2 * count));
    };
    const int start = static_cast<int>(usualRate * 2.0);
    const int len = static_cast<int>(usualRate * 2.0);
    const double wetDb = inDecibels(rmsOf(wet, start, len));
    const double cmpDb = inDecibels(rmsOf(compared, start, len));
    const double dryDb = inDecibels(rmsOf(input, start - usualDelay, len));
    // Wet is much louder than raw dry, and Compare matches wet within 0.5 dB.
    CHECK(wetDb > dryDb + 6.0);
    CHECK(std::abs(cmpDb - wetDb) <= 0.5);

    // Compare preserves dry crest factor (higher peak-to-RMS ratio than limited wet) and is latency-aligned to late(input).
    const Stereo delayedDry = late(input);
    double dotAt0 = 0, dotAt1 = 0, dotAtMinus1 = 0;
    for (int i = start; i < start + 4800; ++i) {
        const auto idx = static_cast<std::size_t>(i);
        dotAt0 += static_cast<double>(compared.left[idx]) * delayedDry.left[idx];
        dotAt1 += static_cast<double>(compared.left[idx]) * delayedDry.left[idx + 1];
        dotAtMinus1 += static_cast<double>(compared.left[idx]) * delayedDry.left[idx - 1];
    }
    CHECK(dotAt0 > dotAt1);
    CHECK(dotAt0 > dotAtMinus1);

    // Compare differs from limited wet (dry is not squashed like wet).
    double maxDiff = 0;
    for (int i = start; i < start + 4800; ++i)
        maxDiff = std::max(maxDiff, std::abs(static_cast<double>(compared.left[static_cast<std::size_t>(i)])
                                             - static_cast<double>(wet.left[static_cast<std::size_t>(i)])));
    CHECK(maxDiff > 0.05);
}

TEST_CASE("toggling Compare crossfades smoothly without clicks, respects safety ceiling, and never boosts silence")
{
    SUBCASE("click-free crossfade on toggle ON and OFF")
    {
        Stereo sound = bothSides(48000, [](int) { return 0.15; });
        MaximizerEffect effect(usualRate);
        run(
            effect, sound,
            [&](int frame) {
                const bool compareOn = frame >= 16000 && frame < 32000;
                effect.follow(Settings{.loudness{12}, .ceiling{-6}, .isOn = true, .compare = compareOn});
            },
            120);
        float widest = 0;
        for (std::size_t frame = 1000; frame < sound.left.size(); ++frame)
            widest = std::max(widest, std::abs(sound.left[frame] - sound.left[frame - 1]));
        CHECK(widest < 0.02f * loudest(std::span(sound.left).subspan(1000)));
    }

    SUBCASE("silence and near-silence noise floor are never boosted by Compare")
    {
        // -80 dBFS noise floor with +24 dB Loudness.
        const float floorAmp = static_cast<float>(std::pow(10.0, -80.0 / 20.0));
        Stereo quiet = noise(floorAmp, 48000);
        Stereo after = quiet;
        MaximizerEffect effect(usualRate);
        run(effect, after, Settings{.loudness{24}, .isOn = true, .compare = true});
        // After crossfade settles, Compare output stays near unity gain (no +24 dB boost).
        CHECK(loudest(std::span(after.left).subspan(4800)) <= floorAmp * 1.5f);
    }

    SUBCASE("safety ceiling protects against extreme dry transients under heavy gain match")
    {
        // Steady quiet body with huge periodic 0 dBFS spikes, +24 dB Loudness.
        Stereo spikes = bothSides(96000, [](int frame) { return frame % 2400 == 0 ? 1.0 : 0.05; });
        MaximizerEffect effect(usualRate);
        run(effect, spikes, Settings{.loudness{24}, .ceiling{-1}, .release{10}, .isOn = true, .compare = true});
        CHECK(loudest(std::span(spikes.left).subspan(4800)) <= 1.0f);
    }
}
