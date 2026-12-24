// The sound stays sane at every sample rate and with every setting.

#include "tests/sound/Measuring.h"
#include "tests/sound/Tape.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <random>
#include <span>

using namespace iconsequence;

namespace {

constexpr double twiceFullScale = 1.995262; // +6 dBFS

bool isSane(std::span<const float> sound)
{
    return std::ranges::all_of(sound, [](float sample) { return std::abs(sample) < twiceFullScale; }); // False for NaN.
}

/// Records until nothing sounds, and then a little more, which must be silent.
void recordToTheEnd(Tape& tape)
{
    tape.recordToTheEnd();
    REQUIRE(tape.player.isSilent());
    const int end = tape.length();
    tape.recordSeconds(0.05);
    CHECK(loudestIn(tape.part(end, tape.length())) == 0);
}

} // namespace

TEST_CASE("every note is sane and ends in silence at every sample rate from 8,000 to 192,000")
{
    for (const double sampleRate : {8000.0, 16000.0, 32000.0, 44100.0, 48000.0, 96000.0, 192000.0}) {
        CAPTURE(sampleRate);
        Tape tape(songWith({Settings{}}), sampleRate);
        for (int note = Pitch::lowest; note <= Pitch::highest; ++note) {
            tape.player.sound(note % trackCount, Note{.pitch = Pitch{note}}, 1);
            tape.recordSeconds(0.02);
        }
        recordToTheEnd(tape);
        CHECK(isSane(tape.left));
        CHECK(loudestIn(tape.left) > 0.1);
    }
}

TEST_CASE("random sounds are sane and end in silence")
{
    for (unsigned seed = 1; seed <= 16; ++seed) {
        CAPTURE(seed);
        std::mt19937 dice(seed);
        Tape tape(songWith({anySettings(dice), anySettings(dice)}));
        for (int note = 0; note < 12; ++note) {
            tape.player.sound(0,
                Note{Pitch{36 + static_cast<int>(dice() % 85)}, InstrumentNumber{1 + static_cast<int>(dice() % 2)},
                    Velocity{1 + static_cast<int>(dice() % 127)}, dice() % 3 == 0});
            tape.record(1 + static_cast<int>(dice() % 3000));
            if (dice() % 4 == 0)
                tape.player.letGo(0);
        }
        tape.player.letGo(0);
        recordToTheEnd(tape);
        CHECK(isSane(tape.left));
        CHECK(isSane(tape.right));
    }
}
