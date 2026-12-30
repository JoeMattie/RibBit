#include "synth/mix/CompressorEffect.h"

#include "synth/mix/Headroom.h"
#include "tests/support/AllocationCount.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <functional>
#include <limits>
#include <numbers>
#include <numeric>
#include <optional>
#include <random>
#include <span>
#include <vector>

using namespace iconsequence;

namespace {

using Amounts = CompressorEffect::Amounts;
using Sound = std::vector<float>;

constexpr double sampleRate = 48000;
constexpr float all = 1;

/// A test names only the settings that it is about.
struct Settings {
    HeardValue threshold{-12};
    HeardValue ratio{4};
    HeardValue attack{10};
    HeardValue release{150};
    HeardValue gain{0};
    HeardValue mix{100};
    CompressorSidechain sidechain{0};
    HeardValue bassCut{0};
    bool autoGain = false;

    operator HeardCompressor() const
    {
        return {.threshold = threshold, .ratio = ratio, .attack = attack, .release = release, .gain = gain,
            .mix = mix, .sidechain = sidechain, .bassCut = bassCut, .autoGain = autoGain};
    }
};
constexpr Settings fastest{.threshold{-36}, .ratio{20}, .attack{1}, .release{20}};

Amounts allTracks(float amount)
{
    Amounts amounts;
    amounts.fill({amount});
    return amounts;
}

int framesIn(double seconds)
{
    return static_cast<int>(std::lround(seconds * sampleRate));
}

/// On the scale of the threshold.
double inDecibels(double level)
{
    return 20 * std::log10(level / fullLevel);
}

double levelAt(double decibels)
{
    return fullLevel * std::pow(10, decibels / 20);
}

float loudest(std::span<const float> sound)
{
    float most = 0;
    for (const float sample : sound)
        most = std::max(most, std::abs(sample));
    return most;
}

/// Sixteen tracks that stay when a block is over.
class Tracks {
public:
    explicit Tracks(int frameCount) : frames(frameCount), buffers(frameCount) {}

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

    void put(std::size_t track, std::span<const float> sound)
    {
        std::ranges::copy(sound, left(track).begin());
        std::ranges::copy(sound, right(track).begin());
    }

    /// Each side of each track has a noise of its own.
    void fillWithNoise(float level)
    {
        std::mt19937 dice(1);
        for (const StereoBlock& block : blocks())
            for (const std::span<float> side : {block.left, block.right})
                for (float& sample : side)
                    sample = level * (static_cast<float>(dice() % 2001) / 1000 - 1);
    }

    Sound everything()
    {
        Sound result;
        for (const StereoBlock& block : blocks())
            for (const std::span<float> side : {block.left, block.right})
                result.insert(result.end(), side.begin(), side.end());
        return result;
    }

    const int frames;

private:
    TrackBuffers buffers;
};

/// Lets everything through in blocks. `follow` gets the first frame of each.
void run(CompressorEffect& effect, Tracks& tracks, const std::function<void(int)>& follow, int block = 480)
{
    for (int done = 0; done < tracks.frames; done += block) {
        follow(done);
        effect.letThrough(tracks.part(done, std::min(block, tracks.frames - done)));
    }
}

void run(CompressorEffect& effect, Tracks& tracks, const Settings& settings, const Amounts& amounts)
{
    run(effect, tracks, [&](int) { effect.follow(settings, amounts); });
}

/// What is left of a sound that goes through alone. `follow` gets the first frame of each block.
Sound afterwards(const Sound& sound, const std::function<void(CompressorEffect&, int)>& follow)
{
    CompressorEffect effect(sampleRate);
    Tracks tracks(static_cast<int>(sound.size()));
    tracks.put(0, sound);
    run(effect, tracks, [&](int frame) { follow(effect, frame); });
    return {tracks.left(0).begin(), tracks.left(0).end()};
}

Sound afterwards(const Sound& sound, const Settings& settings, float amount = all)
{
    return afterwards(sound, [&](CompressorEffect& effect, int) { effect.follow(settings, allTracks(amount)); });
}

constexpr CompressorSidechain toKick{10};

Sidechains withKick(std::span<const float> sound)
{
    Sidechains sidechains;
    sidechains.sounds[9] = {sound, sound};
    return sidechains;
}

/// What is left of a sound that goes through while the compressor listens to a kick.
Sound duckedBy(Sound kick, const Sound& sound, Settings settings)
{
    for (float& sample : kick)
        sample /= fullLevel;
    settings.sidechain = toKick;
    CompressorEffect effect(sampleRate);
    Tracks tracks(static_cast<int>(sound.size()));
    tracks.put(0, sound);
    effect.follow(settings, allTracks(all));
    effect.letThrough(tracks.blocks(), nullptr, nullptr, withKick(kick));
    return {tracks.left(0).begin(), tracks.left(0).end()};
}

/// `levelOf` gets the seconds since the start, and says how loud the tone is there, in decibels.
Sound tone(double hertz, double seconds, const std::function<double(double)>& levelOf)
{
    Sound sound(static_cast<std::size_t>(framesIn(seconds)));
    for (std::size_t frame = 0; frame < sound.size(); ++frame) {
        const double time = static_cast<double>(frame) / sampleRate;
        sound[frame] = static_cast<float>(levelAt(levelOf(time)) * std::sin(2 * std::numbers::pi * hertz * time));
    }
    return sound;
}

Sound tone(double hertz, double seconds, double decibels)
{
    return tone(hertz, seconds, [=](double) { return decibels; });
}

/// Every sample is the same, so one sample tells how much is squashed there.
Sound steady(double decibels, double seconds)
{
    return Sound(static_cast<std::size_t>(framesIn(seconds)), static_cast<float>(levelAt(decibels)));
}

Sound oneAfterTheOther(Sound first, const Sound& second)
{
    first.insert(first.end(), second.begin(), second.end());
    return first;
}

/// How many decibels are missing around this time.
double squashedAt(double seconds, std::span<const float> before, std::span<const float> after)
{
    const auto from = static_cast<std::size_t>(framesIn(seconds));
    const auto count = std::min(before.size() - from, static_cast<std::size_t>(framesIn(0.005)));
    return inDecibels(loudest(before.subspan(from, count))) - inDecibels(loudest(after.subspan(from, count)));
}

/// The part above 4 kHz, where a click is and a low tone is not.
Sound highsOf(Sound sound)
{
    const double turn = 2 * std::numbers::pi * 4000 / sampleRate;
    const double width = std::sin(turn) / std::numbers::sqrt2;
    const double scale = 1 + width;
    for (int time = 0; time < 4; ++time) {
        std::array<double, 2> in{};
        std::array<double, 2> out{};
        for (float& sample : sound) {
            const double high = ((1 + std::cos(turn)) / 2 * (sample - 2 * in[0] + in[1]) + 2 * std::cos(turn) * out[0]
                                    - (1 - width) * out[1])
                / scale;
            in = {sample, in[0]};
            out = {high, out[0]};
            sample = static_cast<float>(high);
        }
    }
    return sound;
}

double power(std::span<const float> sound)
{
    return std::accumulate(sound.begin(), sound.end(), 0.0,
        [](double sum, float sample) { return sum + static_cast<double>(sample) * sample; });
}

} // namespace

TEST_CASE("of what is over the threshold, the ratio says how much is left")
{
    for (const float ratio : {1.0f, 2.0f, 4.0f, 20.0f}) {
        CAPTURE(ratio);
        const Sound after = afterwards(tone(440, 0.5, 0), {.threshold{-12}, .ratio{ratio}});
        CHECK(std::abs(inDecibels(loudest(std::span(after).last(4800))) - (-12 + 12 / ratio)) < 0.05);
    }
}

TEST_CASE("where it does nothing, every sample stays as it is")
{
    CompressorEffect effect(sampleRate);
    Tracks tracks(framesIn(0.2));
    tracks.fillWithNoise(0.1f);
    Settings settings;
    SUBCASE("under the threshold") { tracks.fillWithNoise(0.001f); }
    SUBCASE("at a ratio of 1") { settings.ratio = {1}; }

    const Sound before = tracks.everything();
    run(effect, tracks, settings, allTracks(0.7f));
    CHECK(tracks.everything() == before);
}

TEST_CASE("a track that does not go through keeps its exact samples and squashes nothing")
{
    CompressorEffect effect(sampleRate);
    Tracks tracks(framesIn(0.2));
    tracks.fillWithNoise(0.3f);
    Amounts amounts{};
    SUBCASE("beside one that goes through")
    {
        std::ranges::fill(tracks.left(4), 0.001f);
        std::ranges::fill(tracks.right(4), 0.001f);
        amounts[4] = {all};
    }
    SUBCASE("alone") {}
    const Sound before = tracks.everything();
    run(effect, tracks, Settings{}, amounts);
    CHECK(tracks.everything() == before);
}

TEST_CASE("what goes through is squashed together, so a bass makes room for a kick")
{
    const auto sinceKick = [](double seconds) { return std::fmod(seconds, 0.5); };
    const Sound kick = tone(50, 2, [&](double seconds) { return -4 - 87 * sinceKick(seconds); });
    const Sound bass = tone(110, 2, -9);
    Tracks tracks(framesIn(2));
    tracks.put(0, kick);
    tracks.put(5, bass);
    CompressorEffect one(sampleRate);

    SUBCASE("in one compressor")
    {
        run(one, tracks, Settings{}, allTracks(all));
        const double withKick = squashedAt(1.06, bass, tracks.left(5));
        CHECK(withKick > 7);
        CHECK(std::abs(withKick - squashedAt(1.06, kick, tracks.left(0))) < 0.5);
        CHECK(squashedAt(1.49, bass, tracks.left(5)) < 3.5);
    }
    SUBCASE("but not in two")
    {
        CompressorEffect other(sampleRate);
        Amounts onlyKick{};
        onlyKick[0] = {all};
        Amounts onlyBass{};
        onlyBass[5] = {all};
        run(one, tracks, Settings{}, onlyKick);
        run(other, tracks, Settings{}, onlyBass);
        CHECK(squashedAt(1.06, kick, tracks.left(0)) > 4);
        CHECK(std::abs(squashedAt(1.06, bass, tracks.left(5)) - 2.2) < 0.2);
        CHECK(std::abs(squashedAt(1.49, bass, tracks.left(5)) - 2.2) < 0.2);
    }
}

TEST_CASE("at 50%, half goes past, and the other half reaches the threshold 6 dB quieter")
{
    const Sound after = afterwards(tone(440, 0.5, 0), Settings{}, 0.5f);
    const double squashedInside = (12 - 6.02) * 3 / 4;
    const double expected = 20 * std::log10(0.5 + 0.5 * std::pow(10, -squashedInside / 20));
    CHECK(std::abs(inDecibels(loudest(std::span(after).last(4800))) - expected) < 0.05);
}

TEST_CASE("Gain makes louder what goes through")
{
    const Sound before = tone(440, 0.1, -30);
    CHECK(std::abs(squashedAt(0.05, before, afterwards(before, {.gain{6}})) + 6) < 0.01);
    CHECK(std::abs(squashedAt(0.05, before, afterwards(before, {.gain{6}}, 0.5f)) + 3.51) < 0.01);
}

TEST_CASE("Mix blends the sound as it came in with the squashed one, sample by sample")
{
    const Sound before = tone(440, 0.5, 0);
    const Settings settings{.gain{6}};
    const Sound squashed = afterwards(before, settings);
    const auto mixedAt = [&](float percent) {
        Settings mixed = settings;
        mixed.mix = {percent};
        return afterwards(before, mixed);
    };
    CHECK(mixedAt(0) == before);
    CHECK(mixedAt(100) == squashed);
    for (const float percent : {25.0f, 50.0f, 90.0f}) {
        CAPTURE(percent);
        const Sound mixed = mixedAt(percent);
        float furthest = 0;
        for (std::size_t frame = 0; frame < before.size(); ++frame)
            furthest = std::max(furthest,
                std::abs(mixed[frame] - std::lerp(before[frame], squashed[frame], percent / 100)));
        CHECK(furthest < 1e-6f);
    }
}

TEST_CASE("with a Sidechain, only that track decides how much is squashed")
{
    const Sound kick = oneAfterTheOther(steady(0, 0.2), steady(-40, 0.3));
    const Sound kickAfter = afterwards(kick, Settings{});
    const Sound bass = steady(-20, 0.5); // Under the threshold.
    REQUIRE(afterwards(bass, Settings{}) == bass);
    const Sound ducked = duckedBy(kick, bass, Settings{});
    double furthest = 0;
    for (std::size_t frame = 0; frame < bass.size(); ++frame)
        furthest = std::max(furthest,
            std::abs(inDecibels(ducked[frame]) + 20 - (inDecibels(kickAfter[frame]) - inDecibels(kick[frame]))));
    CHECK(furthest < 0.001);

    const Sound loud = steady(0, 0.5);
    REQUIRE(afterwards(loud, Settings{}) != loud);
    CHECK(duckedBy(steady(-40, 0.5), loud, Settings{}) == loud);
    CHECK(duckedBy(Sound(loud.size()), loud, Settings{}) == loud);
}

TEST_CASE("Attack and Release take the time that they say, whatever the other one is")
{
    double rate = 0;
    SUBCASE("44.1 kHz") { rate = 44100; }
    SUBCASE("48 kHz") { rate = 48000; }
    SUBCASE("96 kHz") { rate = 96000; }
    const Sound sound = oneAfterTheOther(steady(0, 1), steady(-40, 1));
    const auto loudFrames = static_cast<int>(sound.size() / 2); // At 96 kHz, half a second.
    struct Times {
        float attack;
        float release;
    };
    for (const Times& times : std::vector<Times>{{1, 20}, {1, 200}, {10, 150}, {100, 20}, {50, 200}}) {
        CAPTURE(times.attack);
        CAPTURE(times.release);
        CompressorEffect effect(rate);
        Tracks tracks(static_cast<int>(sound.size()));
        tracks.put(0, sound);
        run(effect, tracks, Settings{.attack{times.attack}, .release{times.release}}, allTracks(all));
        const auto levelAfter = [&](int start, double milliseconds) {
            const auto frame = start + std::lround(milliseconds * rate / 1000);
            return inDecibels(tracks.left(0)[static_cast<std::size_t>(frame)]);
        };
        CHECK(std::abs(-levelAfter(0, times.attack) - 0.632 * 9) < 0.1);
        const double untilItLetsGo = 12.5; // It goes by the loudest of the last 12 ms.
        CHECK(std::abs(-40 - levelAfter(loudFrames, untilItLetsGo + times.release) - 0.368 * 9) < 0.15);
    }
}

TEST_CASE("a sound that is over before a long Attack is squashed only a little, also afterwards")
{
    const Sound sound = oneAfterTheOther(steady(0, 0.01), steady(-40, 1));
    const Sound after = afterwards(sound, {.attack{100}, .release{2000}});
    double most = 0;
    for (std::size_t frame = 0; frame < sound.size(); ++frame)
        most = std::max(most, inDecibels(sound[frame]) - inDecibels(after[frame]));
    CHECK(most > 1.5);
    CHECK(most < 2);
}

TEST_CASE("a broken sample stays alone")
{
    float broken = 0;
    SUBCASE("infinite") { broken = std::numeric_limits<float>::infinity(); }
    SUBCASE("infinite below 0") { broken = -std::numeric_limits<float>::infinity(); }
    SUBCASE("not a number") { broken = std::numeric_limits<float>::quiet_NaN(); }
    SUBCASE("as large as a number can be") { broken = std::numeric_limits<float>::max(); }

    constexpr std::size_t place = 5000;
    const auto soundWith = [&](bool isBroken) {
        CompressorEffect effect(sampleRate);
        Tracks tracks(framesIn(0.5));
        tracks.put(0, steady(-3, 0.5));
        tracks.put(1, steady(-6, 0.5));
        if (isBroken)
            tracks.left(0)[place] = tracks.right(0)[place] = broken;
        run(effect, tracks, Settings{}, allTracks(all));
        tracks.left(0)[place] = tracks.right(0)[place] = 0;
        return tracks.everything();
    };
    CHECK(soundWith(true) == soundWith(false));
}

TEST_CASE("a setting outside of its range counts as the end of the range")
{
    constexpr float notANumber = std::numeric_limits<float>::quiet_NaN();
    constexpr float infinite = std::numeric_limits<float>::infinity();
    const Sound sound = oneAfterTheOther(tone(110, 0.1, 0), tone(110, 0.1, -20));
    const auto isTheSame = [&](const Settings& wrong, const Settings& right) {
        return afterwards(sound, wrong) == afterwards(sound, right);
    };
    for (const float low : {0.0f, -5.0f, -infinite, notANumber}) {
        CAPTURE(low);
        CHECK(isTheSame({.ratio{low}}, {.ratio{1}}));
        CHECK(isTheSame({.attack{low}}, {.attack{1}}));
        CHECK(isTheSame({.release{low}}, {.release{20}}));
        CHECK(isTheSame({.gain{low}}, {.gain{0}}));
        CHECK(isTheSame({.mix{low}}, {.mix{0}}));
        CHECK(isTheSame({.threshold{low - 40}}, {.threshold{-36}}));
    }
    for (const float high : {5000.0f, infinite}) {
        CAPTURE(high);
        CHECK(isTheSame({.ratio{high}}, {.ratio{20}}));
        CHECK(isTheSame({.attack{high}}, {.attack{100}}));
        CHECK(isTheSame({.release{high}}, {.release{2000}}));
        CHECK(isTheSame({.gain{high}}, {.gain{24}}));
        CHECK(isTheSame({.mix{high}}, {.mix{100}}));
        CHECK(isTheSame({.threshold{high}}, {.threshold{0}}));
    }
}

TEST_CASE("a low tone stays clean, also at the fastest settings")
{
    double rate = 0;
    SUBCASE("44.1 kHz") { rate = 44100; }
    SUBCASE("48 kHz") { rate = 48000; }
    SUBCASE("96 kHz") { rate = 96000; }
    for (const double hertz : {41.2, 55.0, 110.0}) {
        CAPTURE(hertz);
        const Sound before = tone(hertz * sampleRate / rate, 1, 0); // At `rate`, that is a tone of `hertz`.
        CompressorEffect effect(rate);
        Tracks tracks(static_cast<int>(before.size()));
        tracks.put(0, before);
        run(effect, tracks, fastest, allTracks(all));
        const Sound after(tracks.left(0).begin(), tracks.left(0).end());
        const std::span<const float> in = std::span(before).last(24000);
        const std::span<const float> out = std::span(after).last(24000);
        const double gain = std::inner_product(in.begin(), in.end(), out.begin(), 0.0) / power(in);
        double added = 0;
        for (std::size_t frame = 0; frame < in.size(); ++frame)
            added += std::pow(out[frame] - gain * in[frame], 2);
        CHECK(10 * std::log10(added / power(out)) < -80);
    }
}

TEST_CASE("the fastest Attack does not click")
{
    // 20 dB louder and softer four times a second, within 5 ms each, or the tone would click by itself.
    const Sound before = tone(110, 1, [](double seconds) {
        const double sinceTurn = std::fmod(seconds, 0.125);
        const double way = std::min(1.0, sinceTurn / 0.005);
        const bool getsLouder = static_cast<int>(seconds / 0.125) % 2 == 0;
        return 20 * std::log10(getsLouder ? 0.1 + 0.9 * way : 1 - 0.9 * way);
    });
    const Sound after = afterwards(before, fastest);
    const Sound highs = highsOf(after);
    CHECK(inDecibels(loudest(std::span(highs).subspan(4800))) - inDecibels(loudest(after)) < -52);
}

TEST_CASE("a hand that throws a setting about does not click")
{
    Settings low = fastest;
    Settings high = fastest;
    float least = all;
    SUBCASE("Threshold") { high.threshold = {0}; }
    SUBCASE("Ratio") { low.ratio = {1}; }
    SUBCASE("Gain") { high.gain = {24}; }
    SUBCASE("Mix") { low.mix = {0}; }
    SUBCASE("Sidechain, to a silent track and back") { low.sidechain = toKick; }
    SUBCASE("Bass cut") { high.bassCut = {500}; }
    SUBCASE("Auto Gain") { high.autoGain = true; }
    SUBCASE("the amount") { least = 0; }

    std::mt19937 dice(1);
    const Sound after = afterwards(tone(110, 1, 0), [&](CompressorEffect& effect, int) {
        const bool isHigh = dice() % 2 == 0;
        effect.follow(isHigh ? high : low, allTracks(isHigh ? all : least));
    });
    CHECK(10 * std::log10(power(std::span<const float>(highsOf(after)).subspan(4800)) / power(after)) < -75);
}

TEST_CASE("it is put in and taken out without a click")
{
    std::mt19937 dice(1);
    const Sound after = afterwards(tone(110, 1, 0), [&](CompressorEffect& effect, int) {
        if (dice() % 2 == 0)
            effect.follow(fastest, allTracks(all));
        else
            effect.leave();
    });
    CHECK(10 * std::log10(power(std::span<const float>(highsOf(after)).subspan(4800)) / power(after)) < -75);
}

TEST_CASE("when it is put in while the amounts slide, they still take 20 ms to get there")
{
    Amounts sliding = allTracks(all);
    for (HeardValue& amount : sliding)
        amount.slides = true;
    const Sound after = afterwards(steady(-30, 0.05), [&](CompressorEffect& effect, int frame) {
        if (frame < 480)
            effect.leave();
        else
            effect.follow(Settings{.gain{12}}, sliding);
    });
    CHECK(std::abs(inDecibels(after[480 + 479]) - (-30 + 7.93)) < 0.05); // Half of the sound gets 12 dB louder.
    CHECK(std::abs(inDecibels(after[480 + 960]) - (-30 + 12)) < 0.01);
}

TEST_CASE("a setting that slides is there before its next value comes")
{
    const Settings before{.attack{1}};
    Settings after = before;
    double expected = -9;
    SUBCASE("Threshold")
    {
        after.threshold = {-24, true};
        expected = -18;
    }
    SUBCASE("Ratio")
    {
        after.ratio = {20, true};
        expected = -11.4;
    }
    SUBCASE("Gain")
    {
        after.gain = {12, true};
        expected = 3;
    }
    SUBCASE("Mix")
    {
        after.mix = {50, true};
        expected = -3.38;
    }
    const Sound sound = afterwards(steady(0, 0.2), [&](CompressorEffect& effect, int frame) {
        effect.follow(frame < 4800 ? before : after, allTracks(all));
    });
    CHECK(std::abs(inDecibels(sound[4800 + framesPerSlide + 400]) - expected) < 0.05); // 400 are enough for Attack.
}

TEST_CASE("a new compressor starts with its settings and does not move there")
{
    const Sound before = steady(-40, 0.01);
    for (const CompressorSidechain sidechain : {CompressorSidechain{0}, toKick}) {
        const Sound after = afterwards(before, {.gain{12}, .mix{50}, .sidechain = sidechain});
        CHECK(std::abs(inDecibels(after.front()) - (-40 + 7.93)) < 0.01);
    }
}

TEST_CASE("settings that change while no track goes through count at once")
{
    const auto soundAfter = [](const Settings& start) {
        return afterwards(steady(-3, 0.1), [&](CompressorEffect& effect, int frame) {
            effect.follow(frame < 480 ? start : Settings{.gain{3}}, allTracks(frame < 960 ? 0 : all));
        });
    };
    CHECK(soundAfter({.threshold{-36}, .ratio{20}, .gain{24}, .mix{10}, .sidechain = toKick})
        == soundAfter({.gain{3}}));
}

TEST_CASE("after a loud part it comes back to exactly nothing")
{
    const Sound sound = oneAfterTheOther(steady(0, 0.5), tone(440, 2, -30));
    const Sound after = afterwards(sound, Settings{});
    CHECK(squashedAt(0.55, sound, after) > 5);
    CHECK(std::ranges::equal(std::span(after).last(24000), std::span(sound).last(24000)));
}

TEST_CASE("the louder side decides, and a sound stays where it is between left and right")
{
    const Sound loud = tone(440, 0.5, 0);
    const Sound soft = tone(440, 0.5, -10);
    CompressorEffect effect(sampleRate);
    Tracks tracks(framesIn(0.5));
    bool isLeftLouder = true;
    SUBCASE("left") {}
    SUBCASE("right") { isLeftLouder = false; }
    std::ranges::copy(isLeftLouder ? loud : soft, tracks.left(3).begin());
    std::ranges::copy(isLeftLouder ? soft : loud, tracks.right(3).begin());
    run(effect, tracks, Settings{}, allTracks(all));
    CHECK(std::abs(squashedAt(0.4, isLeftLouder ? loud : soft, tracks.left(3)) - 9) < 0.05);
    CHECK(std::abs(squashedAt(0.4, isLeftLouder ? soft : loud, tracks.right(3)) - 9) < 0.05);
}

TEST_CASE("after silence, the same sound is squashed in the same way again")
{
    const Sound once = oneAfterTheOther(tone(110, 0.2, 0), tone(110, 0.1, -20)); // When it lets go shows in the end.
    const Sound pause(static_cast<std::size_t>(framesIn(1)));
    const Sound after = afterwards(oneAfterTheOther(oneAfterTheOther(once, pause), once), fastest);
    CHECK(std::ranges::equal(std::span(after).last(once.size()), std::span(after).first(once.size())));
}

TEST_CASE("it says how many decibels it takes away, without its Gain, and sounds the same as when nobody asks")
{
    const Settings settings{.threshold{-12}, .ratio{4}, .attack{10}, .release{150}, .gain{12}};
    const auto lastOf = [&](double decibels, float amount) {
        CompressorEffect effect(sampleRate);
        effect.follow(settings, allTracks(amount));
        Tracks tracks(framesIn(0.5));
        tracks.put(3, steady(decibels, 0.5));
        Squash shown;
        effect.letThrough(tracks.blocks(), &shown);
        CHECK(shown.most == doctest::Approx(shown.last));
        return shown.last;
    };
    CHECK(lastOf(0, 1) == doctest::Approx(9).epsilon(0.001)); // Three quarters of 12 dB.
    CHECK(lastOf(-8, 1) == doctest::Approx(3).epsilon(0.001));
    CHECK(lastOf(-13, 1) == 0);
    CHECK(lastOf(0, 0) == 0);

    const Sound sound = oneAfterTheOther(steady(0, 0.2), steady(-40, 0.1));
    CompressorEffect asked(sampleRate);
    CompressorEffect alone(sampleRate);
    Tracks one(static_cast<int>(sound.size()));
    Tracks other(static_cast<int>(sound.size()));
    for (Tracks* tracks : {&one, &other})
        tracks->put(0, sound);
    asked.follow(settings, allTracks(all));
    alone.follow(settings, allTracks(all));
    Squash shown;
    asked.letThrough(one.blocks(), &shown);
    alone.letThrough(other.blocks());
    CHECK(std::ranges::equal(one.left(0), other.left(0)));
    CHECK(shown.most == doctest::Approx(9).epsilon(0.001)); // While it was loud.
    CHECK(shown.last == doctest::Approx(9 * std::exp(-0.088 / 0.15)).epsilon(0.01)); // It lets go 12 ms after that.
}

TEST_CASE("the screen gets how loud it was before and after, and the sound is the same as when nobody looks")
{
    const Settings settings{.threshold{-12}, .ratio{4}, .attack{10}, .release{150}, .gain{12}};
    WatchedCompressor watched;
    watched.prepare(sampleRate);
    watched.watch(0);
    REQUIRE(watched.isWatched(0));
    const Sound sound = oneAfterTheOther(steady(0, 0.5), steady(-20, 0.5));
    CompressorEffect asked(sampleRate);
    CompressorEffect alone(sampleRate);
    Tracks one(static_cast<int>(sound.size()));
    Tracks other(static_cast<int>(sound.size()));
    for (Tracks* tracks : {&one, &other})
        tracks->put(0, sound);
    asked.follow(settings, allTracks(all));
    alone.follow(settings, allTracks(all));
    asked.letThrough(one.blocks(), nullptr, &watched);
    alone.letThrough(other.blocks());
    CHECK(std::ranges::equal(one.left(0), other.left(0)));

    const auto pieces = watched.takeNew();
    REQUIRE(pieces.size() == WatchedCompressor::piecesPerSecond);
    const auto check = [&](std::size_t piece, double before, double squashed) {
        CAPTURE(piece);
        CHECK(20 * std::log10(pieces[piece].before) == doctest::Approx(before).epsilon(0.001));
        CHECK(pieces[piece].squashed == doctest::Approx(squashed).epsilon(0.002));
        CHECK(20 * std::log10(pieces[piece].after) == doctest::Approx(before - squashed + 12).epsilon(0.002));
    };
    check(99, 0, 9); // Three quarters of what is over the threshold, and the Gain.
    check(199, -20, 9 * std::exp(-0.483 / 0.15)); // It let go 12 ms after the loud sound, and most at first.
    CHECK(pieces[3].squashed < pieces[10].squashed);
}

TEST_CASE("with a Sidechain, the screen gets how loud that is before, and what goes through after")
{
    WatchedCompressor watched;
    watched.prepare(sampleRate);
    watched.watch(0);
    REQUIRE(watched.isWatched(0));
    CompressorEffect effect(sampleRate);
    Tracks tracks(framesIn(0.5));
    tracks.put(0, steady(-20, 0.5));
    effect.follow(Settings{.sidechain = toKick}, allTracks(all));
    const Sound kick(static_cast<std::size_t>(tracks.frames), 0.5f);
    Squash shown;
    effect.letThrough(tracks.blocks(), &shown, &watched, withKick(kick));
    const auto pieces = watched.takeNew();
    REQUIRE_FALSE(pieces.empty());
    const double squashed = (12 + 20 * std::log10(0.5)) * 3 / 4;
    CHECK(pieces.back().before == doctest::Approx(0.5));
    CHECK(pieces.back().squashed == doctest::Approx(squashed).epsilon(0.001));
    CHECK(20 * std::log10(pieces.back().after) == doctest::Approx(-20 - squashed).epsilon(0.001));
    CHECK(shown.last == doctest::Approx(squashed).epsilon(0.001));
}

TEST_CASE("without any track, silence goes to the screen")
{
    WatchedCompressor watched;
    watched.prepare(sampleRate);
    watched.watch(0);
    REQUIRE(watched.isWatched(0));
    CompressorEffect effect(sampleRate);
    Tracks tracks(framesIn(0.1));
    tracks.put(0, steady(0, 0.1));
    const Settings settings;
    SUBCASE("since the beginning") { effect.follow(settings, allTracks(0)); }
    SUBCASE("while it still lets go")
    {
        effect.follow(settings, allTracks(all));
        effect.letThrough(tracks.blocks());
        effect.leave();
        effect.arrive();
        REQUIRE_FALSE(effect.isAtRest());
    }
    effect.letThrough(tracks.blocks(), nullptr, &watched);
    CHECK(watched.takeNew() == std::vector<CompressedPiece>(WatchedCompressor::piecesPerSecond / 10));
}

TEST_CASE("one that starts afresh squashes the next sound as a new one does, and is at its settings at once")
{
    CompressorEffect effect(sampleRate);
    Tracks loud(framesIn(0.2));
    loud.put(0, steady(0, 0.2));
    run(effect, loud, Settings{.threshold{-30}, .ratio{20}, .gain{12}}, allTracks(0.4f));
    CHECK_FALSE(effect.isAtRest());
    effect.follow(Settings{}, allTracks(0.8f));
    effect.startAfresh();
    effect.arrive();
    CHECK(effect.isAtRest());

    const Sound sound = tone(110, 0.2, 0);
    Tracks tracks(framesIn(0.2));
    tracks.put(0, sound);
    run(effect, tracks, Settings{}, allTracks(0.8f));
    CHECK(std::ranges::equal(tracks.left(0), afterwards(sound, Settings{}, 0.8f)));
}

TEST_CASE("blocks of any size give the same sound, also while everything changes")
{
    const auto soundIn = [](const std::function<int()>& blockSize) {
        std::mt19937 dice(3);
        const auto between = [&](int lowest, int highest) {
            return HeardValue{static_cast<float>(lowest + static_cast<int>(dice() % (highest - lowest + 1))),
                dice() % 4 == 0};
        };
        CompressorEffect effect(sampleRate);
        Tracks tracks(framesIn(2));
        tracks.fillWithNoise(0.2f);
        Sound kick = tracks.everything();
        for (float& sample : kick)
            sample /= fullLevel;
        for (int start = 9000; start < tracks.frames; start += 24000) // With pauses, so that it comes to rest.
            for (const StereoBlock& block : tracks.part(start, 12000))
                block.clear();
        int done = 0;
        while (done < tracks.frames) {
            const Settings settings{.threshold = between(-36, 0), .ratio = between(1, 20),
                .attack = between(1, 100), .release = between(20, 200), .gain = between(0, 24),
                .mix = between(0, 100), .sidechain = CompressorSidechain{dice() % 2 == 0 ? toKick.value() : 0},
                .bassCut = dice() % 2 == 0 ? between(30, 500) : HeardValue{0},
                .autoGain = dice() % 2 == 0};
            Amounts amounts{};
            const bool isUsed = dice() % 3 != 0;
            for (HeardValue& amount : amounts)
                amount = isUsed && dice() % 2 == 0 ? shareOf(between(0, 100)) : HeardValue{};
            const bool leaves = dice() % 4 == 0;
            const int next = std::min(tracks.frames, done + 1 + static_cast<int>(dice() % 3000));
            while (done < next) {
                const int frames = std::min(blockSize(), next - done);
                if (leaves)
                    effect.leave();
                else
                    effect.follow(settings, amounts);
                const auto kickNow = std::span(kick).subspan(static_cast<std::size_t>(done)).first(
                    static_cast<std::size_t>(frames));
                effect.letThrough(tracks.part(done, frames), nullptr, nullptr, withKick(kickNow));
                done += frames;
            }
        }
        return tracks.everything();
    };
    const Sound inLargeBlocks = soundIn([] { return 4096; });
    CHECK(inLargeBlocks == soundIn([] { return 1; }));
    CHECK(inLargeBlocks == soundIn([dice = std::mt19937(5)]() mutable { return 1 + static_cast<int>(dice() % 700); }));
}

TEST_CASE("when all tracks are turned down, they are squashed as before")
{
    const auto secondHalf = [](float gain) {
        const Sound sound = tone(110, 0.5, 0);
        CompressorEffect effect(sampleRate);
        Tracks tracks(framesIn(0.5));
        tracks.put(0, sound);
        effect.follow(Settings{}, allTracks(all));
        effect.letThrough(tracks.part(0, 12000));
        effect.turnDown(gain);
        for (float& sample : tracks.left(0))
            sample *= gain;
        for (float& sample : tracks.right(0))
            sample *= gain;
        effect.letThrough(tracks.part(12000, 12000));
        return Sound(tracks.left(0).begin() + 12000, tracks.left(0).end());
    };
    Sound expected = secondHalf(1);
    for (float& sample : expected)
        sample *= 0.5f;
    CHECK(secondHalf(0.5f) == expected);
    CHECK(loudest(secondHalf(0)) == 0);
}

TEST_CASE("after a volume of 0, another sound is squashed as if it had not been turned down")
{
    const auto endOf = [](std::optional<float> gain) {
        CompressorEffect effect(sampleRate);
        Tracks silence(12000), tracks(12000);
        effect.follow(Settings{}, allTracks(all));
        if (gain)
            effect.turnDown(*gain);
        effect.letThrough(silence.part(0, 12000));
        tracks.put(0, tone(110, 0.25, 0));
        effect.letThrough(tracks.part(0, 12000));
        return tracks.everything();
    };
    REQUIRE(endOf(0.5f) != endOf({}));
    CHECK(endOf(0.0f) == endOf({}));
}

TEST_CASE("the compressor takes no memory on the sound thread")
{
    CompressorEffect effect(sampleRate);
    Tracks tracks(4800);
    tracks.fillWithNoise(0.3f);
    const TrackBlocks blocks = tracks.blocks();
    const std::size_t before = allocationsOnThisThread();
    effect.follow(Settings{.bassCut{120}, .autoGain = true}, allTracks(0.5f));
    effect.letThrough(blocks);
    effect.follow(fastest, allTracks(1));
    effect.letThrough(blocks);
    effect.turnDown(0.5f);
    effect.leave();
    effect.letThrough(blocks);
    CHECK(allocationsOnThisThread() == before);
}

TEST_CASE("Bass cut keeps a loud bass from pumping highs while the bass itself passes through untouched")
{
    const Sound kick = tone(50, 0.5, 0);
    const Sound hat = tone(4000, 0.5, -24);
    Sound mix(kick.size());
    for (std::size_t i = 0; i < mix.size(); ++i)
        mix[i] = kick[i] + hat[i];

    const Settings base{.threshold{-12}, .ratio{10}, .attack{5}, .release{100}};
    Settings withCut = base;
    withCut.bassCut = {120};

    const Sound withoutCut = afterwards(mix, base);
    const Sound cut = afterwards(mix, withCut);

    // Without Bass cut, the 0 dB 50 Hz kick squashes the mix (including the 4 kHz hi-hat) by ~10.8 dB.
    CHECK(squashedAt(0.4, mix, withoutCut) > 10.0);
    // With Bass cut at 120 Hz, 50 Hz is ~15.6 dB down at the detector (below the -12 dB threshold), so the audio
    // passes through untouched — both the 50 Hz bass and the 4 kHz hi-hat keep their level.
    CHECK(squashedAt(0.4, mix, cut) < 0.2);
    const Sound cutHighs = highsOf(cut);
    const Sound withoutHighs = highsOf(withoutCut);
    CHECK(inDecibels(loudest(std::span(cutHighs).subspan(12000)))
        > inDecibels(loudest(std::span(withoutHighs).subspan(12000))) + 9.0);
    // Passing a pure 50 Hz tone at 0 dB with Bass cut at 200 Hz leaves the 50 Hz audio untouched (no audio HPF).
    const Sound bassOnly = tone(50, 0.5, 0);
    const Sound bassAfter = afterwards(bassOnly, {.threshold{-18}, .ratio{10}, .attack{5}, .bassCut{200}});
    CHECK(std::abs(squashedAt(0.4, bassOnly, bassAfter)) < 0.05);
}

TEST_CASE("Bass cut is a 12 dB/oct high-pass on the detector signal, and WatchedCompressor shows it")
{
    const auto detectedDb = [](double hertz, float cutoff) {
        WatchedCompressor watched;
        watched.prepare(sampleRate);
        watched.watch(0);
        CompressorEffect effect(sampleRate);
        Tracks tracks(framesIn(0.4));
        tracks.put(0, tone(hertz, 0.4, 0));
        effect.follow(Settings{.threshold{0}, .bassCut{cutoff}}, allTracks(all));
        effect.letThrough(tracks.blocks(), nullptr, &watched);
        const auto pieces = watched.takeNew();
        REQUIRE_FALSE(pieces.empty());
        return 20.0 * std::log10(pieces.back().before);
    };
    CHECK(std::abs(detectedDb(120.0, 120.0f) - (-3.01)) < 0.15);
    CHECK(std::abs(detectedDb(60.0, 120.0f) - (-12.30)) < 0.15);
    CHECK(std::abs(detectedDb(30.0, 120.0f) - (-24.10)) < 0.25);
    CHECK(std::abs(detectedDb(2000.0, 120.0f)) < 0.1);
}

TEST_CASE("Bass cut also filters a Sidechain track")
{
    const Sound target = tone(1000, 0.5, -12);
    const Sound lowKick = tone(50, 0.5, 0);
    const Sound highSnare = tone(2000, 0.5, 0);
    const Settings base{.threshold{-15}, .ratio{10}, .attack{5}, .release{100}};
    Settings withCut = base;
    withCut.bassCut = {120};

    CHECK(squashedAt(0.4, target, duckedBy(lowKick, target, base)) > 12.0);
    CHECK(squashedAt(0.4, target, duckedBy(lowKick, target, withCut)) < 0.5);
    CHECK(squashedAt(0.4, target, duckedBy(highSnare, target, withCut)) > 12.0);
}

TEST_CASE("Bass cut clamps out-of-range and NaN values safely and comes to rest after silence")
{
    const Sound low = tone(50, 0.3, 0);
    CHECK(afterwards(low, {.threshold{-24}, .bassCut{10}}) == afterwards(low, {.threshold{-24}, .bassCut{30}}));
    CHECK(afterwards(low, {.threshold{-24}, .bassCut{9000}}) == afterwards(low, {.threshold{-24}, .bassCut{500}}));
    CHECK(afterwards(low, {.threshold{-24}, .bassCut{-50}}) == afterwards(low, {.threshold{-24}, .bassCut{0}}));
    CHECK(afterwards(low, {.threshold{-24}, .bassCut{std::numeric_limits<float>::quiet_NaN()}})
        == afterwards(low, {.threshold{-24}, .bassCut{0}}));

    CompressorEffect effect(sampleRate);
    Tracks loud(framesIn(0.2));
    loud.put(0, tone(50, 0.2, 0));
    run(effect, loud, {.threshold{-24}, .release{20}, .bassCut{120}}, allTracks(all));
    Tracks silence(framesIn(0.5));
    run(effect, silence, {.threshold{-24}, .release{20}, .bassCut{120}}, allTracks(all));
    CHECK(effect.isAtRest());
}

TEST_CASE("Auto Gain adds half of |Threshold| * (1 - 1 / Ratio) dB before Mix, with manual Gain as trim")
{
    // Below threshold so compression is 0 dB: output level directly shows makeup gain.
    const Sound quiet = steady(-30, 0.2);
    const auto gainDb = [&](Settings settings) {
        const Sound out = afterwards(quiet, settings);
        return inDecibels(out.back()) - (-30.0);
    };

    // At Threshold -24 dB, Ratio 4:1: full loss = 24 * 0.75 = 18 dB -> Auto Gain = +9.0 dB.
    CHECK(gainDb({.threshold{-24}, .ratio{4}, .autoGain = true}) == doctest::Approx(9.0).epsilon(0.01));
    CHECK(gainDb({.threshold{-24}, .ratio{4}, .autoGain = false}) == doctest::Approx(0.0).epsilon(0.01));
    // Manual Gain stays active on top as trim: +9.0 + 3.0 = +12.0 dB.
    CHECK(gainDb({.threshold{-24}, .ratio{4}, .gain{3}, .autoGain = true}) == doctest::Approx(12.0).epsilon(0.01));
    // Threshold 0 dB or Ratio 1:1 -> +0 dB.
    CHECK(gainDb({.threshold{0}, .ratio{4}, .autoGain = true}) == doctest::Approx(0.0).epsilon(0.01));
    CHECK(gainDb({.threshold{-24}, .ratio{1}, .autoGain = true}) == doctest::Approx(0.0).epsilon(0.01));

    // Applied before Mix: at Mix 0%, pure dry; at Mix 50%, 0.5 * dry + 0.5 * wet.
    CHECK(gainDb({.threshold{-24}, .ratio{4}, .mix{0}, .autoGain = true}) == doctest::Approx(0.0).epsilon(0.001));
    const double expectedHalf = 20.0 * std::log10(0.5 + 0.5 * std::pow(10.0, 9.0 / 20.0));
    CHECK(gainDb({.threshold{-24}, .ratio{4}, .mix{50}, .autoGain = true}) == doctest::Approx(expectedHalf).epsilon(0.01));

    // Never measures live loudness: a quiet passage after a loud burst gets the exact same gain as after silence.
    const Sound burstThenQuiet = oneAfterTheOther(steady(0, 0.3), steady(-30, 0.5));
    const Sound silenceThenQuiet = oneAfterTheOther(Sound(static_cast<std::size_t>(framesIn(0.3))), steady(-30, 0.5));
    const Settings ag{.threshold{-24}, .ratio{4}, .release{20}, .autoGain = true};
    const Sound a = afterwards(burstThenQuiet, ag);
    const Sound b = afterwards(silenceThenQuiet, ag);
    CHECK(inDecibels(a.back()) == doctest::Approx(inDecibels(b.back())).epsilon(0.001));
}
