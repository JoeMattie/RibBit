#include "synth/mix/LufsMeter.h"

#include "tests/support/AllocationCount.h"

#include <doctest/doctest.h>

#include <cmath>
#include <cstddef>
#include <numbers>
#include <vector>

using namespace iconsequence;

namespace {

struct StereoSignal {
    std::vector<float> left;
    std::vector<float> right;

    explicit StereoSignal(int frames)
        : left(static_cast<std::size_t>(frames), 0.0f), right(static_cast<std::size_t>(frames), 0.0f)
    {
    }

    StereoBlock block() { return {left, right}; }
    StereoBlock part(int start, int count) { return StereoBlock{left, right}.part(start, count); }
};

/// Stereo sine wave with peak amplitude corresponding to `peakDbfs` on both channels.
/// Under ITU-R BS.1770-4, a 997 Hz / 1 kHz stereo sine at peak X dBFS measures X LUFS.
StereoSignal stereoSine(double sampleRate, double hertz, double peakDbfs, double seconds)
{
    const int frames = static_cast<int>(std::lround(sampleRate * seconds));
    const double amplitude = std::pow(10.0, peakDbfs / 20.0);
    StereoSignal signal(frames);
    for (int i = 0; i < frames; ++i) {
        const float sample = static_cast<float>(amplitude * std::sin(2.0 * std::numbers::pi * hertz * i / sampleRate));
        signal.left[static_cast<std::size_t>(i)] = sample;
        signal.right[static_cast<std::size_t>(i)] = sample;
    }
    return signal;
}

} // namespace

TEST_CASE("BS.1770-4 K-weighting is calibrated within +-0.2 LU across 44.1, 48, 96, and 192 kHz")
{
    for (const double sampleRate : {44100.0, 48000.0, 96000.0, 192000.0}) {
        CAPTURE(sampleRate);
        for (const double hertz : {997.0, 1000.0}) {
            CAPTURE(hertz);
            for (const double targetLufs : {-23.0, -14.0, -6.0}) {
                CAPTURE(targetLufs);
                StereoSignal tone = stereoSine(sampleRate, hertz, targetLufs, 4.0);

                ShortTermLufs shortTerm(sampleRate);
                IntegratedLufs integrated(sampleRate);
                for (int done = 0; done < static_cast<int>(tone.left.size()); done += 512) {
                    const int count = std::min(512, static_cast<int>(tone.left.size()) - done);
                    const StereoBlock part = tone.part(done, count);
                    shortTerm.add(part);
                    integrated.add(part);
                }

                CHECK(std::abs(static_cast<double>(shortTerm.lufs()) - targetLufs) <= 0.2);

                const ExportLoudness summary = integrated.finish();
                REQUIRE(summary.integratedLufs.has_value());
                REQUIRE(summary.samplePeakDbfs.has_value());
                CHECK(std::abs(*summary.integratedLufs - targetLufs) <= 0.2);
                CHECK(std::abs(*summary.samplePeakDbfs - targetLufs) <= 0.05);
            }
        }
    }
}

TEST_CASE("K-weighting boosts high frequencies (~+4 dB at 10 kHz) and attenuates low frequencies (~-1.1 dB at 100 Hz)")
{
    constexpr double sampleRate = 48000.0;
    const auto measure = [&](double hertz) {
        StereoSignal tone = stereoSine(sampleRate, hertz, -20.0, 4.0);
        IntegratedLufs meter(sampleRate);
        meter.add(tone.block());
        const ExportLoudness summary = meter.finish();
        REQUIRE(summary.integratedLufs.has_value());
        return *summary.integratedLufs;
    };
    const double at1k = measure(1000.0);
    const double at10k = measure(10000.0);
    const double at100 = measure(100.0);
    // Stage 1 high shelf gives ~+3.35 dB relative to 1 kHz (+4.0 dB absolute minus 0.691 offset).
    CHECK(at10k - at1k == doctest::Approx(3.35).epsilon(0.15));
    // Stage 2 RLB high-pass attenuates 100 Hz by ~1.8 dB relative to 1 kHz.
    CHECK(at1k - at100 == doctest::Approx(1.82).epsilon(0.15));
}

TEST_CASE("3-second short-term LUFS tracks transitions and returns silent sentinel after 3 seconds of silence")
{
    constexpr double sampleRate = 48000.0;
    ShortTermLufs meter(sampleRate);
    CHECK(meter.lufs() == lufsSilent);

    StereoSignal loud = stereoSine(sampleRate, 997.0, -14.0, 3.0);
    meter.add(loud.block());
    CHECK(std::abs(static_cast<double>(meter.lufs()) - (-14.0)) <= 0.2);

    // 1.5 seconds of silence halves the 3-second energy (-3.01 LU).
    StereoSignal halfSilence(static_cast<int>(sampleRate * 1.5));
    meter.add(halfSilence.block());
    CHECK(std::abs(static_cast<double>(meter.lufs()) - (-17.01)) <= 0.25);

    // Another 1.6 seconds of silence clears the 3-second window to the silent sentinel.
    StereoSignal moreSilence(static_cast<int>(sampleRate * 1.6));
    meter.add(moreSilence.block());
    CHECK(meter.lufs() == lufsSilent);
    CHECK(meter.lufs() < -70.0f);
}

TEST_CASE("integrated LUFS applies -70 LUFS absolute gate and -10 LU relative gate")
{
    constexpr double sampleRate = 48000.0;

    SUBCASE("signal below -70 LUFS is gated out completely")
    {
        StereoSignal quiet = stereoSine(sampleRate, 997.0, -75.0, 2.0);
        IntegratedLufs meter(sampleRate);
        meter.add(quiet.block());
        const ExportLoudness summary = meter.finish();
        CHECK_FALSE(summary.integratedLufs.has_value());
        REQUIRE(summary.samplePeakDbfs.has_value());
        CHECK(std::abs(*summary.samplePeakDbfs - (-75.0)) <= 0.05);
    }

    SUBCASE("quiet passage more than 10 LU below loud passage is excluded by relative gate")
    {
        // 4 seconds at -14 LUFS + 4 seconds at -36 LUFS (22 LU quieter -> excluded by -10 LU relative gate).
        StereoSignal loud = stereoSine(sampleRate, 997.0, -14.0, 4.0);
        StereoSignal quiet = stereoSine(sampleRate, 997.0, -36.0, 4.0);
        IntegratedLufs meter(sampleRate);
        meter.add(loud.block());
        meter.add(quiet.block());
        const ExportLoudness summary = meter.finish();
        REQUIRE(summary.integratedLufs.has_value());
        // Ungated would be ~-17.0 LUFS; with -10 LU relative gate, quiet half is excluded so result stays near -14.0 LUFS.
        CHECK(std::abs(*summary.integratedLufs - (-14.0)) <= 0.3);
    }

    SUBCASE("gain adjustment shifts both integrated LUFS and sample peak dBFS")
    {
        StereoSignal loud = stereoSine(sampleRate, 997.0, -6.0, 2.0);
        IntegratedLufs meter(sampleRate);
        meter.add(loud.block());
        const ExportLoudness shifted = meter.finish(-3.0);
        REQUIRE(shifted.integratedLufs.has_value());
        REQUIRE(shifted.samplePeakDbfs.has_value());
        CHECK(std::abs(*shifted.integratedLufs - (-9.0)) <= 0.2);
        CHECK(std::abs(*shifted.samplePeakDbfs - (-9.0)) <= 0.05);
    }

    SUBCASE("clip shorter than 400 ms reports sample peak without integrated LUFS")
    {
        StereoSignal brief = stereoSine(sampleRate, 997.0, -10.0, 0.2);
        IntegratedLufs meter(sampleRate);
        meter.add(brief.block());
        const ExportLoudness summary = meter.finish();
        CHECK_FALSE(summary.integratedLufs.has_value());
        REQUIRE(summary.samplePeakDbfs.has_value());
        CHECK(std::abs(*summary.samplePeakDbfs - (-10.0)) <= 0.05);
    }
}

TEST_CASE("ShortTermLufs makes zero allocations on the sound thread and stays finite at low sample rates")
{
    for (const double rate : {1000.0, 2000.0, 8000.0, 48000.0}) {
        CAPTURE(rate);
        ShortTermLufs meter(rate);
        StereoSignal tone = stereoSine(rate, 200.0, -12.0, 0.5);
        const std::size_t before = allocationsOnThisThread();
        meter.add(tone.block());
        const float value = meter.lufs();
        meter.reset();
        CHECK(allocationsOnThisThread() == before);
        CHECK(std::isfinite(value));
    }
}
