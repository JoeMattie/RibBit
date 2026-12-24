#include "core/playback/Timing.h"
#include "synth/voices/Filter.h"
#include "synth/voices/tests/Measure.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <random>

using namespace iconsequence;
using namespace iconsequence::measure;

namespace {

double stepAt(int beatsPerMinute)
{
    return framesPerStep(Tempo{beatsPerMinute}, sampleRate);
}

Note noteOf(int pitch, bool glide, int velocity)
{
    return {.pitch = Pitch{pitch}, .instrument = InstrumentNumber{1}, .velocity = Velocity{velocity}, .glide = glide};
}

/// Plays a sine that glides, and beside it works out every sample on its own as the spec describes it.
/// Being a single sample late would show.
class GlideCheck {
public:
    GlideCheck(double glideSteps, int beatsPerMinute)
        : recorder({{{"waveform", "sine"}, {"glide_time", glideSteps}}})
        , steps(glideSteps)
    {
        setTempo(beatsPerMinute);
        filter.start(std::array{1.0, 0.0, 0.0}, 18000, 0); // As wide open as it is by default.
        recorder.start(noteOf(60, false, 127));
    }

    void setTempo(int beatsPerMinute) { recorder.framesPerStep = stepAt(beatsPerMinute); }

    void setGlideSteps(double glideSteps)
    {
        recorder.set(1, {{"waveform", "sine"}, {"glide_time", glideSteps}});
        steps = glideSteps;
    }

    void glideTo(int pitch, int velocity)
    {
        recorder.start(noteOf(pitch, true, velocity));
        hertzFrom = hertz();
        loudnessFrom = loudness();
        hertzTo = hertzOf(Pitch{pitch});
        loudnessTo = velocity / 127.0;
        slid = 0;
    }

    void record(int frames)
    {
        const auto before = static_cast<std::size_t>(recorder.length());
        recorder.record(frames);
        for (std::size_t frame = before; frame < recorder.left.size(); ++frame) {
            slid = std::min(1.0, slid + 1 / (steps * recorder.framesPerStep));
            cycles += hertz() / sampleRate;
            const double attack = std::min(1.0, static_cast<double>(frame + 1) / 44.1);
            const double sine = std::sqrt(0.5) * std::sin(2 * std::numbers::pi * cycles);
            const double wanted = filter.next(sine) * attack * loudness();
            worst = std::max(worst, std::abs(wanted - static_cast<double>(recorder.left[frame])));
        }
    }

    double worstError() const { return worst; }

private:
    double hertz() const { return std::lerp(hertzFrom, hertzTo, slid); }
    double loudness() const { return std::lerp(loudnessFrom, loudnessTo, slid); }

    Recorder recorder;
    Filter filter;
    double steps;
    double hertzFrom = hertzOf(Pitch{60});
    double hertzTo = hertzFrom;
    double loudnessFrom = 1;
    double loudnessTo = 1;
    double slid = 1;
    double cycles = 0;
    double worst = 0;
};

constexpr double allowed = 0.0005;

} // namespace

TEST_CASE("a glide begins and ends on its exact sample, wherever the note is in its tick")
{
    for (int offset = 0; offset < 16; ++offset) {
        CAPTURE(offset);
        GlideCheck check(0.25, 249); // The glide takes 664.2 samples.
        check.record(2625 + offset);
        check.glideTo(108, 64);
        check.record(2000);
        CHECK(check.worstError() < allowed);
    }
}

TEST_CASE("a new glide time holds from the exact sample a glide begins")
{
    // At 44,100 samples a second and 120 beats a minute, 4 steps are 22,050 samples. A glide time
    // that came in one tick late would end it at 21,810.
    GlideCheck check(0.25, 120);
    check.setGlideSteps(4);
    check.glideTo(84, 127);
    check.record(22050 + 1000);
    CHECK(check.worstError() < allowed);
}

TEST_CASE("a glide follows a change of tempo from the exact sample on")
{
    for (int offset = 0; offset < 16; ++offset) {
        CAPTURE(offset);
        GlideCheck check(0.25, 280);
        check.record(2362);
        check.glideTo(96, 100);
        check.record(250 + offset);
        check.setTempo(40);
        check.record(4000);
        CHECK(check.worstError() < allowed);
    }
}

TEST_CASE("glides are right with any notes, tempo changes and buffer sizes")
{
    std::mt19937 random(1); // The same numbers on every computer.
    const auto pick = [&](int from, int to) { return from + static_cast<int>(random() % static_cast<unsigned>(to - from + 1)); };
    for (int round = 0; round < 40; ++round) {
        CAPTURE(round);
        GlideCheck check(pick(1, 12) / 4.0, pick(40, 280));
        for (int event = 0; event < 40; ++event) {
            check.record(pick(0, 700));
            if (pick(0, 2) == 0)
                check.setTempo(pick(40, 280));
            if (pick(0, 2) == 0)
                check.glideTo(pick(36, 120), pick(1, 127));
        }
        CHECK(check.worstError() < allowed);
    }
}
