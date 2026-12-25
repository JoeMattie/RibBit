// How a note swells, falls and fades, and when it starts and is let go. The limit for times is 2% or
// half a millisecond, whichever is larger, from docs/spec/synth-proposal.md.

#include "tests/sound/Measuring.h"
#include "tests/sound/Tape.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

using namespace iconsequence;

namespace {

constexpr Note c6{.pitch = Pitch{108}};

bool isCloseTo(double milliseconds, double wanted)
{
    return std::abs(milliseconds - wanted) <= std::max(0.5, 0.02 * wanted);
}

std::vector<double> envelopeOn(const Tape& tape)
{
    return envelopeOf(tape.left, hertzOfNote(c6.pitch.value()), tape.sampleRate);
}

/// Milliseconds from `start` until the envelope is first above or below a level.
double timeUntil(const std::vector<double>& envelope, int start, double sampleRate, auto reached)
{
    const auto from = envelope.begin() + start;
    return static_cast<double>(std::find_if(from, envelope.end(), reached) - from) * 1000 / sampleRate;
}

} // namespace

TEST_CASE("the attack is a straight line that takes the time its control shows")
{
    for (const double sampleRate : {44100.0, 48000.0})
        for (const double attack : {1.0, 5.0, 20.0, 100.0, 500.0, 2000.0}) {
            CAPTURE(sampleRate);
            CAPTURE(attack);
            Tape tape(songWith({sine({{"attack", attack}})}), sampleRate);
            tape.player.sound(0, c6);
            tape.recordSeconds(attack / 1000 + 0.1);
            const std::vector<double> envelope = envelopeOn(tape);
            const double full = envelope[envelope.size() - 1000];
            for (const double share : {0.25, 0.5, 0.75, 0.99}) {
                CAPTURE(share);
                const auto reached = [=](double level) { return level >= share * full; };
                CHECK(isCloseTo(timeUntil(envelope, 0, sampleRate, reached), share * attack));
            }
        }
}

TEST_CASE("the decay falls 60 dB in the time its control shows, down to the sustain level")
{
    for (const double sustain : {0.0, 25.0, 50.0, 100.0})
        for (const double decay : {10.0, 50.0, 300.0, 2000.0}) {
            CAPTURE(sustain);
            CAPTURE(decay);
            const auto envelopeWith = [=](double percent) {
                Tape tape(songWith({sine({{"attack", 1.0}, {"decay", decay}, {"sustain", percent}})}));
                tape.player.sound(0, c6);
                tape.recordSeconds(decay / 1000 + 0.05);
                return envelopeOn(tape);
            };
            const std::vector<double> envelope = envelopeWith(sustain);
            const std::vector<double> steady = envelopeWith(100);
            const double full = steady[steady.size() - 100];
            const double held = sustain / 100;
            CHECK(std::abs(envelope[envelope.size() - 100] / full - held) < 0.002);
            if (sustain == 100) { // Nothing falls, not even for a moment.
                const auto afterAttack = envelope.begin() + 100;
                CHECK(*std::min_element(afterAttack, envelope.end()) / full > 0.998);
                CHECK(*std::max_element(afterAttack, envelope.end()) / full < 1.002);
                continue;
            }
            for (const double share : {0.25, 0.5, 0.75}) {
                CAPTURE(share);
                const double wanted = full * (held + (1 - held) * std::pow(0.001, share));
                const auto reached = [=](double level) { return level <= wanted; };
                CHECK(isCloseTo(timeUntil(envelope, 44, 44100, reached), share * decay)); // After the attack.
            }
        }
}

TEST_CASE("the release falls 60 dB in the time its control shows, from wherever the level is")
{
    for (const double release : {10.0, 50.0, 300.0, 2000.0})
        for (const double sustain : {30.0, 100.0}) {
            CAPTURE(release);
            CAPTURE(sustain);
            Tape tape(songWith({sine({{"release", release}, {"sustain", sustain}, {"decay", 10.0}})}));
            tape.player.sound(0, c6);
            tape.recordSeconds(0.1);
            const int letGo = tape.length();
            tape.player.letGo(0);
            tape.recordSeconds(release / 1000 + 0.02);
            const std::vector<double> envelope = envelopeOn(tape);
            const double before = envelope[static_cast<std::size_t>(letGo - 10)];
            for (const double decades : {1.0, 2.0}) { // 20 and 40 dB down.
                CAPTURE(decades);
                const double wanted = before * std::pow(10, -decades);
                const auto reached = [=](double level) { return level <= wanted; };
                CHECK(isCloseTo(timeUntil(envelope, letGo, tape.sampleRate, reached), release * decades / 3));
            }
        }
}

TEST_CASE("a note that is let go during its attack fades from the level it had reached")
{
    Tape tape(songWith({sine({{"attack", 200.0}, {"release", 300.0}})}));
    tape.player.sound(0, c6);
    tape.recordSeconds(0.1);
    tape.player.letGo(0);
    tape.recordSeconds(0.4);
    const std::vector<double> envelope = envelopeOn(tape);
    const double reached = envelope[4400];
    CHECK(std::ranges::max(envelope) == closeTo(reached, 0.02));
    const auto tenth = [=](double level) { return level <= reached / 10; };
    CHECK(isCloseTo(timeUntil(envelope, 4410, tape.sampleRate, tenth), 100));
}

TEST_CASE("a stop in the grid lets go on its exact sample, and a sound is the same wherever it starts")
{
    // The same bar with and without the stop is the same up to the stop, and differs right after it.
    for (const int beatsPerMinute : {40, 97, 133, 280}) {
        CAPTURE(beatsPerMinute);
        Song song = songWith({sine()});
        song.tempo = Tempo{beatsPerMinute};
        write(song, {0, 1}, Note{.pitch = Pitch{71}});
        Song stopped = song;
        write(stopped, {0, 6}, Stop{});
        const double stepFrames = 44100.0 * 60 / beatsPerMinute / 4;

        Tape held(song);
        Tape letGo(stopped);
        for (Tape* tape : {&held, &letGo}) {
            tape->player.play(startOfSong(tape->song));
            tape->record(static_cast<int>(stepFrames * 8));
        }
        const auto [heldFrom, letGoFrom] = std::ranges::mismatch(held.left, letGo.left);
        const auto differs = static_cast<double>(heldFrom - held.left.begin());
        CHECK(differs >= std::floor(stepFrames * 6 + 0.5));
        CHECK(differs <= std::floor(stepFrames * 6 + 0.5) + 2); // The sine may be at zero there.

        Tape alone(song);
        alone.player.sound(0, Note{.pitch = Pitch{71}});
        alone.record(static_cast<int>(stepFrames * 4));
        const auto start = static_cast<int>(std::floor(stepFrames + 0.5));
        CHECK(loudestIn(held.part(0, start)) == 0);
        CHECK(std::ranges::equal(alone.left, held.part(start, static_cast<int>(alone.left.size()))));
    }
}

TEST_CASE("a sound ends in exact silence, and the player knows when, also with eight tracks")
{
    Song song = songWith({{{"release", 10.0}}, {{"release", 700.0}}, sine({{"release", 2000.0}})});
    Tape tape(song);
    for (int track = 0; track < trackCount; ++track)
        tape.player.sound(track, Note{.pitch = Pitch{50 + 3 * track}, .instrument = InstrumentNumber{1 + track % 3}});
    tape.recordSeconds(0.2);
    CHECK_FALSE(tape.player.isSilent());
    for (int track = 0; track < trackCount; ++track)
        tape.player.letGo(track);
    while (!tape.player.isSilent() && tape.length() < 44100 * 20)
        tape.record(441);
    const int end = tape.length();

    // The longest release is 2 seconds for 60 dB, and a sound ends 100 dB down.
    REQUIRE(end > tape.framesIn(0.2 + 2.0 * 90 / 60));
    CHECK(end < tape.framesIn(0.2 + 2.0 * 110 / 60));
    CHECK(loudestIn(tape.part(end - 44100, 441)) > 0);
    tape.recordSeconds(1);
    CHECK(loudestIn(tape.part(end, tape.length())) == 0);
    CHECK(tape.player.isSilent());
}
