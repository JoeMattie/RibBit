// The sound stays sane at every sample rate and with every setting.

#include "tests/sound/Measuring.h"
#include "tests/sound/Tape.h"
#include "tests/sound/ThreadCheck.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <random>
#include <span>
#include <string>
#include <vector>

using namespace iconsequence;

namespace {

constexpr double twiceFullScale = 1.995262; // +6 dBFS

bool isSilence(std::span<const float> sound)
{
    return std::ranges::all_of(sound, [](float sample) { return sample == 0; });
}

/// Records until nothing sounds, and then a little more, which must be silent. The limiter hides how loud the
/// sound was, so the peaks count before it.
void checkToTheEnd(Tape& tape)
{
    tape.recordToTheEnd();
    REQUIRE(tape.player.isSilent());
    const auto end = static_cast<std::size_t>(tape.length());
    tape.recordSeconds(0.05);
    CHECK(tape.loudestTrack < twiceFullScale);
    for (const std::vector<float>* side : {&tape.left, &tape.right}) {
        CHECK(std::ranges::all_of(*side, [](float sample) { return std::isfinite(sample); }));
        REQUIRE(side->size() > end);
        CHECK(isSilence(std::span(*side).subspan(end)));
    }
}

constexpr double allSampleRates[]{8000, 16000, 32000, 44100, 48000, 96000, 192000};

void checkRandomSound(unsigned seed, double sampleRate)
{
    CAPTURE(seed);
    CAPTURE(sampleRate);
    std::mt19937 dice(seed);
    Tape tape(songWith({anySettings(dice), anySettings(dice)}), sampleRate);
    for (int note = 0; note < 12; ++note) {
        tape.player.sound(0,
            Note{Pitch{36 + static_cast<int>(dice() % 85)}, InstrumentNumber{1 + static_cast<int>(dice() % 2)},
                Velocity{1 + static_cast<int>(dice() % 127)}, dice() % 3 == 0});
        tape.record(1 + static_cast<int>(dice() % 3000));
        if (dice() % 4 == 0)
            tape.player.letGo(0);
    }
    tape.player.letGo(0);
    checkToTheEnd(tape);
}

} // namespace

TEST_CASE("every note is sane and ends in silence at every sample rate from 8,000 to 192,000")
{
    for (const double sampleRate : allSampleRates) {
        CAPTURE(sampleRate);
        Tape tape(songWith({Settings{}}), sampleRate);
        for (int note = Pitch::lowest; note <= Pitch::highest; ++note) {
            tape.player.sound(note % trackCount, Note{.pitch = Pitch{note}}, 1);
            tape.recordSeconds(0.02);
        }
        checkToTheEnd(tape);
        CHECK(loudestIn(tape.left) > 0.1);
    }
}

TEST_CASE("full Resonance is sane at every sample rate, also when the cutoff is pushed past its limit")
{
    for (const double sampleRate : allSampleRates)
        for (const std::string wave : {"saw", "square", "hiss"})
            for (const std::string type : {"low", "band", "high"}) {
                CAPTURE(sampleRate);
                CAPTURE(wave);
                CAPTURE(type);
                Tape tape(songWith({{{"waveform", wave}, {"filter_type", type}, {"cutoff", 500.0}, {"resonance", 100.0},
                              {"sweep_to_cutoff", 8.0}, {"sweep_time", 200.0}, {"lfo_target", "cutoff"},
                              {"lfo_amount", 100.0}, {"lfo_hz", 20.0}, {"release", 30.0}}}),
                    sampleRate);
                for (const int note : {Pitch::lowest, 84, Pitch::highest}) {
                    tape.player.sound(0, Note{.pitch = Pitch{note}});
                    tape.recordSeconds(0.06);
                }
                tape.player.letGo(0);
                checkToTheEnd(tape);
                CHECK(tape.loudestTrack > 0.1);
            }
}

TEST_CASE("random sounds are sane and end in silence")
{
    constexpr unsigned seeds = IS_THREAD_CHECK ? 7 : 21; // One or three at each sample rate.
    for (unsigned seed = 1; seed <= seeds; ++seed)
        checkRandomSound(seed, allSampleRates[seed % std::size(allSampleRates)]);
}

// Too many for every run. Run it by hand after a change to the synth, in a release build:
// sound_tests --no-skip -tc="300 random*"
TEST_CASE("300 random sounds are sane and end in silence at every sample rate" * doctest::skip())
{
    for (unsigned seed = 1; seed <= 300; ++seed)
        for (const double sampleRate : allSampleRates)
            checkRandomSound(seed, sampleRate);
}
