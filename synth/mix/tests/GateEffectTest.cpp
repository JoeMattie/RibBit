#include "synth/mix/GateEffect.h"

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
#include <random>
#include <span>
#include <utility>
#include <vector>

using namespace iconsequence;

namespace {

using Amounts = GateEffect::Amounts;
using Sound = std::vector<float>;

constexpr double sampleRate = 48000;
constexpr float all = 1;
constexpr float full = GateRange::highest;
constexpr Sidechain toHat{10};

/// A test names only the settings that it is about.
struct Settings {
    HeardValue threshold{-18};
    HeardValue attack{1};
    HeardValue hold{20};
    HeardValue release{50};
    HeardValue range{full};
    Sidechain sidechain{0};

    operator HeardGate() const
    {
        return {.threshold = threshold,
            .attack = attack,
            .hold = hold,
            .release = release,
            .range = range,
            .sidechain = sidechain};
    }
};
constexpr Settings fastest{.attack{1}, .hold{10}, .release{10}};

Amounts allTracks(float amount)
{
    Amounts amounts;
    amounts.fill({amount});
    return amounts;
}

Amounts onlyFirst(float amount)
{
    Amounts amounts{};
    amounts.front() = {amount};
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

/// `to` is the first frame after it.
std::span<const float> part(std::span<const float> sound, int from, int to)
{
    return sound.subspan(static_cast<std::size_t>(from), static_cast<std::size_t>(to - from));
}

/// Whether every sample of this part is exactly as it was.
bool isWhole(std::span<const float> after, std::span<const float> before, int from, int to)
{
    return std::ranges::equal(part(after, from, to), part(before, from, to));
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
void run(GateEffect& effect, Tracks& tracks, const std::function<void(int)>& follow, int block = 480)
{
    for (int done = 0; done < tracks.frames; done += block) {
        follow(done);
        effect.letThrough(tracks.part(done, std::min(block, tracks.frames - done)));
    }
}

void run(GateEffect& effect, Tracks& tracks, const Settings& settings, const Amounts& amounts)
{
    run(effect, tracks, [&](int) { effect.follow(settings, amounts); });
}

/// What is left of a sound on the first track. `follow` gets the first frame of each block.
Sound afterwards(const Sound& sound, const std::function<void(GateEffect&, int)>& follow)
{
    GateEffect effect(sampleRate);
    Tracks tracks(static_cast<int>(sound.size()));
    tracks.put(0, sound);
    run(effect, tracks, [&](int frame) { follow(effect, frame); });
    return {tracks.left(0).begin(), tracks.left(0).end()};
}

Sound afterwards(const Sound& sound, const Settings& settings, float amount = all)
{
    return afterwards(sound, [&](GateEffect& effect, int) { effect.follow(settings, onlyFirst(amount)); });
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

/// The levels of track 10, frame by frame.
Sidechains withHat(std::span<const float> levels)
{
    Sidechains sidechains;
    sidechains.sounds[static_cast<std::size_t>(toHat.value() - 1)] = {levels, levels};
    return sidechains;
}

/// How loud a track is, as a Sidechain has it.
Sound levelsAt(double decibels, double seconds)
{
    return Sound(static_cast<std::size_t>(framesIn(seconds)), static_cast<float>(std::pow(10, decibels / 20)));
}

/// Every sample is the same, so one sample tells how far the door is open there.
Sound steady(double decibels, double seconds)
{
    return Sound(static_cast<std::size_t>(framesIn(seconds)), static_cast<float>(levelAt(decibels)));
}

Sound oneAfterTheOther(Sound first, const Sound& second)
{
    first.insert(first.end(), second.begin(), second.end());
    return first;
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

/// How loud the highs are beside the whole sound, in decibels. Without the first 0.1 s, where the tone itself begins.
double shareOfHighs(const Sound& sound)
{
    return 10 * std::log10(power(std::span<const float>(highsOf(sound)).subspan(4800)) / power(sound));
}

} // namespace

TEST_CASE("the gate hears each setting of the song")
{
    const Gate gate{.threshold = GateThreshold{-30},
        .attack = GateAttack{2},
        .hold = GateHold{300},
        .release = GateRelease{400},
        .range = GateRange{12},
        .sidechain = toHat,
        .isOn = false};
    CHECK((asHeard(gate)
        == HeardGate{.threshold{-30},
            .attack{2},
            .hold{300},
            .release{400},
            .range{12},
            .sidechain = toHat,
            .isOn = false}));
    const HeardGate usual = Settings{};
    CHECK((asHeard(Gate{}) == usual));
}

TEST_CASE("a drum is over earlier, and its beginning is whole")
{
    // It gets over -18 dB after 0.7 ms and is over -24 dB for the last time at 226 ms. Then come Hold and Release.
    const Sound before = tone(50, 0.5, [](double seconds) { return -4 - 87 * seconds; });
    const Sound after = afterwards(before, Settings{});
    CHECK(isWhole(after, before, framesIn(0.002), framesIn(0.245)));
    CHECK(loudest(part(after, framesIn(0.297), framesIn(0.5))) == 0);
    CHECK(inDecibels(loudest(part(before, framesIn(0.297), framesIn(0.5)))) > -31);
}

TEST_CASE("a sound just over Threshold keeps its exact samples, and one just under it is gone")
{
    for (const float threshold : {-60.0f, -18.0f, 0.0f}) {
        CAPTURE(threshold);
        const Sound over = tone(440, 0.1, threshold + 0.1);
        const Sound under = tone(440, 0.1, threshold - 0.1);
        CHECK(isWhole(afterwards(over, {.threshold{threshold}}), over, 100, 4800)); // The first wave opens the door.
        CHECK(loudest(afterwards(under, {.threshold{threshold}})) == 0);
    }
}

TEST_CASE("each track opens only its own door")
{
    const Sound loud = tone(110, 0.1, -3);
    const Sound quiet = tone(440, 0.1, -20);
    GateEffect effect(sampleRate);
    Tracks tracks(framesIn(0.1));
    for (std::size_t track = 0; track < trackCount; ++track)
        tracks.put(track, track % 3 == 0 ? loud : quiet);
    run(effect, tracks, Settings{}, allTracks(all));
    for (std::size_t track = 0; track < trackCount; ++track) {
        CAPTURE(track);
        if (track % 3 == 0)
            CHECK(isWhole(tracks.left(track), loud, 480, 4800));
        else
            CHECK(loudest(tracks.left(track)) == 0);
    }
}

TEST_CASE("the louder side of a track opens the door for both")
{
    const Sound loud = steady(-10, 0.1);
    const Sound quiet = steady(-40, 0.1);
    bool isLeftLouder = true;
    SUBCASE("left") {}
    SUBCASE("right") { isLeftLouder = false; }
    GateEffect effect(sampleRate);
    Tracks tracks(framesIn(0.1));
    std::ranges::copy(isLeftLouder ? loud : quiet, tracks.left(3).begin());
    std::ranges::copy(isLeftLouder ? quiet : loud, tracks.right(3).begin());
    run(effect, tracks, Settings{}, allTracks(all));
    CHECK(isWhole(tracks.left(3), isLeftLouder ? loud : quiet, 480, 4800));
    CHECK(isWhole(tracks.right(3), isLeftLouder ? quiet : loud, 480, 4800));
}

TEST_CASE("a track that does not go through keeps its exact samples, beside one that does")
{
    GateEffect effect(sampleRate);
    Tracks tracks(framesIn(0.2));
    tracks.fillWithNoise(0.001f);
    Tracks expected = tracks;
    expected.blocks()[4].clear();
    Amounts amounts{};
    amounts[4] = {all};
    run(effect, tracks, Settings{}, amounts);
    CHECK(tracks.everything() == expected.everything());
}

TEST_CASE("the amount says how much is cut, and not when")
{
    const Sound quiet = steady(-40, 0.1);
    Sound half = quiet;
    for (float& sample : half)
        sample *= 0.5f;
    CHECK(afterwards(quiet, Settings{}, 0.5f) == half);
    const Sound loud = tone(440, 0.1, -17.9);
    CHECK(isWhole(afterwards(loud, Settings{}, 0.1f), loud, 100, 4800));
}

TEST_CASE("with a Range, a shut door leaves the sound that much quieter, and an open one leaves it as it was")
{
    const Sound sound = oneAfterTheOther(steady(-40, 0.1), oneAfterTheOther(steady(-6, 0.1), steady(-40, 0.2)));
    for (const float range : {1.0f, 12.0f, 60.0f}) {
        CAPTURE(range);
        const Sound after = afterwards(sound, {.range{range}});
        CHECK(isWhole(after, sound, framesIn(0.1) + 50, framesIn(0.22)));
        CHECK(inDecibels(after.front()) == doctest::Approx(-40 - range).epsilon(0.0001));
        CHECK(inDecibels(after.back()) == doctest::Approx(-40 - range).epsilon(0.0001));
    }
    CHECK(afterwards(sound, {.range{full}}).back() == 0);
    // Half of the track goes through, and a quarter of that is left.
    CHECK(afterwards(sound, {.range{12.0412f}}, 0.5f).back() == doctest::Approx(sound.back() * 0.625));
}

TEST_CASE("Attack, Hold and Release take as long with a Range")
{
    const Sound sound = oneAfterTheOther(steady(-6, 0.1), steady(-40, 0.2));
    const Settings settings{.attack{50}, .release{100}};
    Settings withRange = settings;
    withRange.range = {12.0412f};
    const Sound whole = afterwards(sound, settings);
    const Sound after = afterwards(sound, withRange);
    float furthest = 0;
    for (std::size_t frame = 0; frame < sound.size(); ++frame) // Three quarters of what else would be gone.
        furthest = std::max(furthest, std::abs(after[frame] - std::lerp(whole[frame], sound[frame], 0.25f)));
    CHECK(furthest < 1e-6f);
}

TEST_CASE("with a Sidechain, only that track opens the door, and it is one for all that goes through")
{
    // The hat is as loud as Threshold wants for 0.1 s of each 0.2 s. All tracks are louder than that all the time.
    Sound hat = oneAfterTheOther(levelsAt(-17.9, 0.1), levelsAt(-24.1, 0.1));
    hat = oneAfterTheOther(hat, hat);
    const Sound pad = steady(0, 0.4);
    Tracks tracks(framesIn(0.4));
    for (std::size_t track = 0; track < trackCount; ++track)
        tracks.put(track, pad);
    GateEffect effect(sampleRate);
    Amounts amounts = allTracks(all);
    amounts[3] = {};
    const int block = 480;
    for (int done = 0; done < tracks.frames; done += block) {
        effect.follow(Settings{.sidechain = toHat}, amounts);
        effect.letThrough(tracks.part(done, block), nullptr, withHat(part(hat, done, done + block)));
    }
    const std::span<const float> first = tracks.left(0);
    for (const double hit : {0.0, 0.2}) {
        CAPTURE(hit);
        CHECK(isWhole(first, pad, framesIn(hit) + 50, framesIn(hit + 0.12)));
        CHECK(loudest(part(first, framesIn(hit + 0.17) + 1, framesIn(hit + 0.2))) == 0);
    }
    for (std::size_t track = 0; track < trackCount; ++track) {
        CAPTURE(track);
        CHECK(std::ranges::equal(tracks.left(track), track == 3 ? std::span<const float>(pad) : first));
        CHECK(std::ranges::equal(tracks.right(track), tracks.left(track)));
    }
}

TEST_CASE("a Sidechain that nobody has played yet, or that is broken, leaves the door shut")
{
    const auto soundWith = [](const Sound& levels) {
        GateEffect effect(sampleRate);
        Tracks tracks(4800);
        tracks.put(0, steady(0, 0.1));
        effect.follow(Settings{.sidechain = toHat}, onlyFirst(all));
        effect.letThrough(tracks.blocks(), nullptr, levels.empty() ? Sidechains{} : withHat(levels));
        return loudest(tracks.left(0));
    };
    CHECK(soundWith({}) == 0);
    CHECK(soundWith(Sound(4800, 0.0f)) == 0);
    CHECK(soundWith(Sound(4800, std::numeric_limits<float>::infinity())) == 0);
    CHECK(soundWith(Sound(4800, std::numeric_limits<float>::quiet_NaN())) == 0);
    CHECK(soundWith(levelsAt(0, 0.1)) > 0);
}

TEST_CASE("with a Sidechain, a track that comes in later finds the one door as it stands")
{
    const Sound pad = steady(0, 0.1);
    Tracks tracks(4800);
    tracks.put(0, pad);
    tracks.put(1, pad);
    const Sound silent(480, 0.0f);
    GateEffect effect(sampleRate);
    for (int done = 0; done < tracks.frames; done += 480) {
        Amounts amounts = onlyFirst(all);
        amounts[1] = {done < 2400 ? 0.0f : all};
        effect.follow(Settings{.sidechain = toHat}, amounts);
        effect.letThrough(tracks.part(done, 480), nullptr, withHat(silent));
    }
    CHECK(loudest(tracks.left(0)) == 0);
    CHECK(isWhole(tracks.left(1), pad, 0, 2400));
    CHECK(loudest(part(tracks.left(1), 2400 + framesIn(0.02), 4800)) == 0); // As soon as its amount is there.
}

TEST_CASE("Attack, Hold and Release take the time that they say")
{
    double rate = 0;
    SUBCASE("44.1 kHz") { rate = 44100; }
    SUBCASE("48 kHz") { rate = 48000; }
    SUBCASE("96 kHz") { rate = 96000; }
    const Sound sound = oneAfterTheOther(steady(0, 0.5), steady(-40, 1.5));
    const double quietFrom = sampleRate / 2; // In frames, at any rate.
    struct Times {
        float attack;
        float hold;
        float release;
    };
    for (const Times& times : std::vector<Times>{{1, 10, 10}, {1, 20, 50}, {10, 100, 200}, {100, 10, 500}}) {
        CAPTURE(times.attack);
        CAPTURE(times.hold);
        CAPTURE(times.release);
        GateEffect effect(rate);
        Tracks tracks(static_cast<int>(sound.size()));
        tracks.put(0, sound);
        run(effect, tracks,
            Settings{.attack{times.attack}, .hold{times.hold}, .release{times.release}}, onlyFirst(all));
        const auto gainAt = [&](double frame) {
            const auto index = static_cast<std::size_t>(std::lround(frame));
            return tracks.left(0)[index] / sound[index];
        };
        const double attack = times.attack * rate / 1000;
        const double shuts = quietFrom + times.hold * rate / 1000;
        const double release = times.release * rate / 1000;
        CHECK(std::abs(gainAt(attack / 2 - 1) - 0.5) < 0.02); // One frame of the shortest Attack is 0.03.
        CHECK(gainAt(0.9 * attack) < 1);
        CHECK(gainAt(1.01 * attack + 1) == 1);
        CHECK(gainAt(shuts - 1) == 1);
        CHECK(std::abs(gainAt(shuts + release / 2 - 1) - 0.5) < 0.02);
        CHECK(gainAt(shuts + 0.9 * release) > 0);
        CHECK(gainAt(shuts + 1.01 * release + 1) == 0);
    }
}

TEST_CASE("a sound that hovers around Threshold keeps the door open, and so does each wave of a low tone")
{
    Sound before;
    SUBCASE("2 dB up and down")
    {
        before = tone(440, 1, [](double seconds) { return -18 + 2 * std::sin(2 * std::numbers::pi * 5 * seconds); });
    }
    SUBCASE("30 Hz, just loud enough") { before = tone(30, 1, -17.9); }
    CHECK(isWhole(afterwards(before, fastest), before, 480, 48000));
}

TEST_CASE("up to 6 dB under Threshold, an open door stays open and a shut one stays shut")
{
    for (const auto& [decibels, staysOpen] : {std::pair{-18.1, true}, {-23.9, true}, {-24.1, false}}) {
        CAPTURE(decibels);
        const Sound quiet = steady(decibels, 0.5);
        CHECK(loudest(afterwards(quiet, fastest)) == 0);
        const Sound before = oneAfterTheOther(steady(-10, 0.1), quiet);
        const Sound after = afterwards(before, fastest);
        CHECK(isWhole(after, before, 480, framesIn(0.6)) == staysOpen);
        CHECK((after.back() == 0) == !staysOpen);
    }
}

TEST_CASE("a door does not click, also at the fastest Attack")
{
    // Louder and softer four times a second, within 5 ms each and without a corner, or the tone would click by itself.
    const Sound before = tone(110, 1, [](double seconds) {
        const double way = std::min(1.0, std::fmod(seconds, 0.125) / 0.005);
        const double share = (1 - std::cos(std::numbers::pi * way)) / 2;
        const bool getsLouder = static_cast<int>(seconds / 0.125) % 2 == 0;
        return 20 * std::log10(getsLouder ? 0.03 + 0.97 * share : 1 - 0.97 * share);
    });
    Settings settings = fastest;
    double most = -60;
    bool isShutBetween = true;
    SUBCASE("when it opens and shuts all the way") {}
    SUBCASE("when the sound gets loud again in the middle of Release")
    {
        settings.release = {200};
        most = -50; // There it turns round at once, but the sound is only just louder than Threshold.
        isShutBetween = false;
    }
    const Sound after = afterwards(before, settings);
    CHECK((loudest(part(after, framesIn(0.16), framesIn(0.25))) == 0) == isShutBetween);
    const Sound highs = highsOf(after);
    CHECK(inDecibels(loudest(std::span(highs).subspan(4800))) - inDecibels(loudest(after)) < most);
}

TEST_CASE("a sound that gets loud again in the middle of Release opens the door from where it is")
{
    const Sound start = oneAfterTheOther(steady(0, 0.1), steady(-40, 0.06)); // Hold, and half of Release.
    const Sound before = oneAfterTheOther(start, steady(0, 0.1));
    const Sound after = afterwards(before, {.hold{10}, .release{100}});
    float steepest = 0;
    float last = 0;
    for (std::size_t frame = 0; frame < before.size(); ++frame) {
        const float gain = after[frame] / before[frame];
        steepest = std::max(steepest, std::abs(gain - last));
        last = gain;
    }
    CHECK(steepest < 1.6f / 48); // The curve of Attack has 1.5 in its middle.
    const auto turn = static_cast<int>(start.size());
    CHECK(std::abs(after[start.size() - 1] / before[start.size() - 1] - 0.5f) < 0.001f);
    CHECK(isWhole(after, before, turn + 25, static_cast<int>(before.size()))); // Half of Attack is enough.
}

TEST_CASE("a hand that throws a setting about does not click")
{
    Settings low = fastest;
    Settings high = fastest;
    low.threshold = {-30};
    high.threshold = {0};
    float least = all;
    bool isThresholdThrown = false;
    SUBCASE("Threshold") { isThresholdThrown = true; }
    SUBCASE("Attack") { high.attack = {100}; }
    SUBCASE("Hold") { high.hold = {1000}; }
    SUBCASE("Release") { high.release = {2000}; }
    SUBCASE("the amount") { least = 0; }
    SUBCASE("Range") { high.range = {3}; }
    SUBCASE("Sidechain, to a silent track and back") { high.sidechain = toHat; }

    std::mt19937 dice(1);
    const Sound after = afterwards(tone(110, 2, -23), [&](GateEffect& effect, int frame) {
        const bool isHigh = dice() % 2 == 0;
        Settings settings = isHigh ? high : low;
        if (!isThresholdThrown) // So the door still goes back and forth.
            settings.threshold = {frame / 4800 % 2 == 0 ? -30.0f : 0.0f};
        effect.follow(settings, onlyFirst(isHigh ? all : least));
    });
    CHECK(shareOfHighs(after) < -65);
}

TEST_CASE("it is put in and taken out without a click")
{
    std::mt19937 dice(1);
    const Sound after = afterwards(tone(110, 1, -30), [&](GateEffect& effect, int) {
        if (dice() % 2 == 0)
            effect.follow(fastest, onlyFirst(all));
        else
            effect.leave();
    });
    CHECK(shareOfHighs(after) < -75);
}

TEST_CASE("a broken sample stays alone")
{
    float broken = 0;
    SUBCASE("infinite") { broken = std::numeric_limits<float>::infinity(); }
    SUBCASE("infinite below 0") { broken = -std::numeric_limits<float>::infinity(); }
    SUBCASE("not a number") { broken = std::numeric_limits<float>::quiet_NaN(); }
    SUBCASE("as large as a number can be") { broken = std::numeric_limits<float>::max(); }

    constexpr std::size_t place = 5000;
    constexpr std::size_t frames = 24000;
    const auto soundWith = [&](float sample) {
        GateEffect effect(sampleRate);
        Tracks tracks(static_cast<int>(frames));
        tracks.put(0, steady(-3, 0.5));
        tracks.put(1, steady(-40, 0.5));
        for (std::size_t track = 0; track < 2; ++track)
            tracks.left(track)[place] = tracks.right(track)[place] = sample;
        run(effect, tracks, Settings{}, allTracks(all));
        return tracks.everything();
    };
    Sound after = soundWith(broken);
    CHECK((after[place] == broken || std::isnan(broken))); // An open door does not even touch it.
    for (std::size_t side = 0; side < 4; ++side)
        after[side * frames + place] = 0;
    CHECK(after == soundWith(0));

    const auto whileItShuts = [&](float sample) {
        Sound sound = oneAfterTheOther(steady(-3, 0.1), steady(-40, 0.2));
        sound[place + 2400] = sample;
        return afterwards(sound, Settings{.release{200}});
    };
    after = whileItShuts(broken);
    CHECK(std::isfinite(after[place + 2400]));
    CHECK((after[place + 2400] == 0 || std::isfinite(broken)));
    after[place + 2400] = 0;
    CHECK(after == whileItShuts(0));
}

TEST_CASE("a setting outside of its range counts as the end of the range")
{
    constexpr float notANumber = std::numeric_limits<float>::quiet_NaN();
    constexpr float infinite = std::numeric_limits<float>::infinity();
    const Sound sound = oneAfterTheOther(tone(110, 0.1, 3), tone(110, 1.2, -80)); // Longer than the longest Hold.
    const auto isTheSame = [&](const Settings& wrong, const Settings& right) {
        return afterwards(sound, wrong) == afterwards(sound, right);
    };
    for (const float low : {0.0f, -5.0f, -infinite, notANumber}) {
        CAPTURE(low);
        CHECK(isTheSame({.threshold{low - 100}}, {.threshold{-60}}));
        CHECK(isTheSame({.attack{low}}, {.attack{1}}));
        CHECK(isTheSame({.hold{low}}, {.hold{10}}));
        CHECK(isTheSame({.release{low}}, {.release{10}}));
        CHECK(isTheSame({.range{low}}, {.range{1}}));
    }
    for (const float high : {5000.0f, infinite}) {
        CAPTURE(high);
        CHECK(isTheSame({.threshold{high}}, {.threshold{0}}));
        CHECK(isTheSame({.attack{high}}, {.attack{100}}));
        CHECK(isTheSame({.hold{high}}, {.hold{1000}}));
        CHECK(isTheSame({.release{high}}, {.release{2000}}));
        CHECK(isTheSame({.range{high}}, {.range{full}}));
    }
}

TEST_CASE("Threshold takes 20 ms, and one that slides is there before its next value comes")
{
    const Settings first{.threshold{-12}};
    Settings second{.threshold{-24}};
    int way = framesIn(0.02);
    SUBCASE("a jump") {}
    SUBCASE("a slide")
    {
        second.threshold.slides = true;
        way = framesPerSlide;
    }
    const Sound before = steady(-23.9, 0.2); // So the door opens at the very end of the way.
    const Sound after = afterwards(before, [&](GateEffect& effect, int frame) {
        effect.follow(frame < 4800 ? first : second, onlyFirst(all));
    });
    CHECK(loudest(part(after, 0, 4800 + way * 9 / 10)) == 0);
    CHECK(isWhole(after, before, 4800 + way + 48, 9600));
}

TEST_CASE("Range takes 20 ms, and one that slides is there before its next value comes")
{
    const Settings first{.range{full}};
    Settings second{.range{12}};
    int way = framesIn(0.02);
    SUBCASE("a jump") {}
    SUBCASE("a slide")
    {
        second.range.slides = true;
        way = framesPerSlide;
    }
    const Sound after = afterwards(steady(-40, 0.2), [&](GateEffect& effect, int frame) {
        effect.follow(frame < 4800 ? first : second, onlyFirst(all));
    });
    CHECK(loudest(part(after, 0, 4800)) == 0);
    CHECK(after[static_cast<std::size_t>(4800 + way / 2 - 1)] == doctest::Approx(after.back() / 2).epsilon(0.001));
    CHECK(isWhole(after, Sound(after.size(), after.back()), 4800 + way, 9600));
    CHECK(inDecibels(after.back()) == doctest::Approx(-52).epsilon(0.0001));
}

TEST_CASE("when it is put in while the amounts slide, they still take 20 ms to get there")
{
    Amounts sliding = onlyFirst(all);
    sliding.front().slides = true;
    const Sound before = steady(-30, 0.05);
    const Sound after = afterwards(before, [&](GateEffect& effect, int frame) {
        if (frame < 480)
            effect.leave();
        else
            effect.follow(fastest, sliding);
    });
    // After Hold and half of Release, half of what goes through is gone. That is three quarters of the sound by then.
    const std::size_t place = 480 + 480 + 240 - 1;
    CHECK(std::abs(after[place] / before[place] - (1 - 0.75f * 0.5f)) < 0.002f);
    CHECK(after.back() == 0);
}

TEST_CASE("a new gate starts shut")
{
    CHECK(loudest(afterwards(steady(-30, 0.1), Settings{})) == 0);
    const Sound loud = steady(0, 0.1);
    CHECK(afterwards(loud, Settings{}).front() < 0.01f * loud.front());
}

TEST_CASE("a track that comes in later does not dip, and is shut in time when it is quiet")
{
    bool isInBefore = true;
    SUBCASE("because its amount rises") {}
    SUBCASE("because the gate is put in") { isInBefore = false; }
    const auto comesIn = [&](const Sound& sound, const Settings& settings) {
        return afterwards(sound, [&](GateEffect& effect, int frame) {
            if (frame >= 480 || isInBefore)
                effect.follow(settings, onlyFirst(frame < 480 ? 0 : all));
            else
                effect.leave();
        });
    };
    const Sound loud = tone(110, 0.2, 0);
    CHECK(comesIn(loud, {.attack{100}}) == loud);

    const Sound quiet = steady(-30, 0.1);
    const Sound after = comesIn(quiet, Settings{});
    const int shuts = 480 + framesIn(0.02);
    CHECK(isWhole(after, quiet, 0, shuts));
    CHECK(loudest(part(after, shuts + framesIn(0.05) + 1, 4800)) == 0);
}

TEST_CASE("one that starts afresh sounds as a new one does, and is at its Threshold at once")
{
    GateEffect effect(sampleRate);
    Tracks loud(framesIn(0.1));
    loud.fillWithNoise(0.3f);
    run(effect, loud, Settings{.threshold{-60}}, onlyFirst(0.8f));
    effect.follow(Settings{}, onlyFirst(0.8f));
    effect.startAfresh();

    const Sound sound = oneAfterTheOther(tone(110, 0.02, -30), tone(110, 0.1, 0));
    Tracks tracks(static_cast<int>(sound.size()));
    tracks.put(0, sound);
    run(effect, tracks, Settings{}, onlyFirst(0.8f));
    CHECK(std::ranges::equal(tracks.left(0), afterwards(sound, Settings{}, 0.8f)));
}

TEST_CASE("the amounts still take their way when it starts afresh, and only arrive() has them at once")
{
    float amount = 0.4f;
    bool arrives = false;
    SUBCASE("when it starts afresh") {}
    SUBCASE("with arrive()")
    {
        amount = 0.8f;
        arrives = true;
    }
    GateEffect effect(sampleRate);
    effect.follow(Settings{}, onlyFirst(0.4f));
    effect.follow(Settings{}, onlyFirst(0.8f));
    effect.startAfresh();
    if (arrives)
        effect.arrive();
    const Sound quiet = steady(-30, 0.01);
    Tracks tracks(480);
    tracks.put(0, quiet);
    effect.letThrough(tracks.blocks());
    CHECK(std::abs(tracks.left(0).front() / quiet.front() - (1 - amount)) < 0.001f);
}

TEST_CASE("it is at rest once the doors of all tracks that go through are shut")
{
    GateEffect effect(sampleRate);
    CHECK(effect.isAtRest());
    effect.follow(Settings{}, allTracks(all));
    const auto letThrough = [&](double decibels, double seconds) {
        Tracks tracks(framesIn(seconds));
        tracks.put(3, steady(decibels, seconds));
        effect.letThrough(tracks.blocks());
    };
    letThrough(-30, 0.1);
    CHECK(effect.isAtRest());
    letThrough(0, 0.01);
    CHECK_FALSE(effect.isAtRest());
    letThrough(-30, 0.069); // Hold and Release together are 70 ms.
    CHECK_FALSE(effect.isAtRest());
    letThrough(-30, 0.002);
    CHECK(effect.isAtRest());

    letThrough(0, 0.01);
    effect.leave();
    letThrough(0, 0.01);
    CHECK_FALSE(effect.isAtRest());
    letThrough(0, 0.01); // The door is still open, but now the track goes past it.
    CHECK(effect.isAtRest());
}

TEST_CASE("when a track is turned down, its door opens and shuts as before, and so does the one beside it")
{
    constexpr float quieter = 0.5f; // A power of two, so that not even the last digit is another one.
    // From -3 to -27 dB and back, four times a second. So the door shuts and opens again in the second half.
    const Sound sound = tone(
        110, 0.5, [](double seconds) { return -15 + 12 * std::cos(2 * std::numbers::pi * 4 * seconds); });
    const auto secondHalves = [&](bool isQuieter) {
        GateEffect effect(sampleRate);
        Tracks tracks(framesIn(0.5));
        tracks.put(0, sound);
        tracks.put(1, sound);
        effect.follow(fastest, allTracks(all));
        effect.letThrough(tracks.part(0, 12000));
        if (isQuieter) {
            std::array<float, trackCount> gains;
            gains.fill(1);
            gains[0] = quieter;
            effect.turnDown(gains);
            for (const std::span<float> side : {tracks.left(0), tracks.right(0)})
                for (float& sample : side.subspan(12000))
                    sample *= quieter;
        }
        effect.letThrough(tracks.part(12000, 12000));
        const auto endOf = [&](std::size_t track) {
            const std::span<const float> end = tracks.left(track).subspan(12000);
            return Sound(end.begin(), end.end());
        };
        return std::array{endOf(0), endOf(1)};
    };
    auto expected = secondHalves(false);
    CHECK(std::ranges::count(expected[1], 0.0f) > 1000);
    for (float& sample : expected[0])
        sample *= quieter;
    CHECK(secondHalves(true) == expected);
}

TEST_CASE("silence does not hold a door open, also when all tracks are turned down to nothing")
{
    GateEffect effect(sampleRate);
    Tracks tracks(framesIn(0.1));
    tracks.fillWithNoise(0.3f);
    run(effect, tracks, Settings{}, allTracks(all));
    CHECK_FALSE(effect.isAtRest());
    effect.turnDown({});
    for (const StereoBlock& block : tracks.blocks())
        block.clear();
    run(effect, tracks, Settings{}, allTracks(all));
    CHECK(effect.isAtRest());
}

TEST_CASE("settings that change while no track goes through count at once")
{
    const auto soundAfter = [](const Settings& start) {
        return afterwards(steady(-30, 0.1), [&](GateEffect& effect, int frame) {
            effect.follow(frame < 480 ? start : Settings{}, onlyFirst(frame < 960 ? 0 : all));
        });
    };
    CHECK(soundAfter({.threshold{-60}, .attack{100}, .hold{1000}, .release{2000}}) == soundAfter(Settings{}));
}

TEST_CASE("blocks of any size give the same sound, also while everything changes")
{
    const auto soundIn = [](const std::function<int()>& blockSize) {
        std::mt19937 dice(3);
        const auto upTo = [&](int highest) { return static_cast<int>(dice() % static_cast<unsigned>(highest + 1)); };
        const auto between = [&](int lowest, int highest) {
            const auto value = static_cast<float>(lowest + upTo(highest - lowest));
            return HeardValue{value, upTo(3) == 0};
        };
        GateEffect effect(sampleRate);
        Tracks tracks(framesIn(2));
        tracks.fillWithNoise(0.3f);
        Sound hat;
        while (std::ssize(hat) < tracks.frames)
            hat.resize(hat.size() + 1500, static_cast<float>(std::pow(0.3, upTo(4))));
        for (int start = 0; start < tracks.frames; start += 1500) // Each track gets louder and softer on its own.
            for (const StereoBlock& block : tracks.part(start, 1500)) {
                const auto loudness = static_cast<float>(std::pow(0.3, upTo(4)));
                for (const std::span<float> side : {block.left, block.right})
                    for (float& sample : side)
                        sample *= loudness;
            }
        int done = 0;
        while (done < tracks.frames) {
            const Settings settings{.threshold = between(-60, 0),
                .attack = between(1, 100),
                .hold = between(10, 60),
                .release = between(10, 200),
                .range = upTo(1) == 0 ? HeardValue{full} : between(1, GateRange::highest),
                .sidechain = upTo(1) == 0 ? toHat : Sidechain{0}};
            Amounts amounts{};
            const bool isUsed = upTo(2) != 0;
            for (HeardValue& amount : amounts)
                amount = isUsed && upTo(1) == 0 ? shareOf(between(0, 100)) : HeardValue{};
            const bool leaves = upTo(3) == 0;
            if (upTo(9) == 0)
                effect.startAfresh();
            // An amount needs 960 frames to get to 0. Often the next change comes just before or after that.
            const int length = upTo(1) == 0 ? 950 + upTo(40) : 1 + upTo(2999);
            const int next = std::min(tracks.frames, done + length);
            while (done < next) {
                const int frames = std::min(blockSize(), next - done);
                if (leaves)
                    effect.leave();
                else
                    effect.follow(settings, amounts);
                effect.letThrough(tracks.part(done, frames), nullptr, withHat(part(hat, done, done + frames)));
                done += frames;
            }
        }
        return tracks.everything();
    };
    const Sound inLargeBlocks = soundIn([] { return 4096; });
    CHECK(inLargeBlocks == soundIn([] { return 1; }));
    CHECK(inLargeBlocks == soundIn([dice = std::mt19937(5)]() mutable { return 1 + static_cast<int>(dice() % 700); }));
}

TEST_CASE("it says how far it is open, which is the share of the sound that goes through")
{
    const Sound sound = oneAfterTheOther(steady(-6, 0.1), steady(-40, 0.2));
    Tracks tracks(static_cast<int>(sound.size()));
    tracks.put(0, sound);
    GateEffect effect(sampleRate);
    std::vector<float> openings;
    Settings settings{.attack{30}};
    float leastOpen = 0;
    SUBCASE("at a Range of Full") {}
    SUBCASE("at another one, where some always goes through")
    {
        settings.range = {12};
        leastOpen = std::pow(10.0f, -12.0f / 20);
    }
    for (int done = 0; done < tracks.frames; done += 96) {
        effect.follow(settings, onlyFirst(all));
        Opening shown;
        effect.letThrough(tracks.part(done, 96), &shown);
        const auto shareAt = [&](int frame) {
            const auto place = static_cast<std::size_t>(done + frame);
            return tracks.left(0)[place] / sound[place];
        };
        CAPTURE(done);
        CHECK(shown.last == doctest::Approx(shareAt(95)).epsilon(0.001));
        CHECK(shown.most == doctest::Approx(std::max({shareAt(31), shareAt(63), shareAt(95)})).epsilon(0.001));
        openings.push_back(shown.last);
    }
    CHECK(openings.front() > leastOpen);
    CHECK(openings.front() < leastOpen + 0.1f);
    CHECK(std::ranges::count(openings, 1.0f) > 30);
    CHECK(openings.back() == doctest::Approx(leastOpen));
}

TEST_CASE("of several tracks, the one that is open furthest counts, however little of it goes through")
{
    Tracks tracks(framesIn(0.05));
    Amounts amounts{};
    amounts[3] = amounts[12] = {1};
    amounts[7] = {0.1f};
    GateEffect effect(sampleRate);
    const auto openingAfter = [&] {
        for (const std::size_t quiet : {3u, 12u})
            tracks.put(quiet, steady(-40, 0.05));
        tracks.put(7, steady(-6, 0.05));
        tracks.put(9, steady(0, 0.05)); // It does not go through.
        effect.follow(Settings{.attack{100}}, amounts);
        Opening shown;
        effect.letThrough(tracks.blocks(), &shown);
        return shown.last;
    };
    CHECK(openingAfter() == doctest::Approx(0.5).epsilon(0.01));
    CHECK(openingAfter() == doctest::Approx(1).epsilon(0.01));
    amounts[7] = {0};
    CHECK(openingAfter() == 0);
}

TEST_CASE("nobody hears whether somebody looks at how far it is open")
{
    const auto soundWhen = [](bool isShown) {
        GateEffect effect(sampleRate);
        Tracks tracks(4800);
        tracks.fillWithNoise(0.1f);
        for (int done = 0; done < tracks.frames; done += 100) {
            effect.follow(Settings{.threshold{-11}, .attack{5}}, allTracks(0.7f));
            const TrackBlocks blocks = tracks.part(done, 100);
            Opening shown;
            const std::size_t before = allocationsOnThisThread();
            effect.letThrough(blocks, isShown ? &shown : nullptr);
            CHECK(allocationsOnThisThread() == before);
        }
        return tracks.everything();
    };
    CHECK(soundWhen(true) == soundWhen(false));
}

TEST_CASE("the gate takes no memory on the sound thread")
{
    GateEffect effect(sampleRate);
    Tracks tracks(4800);
    tracks.fillWithNoise(0.3f);
    const TrackBlocks blocks = tracks.blocks();
    const std::size_t before = allocationsOnThisThread();
    effect.follow(Settings{}, allTracks(0.5f));
    effect.letThrough(blocks);
    effect.follow(Settings{.threshold{0}}, allTracks(1));
    effect.letThrough(blocks);
    effect.turnDown({0.5f});
    effect.startAfresh();
    effect.leave();
    effect.letThrough(blocks);
    effect.arrive();
    const bool isAtRest = effect.isAtRest();
    CHECK(allocationsOnThisThread() == before);
    CHECK(isAtRest);
}
