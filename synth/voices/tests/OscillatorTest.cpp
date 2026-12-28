#include "synth/voices/MovingPitch.h"
#include "synth/voices/Oscillator.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <numbers>
#include <vector>

using namespace iconsequence;

namespace {

constexpr double sampleRate = 44100;

/// A wave with a single harmonic, so that anything heard is known to come from it.
WaveTable onlyHarmonic(std::size_t number)
{
    std::vector<Harmonic> harmonics(number);
    harmonics.back().sine = 1;
    return WaveTable(harmonics);
}

/// The loudest that the only harmonic in the table gets while it is too high for the sample rate, as the
/// pitch moves in a straight line. With a `nextTable`, the table is the one that fades out under it.
double loudestWhenTooHigh(const WaveTable& table, std::size_t harmonic, double from, double to, int frames,
    const WaveTable* nextTable = nullptr)
{
    Oscillator oscillator;
    oscillator.start({&table}, from, 1, 0);
    double loudest = 0;
    const auto pitchAt = [&](int frame) { return std::lerp(from, to, static_cast<double>(frame) / frames); };
    for (int frame = 0; frame < frames; ++frame) {
        const double pitch = pitchAt(frame - frame % longestTick + longestTick);
        if (frame % longestTick == 0 && nextTable)
            oscillator.beginTick({nextTable}, {&table}, pitch, 1, longestTick);
        else if (frame % longestTick == 0)
            oscillator.beginTick({&table}, pitch, 1, longestTick);
        const double sample = std::abs(static_cast<double>(oscillator.next(nextTable ? 1.0F : 0.0F)));
        if (pitchAt(frame + 1) * static_cast<double>(harmonic) > WaveTable::highestPitch)
            loudest = std::max(loudest, sample);
    }
    return loudest;
}

} // namespace

TEST_CASE("no harmonic goes too high, however fast the pitch moves, also in a wave that fades out")
{
    const double lowest = 65.4 / sampleRate;
    const double highest = 8372.0 / sampleRate;
    const WaveTable next = onlyHarmonic(1);
    for (const std::size_t harmonic : {2, 5, 40, 161, 256}) {
        const WaveTable table = onlyHarmonic(harmonic);
        for (const int frames : {16, 592, 4096}) { // 592 samples are a quarter step at 280 beats a minute.
            CAPTURE(harmonic);
            CAPTURE(frames);
            CHECK(loudestWhenTooHigh(table, harmonic, lowest, highest, frames) == 0);
            CHECK(loudestWhenTooHigh(table, harmonic, highest, lowest, frames) == 0);
            CHECK(loudestWhenTooHigh(table, harmonic, lowest, highest, frames, &next) == 0);
            CHECK(loudestWhenTooHigh(table, harmonic, highest, lowest, frames, &next) == 0);
        }
    }
}

TEST_CASE("a harmonic that becomes too high fades out when the pitch rises slowly")
{
    const WaveTable table = onlyHarmonic(161);
    Oscillator oscillator;
    double pitch = 0.0025;
    oscillator.start({&table}, pitch, 1, 0);
    double before = 0;
    double steepest = 0;
    for (int frame = 0; frame < 100000; ++frame) {
        if (frame % longestTick == 0) {
            pitch *= 1.0001;
            oscillator.beginTick({&table}, pitch, 1, longestTick);
        }
        const double sample = static_cast<double>(oscillator.next());
        // The tone itself moves this fast at most.
        steepest = std::max(steepest, std::abs(sample - before) - 2 * 0.7072 * std::sin(3.1416 * 161 * pitch));
        before = sample;
    }
    CHECK(before == 0);
    CHECK(steepest < 1e-3);
}

TEST_CASE("an oscillator plays a whole tick like its samples one by one, to the last bit")
{
    const WaveTable first = onlyHarmonic(161), second = onlyHarmonic(3);
    const WaveSource full{.table = &first}, thin{.table = &second};
    Oscillator whole, single;
    whole.start(full, 0.002, 1, 0.3);
    single.start(full, 0.002, 1, 0.3);
    float loudest = 0;
    for (int tick = 0; tick < 400; ++tick) {
        const double pitch = 0.002 * std::exp2(2 * std::sin(tick / 20.0)); // Through many layers, up and down.
        const double loudness = tick % 90 < 80 ? 1 : 0;
        const std::size_t frames = tick % 7 == 0 ? 5 : static_cast<std::size_t>(longestTick);
        const bool isFading = tick % 50 < 10;
        for (Oscillator* one : {&whole, &single})
            if (isFading)
                one->beginTick(thin, full, pitch, loudness, static_cast<int>(frames));
            else
                one->beginTick(full, pitch, loudness, static_cast<int>(frames));
        FoursOfTick shares, sound;
        for (std::size_t four = 0; four < sound.size(); ++four) {
            shares[four] = Four::of(1 - static_cast<float>(four) / 100);
            sound[four] = Four::of(0);
        }
        whole.addTo(sound, frames, isFading ? &shares : nullptr);
        std::array<float, longestTick> samples;
        for (std::size_t four = 0; four < sound.size(); ++four)
            sound[four].to(samples.data() + 4 * four);
        for (std::size_t frame = 0; frame < frames; ++frame) {
            const float wanted = single.next(isFading ? 1 - static_cast<float>(frame / 4) / 100 : 0);
            CHECK(samples[frame] == wanted);
            loudest = std::max(loudest, std::abs(wanted));
        }
    }
    CHECK(loudest > 0.5F);
}

TEST_CASE("a tone that jumps too high fades out at its last pitch, and comes back at the new one")
{
    const WaveTable table = onlyHarmonic(1);
    const double low = 4186 / sampleRate;
    const double tooHigh = 33488 / sampleRate;
    const auto wanted = [](double pitch) {
        return MovingPitch::Wanted{.pitch = pitch, .tune = 0, .arpeggio = 0, .highest = 0.45};
    };
    const MovingPitch::Shares shares = MovingPitch::sharesIn(longestTick, sampleRate);
    MovingPitch moving;
    moving.jumpTo(wanted(low));
    Oscillator oscillator;
    oscillator.start({&table}, moving.pitch(), moving.loudness(), 0);
    double cycle = 0;
    double loudness = 1;
    const auto check = [&](double pitch, double heardPitch, double loudnessAfter, int ticks) {
        double worst = 0;
        const double step = (loudnessAfter > loudness ? 1 : -1) / (0.005 * sampleRate);
        for (int tick = 0; tick < ticks; ++tick) {
            moving.follow(wanted(pitch), shares);
            oscillator.beginTick({&table}, moving.pitch(), moving.loudness(), longestTick);
            const double start = loudness;
            const double end = start == loudnessAfter ? start : std::clamp(start + step * longestTick, 0.0, 1.0);
            for (int frame = 1; frame <= longestTick; ++frame) {
                cycle += start == 0 && end == 0 ? pitch : heardPitch;
                loudness = std::lerp(start, end, static_cast<double>(frame) / longestTick);
                const double expected = std::sqrt(0.5) * loudness * std::sin(2 * std::numbers::pi * cycle);
                worst = std::max(worst, std::abs(static_cast<double>(oscillator.next()) - expected));
            }
        }
        return worst;
    };
    CHECK(check(low, low, 1, 20) < 1e-5);
    CHECK(check(tooHigh, low, 0, 30) < 1e-5);
    CHECK(loudness == 0);
    CHECK(check(low, low, 1, 5) < 1e-5);
    CHECK(loudness < 1);
    CHECK(check(tooHigh, low, 0, 2) < 1e-5); // It turns round halfway.
}

TEST_CASE("a tone that jumps slides to its new pitch, an arpeggio faster than Tune")
{
    const MovingPitch::Shares shares = MovingPitch::sharesIn(longestTick, sampleRate);
    const auto secondsToSlide = [&](double tune, double arpeggio) {
        const double pitch = 0.01 * std::exp2((tune + arpeggio) / 12);
        MovingPitch moving;
        moving.jumpTo({.pitch = 0.01, .tune = 0, .arpeggio = 0, .highest = 0.45});
        int ticks = 0;
        for (double before = 0.01; std::abs(12 * std::log2(moving.pitch() / pitch)) > 0.05; ++ticks) {
            moving.follow({.pitch = pitch, .tune = tune, .arpeggio = arpeggio, .highest = 0.45}, shares);
            CHECK(moving.pitch() > before);
            before = moving.pitch();
        }
        CHECK(moving.loudness() == 1);
        return ticks * longestTick / sampleRate;
    };
    // From 12 semitones to 0.05 it takes 5.5 times the time constant, rounded up to whole ticks.
    CHECK(secondsToSlide(12, 0) == doctest::Approx(5.5 * 0.005).epsilon(0.02));
    CHECK(secondsToSlide(0, 12) == doctest::Approx(5.5 * 0.001).epsilon(0.07));
}
