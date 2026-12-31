#include "synth/mix/TubeDriveEffect.h"

#include "synth/mix/FuzzEffect.h"
#include "synth/mix/Headroom.h"
#include "synth/mix/tests/ThroughTracks.h"
#include "tests/support/AllocationCount.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <limits>
#include <numbers>
#include <optional>
#include <random>
#include <span>
#include <string>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::throughtracks;

namespace {

/// A test names only the settings that it is about.
struct Settings {
    HeardValue drive{40};
    HeardValue tone{50};
    HeardValue cleanBass{0};
    HeardValue volume{0};
    TubeDrive::Mode mode = TubeDrive::Mode::tube;

    operator HeardTubeDrive() const
    {
        return {.drive = drive, .tone = tone, .cleanBass = cleanBass, .volume = volume, .mode = mode};
    }
};

void run(TubeDriveEffect& effect, Tracks& tracks, const Settings& settings, const Amounts& amounts)
{
    run(effect, tracks, [&](int) { effect.follow(settings, amounts); });
}

Sound afterwards(const Sound& sound, const std::function<void(TubeDriveEffect&, int)>& follow, double rate = usualRate)
{
    return soundThrough(sound, follow, rate);
}

Sound afterwards(const Sound& sound, const Settings& settings, float amount = all, double rate = usualRate)
{
    const auto follow = [&](TubeDriveEffect& effect, int) { effect.follow(settings, allTracks(amount)); };
    return afterwards(sound, follow, rate);
}

// A copy of the Tube saturator as it was before the modes were added. It is the reference that Mode::tube, with Clean
// bass off, must match bit for bit on whatever machine and in whatever build it runs.
constexpr double refThinnedBelow = 350;
constexpr double refRoundedAbove = 8000;
constexpr double refCoupledAbove = 30;
constexpr double refLetOutAbove = 10;
constexpr double refDarkestTone = 1500;
constexpr double refBrightestTone = 20000;
constexpr float refThinning = 0.7f;
constexpr float refLeastBias = 0.3f;
constexpr float refColdness = 0.1f;
constexpr float refSecondBias = 0.3f;
constexpr double refRestSeconds = 0.2;
constexpr std::array<float, 11> refMakeup{
    5.2f, 1.2f, -2.7f, -5.3f, -7.1f, -8.1f, -8.8f, -9.3f, -9.7f, -9.9f, -10.1f};

float refGainOf(float decibels)
{
    constexpr float octavesPerDecibel = 0.16609640f;
    return std::exp2(octavesPerDecibel * decibels);
}

float refMakeupAt(float drive)
{
    const float place = drive * static_cast<float>(refMakeup.size() - 1);
    const auto before = std::min(static_cast<std::size_t>(place), refMakeup.size() - 2);
    return std::lerp(refMakeup[before], refMakeup[before + 1], place - static_cast<float>(before));
}

float refDirtAt(float drive)
{
    constexpr float allDirt = 0.5f;
    const float way = std::min(drive / allDirt, 1.0f);
    return way * way * (3 - 2 * way);
}

struct ReferenceTubeKnobs {
    float clean = 1;
    float dirty = 0;
    float firstGain = 1;
    float firstBias = 0;
    float firstRest = 0;
    float secondGain = 1;
    float toneStep = 1;

    friend bool operator==(const ReferenceTubeKnobs&, const ReferenceTubeKnobs&) = default;
};

struct ReferenceTubeRates {
    explicit ReferenceTubeRates(double sampleRate)
        : momentsInFrame(HigherRate::momentsInFrame(sampleRate))
        , momentsInSecond(static_cast<double>(momentsInFrame) * sampleRate)
        , framesOfRest(static_cast<int>(refRestSeconds * sampleRate))
    {
        const auto stepAt = [this](double hertz) {
            return static_cast<float>(1 - std::exp(-2 * std::numbers::pi * hertz / momentsInSecond));
        };
        lowStep = stepAt(refThinnedBelow);
        roundStep = stepAt(refRoundedAbove);
        coupleStep = stepAt(refCoupledAbove);
        directStep = stepAt(refLetOutAbove);
        secondRest = SoftBend::of(refSecondBias);
    }

    ReferenceTubeKnobs knobsFor(float drive, float tone, float volume) const
    {
        drive /= 100;
        const float dirt = refDirtAt(drive);
        const float gain = refGainOf(volume);
        const double hertz =
            refDarkestTone * std::pow(refBrightestTone / refDarkestTone, static_cast<double>(tone) / 100);
        ReferenceTubeKnobs knobs;
        knobs.clean = gain * (1 - dirt);
        knobs.dirty = gain * dirt * refGainOf(refMakeupAt(drive));
        knobs.firstGain = 1.5f * std::pow(20.0f, drive);
        knobs.firstBias = refLeastBias + refColdness * knobs.firstGain;
        knobs.firstRest = SoftBend::of(knobs.firstBias);
        knobs.secondGain = 1 + 3 * drive;
        knobs.toneStep = static_cast<float>(1 - std::exp(-2 * std::numbers::pi * hertz / momentsInSecond));
        return knobs;
    }

    std::size_t momentsInFrame;
    double momentsInSecond;
    int framesOfRest;
    float lowStep;
    float roundStep;
    float coupleStep;
    float directStep;
    float secondRest;
};

class ReferenceTubes {
public:
    static constexpr std::size_t mostFrames = HigherRate::mostFrames;
    using Knobs = ReferenceTubeKnobs;
    using Rates = ReferenceTubeRates;

    struct Stretch {
        std::array<Lanes, mostFrames> sounds{};
        std::array<Lanes, mostFrames> inside{};
        std::array<Lanes, mostFrames> amounts{};
    };

    void letThrough(Stretch& stretch, std::span<const ReferenceTubeKnobs> knobs, const ReferenceTubeRates& rates)
    {
        for (std::size_t start = 0; start < knobs.size();) {
            const std::size_t most = knobs.size() - start;
            std::array<Lanes, mostFrames> heard;
            const std::size_t frames = rests.listen(std::span(stretch.sounds).subspan(start, most),
                std::span(stretch.inside).subspan(start, most), heard, rates.framesOfRest,
                [this](std::size_t lane) { forget(lane); });
            const std::span<const Lanes> amounts = std::span(stretch.amounts).subspan(start, frames);
            const std::span<const ReferenceTubeKnobs> knobsNow = knobs.subspan(start, frames);
            std::array<Lanes, mostFrames> through;
            higherRate.letThrough(std::span(heard).first(frames), std::span(through).first(frames),
                rates.momentsInFrame, [&](std::span<Lanes> moments) { glow(moments, amounts, knobsNow, rates); });

            const Lanes awake = rests.awake(rates.framesOfRest);
            for (std::size_t frame = 0; frame < frames; ++frame) {
                const Lanes before = stretch.sounds[start + frame];
                const Lanes inside = stretch.inside[start + frame];
                const Lanes clean = heard[frame];
                const Lanes dirty = through[frame];
                Lanes result;
                for (std::size_t lane = 0; lane < laneCount; ++lane) {
                    const float mixed = clean[lane] + inside[lane] * (awake[lane] * dirty[lane] - clean[lane]);
                    result[lane] = inside[lane] != 0 ? mixed : before[lane];
                }
                stretch.sounds[start + frame] = result;
            }
            start += frames;
        }
    }

    bool isSilent(const ReferenceTubeRates& rates) const { return rests.isAllAtRest(rates.framesOfRest); }

private:
    struct Tube {
        Lanes rounded{};
        SoftBend bend;
    };

    struct State {
        Lanes low{};
        Tube first;
        Lanes coupled{};
        Tube second;
        Lanes bright{};
        Lanes direct{};
    };

    void forget(std::size_t lane)
    {
        higherRate.forget(lane);
        for (Lanes* each : {&state.low, &state.first.rounded, &state.coupled, &state.second.rounded, &state.bright,
                 &state.direct})
            (*each)[lane] = 0;
        warmFor.reset();
    }

    static void warmUp(State& state, ReferenceTubeKnobs knobs)
    {
        const auto warm = [](Tube& tube, float gain, float bias) {
            for (std::size_t lane = 0; lane < laneCount; ++lane)
                tube.bend.startAt(lane, gain * tube.rounded[lane] + bias);
        };
        warm(state.first, knobs.firstGain, knobs.firstBias);
        warm(state.second, knobs.secondGain, refSecondBias);
    }

    void glow(std::span<Lanes> moments, std::span<const Lanes> amounts, std::span<const ReferenceTubeKnobs> knobs,
        const ReferenceTubeRates& rates)
    {
        State now = state;
        const ReferenceTubeRates steps = rates;
        for (std::size_t frame = 0; frame < knobs.size(); ++frame) {
            const ReferenceTubeKnobs all = knobs[frame];
            const Lanes amount = amounts[frame];
            if (warmFor != all) {
                warmUp(now, all);
                warmFor = all;
            }
            for (Lanes& moment : moments.subspan(rates.momentsInFrame * frame, rates.momentsInFrame)) {
                const Lanes sound = moment;
                Lanes result;
                for (std::size_t lane = 0; lane < laneCount; ++lane) {
                    now.low[lane] += steps.lowStep * (sound[lane] - now.low[lane]);
                    const float thinned = sound[lane] - refThinning * now.low[lane];
                    now.first.rounded[lane] += steps.roundStep * (thinned - now.first.rounded[lane]);
                    const float intoFirst = all.firstGain * now.first.rounded[lane] + all.firstBias;
                    const float warm = now.first.bend.next(lane, intoFirst) - all.firstRest;

                    now.coupled[lane] += steps.coupleStep * (warm - now.coupled[lane]);
                    now.second.rounded[lane] += steps.roundStep * (warm - now.coupled[lane] - now.second.rounded[lane]);
                    const float intoSecond = all.secondGain * now.second.rounded[lane] + refSecondBias;
                    const float square = now.second.bend.next(lane, intoSecond) - steps.secondRest;

                    now.bright[lane] += all.toneStep * (square - now.bright[lane]);
                    now.direct[lane] += steps.directStep * (now.bright[lane] - now.direct[lane]);
                    const float through = all.clean * sound[lane] + all.dirty * (now.bright[lane] - now.direct[lane]);
                    result[lane] = sound[lane] + amount[lane] * (through - sound[lane]);
                }
                moment = result;
            }
        }
        state = now;
    }

    LaneRests rests;
    HigherRate higherRate;
    std::optional<ReferenceTubeKnobs> warmFor;
    State state;
};

class ReferenceTubeDriveEffect {
public:
    using Amounts = TracksInLanes<ReferenceTubes>::Amounts;

    explicit ReferenceTubeDriveEffect(double sampleRate) : way(sampleRate, fullLevel)
    {
        drive.jumpTo(settings.drive.now);
        tone.jumpTo(settings.tone.now);
        volume.jumpTo(settings.volume.now);
        settled = way.rates().knobsFor(drive.now(), tone.now(), volume.now());
    }

    void follow(const HeardTubeDrive& wanted, const Amounts& amounts)
    {
        if (wanted != settings) {
            settings = wanted;
            const int frames = way.framesOfMove();
            drive.follow(withinRange<TubeDriveAmount>(wanted.drive), frames);
            tone.follow(withinRange<TubeDriveTone>(wanted.tone), frames);
            volume.follow(withinRange<TubeDriveVolume>(wanted.volume, 2), frames);
        }
        if (!isAnyUsed())
            arrive();
        way.follow(amounts);
    }

    void letThrough(const TrackBlocks& tracks)
    {
        way.letThrough(tracks, [this] {
            if (!drive.isStill() || !tone.isStill() || !volume.isStill())
                settled = way.rates().knobsFor(drive.next(), tone.next(), volume.next());
            return settled;
        });
    }

    void arrive()
    {
        for (SmoothGain* value : {&drive, &tone, &volume})
            value->arrive();
        settled = way.rates().knobsFor(drive.now(), tone.now(), volume.now());
        way.arrive();
    }

    bool isAnyUsed() const { return way.isAnyUsed(); }

private:
    TracksInLanes<ReferenceTubes> way;
    HeardTubeDrive settings = asHeard(TubeDrive{});
    SmoothGain drive;
    SmoothGain tone;
    SmoothGain volume;
    ReferenceTubeKnobs settled;
};

float integerNoise(std::uint64_t seed)
{
    std::uint64_t z = seed + 0x9E3779B97F4A7C15ULL;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    z ^= z >> 31;
    const auto value = static_cast<std::int32_t>(z >> 40) - 0x800000;
    return static_cast<float>(value) / 8388608.0f;
}

} // namespace

TEST_CASE("a track that does not go through the tubes keeps its exact samples")
{
    TubeDriveEffect effect(usualRate);
    Tracks tracks(9600);
    tracks.fillWithNoise(0.3f);
    const Sound before = tracks.everything();
    const auto isAsBefore = [&](std::size_t track) {
        const std::size_t place = 2 * track * static_cast<std::size_t>(tracks.frames);
        const std::span<const float> old = std::span(before).subspan(place, 2 * tracks.left(track).size());
        return std::ranges::equal(tracks.left(track), old.first(tracks.left(track).size()))
            && std::ranges::equal(tracks.right(track), old.last(tracks.left(track).size()));
    };

    SUBCASE("because its amount is 0")
    {
        run(effect, tracks, Settings{}, onlyTrack(5));
        CHECK_FALSE(isAsBefore(5));
    }
    SUBCASE("because the effect is gone") { run(effect, tracks, [&](int) { effect.leave(); }); }

    for (const std::size_t track : {0, 4, 6, 7, 15}) {
        CAPTURE(track);
        CHECK(isAsBefore(track));
    }
}

TEST_CASE("each track goes through by itself")
{
    const Sound sound = tone(Wave::saw, 2, 480, -6);
    const auto thirdTrack = [&](float levelOfOthers) {
        TubeDriveEffect effect(usualRate);
        Tracks tracks(static_cast<int>(sound.size()));
        tracks.fillWithNoise(levelOfOthers);
        tracks.put(2, sound);
        run(effect, tracks, Settings{.drive{100}}, allTracks(all));
        return Sound(tracks.left(2).begin(), tracks.left(2).end());
    };
    CHECK(thirdTrack(0) == thirdTrack(1));
}

TEST_CASE("with Drive at 0, a sound stays as good as it was")
{
    double rate = 0;
    SUBCASE("44.1 kHz") { rate = 44100; }
    SUBCASE("48 kHz") { rate = 48000; }
    SUBCASE("96 kHz") { rate = 96000; }
    const int stretch = static_cast<int>(rate / 100);
    for (const int hundreds : {1, 10, 50, 100, 150, 180}) {
        CAPTURE(hundreds);
        const Sound before = tone(Wave::sine, hundreds, stretch, 0);
        for (const float amount : {all, 0.5f}) {
            CAPTURE(amount);
            const Sound after = afterwards(before, {.drive{0}}, amount, rate);
            CHECK(std::abs(loudnessOf(after) - loudnessOf(before)) < 0.05);
            const auto tones = tonesOf(after, stretch);
            for (std::size_t number = 0; number < tones.size(); ++number)
                if (number != static_cast<std::size_t>(hundreds) && std::abs(tones[number]) > 0.00001 * fullLevel)
                    FAIL_CHECK("a tone at " << number << " hundred hertz");
        }
    }
}

TEST_CASE("what comes out is less than 0.1 ms late, and the part that goes past waits for it")
{
    for (const double rate : {44100.0, 48000.0, 88200.0, 96000.0, 192000.0}) {
        CAPTURE(rate);
        const int stretch = static_cast<int>(rate / 100);
        const auto lateBy = [&](int times, float amount) {
            const Sound before = tone(Wave::sine, times, stretch, -6);
            const auto place = static_cast<std::size_t>(times);
            const std::complex<double> in = tonesOf(before, stretch).at(place);
            const std::complex<double> out = tonesOf(afterwards(before, {.drive{0}}, amount, rate), stretch).at(place);
            return -std::arg(out / in) / (2 * std::numbers::pi * times / stretch); // In samples.
        };
        for (const int hundreds : {2, 10, 30}) {
            CAPTURE(hundreds);
            const double late = lateBy(hundreds, all);
            MESSAGE("values: ", rate, " Hz, a tone of ", 100 * hundreds, " Hz is ", late, " samples late");
            CHECK(late > 0);
            CHECK(1000 * late / rate < 0.1);
            CHECK(std::abs(late - lateBy(hundreds, 0.5f)) < 0.01);
        }
    }
}

TEST_CASE("Drive goes from warm to really dirty")
{
    const auto harmonicsAt = [](Wave wave, float drive) {
        return harmonicsOf(afterwards(tone(wave, 1, 240, -6, 300), {.drive{drive}}), 1, 240, 9);
    };
    const auto values = [](const std::vector<double>& levels) {
        std::string text;
        for (const double level : levels)
            text += std::to_string(std::lround(level)) + " ";
        return text;
    };
    for (const Wave wave : {Wave::sine, Wave::square, Wave::saw})
        for (const float drive : {0.0f, 10.0f, 20.0f, 30.0f, 40.0f, 60.0f, 80.0f, 100.0f})
            MESSAGE("values: wave ", static_cast<int>(wave), ", Drive ", drive, ": ", values(harmonicsAt(wave, drive)));

    // The second harmonic makes it warm, and the high ones make it dirty.
    const auto warm = harmonicsAt(Wave::sine, 20);
    CHECK(warm[1] > -30);
    CHECK(warm[1] < -10);
    CHECK(warm[2] < warm[1] - 10);
    CHECK(warm[7] < -50);
    const auto dirty = harmonicsAt(Wave::sine, 100);
    CHECK(dirty[1] > -12);
    CHECK(dirty[6] > -25); // The 8th is almost gone at this level, and those beside it are not.
    CHECK(dirty[8] > -25);
}

TEST_CASE("a square wave gets warm too, though a tube alone would leave it square")
{
    const auto second = [](float drive) {
        return harmonicsOf(afterwards(tone(Wave::square, 2, 480, -8, 200), {.drive{drive}}), 2, 480, 2)[1];
    };
    CHECK(second(0) < -90);
    CHECK(second(60) > -30);
}

TEST_CASE("high notes bring up next to no false tones, also with all Drive")
{
    double rate = 0;
    double more = 0; // At a high rate, the tubes work at two times that and no longer at four times.
    SUBCASE("44.1 kHz") { rate = 44100; }
    SUBCASE("48 kHz") { rate = 48000; }
    SUBCASE("88.2 kHz") { rate = 88200, more = 10; }
    SUBCASE("96 kHz") { rate = 96000, more = 10; }
    const int stretch = static_cast<int>(rate / 100);
    const auto worst = [&](int hundreds, double decibels, float drive = 100) {
        double most = -200;
        for (const Wave wave : {Wave::sine, Wave::square, Wave::saw})
            for (const float bright : {50.0f, 100.0f})
                most = std::max(most,
                    falseTones(
                        afterwards(tone(wave, hundreds, stretch, decibels), {.drive{drive}, .tone{bright}}, all, rate),
                        hundreds, stretch, rate));
        MESSAGE("values: ", rate, " Hz, Drive ", drive, ", a note of ", 100 * hundreds, " Hz at ", decibels,
            " dB: ", most, " dB");
        return most;
    };
    CHECK(worst(11, -6) < -76 + more);
    CHECK(worst(23, -6) < -66 + more);
    CHECK(worst(41, -6) < -59 + more);
    CHECK(worst(83, -6) < -48 + more); // The highest note.
    CHECK(worst(23, 0) < -64 + more);
    CHECK(worst(83, 0) < -46 + more);
    CHECK(worst(23, -6, 40) < -85 + more);
    CHECK(worst(83, -6, 40) < -65 + more);
}

TEST_CASE("Drive changes the sound and hardly the loudness")
{
    for (const Wave wave : {Wave::sine, Wave::square, Wave::saw})
        for (const int times : {1, 2, 4, 9}) { // From 100 to 900 Hz.
            const Sound before = tone(wave, times, 480, -8);
            for (const float drive : {10.0f, 25.0f, 50.0f, 75.0f, 100.0f}) {
                const double change = loudnessOf(afterwards(before, {.drive{drive}})) - loudnessOf(before);
                CAPTURE(static_cast<int>(wave));
                CAPTURE(times);
                CAPTURE(drive);
                CHECK(std::abs(change) < 4); // The makeup fits our own sounds best, and not each plain wave.
            }
        }
}

TEST_CASE("Tone says how bright the dirt is")
{
    const auto harmonicsAt = [](float toneValue) {
        return harmonicsOf(afterwards(tone(Wave::sine, 2, 480, -6, 200), {.drive{80}, .tone{toneValue}}), 2, 480, 21);
    };
    const auto dark = harmonicsAt(0);
    const auto middle = harmonicsAt(50);
    const auto bright = harmonicsAt(100);
    CHECK(dark[20] < middle[20] - 6);
    CHECK(middle[20] < bright[20] - 1);
}

TEST_CASE("Volume makes what goes through louder or quieter")
{
    const Sound sound = tone(Wave::sine, 4, 480, -6);
    const double usual = loudnessOf(afterwards(sound, Settings{}));
    CHECK(std::abs(loudnessOf(afterwards(sound, {.volume{12}})) - usual - 12) < 0.01);
    CHECK(std::abs(loudnessOf(afterwards(sound, {.volume{-12}})) - usual + 12) < 0.01);
}

TEST_CASE("no direct current comes out")
{
    for (const Wave wave : {Wave::sine, Wave::saw})
        for (const float drive : {20.0f, 60.0f, 100.0f}) {
            CAPTURE(static_cast<int>(wave));
            CAPTURE(drive);
            const Sound after = afterwards(tone(wave, 1, 480, 0, 200), {.drive{drive}});
            CHECK(inDecibels(std::abs(tonesOf(after, 480)[0]) / fullLevel) < -80);
        }
}

TEST_CASE("nothing comes out of silence, and it is silent again soon after the last sound")
{
    TubeDriveEffect effect(usualRate);
    CHECK(effect.isSilent());
    Tracks nothing(480);
    int block = 0;
    const auto turnEverything = [&](int) {
        const float value = static_cast<float>(++block % 2 * 100);
        effect.follow(Settings{.drive{value}, .tone{value}, .volume{value / 10}}, allTracks(all));
    };
    run(effect, nothing, turnEverything);
    CHECK(loudest(nothing.everything()) == 0.0f);
    CHECK(effect.isSilent());

    Tracks tracks(4800);
    tracks.fillWithNoise(1);
    run(effect, tracks, Settings{.drive{100}}, allTracks(all));
    CHECK_FALSE(effect.isSilent());
    double seconds = 0;
    while (!effect.isSilent() && seconds < 10) {
        nothing = Tracks(480);
        run(effect, nothing, turnEverything);
        seconds += 0.01;
    }
    CHECK(seconds < 0.3);
    CHECK(loudest(nothing.left(0)) < 0.00001f);
    run(effect, nothing = Tracks(480), turnEverything);
    CHECK(loudest(nothing.everything()) == 0.0f);
}

TEST_CASE("after a silence, a sound comes out as from new tubes")
{
    const Sound sound = tone(Wave::saw, 3, 480, -3, 10);
    Sound twice = sound;
    twice.resize(sound.size() + 14400);
    twice.insert(twice.end(), sound.begin(), sound.end());
    const Sound after = afterwards(twice, {.drive{90}});
    CHECK(std::ranges::equal(std::span(after).first(sound.size()), std::span(after).last(sound.size())));
}

TEST_CASE("nothing rings on in tubes that all tracks have left")
{
    TubeDriveEffect effect(usualRate);
    Tracks tracks(4800);
    tracks.fillWithNoise(1);
    run(effect, tracks, Settings{}, allTracks(all));
    Tracks more(1440);
    more.fillWithNoise(1);
    run(effect, more, [&](int) { effect.leave(); });
    CHECK(effect.isSilent());
}

TEST_CASE("nothing jumps when an amount or a setting changes, or when the effect is put in or taken out")
{
    Settings usual{.drive{30}};
    Settings changed = usual;
    std::function<void(TubeDriveEffect&, bool)> change = [&](TubeDriveEffect& effect, bool isAfter) {
        effect.follow(isAfter ? changed : usual, allTracks(all));
    };

    float cornerOfSlide = 0.001f; // A straight slide of 20 ms has a small one where it begins and where it ends.
    SUBCASE("Drive up")
    {
        usual.drive = {0};
        changed.drive = {100};
    }
    SUBCASE("Drive down")
    {
        usual.drive = {100};
        changed.drive = {0};
    }
    SUBCASE("Tone up")
    {
        usual = {.drive{100}, .tone{0}};
        changed = {.drive{100}, .tone{100}};
    }
    SUBCASE("Tone down")
    {
        usual = {.drive{100}, .tone{100}};
        changed = {.drive{100}, .tone{0}};
    }
    SUBCASE("Volume")
    {
        changed.volume = {12};
        cornerOfSlide = 0.004f; // Four times as loud.
    }
    SUBCASE("everything")
    {
        usual = {.drive{10}, .tone{0}, .volume{-12}};
        changed = {.drive{90}, .tone{100}, .volume{12}};
    }
    SUBCASE("Clean bass on")
    {
        usual = {.drive{80}, .cleanBass{0}};
        changed = {.drive{80}, .cleanBass{150}};
    }
    SUBCASE("Clean bass off")
    {
        usual = {.drive{80}, .cleanBass{150}};
        changed = {.drive{80}, .cleanBass{0}};
    }
    SUBCASE("Clean bass frequency")
    {
        usual = {.drive{80}, .cleanBass{60}};
        changed = {.drive{80}, .cleanBass{500}};
    }
    SUBCASE("Tube to Tape")
    {
        usual = {.drive{60}, .mode = TubeDrive::Mode::tube};
        changed = {.drive{60}, .mode = TubeDrive::Mode::tape};
    }
    SUBCASE("Tape to Transistor")
    {
        usual = {.drive{60}, .mode = TubeDrive::Mode::tape};
        changed = {.drive{60}, .mode = TubeDrive::Mode::transistor};
    }
    SUBCASE("Transistor to Tube")
    {
        usual = {.drive{60}, .mode = TubeDrive::Mode::transistor};
        changed = {.drive{60}, .mode = TubeDrive::Mode::tube};
    }
    SUBCASE("the amount up")
    {
        change = [&](TubeDriveEffect& effect, bool isAfter) {
            effect.follow(usual, allTracks(isAfter ? 1.0f : 0.0f));
        };
    }
    SUBCASE("the amount down")
    {
        change = [&](TubeDriveEffect& effect, bool isAfter) {
            effect.follow(usual, allTracks(isAfter ? 0.0f : 1.0f));
        };
    }
    SUBCASE("a small amount")
    {
        change = [&](TubeDriveEffect& effect, bool isAfter) {
            effect.follow(usual, allTracks(isAfter ? 0.02f : 0.0f));
        };
    }
    SUBCASE("put in")
    {
        change = [&](TubeDriveEffect& effect, bool isAfter) {
            if (isAfter)
                effect.follow(usual, allTracks(all));
            else
                effect.leave();
        };
    }
    SUBCASE("taken out")
    {
        change = [&](TubeDriveEffect& effect, bool isAfter) {
            if (isAfter)
                effect.leave();
            else
                effect.follow(usual, allTracks(all));
        };
    }

    // The change comes at different moments of the wave.
    const Sound sound = tone(Wave::sine, 1, 480, -6, 40);
    for (const int when : {4800, 4920, 5040, 5160}) {
        CAPTURE(when);
        TubeDriveEffect effect(usualRate);
        Tracks tracks(static_cast<int>(sound.size()));
        tracks.put(0, sound);
        run(effect, tracks, [&](int frame) { change(effect, frame >= when); }, 120);
        const std::span<const float> after = tracks.left(0);
        const float usualCorner = std::max(sharpest(after.subspan(3000, 1000)), sharpest(after.last(4800)));
        const float cornerWithin = sharpest(after.subspan(4000, 4800));
        MESSAGE("values: corner ", cornerWithin / fullLevel, ", usually ", usualCorner / fullLevel);
        CHECK(cornerWithin < 1.5f * usualCorner + cornerOfSlide * fullLevel);
    }
}

TEST_CASE("what automation slides has arrived soon after its last value, and what a person moves takes longer")
{
    const auto soundAfter = [](int pieces, bool slides) {
        TubeDriveEffect effect(usualRate);
        Settings settings;
        Amounts amounts{};
        for (int piece = 0; piece <= pieces; ++piece) { // In silence, so that only where it has got to is heard later.
            const float way = pieces == 0 ? 1 : static_cast<float>(piece) / static_cast<float>(pieces);
            settings = {.drive{80 * way, slides}, .tone{20 + 60 * way, slides}, .volume{-6 * way, slides}};
            amounts.fill({0.2f + 0.7f * way, slides});
            Tracks nothing(framesPerSlide);
            run(effect, nothing, [&](int) { effect.follow(settings, amounts); });
        }
        Tracks tracks(2400);
        tracks.fillWithNoise(0.3f);
        run(effect, tracks, [&](int) { effect.follow(settings, amounts); });
        return tracks.everything();
    };
    const Sound atRest = soundAfter(0, false);
    CHECK(soundAfter(100, true) == atRest);
    CHECK(soundAfter(100, false) != atRest);
}

TEST_CASE("while automation slides Drive, Tone and Volume without a pause, the sound changes evenly")
{
    constexpr int slideFrames = 9600; // 200 ms up, and as long down again.
    const Sound sound = tone(Wave::sine, 1, 480, -6);
    const auto settingsAt = [](float way) {
        const bool slides = true;
        return Settings{.drive{100 * way, slides}, .tone{100 * way, slides}, .volume{6 * way - 6, slides}};
    };
    const auto soundIn = [&](int cut) { // Each piece of a slide comes in two blocks when there is a cut.
        TubeDriveEffect effect(usualRate);
        Tracks tracks(static_cast<int>(sound.size()));
        tracks.put(0, sound);
        for (int done = 0; done < tracks.frames; done += framesPerSlide) {
            const int in = (done + framesPerSlide) % (2 * slideFrames);
            const float way = static_cast<float>(in < slideFrames ? in : 2 * slideFrames - in) / slideFrames;
            const int frames = std::min(framesPerSlide, tracks.frames - done);
            const int first = std::min(cut, frames);
            effect.follow(settingsAt(way), allTracks(all));
            if (first > 0)
                effect.letThrough(tracks.part(done, first));
            effect.follow(settingsAt(way), allTracks(all));
            if (first < frames)
                effect.letThrough(tracks.part(done + first, frames - first));
        }
        return Sound(tracks.left(0).begin(), tracks.left(0).end());
    };
    const Sound moving = soundIn(0);
    CHECK(moving == soundIn(17));

    float cornerAtRest = 0;
    for (const float way : {0.0f, 0.25f, 0.5f, 0.75f, 1.0f}) {
        const Sound still = afterwards(sound, settingsAt(way));
        cornerAtRest = std::max(cornerAtRest, sharpest(std::span(still).last(4800)));
    }
    CHECK(sharpest(moving) < 1.1f * cornerAtRest);
}

TEST_CASE("settings that change while no track goes through count at once")
{
    const auto soundAfter = [](const Settings& start) {
        TubeDriveEffect effect(usualRate);
        Tracks tracks(4800);
        tracks.fillWithNoise(0.3f);
        run(effect, tracks, [&](int frame) {
            effect.follow(frame < 480 ? start : Settings{.drive{70}}, frame < 960 ? Amounts{} : allTracks(all));
        });
        return tracks.everything();
    };
    CHECK(soundAfter({.drive{0}, .tone{0}, .volume{12}}) == soundAfter({.drive{70}}));
}

TEST_CASE("when a track gets quieter, the tubes make it as dirty as before, and the track beside it does not change")
{
    constexpr float quieter = 0.25f; // A power of two, so that not even the last digit is another one.
    const Sound sound = tone(Wave::saw, 2, 480, -3, 20);
    const auto soundWith = [&](bool isQuieter) {
        TubeDriveEffect effect(usualRate);
        Tracks tracks(static_cast<int>(sound.size()));
        tracks.put(0, sound);
        tracks.put(1, sound);
        const int half = tracks.frames / 2;
        effect.follow(Settings{.drive{90}}, allTracks(all));
        effect.letThrough(tracks.part(0, half));
        const TrackBlocks secondHalf = tracks.part(half, half);
        if (isQuieter) {
            std::array<float, trackCount> gains;
            gains.fill(1);
            gains[0] = quieter;
            effect.turnDown(gains);
            for (float& sample : secondHalf[0].left)
                sample *= quieter;
        }
        effect.letThrough(secondHalf);
        const auto endOf = [&](int track) {
            const std::span<const float> end = tracks.left(track).last(static_cast<std::size_t>(half));
            return Sound(end.begin(), end.end());
        };
        return std::array{endOf(0), endOf(1)};
    };
    auto expected = soundWith(false);
    REQUIRE(loudest(expected[1]) > 0);
    for (float& sample : expected[0])
        sample *= quieter;
    CHECK(soundWith(true) == expected);

    TubeDriveEffect effect(usualRate);
    Tracks tracks(480);
    effect.turnDown({});
    run(effect, tracks, Settings{}, allTracks(all));
    CHECK(loudest(tracks.everything()) == 0.0f);
}

TEST_CASE("a broken sample leaves nothing behind")
{
    float broken = 0;
    SUBCASE("infinite") { broken = std::numeric_limits<float>::infinity(); }
    SUBCASE("infinite below 0") { broken = -std::numeric_limits<float>::infinity(); }
    SUBCASE("not a number") { broken = std::numeric_limits<float>::quiet_NaN(); }
    SUBCASE("as large as a number can be") { broken = std::numeric_limits<float>::max(); }

    TubeDriveEffect effect(usualRate);
    Tracks tracks(4800);
    tracks.fillWithNoise(0.3f);
    tracks.left(0)[1000] = broken;
    run(effect, tracks, Settings{.drive{100}}, allTracks(all));
    CHECK(std::ranges::all_of(tracks.everything(), [](float sample) { return std::abs(sample) < 4; }));
}

TEST_CASE("a setting outside of its range counts as the end of the range")
{
    constexpr float notANumber = std::numeric_limits<float>::quiet_NaN();
    constexpr float infinite = std::numeric_limits<float>::infinity();
    const Sound sound = tone(Wave::saw, 2, 480, -6, 10);
    const auto isTheSame = [&](const Settings& wrong, const Settings& right) {
        return afterwards(sound, wrong) == afterwards(sound, right);
    };
    for (const float low : {-100.0f, -infinite, notANumber}) {
        CAPTURE(low);
        CHECK(isTheSame({.drive{low}}, {.drive{0}}));
        CHECK(isTheSame({.tone{low}}, {.tone{0}}));
        CHECK(isTheSame({.volume{low}}, {.volume{-12}}));
    }
    for (const float high : {500.0f, infinite}) {
        CAPTURE(high);
        CHECK(isTheSame({.drive{high}}, {.drive{100}}));
        CHECK(isTheSame({.tone{high}}, {.tone{100}}));
        CHECK(isTheSame({.volume{high}}, {.volume{24}}));
    }
}

TEST_CASE("an amount outside of its range counts as the end of the range, and does not stay")
{
    const Sound sound = tone(Wave::saw, 2, 480, -6, 20);
    const auto soundWith = [&](float amount, bool isFirst) { // From the start or from the middle on, and then half.
        const auto follow = [&](TubeDriveEffect& effect, int frame) {
            const bool isOut = isFirst ? frame < 4800 : frame >= 2400 && frame < 4800;
            effect.follow(Settings{.drive{80}}, allTracks(isOut ? amount : 0.5f));
        };
        return afterwards(sound, follow);
    };
    constexpr float infinite = std::numeric_limits<float>::infinity();
    for (const bool isFirst : {true, false}) {
        CAPTURE(isFirst);
        for (const float low : {-3.0f, -infinite, std::numeric_limits<float>::quiet_NaN()}) {
            CAPTURE(low);
            CHECK(soundWith(low, isFirst) == soundWith(0, isFirst));
        }
        for (const float high : {5.0f, infinite}) {
            CAPTURE(high);
            CHECK(soundWith(high, isFirst) == soundWith(1, isFirst));
        }
    }
}

TEST_CASE("the loudest sounds stay within bounds at every sample rate")
{
    for (const double rate : {8000.0, 22050.0, 44100.0, 96000.0, 192000.0}) {
        CAPTURE(rate);
        std::mt19937 dice(1);
        TubeDriveEffect effect(rate);
        Tracks tracks(static_cast<int>(rate / 2));
        tracks.fillWithNoise(1);
        const auto somewhere = [&](int) {
            const auto any = [&](int most) { return static_cast<float>(dice() % static_cast<unsigned>(most + 1)); };
            effect.follow(Settings{.drive{any(100)}, .tone{any(100)}, .volume{any(24) - 12}}, allTracks(any(4) / 4));
        };
        run(effect, tracks, somewhere, static_cast<int>(rate / 100));
        CHECK(loudest(tracks.everything()) < 8);
    }
}

TEST_CASE("blocks of any size give the same sound, also while everything changes")
{
    const auto soundIn = [](const std::function<int()>& blockSize) {
        std::mt19937 dice(3);
        TubeDriveEffect effect(usualRate);
        Tracks tracks(96000);
        tracks.fillWithNoise(0.4f);
        std::size_t track = 0;
        for (const StereoBlock& block : tracks.blocks()) { // With pauses, long enough for some to fall silent.
            const int shift = static_cast<int>(track++) * 1777;
            for (int start = 6000 + shift; start + 18000 < tracks.frames; start += 40000)
                block.part(start, 18000).clear();
        }
        int done = 0;
        while (done < tracks.frames) {
            const auto any = [&](int most) { return static_cast<float>(dice() % static_cast<unsigned>(most + 1)); };
            const Settings settings{.drive{any(100)},
                .tone{any(100)},
                .cleanBass{dice() % 2 == 0 ? 0.0f : 60.0f + any(440)},
                .volume{any(24) - 12},
                .mode = static_cast<TubeDrive::Mode>(dice() % TubeDrive::modeCount)};
            Amounts amounts{};
            const bool isUsed = dice() % 3 != 0;
            for (HeardValue& amount : amounts)
                amount.now = isUsed && dice() % 2 == 0 ? any(100) / 100 : 0.0f;
            const bool leaves = dice() % 4 == 0;
            const int next = std::min(tracks.frames, done + 1 + static_cast<int>(dice() % 3000));
            while (done < next) {
                const int frames = std::min(blockSize(), next - done);
                if (leaves)
                    effect.leave();
                else
                    effect.follow(settings, amounts);
                effect.letThrough(tracks.part(done, frames));
                done += frames;
            }
        }
        return tracks.everything();
    };
    const Sound inLargeBlocks = soundIn([] { return 4096; });
    CHECK(inLargeBlocks == soundIn([] { return 1; }));
    CHECK(inLargeBlocks == soundIn([dice = std::mt19937(5)]() mutable { return 1 + static_cast<int>(dice() % 700); }));
}

TEST_CASE("the tubes take no memory on the sound thread")
{
    TubeDriveEffect effect(usualRate);
    Tracks tracks(4800);
    tracks.fillWithNoise(0.3f);
    const TrackBlocks blocks = tracks.blocks();
    const std::size_t before = allocationsOnThisThread();
    effect.follow(Settings{}, allTracks(0.5f));
    effect.letThrough(blocks);
    effect.follow(Settings{.drive{100}, .tone{0}, .cleanBass{150}, .mode = TubeDrive::Mode::tape}, allTracks(all));
    effect.letThrough(blocks);
    effect.follow(Settings{.drive{80}, .tone{60}, .cleanBass{220}, .mode = TubeDrive::Mode::transistor}, allTracks(all));
    effect.letThrough(blocks);
    const TubeDriveEffect copy = effect;
    effect.leave();
    effect.letThrough(blocks);
    CHECK(effect.isSilent());
    CHECK(allocationsOnThisThread() == before);
    CHECK_FALSE(copy.isSilent());
}

TEST_CASE("Tube mode with Clean bass off is bit-identical to the pre-modes baseline")
{
    struct Case {
        double rate;
        int drive;
        int tone;
        int volume;
        float amount;
    };
    constexpr std::array<Case, 9> cases{{
        {44100.0, 0, 50, 0, 1.0f},
        {44100.0, 60, 20, -12, 0.75f},
        {48000.0, 40, 50, 0, 1.0f},
        {48000.0, 85, 80, 12, 0.5f},
        {48000.0, 100, 0, -6, 1.0f},
        {48000.0, 25, 100, 6, 0.35f},
        {88200.0, 0, 50, 0, 1.0f},
        {96000.0, 75, 30, -3, 0.8f},
        {192000.0, 50, 60, 9, 0.6f},
    }};
    constexpr int frames = 2048;
    constexpr int block = 128;
    for (const Case& item : cases) {
        CAPTURE(item.rate);
        CAPTURE(item.drive);
        CAPTURE(item.tone);
        CAPTURE(item.volume);
        CAPTURE(item.amount);
        Tracks actual(frames);
        Tracks expected(frames);
        for (std::size_t track = 0; track < trackCount; ++track) {
            const auto left = actual.left(track);
            const auto right = actual.right(track);
            for (int frame = 0; frame < frames; ++frame) {
                const auto place = static_cast<std::size_t>(frame);
                const std::uint64_t seed = (static_cast<std::uint64_t>(track) << 40)
                    | (static_cast<std::uint64_t>(frame) << 8);
                left[place] = fullLevel * integerNoise(seed ^ 0xA5A5A5A5ULL);
                right[place] = fullLevel * integerNoise(seed ^ 0x5A5A5A5AULL);
            }
            std::ranges::copy(left, expected.left(track).begin());
            std::ranges::copy(right, expected.right(track).begin());
        }

        TubeDriveEffect effect(item.rate);
        ReferenceTubeDriveEffect reference(item.rate);
        const HeardTubeDrive settings = asHeard(TubeDrive{.drive = TubeDriveAmount{item.drive},
            .tone = TubeDriveTone{item.tone},
            .volume = TubeDriveVolume{2 * item.volume}});
        const Amounts amounts = allTracks(item.amount);
        for (int start = 0; start < frames; start += block) {
            const int count = std::min(block, frames - start);
            effect.follow(settings, amounts);
            reference.follow(settings, amounts);
            effect.letThrough(actual.part(start, count));
            reference.letThrough(expected.part(start, count));
        }

        const Sound actualOut = actual.everything();
        const Sound expectedOut = expected.everything();
        REQUIRE(actualOut.size() == expectedOut.size());
        std::size_t differingBits = 0;
        for (std::size_t sample = 0; sample < actualOut.size(); ++sample) {
            std::uint32_t actualBits = 0;
            std::uint32_t expectedBits = 0;
            std::memcpy(&actualBits, &actualOut[sample], sizeof(actualBits));
            std::memcpy(&expectedBits, &expectedOut[sample], sizeof(expectedBits));
            if (actualBits != expectedBits)
                ++differingBits;
        }
        CHECK(differingBits == 0);
    }
}

TEST_CASE("Clean bass keeps sub-bass clean, drives highs, stays phase-aligned, and applies Volume after recombining")
{
    // 60 Hz sub-bass stays clean at Clean bass 150 Hz with high Drive, while 600 Hz highs stay driven.
    const Sound sub = tone(Wave::sine, 3, 2400, -6, 30); // 60 Hz at 48 kHz.
    const Sound high = tone(Wave::sine, 6, 480, -6, 150); // 600 Hz at 48 kHz.
    for (const TubeDrive::Mode mode : {TubeDrive::Mode::tube, TubeDrive::Mode::tape, TubeDrive::Mode::transistor}) {
        CAPTURE(static_cast<int>(mode));
        const auto subOff = harmonicsOf(afterwards(sub, {.drive{90}, .cleanBass{0}, .mode = mode}), 3, 2400, 5);
        const auto subClean = harmonicsOf(afterwards(sub, {.drive{90}, .cleanBass{150}, .mode = mode}), 3, 2400, 5);
        const double worstHarmonicOff = std::max({subOff[1], subOff[2], subOff[3], subOff[4]});
        const double worstHarmonicClean = std::max({subClean[1], subClean[2], subClean[3], subClean[4]});
        CHECK(worstHarmonicOff > -20);
        CHECK(worstHarmonicClean < worstHarmonicOff - 25);

        const auto highOff = harmonicsOf(afterwards(high, {.drive{90}, .cleanBass{0}, .mode = mode}), 6, 480, 5);
        const auto highClean = harmonicsOf(afterwards(high, {.drive{90}, .cleanBass{150}, .mode = mode}), 6, 480, 5);
        CHECK(std::abs(std::max(highClean[1], highClean[2]) - std::max(highOff[1], highOff[2])) < 3);

        // Volume applies after recombining clean bass and driven highs.
        const double subLoud0 = loudnessOf(afterwards(sub, {.drive{80}, .cleanBass{150}, .volume{0}, .mode = mode}));
        const double subLoud12 = loudnessOf(afterwards(sub, {.drive{80}, .cleanBass{150}, .volume{12}, .mode = mode}));
        CHECK(std::abs((subLoud12 - subLoud0) - 12.0) < 0.05);
    }

    // With Drive at 0 and Clean bass at 150 Hz, magnitude is flat across crossover and at 50% dry/wet Mix.
    for (const int hertz : {60, 150, 500, 2000, 8000}) {
        CAPTURE(hertz);
        const int stretch = 4800;
        const int cycles = hertz / 10;
        const Sound before = tone(Wave::sine, cycles, stretch, -6, 4);
        for (const float amount : {all, 0.5f}) {
            CAPTURE(amount);
            const Sound after = afterwards(before, {.drive{0}, .tone{100}, .cleanBass{150}}, amount);
            CHECK(std::abs(loudnessOf(after) - loudnessOf(before)) < 0.1);
        }
    }

    // Clean bass path matches HigherRate latency (~3.14 samples at 48 kHz) so bass and highs recombine in phase.
    {
        const int stretch = 480;
        const Sound sub100 = tone(Wave::sine, 1, stretch, -6, 20);
        const Sound split = afterwards(sub100, {.drive{0}, .tone{100}, .cleanBass{500}});
        const Sound plain = afterwards(sub100, {.drive{0}, .tone{100}, .cleanBass{0}});
        const std::complex<double> in = tonesOf(sub100, stretch).at(1);
        const std::complex<double> outSplit = tonesOf(split, stretch).at(1);
        const std::complex<double> outPlain = tonesOf(plain, stretch).at(1);
        const double plainSamples = -std::arg(outPlain / in) / (2 * std::numbers::pi / stretch);
        const double r = 100.0 / 500.0;
        const double splitPhase = -2.0 * std::atan2(std::numbers::sqrt2 * r, 1.0 - r * r);
        const double splitSamples = -(std::arg(outSplit / in) - splitPhase) / (2 * std::numbers::pi / stretch);
        CHECK(std::abs(splitSamples - plainSamples) < 0.1);
    }
}

TEST_CASE("Tube, Tape and Transistor are distinct in character, loudness-matched around 50% Drive, and distinct from Fuzz")
{
    const Sound s200 = tone(Wave::sine, 2, 480, -6, 200);
    const auto hTube = harmonicsOf(afterwards(s200, {.drive{50}, .mode = TubeDrive::Mode::tube}), 2, 480, 9);
    const auto hTape = harmonicsOf(afterwards(s200, {.drive{50}, .mode = TubeDrive::Mode::tape}), 2, 480, 9);
    const auto hTrans = harmonicsOf(afterwards(s200, {.drive{50}, .mode = TubeDrive::Mode::transistor}), 2, 480, 9);

    // Tube is asymmetric even-harmonic warm; Tape is smooth 3rd-dominant with low upper fizz;
    // Transistor is pure symmetric odd-harmonic with sharper 5th/7th crunch than Tape.
    CHECK(hTube[1] > -15);
    CHECK(hTape[1] < hTube[1] - 15);
    CHECK(hTape[2] > -20);
    CHECK(hTape[6] < hTube[6] - 10);
    CHECK(hTape[6] < hTrans[6] - 8);
    CHECK(hTrans[1] < -60);
    CHECK(hTrans[2] > -18);
    CHECK(hTrans[4] > hTape[4] + 6);

    // Tape has warmer low-mid body (120 Hz) than Tube; Transistor has stronger midrange/edge than Tape.
    const Sound lowMid = tone(Wave::sine, 6, 2400, -8, 15); // 120 Hz.
    const Sound midBite = tone(Wave::sine, 12, 480, -8, 60); // 1200 Hz.
    CHECK(loudnessOf(afterwards(lowMid, {.drive{50}, .mode = TubeDrive::Mode::tape}))
        > loudnessOf(afterwards(lowMid, {.drive{50}, .mode = TubeDrive::Mode::tube})) + 0.5);
    CHECK(loudnessOf(afterwards(midBite, {.drive{50}, .mode = TubeDrive::Mode::transistor}))
        > loudnessOf(afterwards(midBite, {.drive{50}, .mode = TubeDrive::Mode::tape})) + 0.5);

    // Loudness-matched around 50% Drive across waves.
    double sumTube = 0, sumTape = 0, sumTrans = 0;
    int count = 0;
    for (const Wave wave : {Wave::sine, Wave::square, Wave::saw})
        for (const int times : {1, 2, 4, 9}) {
            const Sound before = tone(wave, times, 480, -8);
            sumTube += loudnessOf(afterwards(before, {.drive{50}, .mode = TubeDrive::Mode::tube}));
            sumTape += loudnessOf(afterwards(before, {.drive{50}, .mode = TubeDrive::Mode::tape}));
            sumTrans += loudnessOf(afterwards(before, {.drive{50}, .mode = TubeDrive::Mode::transistor}));
            ++count;
        }
    CHECK(std::abs((sumTape - sumTube) / count) < 1.0);
    CHECK(std::abs((sumTrans - sumTube) / count) < 1.0);

    // Transistor stays tight and dynamic on quiet tails, distinct from Fuzz's sustain leveling.
    const Sound medium = tone(Wave::sine, 4, 480, -12, 60);
    const Sound quiet = tone(Wave::sine, 4, 480, -36, 60);
    const double transSpread =
        loudnessOf(afterwards(medium, {.drive{60}, .mode = TubeDrive::Mode::transistor}))
        - loudnessOf(afterwards(quiet, {.drive{60}, .mode = TubeDrive::Mode::transistor}));
    const auto throughFuzz = [](const Sound& sound) {
        const std::function<void(FuzzEffect&, int)> follow = [](FuzzEffect& fuzz, int) {
            fuzz.follow(asHeard(Fuzz{.drive = FuzzDrive{60}}), allTracks(all));
        };
        return soundThrough(sound, follow, usualRate);
    };
    const double fuzzSpread = loudnessOf(throughFuzz(medium)) - loudnessOf(throughFuzz(quiet));
    CHECK(transSpread > fuzzSpread + 4.0);
}

TEST_CASE("Tape and Transistor stay clean of false tones, DC, and instability across 44.1 to 192 kHz")
{
    for (const TubeDrive::Mode mode : {TubeDrive::Mode::tape, TubeDrive::Mode::transistor}) {
        CAPTURE(static_cast<int>(mode));
        for (const double rate : {44100.0, 48000.0, 88200.0, 96000.0, 192000.0}) {
            CAPTURE(rate);
            const double more = rate >= 80000.0 ? 12.0 : 0.0;
            const int stretch = static_cast<int>(rate / 100);
            const auto worst = [&](int hundreds, float drive) {
                double most = -200;
                for (const Wave wave : {Wave::sine, Wave::saw})
                    most = std::max(most,
                        falseTones(afterwards(tone(wave, hundreds, stretch, -6),
                                       {.drive{drive}, .tone{100}, .mode = mode}, all, rate),
                            hundreds, stretch, rate));
                return most;
            };
            CHECK(worst(11, 100) < -70 + more);
            CHECK(worst(23, 100) < -60 + more);
            CHECK(worst(83, 100) < -42 + more);
            CHECK(worst(23, 40) < -78 + more);
        }
        const Sound dcCheck = afterwards(tone(Wave::saw, 1, 480, 0, 200), {.drive{100}, .mode = mode});
        CHECK(inDecibels(std::abs(tonesOf(dcCheck, 480)[0]) / fullLevel) < -80);

        TubeDriveEffect effect(usualRate);
        Tracks tracks(4800);
        tracks.fillWithNoise(0.3f);
        tracks.left(0)[1000] = std::numeric_limits<float>::quiet_NaN();
        tracks.right(0)[1200] = std::numeric_limits<float>::infinity();
        run(effect, tracks, Settings{.drive{100}, .cleanBass{150}, .mode = mode}, allTracks(all));
        CHECK(std::ranges::all_of(tracks.everything(), [](float sample) { return std::isfinite(sample) && std::abs(sample) < 4; }));
    }
}
