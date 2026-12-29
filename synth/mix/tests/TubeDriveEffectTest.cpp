#include "synth/mix/TubeDriveEffect.h"

#include "synth/mix/Headroom.h"
#include "tests/support/AllocationCount.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstddef>
#include <functional>
#include <limits>
#include <numbers>
#include <numeric>
#include <random>
#include <span>
#include <string>
#include <vector>

using namespace iconsequence;

namespace {

using Amounts = TubeDriveEffect::Amounts;
using Sound = std::vector<float>;

constexpr double usualRate = 48000;
constexpr float all = 1;

/// A test names only the settings that it is about.
struct Settings {
    HeardValue drive{40};
    HeardValue tone{50};
    HeardValue volume{0};

    operator HeardTubeDrive() const { return {.drive = drive, .tone = tone, .volume = volume}; }
};

Amounts allTracks(float amount)
{
    Amounts amounts;
    amounts.fill({amount});
    return amounts;
}

Amounts onlyTrack(std::size_t track, float amount = all)
{
    Amounts amounts{};
    amounts[track] = {amount};
    return amounts;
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

    int frames;

private:
    TrackBuffers buffers;
};

/// Lets everything through in blocks. `follow` gets the first frame of each.
void run(TubeDriveEffect& effect, Tracks& tracks, const std::function<void(int)>& follow, int block = 480)
{
    for (int done = 0; done < tracks.frames; done += block) {
        follow(done);
        effect.letThrough(tracks.part(done, std::min(block, tracks.frames - done)));
    }
}

void run(TubeDriveEffect& effect, Tracks& tracks, const Settings& settings, const Amounts& amounts)
{
    run(effect, tracks, [&](int) { effect.follow(settings, amounts); });
}

/// What is left of a sound that goes through alone. `follow` gets the first frame of each block.
Sound afterwards(const Sound& sound, const std::function<void(TubeDriveEffect&, int)>& follow, double rate = usualRate)
{
    TubeDriveEffect effect(rate);
    Tracks tracks(static_cast<int>(sound.size()));
    tracks.put(0, sound);
    run(effect, tracks, [&](int frame) { follow(effect, frame); });
    return {tracks.left(0).begin(), tracks.left(0).end()};
}

Sound afterwards(const Sound& sound, const Settings& settings, float amount = all, double rate = usualRate)
{
    const auto follow = [&](TubeDriveEffect& effect, int) { effect.follow(settings, allTracks(amount)); };
    return afterwards(sound, follow, rate);
}

double inDecibels(double level)
{
    return 20 * std::log10(level);
}

enum class Wave { sine, square, saw };

/// Goes through its whole way `times` in each stretch of `stretch` frames. Has no harmonics that the rate cannot hold.
/// Its mean power is that of a sine that reaches this many decibels.
Sound tone(Wave wave, int times, int stretch, double decibels, int stretches = 100)
{
    std::vector<double> once(static_cast<std::size_t>(stretch));
    for (int harmonic = 1; harmonic * times < 0.45 * stretch; ++harmonic) {
        const bool isIn = wave == Wave::saw || harmonic == 1 || (wave == Wave::square && harmonic % 2 == 1);
        for (int frame = 0; isIn && frame < stretch; ++frame)
            once[static_cast<std::size_t>(frame)]
                += std::sin(2 * std::numbers::pi * harmonic * times * frame / stretch) / harmonic;
    }
    const double power = std::inner_product(once.begin(), once.end(), once.begin(), 0.0) / stretch;
    const double level = fullLevel * std::pow(10, decibels / 20) / std::sqrt(2 * power);
    Sound sound;
    for (int n = 0; n < stretches; ++n)
        for (const double sample : once)
            sound.push_back(static_cast<float>(level * sample));
    return sound;
}

/// How loud each tone in the last stretch is, and in which phase. The first of them is what stands still.
std::vector<std::complex<double>> tonesOf(const Sound& sound, int stretch)
{
    const std::span<const float> last = std::span(sound).last(static_cast<std::size_t>(stretch));
    std::vector<std::complex<double>> tones;
    for (int number = 0; number < stretch / 2; ++number) {
        std::complex<double> sum;
        for (int frame = 0; frame < stretch; ++frame)
            sum += static_cast<double>(last[static_cast<std::size_t>(frame)])
                * std::polar(1.0, -2 * std::numbers::pi * ((number * frame) % stretch) / stretch);
        tones.push_back(sum * (number == 0 ? 1.0 : 2.0) / static_cast<double>(stretch));
    }
    return tones;
}

/// The harmonics of such a tone, from the first one on, in decibels against the first one.
std::vector<double> harmonicsOf(const Sound& sound, int times, int stretch, int count)
{
    const auto tones = tonesOf(sound, stretch);
    std::vector<double> levels;
    for (int harmonic = 1; harmonic <= count; ++harmonic)
        levels.push_back(inDecibels(std::abs(tones.at(static_cast<std::size_t>(harmonic * times))))
            - inDecibels(std::abs(tones.at(static_cast<std::size_t>(times)))));
    return levels;
}

/// The loudest tone below 18 kHz that is no harmonic, against the loudest harmonic.
double falseTones(const Sound& sound, int times, int stretch, double rate)
{
    const auto tones = tonesOf(sound, stretch);
    double own = 0;
    double wrong = 0;
    for (std::size_t number = 1; number < tones.size(); ++number) {
        const bool isHarmonic = number % static_cast<std::size_t>(times) == 0;
        if (isHarmonic)
            own = std::max(own, std::abs(tones[number]));
        else if (static_cast<double>(number) * rate / stretch < 18000)
            wrong = std::max(wrong, std::abs(tones[number]));
    }
    return inDecibels(wrong / own);
}

double loudnessOf(std::span<const float> sound)
{
    const std::span<const float> end = sound.last(sound.size() / 2);
    double sum = 0;
    for (const float sample : end)
        sum += static_cast<double>(sample) * sample;
    return 10 * std::log10(sum / static_cast<double>(end.size()));
}

float loudest(std::span<const float> sound)
{
    float most = 0;
    for (const float sample : sound)
        most = std::max(most, std::abs(sample));
    return most;
}

/// How sharp the sharpest corner is. A jump has one that is as large as the jump.
float sharpest(std::span<const float> sound)
{
    float most = 0;
    for (std::size_t frame = 2; frame < sound.size(); ++frame)
        most = std::max(most, std::abs(sound[frame] - 2 * sound[frame - 1] + sound[frame - 2]));
    return most;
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
        if (isQuieter) {
            std::array<float, trackCount> gains;
            gains.fill(1);
            gains[0] = quieter;
            effect.turnDown(gains);
            for (float& sample : tracks.part(half, half)[0].left)
                sample *= quieter;
        }
        effect.letThrough(tracks.part(half, half));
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
        CHECK(isTheSame({.volume{high}}, {.volume{12}}));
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
            const Settings settings{.drive{any(100)}, .tone{any(100)}, .volume{any(24) - 12}};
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
    effect.follow(Settings{.drive{100}, .tone{0}}, allTracks(all));
    effect.letThrough(blocks);
    const TubeDriveEffect copy = effect;
    effect.leave();
    effect.letThrough(blocks);
    CHECK(effect.isSilent());
    CHECK(allocationsOnThisThread() == before);
    CHECK_FALSE(copy.isSilent());
}
