#include "synth/mix/EffectChain.h"
#include "synth/mix/EffectRack.h"
#include "synth/mix/RingModEffect.h"
#include "tests/support/AllocationCount.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstddef>
#include <numbers>
#include <span>
#include <vector>

using namespace iconsequence;

namespace {

std::vector<float> sineWave(double freqHz, double sampleRate, int frames, float amp = 0.5f)
{
    std::vector<float> out(static_cast<std::size_t>(frames));
    for (int i = 0; i < frames; ++i)
        out[static_cast<std::size_t>(i)] =
            amp * static_cast<float>(std::sin(2.0 * std::numbers::pi * freqHz * static_cast<double>(i) / sampleRate));
    return out;
}

/// Windowed single-frequency magnitude, normalized to peak sine amplitude.
double toneMagnitude(std::span<const float> signal, double freqHz, double sampleRate)
{
    const std::size_t n = signal.size();
    double re = 0.0;
    double im = 0.0;
    double winSum = 0.0;
    const double omega = 2.0 * std::numbers::pi * freqHz / sampleRate;
    for (std::size_t i = 0; i < n; ++i) {
        const double w = 0.5 * (1.0 - std::cos(2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(n - 1)));
        const double x = static_cast<double>(signal[i]) * w;
        const double angle = omega * static_cast<double>(i);
        re += x * std::cos(angle);
        im -= x * std::sin(angle);
        winSum += w;
    }
    return 2.0 * std::hypot(re, im) / std::max(winSum, 1e-12);
}

double rmsOf(std::span<const float> signal)
{
    double sum = 0.0;
    for (const float s : signal)
        sum += static_cast<double>(s) * static_cast<double>(s);
    return std::sqrt(sum / static_cast<double>(std::max<std::size_t>(signal.size(), 1)));
}

std::vector<float> runSingleTrack(const std::vector<float>& in,
    const RingMod& settings,
    double sampleRate,
    int blockSize = 512,
    float amount = 1.0f,
    const Sidechains& firstBlockSidechains = {})
{
    RingModEffect effect(sampleRate);
    std::vector<float> left = in;
    std::vector<float> right = in;
    const auto amounts = firstTrackAmount({amount});
    effect.follow(asHeard(settings), amounts, sampleRate * 0.125);
    effect.arrive();

    const int total = static_cast<int>(in.size());
    for (int done = 0; done < total; done += blockSize) {
        const int count = std::min(blockSize, total - done);
        const StereoBlock stereo{
            std::span(left).subspan(static_cast<std::size_t>(done), static_cast<std::size_t>(count)),
            std::span(right).subspan(static_cast<std::size_t>(done), static_cast<std::size_t>(count))};
        effect.letThrough(onFirstTrack(stereo), std::nullopt, done == 0 ? firstBlockSidechains : Sidechains{});
    }
    return left;
}

} // namespace

TEST_CASE("the ring mod all-pass branches stay in quadrature across the audible band")
{
    for (const double rate : {44100.0, 48000.0, 88200.0, 96000.0, 192000.0}) {
        const RingModRates rates(rate);
        for (double hz = 20; hz <= std::min(19500.0, 0.44 * rate); hz *= 1.025) {
            CAPTURE(rate);
            CAPTURE(hz);
            const auto delay = std::polar(1.0, -2 * std::numbers::pi * hz / rate);
            const auto response = [&](const auto& branch) {
                std::complex<double> result{1, 0};
                for (float gain : branch) {
                    const double pole = 2.0 * gain - 1.0;
                    result *= (pole + delay) / (1.0 + pole * delay);
                }
                return result;
            };
            const auto ratio = response(rates.hilbertA) / response(rates.hilbertB);
            CHECK(std::abs(ratio.real()) < 0.011);
        }
    }
}

TEST_CASE("Hilbert phase-splitter gives symmetric Both sidebands and >45 dB Up/Down rejection across 44.1-192 kHz")
{
    for (const double sampleRate : {44100.0, 48000.0, 88200.0, 96000.0, 192000.0}) {
        CAPTURE(sampleRate);
        const int frames = static_cast<int>(sampleRate * 0.4);
        const std::size_t steadyStart = static_cast<std::size_t>(frames / 2);
        const std::size_t steadyLen = static_cast<std::size_t>(frames) - steadyStart;

        for (const auto& [inHz, carHz] : std::vector<std::pair<double, double>>{
                 {120.0, 40.0}, {1000.0, 220.0}, {6000.0, 1500.0}}) {
            CAPTURE(inHz);
            CAPTURE(carHz);
            const auto input = sineWave(inHz, sampleRate, frames, 0.5f);
            const double sumHz = inHz + carHz;
            const double diffHz = std::abs(inHz - carHz);

            RingMod both{.frequency = RingModFrequency{static_cast<int>(carHz)},
                .wave = RingModWave{0},
                .direction = RingMod::Direction::both,
                .mix = RingModMix{100}};
            const auto outBoth = runSingleTrack(input, both, sampleRate);
            const auto segBoth = std::span(outBoth).subspan(steadyStart, steadyLen);
            const double bothSum = toneMagnitude(segBoth, sumHz, sampleRate);
            const double bothDiff = toneMagnitude(segBoth, diffHz, sampleRate);
            CHECK(bothSum > 0.22);
            CHECK(bothDiff > 0.22);
            CHECK(std::abs(20.0 * std::log10(bothSum / bothDiff)) < 0.5);

            RingMod up = both;
            up.direction = RingMod::Direction::up;
            const auto outUp = runSingleTrack(input, up, sampleRate);
            const auto segUp = std::span(outUp).subspan(steadyStart, steadyLen);
            const double upSum = toneMagnitude(segUp, sumHz, sampleRate);
            const double upDiff = toneMagnitude(segUp, diffHz, sampleRate);
            const double upRejectionDb = 20.0 * std::log10(upSum / std::max(upDiff, 1e-12));
            CHECK(upSum > 0.45);
            CHECK(upRejectionDb > 45.0);

            RingMod down = both;
            down.direction = RingMod::Direction::down;
            const auto outDown = runSingleTrack(input, down, sampleRate);
            const auto segDown = std::span(outDown).subspan(steadyStart, steadyLen);
            const double downSum = toneMagnitude(segDown, sumHz, sampleRate);
            const double downDiff = toneMagnitude(segDown, diffHz, sampleRate);
            const double downRejectionDb = 20.0 * std::log10(downDiff / std::max(downSum, 1e-12));
            CHECK(downDiff > 0.45);
            CHECK(downRejectionDb > 45.0);
        }
    }
}

TEST_CASE("antialiased Wave morph moves cleanly through Sine, Triangle, Saw and Square without harsh aliasing across 44.1-192 kHz")
{
    for (const double sampleRate : {44100.0, 48000.0, 96000.0, 192000.0}) {
        CAPTURE(sampleRate);
        const int frames = static_cast<int>(sampleRate * 0.25);
        const std::size_t steadyStart = static_cast<std::size_t>(frames / 2);
        const std::size_t steadyLen = static_cast<std::size_t>(frames) - steadyStart;

        // Low carrier (300 Hz) modulating a 1000 Hz sine exposes carrier harmonic structure clearly.
        const auto lowIn = sineWave(1000.0, sampleRate, frames, 0.5f);
        const auto harmonicAt = [&](int wavePercent, int carrierHarmonic) {
            RingMod cfg{.frequency = RingModFrequency{300},
                .wave = RingModWave{wavePercent},
                .direction = RingMod::Direction::both,
                .mix = RingModMix{100}};
            const auto out = runSingleTrack(lowIn, cfg, sampleRate);
            const auto seg = std::span(out).subspan(steadyStart, steadyLen);
            return toneMagnitude(seg, 1000.0 + 300.0 * carrierHarmonic, sampleRate);
        };

        // Sine has only the fundamental carrier (no 2nd or 3rd harmonic).
        CHECK(harmonicAt(0, 1) > 0.22);
        CHECK(harmonicAt(0, 2) < 1e-3);
        CHECK(harmonicAt(0, 3) < 1e-3);

        // Triangle (33%) adds odd harmonics (3rd) while suppressing even harmonics (2nd).
        CHECK(harmonicAt(33, 3) > 0.015);
        CHECK(harmonicAt(33, 2) < 1e-3);

        // Saw (67%) has both 2nd and 3rd harmonics.
        CHECK(harmonicAt(67, 2) > 0.08);
        CHECK(harmonicAt(67, 3) > 0.04);

        // Square (100%) has strong 3rd harmonic and suppresses even harmonics (2nd).
        CHECK(harmonicAt(100, 3) > harmonicAt(33, 3) * 2.0);
        CHECK(harmonicAt(100, 2) < 1e-3);

        // Smooth loudness across full 0..100% morph (no cancellation dip).
        std::vector<double> levels;
        for (const int pct : {0, 17, 33, 50, 67, 83, 100}) {
            RingMod cfg{.frequency = RingModFrequency{300}, .wave = RingModWave{pct}, .mix = RingModMix{100}};
            const auto out = runSingleTrack(lowIn, cfg, sampleRate);
            levels.push_back(rmsOf(std::span(out).subspan(steadyStart, steadyLen)));
        }
        const auto [lo, hi] = std::ranges::minmax(levels);
        CHECK(20.0 * std::log10(hi / lo) < 1.5);

        // High carrier (3500 Hz) Square wave modulating 400 Hz tone: check alias foldback is suppressed.
        // At 44.1 kHz, naive 7th harmonic (24500 Hz) would fold to 19600 Hz and create alias sidebands at
        // 19600 +/- 400 = 19200 / 20000 Hz; naive 9th harmonic (31500 Hz) folds to 12600 Hz -> 12200 / 13000 Hz.
        if (sampleRate <= 48000.0) {
            const auto hiIn = sineWave(400.0, sampleRate, frames, 0.5f);
            RingMod hiSqr{.frequency = RingModFrequency{3500},
                .wave = RingModWave{100},
                .direction = RingMod::Direction::both,
                .mix = RingModMix{100}};
            const auto outHi = runSingleTrack(hiIn, hiSqr, sampleRate);
            const auto segHi = std::span(outHi).subspan(steadyStart, steadyLen);
            const double mainSideband = toneMagnitude(segHi, 3900.0, sampleRate);
            const double folded9th = std::abs(sampleRate - 9.0 * 3500.0) + 400.0;
            const double folded7th = std::abs(sampleRate - 7.0 * 3500.0) - 400.0;
            const double aliasPeak =
                std::max(toneMagnitude(segHi, folded9th, sampleRate), toneMagnitude(segHi, folded7th, sampleRate));
            CHECK(mainSideband > 0.15);
            CHECK(20.0 * std::log10(mainSideband / std::max(aliasPeak, 1e-12)) > 55.0);
        }

        // Up mode with Square carrier shifts carrier harmonics strictly upward (suppresses lower sidebands).
        RingMod upSqr{.frequency = RingModFrequency{300},
            .wave = RingModWave{100},
            .direction = RingMod::Direction::up,
            .mix = RingModMix{100}};
        const auto outUpSqr = runSingleTrack(lowIn, upSqr, sampleRate);
        const auto segUpSqr = std::span(outUpSqr).subspan(steadyStart, steadyLen);
        const double up1 = toneMagnitude(segUpSqr, 1300.0, sampleRate);
        const double dn1 = toneMagnitude(segUpSqr, 700.0, sampleRate);
        const double up3 = toneMagnitude(segUpSqr, 1900.0, sampleRate);
        const double dn3 = toneMagnitude(segUpSqr, 100.0, sampleRate);
        CHECK(20.0 * std::log10(up1 / std::max(dn1, 1e-12)) > 45.0);
        CHECK(20.0 * std::log10(up3 / std::max(dn3, 1e-12)) > 40.0);
    }
}

TEST_CASE("Wobble modulates carrier frequency with free Speed and Synced steps, and block sizes 512/73/17 match bit-for-bit")
{
    constexpr double sampleRate = 48000.0;
    const auto input = sineWave(600.0, sampleRate, 24000, 0.5f);
    RingMod steady{.frequency = RingModFrequency{220},
        .wave = RingModWave{50},
        .direction = RingMod::Direction::up,
        .wobble = RingModWobble{0},
        .sync = false,
        .speed = RingModSpeed{400},
        .mix = RingModMix{100}};
    RingMod wobbly = steady;
    wobbly.wobble = RingModWobble{70};

    const auto outSteady = runSingleTrack(input, steady, sampleRate, 512);
    const auto outWobbly512 = runSingleTrack(input, wobbly, sampleRate, 512);
    const auto outWobbly73 = runSingleTrack(input, wobbly, sampleRate, 73);
    const auto outWobbly17 = runSingleTrack(input, wobbly, sampleRate, 17);

    CHECK(outWobbly512 != outSteady);
    CHECK(outWobbly73 == outWobbly512);
    CHECK(outWobbly17 == outWobbly512);

    // Follow notes pitch tracking is also bit-exact across 512/73/17 block sizes.
    RingMod followed = wobbly;
    followed.followNotes = true;
    followed.transpose = RingModTranspose{7};
    Sidechains sc{};
    sc.notes.pitch[0] = 69; // A4 = 440 Hz
    sc.notes.pitchVelocity[0] = 100;
    sc.framesLate = 144;
    const auto fol512 = runSingleTrack(input, followed, sampleRate, 512, 1.0f, sc);
    const auto fol73 = runSingleTrack(input, followed, sampleRate, 73, 1.0f, sc);
    const auto fol17 = runSingleTrack(input, followed, sampleRate, 17, 1.0f, sc);
    CHECK(fol512 != outWobbly512);
    CHECK(fol73 == fol512);
    CHECK(fol17 == fol512);
}

TEST_CASE("Mix 0% is exact dry, and EffectChain strip/Master Mix applies a single blend with no double mix")
{
    constexpr double sampleRate = 48000.0;
    const int frames = 9600;
    const auto input = sineWave(1000.0, sampleRate, frames, 0.5f);

    // Direct 0% Mix is exact bit-identical dry.
    const auto dryOut = runSingleTrack(input, RingMod{.mix = RingModMix{0}}, sampleRate);
    CHECK(dryOut == input);

    // Through EffectChain (Master and 4-track strip), Mix = 50% must equal 0.5 * dry + 0.5 * wet100 (NO 25% double blend).
    const auto throughChain = [&](Rack rack, int mixPercent) {
        EffectChain chain(sampleRate, 512, 1.0f, rack);
        const RingMod pedal{.frequency = RingModFrequency{220},
            .wave = RingModWave{0},
            .direction = RingMod::Direction::up,
            .mix = RingModMix{mixPercent}};
        std::vector<Effect> effects(static_cast<std::size_t>(placesIn(rack)), NoEffect{});
        effects[0] = pedal;
        chain.makeRoomFor(effects);
        std::vector<HeardEffect> heard(effects.size(), NoEffect{});
        heard[0] = asHeard(pedal);

        std::vector<float> left = input;
        std::vector<float> right = input;
        for (int done = 0; done < frames; done += 512) {
            const int count = std::min(512, frames - done);
            const StereoBlock block{
                std::span(left).subspan(static_cast<std::size_t>(done), static_cast<std::size_t>(count)),
                std::span(right).subspan(static_cast<std::size_t>(done), static_cast<std::size_t>(count))};
            chain.letThrough(block, heard, 6000.0);
        }
        return left;
    };

    for (const Rack rack : {Rack::group1, Rack::master}) {
        CAPTURE(static_cast<int>(rack));
        const auto zero = throughChain(rack, 0);
        const auto half = throughChain(rack, 50);
        const auto full = throughChain(rack, 100);
        CHECK(zero == input);
        float maxDiff = 0.0f;
        for (std::size_t i = 0; i < input.size(); ++i)
            maxDiff = std::max(maxDiff, std::abs(half[i] - 0.5f * (input[i] + full[i])));
        CHECK(maxDiff < 1e-5f);
    }
}

TEST_CASE("RingMod in WhenNeeded stays null until makeRoomFor allocates it, and decays cleanly to isSilent and isAtRest")
{
    constexpr double sampleRate = 48000.0;
    EffectRack::Passage passage(sampleRate);
    CHECK(passage.ringMod.get() == nullptr);
    CHECK(passage.isSilent());
    CHECK(passage.isAtRest());

    passage.makeRingMod(sampleRate);
    REQUIRE(passage.ringMod.get() != nullptr);

    RingModEffect& effect = *passage.ringMod.get();
    const RingMod up{.frequency = RingModFrequency{300}, .direction = RingMod::Direction::up, .mix = RingModMix{100}};
    effect.follow(asHeard(up), firstTrackAmount({1.0f}), 6000.0);
    effect.arrive();

    auto burst = sineWave(440.0, sampleRate, 2400, 0.5f);
    auto burstRight = burst;
    std::vector<float> zeroL(512, 0.0f);
    std::vector<float> zeroR(512, 0.0f);

    const std::size_t before = allocationsOnThisThread();
    effect.letThrough(onFirstTrack({burst, burstRight}));
    CHECK_FALSE(effect.isSilent());

    for (int block = 0; block < 60; ++block) { // ~0.64 s of silence
        std::ranges::fill(zeroL, 0.0f);
        std::ranges::fill(zeroR, 0.0f);
        effect.letThrough(onFirstTrack({zeroL, zeroR}));
    }
    CHECK(allocationsOnThisThread() == before);
    CHECK(effect.isSilent());
    CHECK(effect.isAtRest());
    CHECK(std::ranges::all_of(zeroL, [](float s) { return s == 0.0f; }));
}

TEST_CASE("a ring mod pitch sweep fades out each harmonic before it can fold back")
{
    const RingModRates rates(44100);
    for (const int harmonic : {5, 6, 8, 12, 16, 24, 32, 48, 64}) {
        CAPTURE(harmonic);
        const double boundary = 0.47 / harmonic;
        for (const double phase : {0.03, 0.17, 0.32}) {
            const auto before = rates.sampleCarrier(phase, 0.67f, boundary - 1e-10);
            const auto after = rates.sampleCarrier(phase, 0.67f, boundary + 1e-10);
            CHECK(std::abs(before.c - after.c) < 1e-5f);
            CHECK(std::abs(before.s - after.s) < 1e-5f);
        }
    }
}

TEST_CASE("Ring mod follows the first audition pitch behind Master Maximizer")
{
    const RingMod up{.direction = RingMod::Direction::up, .followNotes = true, .mix = RingModMix{100}};
    const MasterPlaces pedals{Maximizer{}, up};
    EffectChain chain(48000, 512, 1);
    chain.makeRoomFor(pedals);
    auto left = sineWave(1000, 48000, 24000);
    auto right = left;
    Sidechains sc;
    sc.notes.pitch[0] = 69;
    sc.notes.pitchVelocity[0] = 100;
    for (int i = 0; i < 24000; i += 512) {
        chain.letThrough(StereoBlock{left, right}.part(i, std::min(512, 24000 - i)), chainOf(pedals), 6000, {}, {}, sc);
        sc = {};
    }
    const auto steady = std::span(left).last(12000);
    CHECK(toneMagnitude(steady, 1440, 48000) > toneMagnitude(steady, 1220, 48000));
}
