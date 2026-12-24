#include "core/playback/Timing.h"
#include "synth/voices/tests/Measure.h"
#include "tests/support/AllocationCount.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::measure;

namespace {

constexpr double sineWave = 0;
constexpr double squareWave = 1;

const Settings sine{{"waveform", sineWave}};

Note noteOf(int pitch, bool glide = false, int velocity = 127)
{
    return {.pitch = Pitch{pitch}, .instrument = InstrumentNumber{1}, .velocity = Velocity{velocity}, .glide = glide};
}

/// Compared with a sine wave whose peak is 0.707. Cutting that off dead gives 0.2, or 11 dB below it.
constexpr double highestClick = 0.004; // 45 dB below it.

} // namespace

TEST_CASE("every note is in tune")
{
    for (const double wave : {sineWave, squareWave})
        for (int pitch = Pitch::lowest; pitch <= Pitch::highest; ++pitch) {
            CAPTURE(wave);
            CAPTURE(pitch);
            Recorder recorder({{{"waveform", wave}}});
            recorder.start(noteOf(pitch));
            recorder.recordSeconds(0.5);
            const double wanted = hertzOf(Pitch{pitch});
            CHECK(std::abs(centsBetween(hertzNear(recorder.sound(0.02), wanted), wanted)) < 0.1);
        }
}

TEST_CASE("the square wave has no out-of-tune sound in it")
{
    for (int pitch = Pitch::lowest; pitch <= Pitch::highest; ++pitch) {
        CAPTURE(pitch);
        Recorder recorder;
        recorder.start(noteOf(pitch));
        recorder.recordSeconds(0.5);
        const std::vector<double> spectrum = spectrumOf(recorder.sound(0.1));
        const double hertzPerPlace = sampleRate / 2 / static_cast<double>(spectrum.size());
        const double hertz = hertzOf(Pitch{pitch});
        double worst = 0;
        for (std::size_t place = 20; place < spectrum.size(); ++place) {
            const double harmonics = static_cast<double>(place) * hertzPerPlace / hertz;
            const double hertzAway = std::abs(harmonics - std::round(harmonics)) * hertz;
            if (hertzAway > 6 * hertzPerPlace)
                worst = std::max(worst, spectrum[place]);
        }
        CHECK(decibels(worst / *std::ranges::max_element(spectrum)) < -85);
    }
}

TEST_CASE("the envelope takes the time that its controls show")
{
    // At C-7 the peaks come so often that they trace the envelope.
    Settings settings = sine;
    settings.insert({{"attack", 100}, {"decay", 200}, {"sustain", 50}, {"release", 400}});
    Recorder recorder({settings});
    recorder.start(noteOf(120));
    recorder.recordSeconds(1);
    recorder.release();
    recorder.recordSeconds(1);

    const auto levelAround = [&](double seconds) { return powerOf(recorder.sound(seconds - 0.001, 0.002)) / 0.5; };
    CHECK(levelAround(0.050) == doctest::Approx(0.5).epsilon(0.02));
    CHECK(levelAround(0.100) == doctest::Approx(1.0).epsilon(0.02));
    CHECK(levelAround(0.200) == doctest::Approx(0.5 + 0.5 * std::pow(0.001, 0.5)).epsilon(0.02));
    CHECK(levelAround(0.900) == doctest::Approx(0.5).epsilon(0.02));
    CHECK(levelAround(1.200) == doctest::Approx(0.5 * std::pow(0.001, 0.5)).epsilon(0.02));
    CHECK(levelAround(1.400) == doctest::Approx(0.5 * 0.001).epsilon(0.03));
}

TEST_CASE("a sound ends in exact silence")
{
    SUBCASE("after it is let go")
    {
        Recorder recorder;
        recorder.start(noteOf(60));
        recorder.recordSeconds(0.1);
        recorder.release();
        CHECK_FALSE(recorder.isSilent());
        recorder.recordSeconds(0.1);
        CHECK(recorder.isSilent());
        CHECK(recorder.left.back() == 0.0f);
    }
    SUBCASE("by itself when nothing is sustained, as a drum does")
    {
        Recorder recorder({{{"decay", 100}, {"sustain", 0}}});
        recorder.start(noteOf(60));
        recorder.recordSeconds(0.2);
        CHECK(recorder.isSilent());
    }
}

TEST_CASE("a glide moves in a straight line in Hz over its number of steps")
{
    for (const double steps : {0.25, 1.0, 4.0, 16.0}) {
        for (const double framesPerStep : {stepFrames, stepFrames * 2}) {
            CAPTURE(steps);
            CAPTURE(framesPerStep);
            Settings settings = sine;
            settings["glide_time"] = steps;
            Recorder recorder({settings});
            recorder.framesPerStep = framesPerStep;
            recorder.start(noteOf(96));
            recorder.record(4001);
            recorder.start(noteOf(103, true));
            const double from = hertzOf(Pitch{96});
            const double to = hertzOf(Pitch{103});
            const double slideFrames = steps * framesPerStep;
            recorder.record(static_cast<int>(slideFrames) + 8000);
            for (const double part : {0.25, 0.5, 0.75}) {
                const double wanted = std::lerp(from, to, part);
                const double reach = std::min(0.05, slideFrames / sampleRate / 8);
                const double middle = (4001 + part * slideFrames) / sampleRate;
                CHECK(hertzNear(recorder.sound(middle - reach, 2 * reach), wanted) == doctest::Approx(wanted).epsilon(0.005));
            }
            const double end = (4001 + slideFrames) / sampleRate;
            CHECK(std::abs(centsBetween(hertzNear(recorder.sound(end + 0.001, 0.15), to), to)) < 0.5);
        }
    }
}

TEST_CASE("letting go is heard on its exact sample, wherever the note is in its tick")
{
    const Settings settings{{"waveform", sineWave}, {"release", 100}};
    Recorder steady({settings});
    steady.start(noteOf(60));
    steady.record(8000);
    for (int offset = 0; offset < 16; ++offset) {
        CAPTURE(offset);
        Recorder recorder({settings});
        recorder.start(noteOf(60));
        const int before = 4000 + offset;
        recorder.record(before);
        recorder.release();
        recorder.record(8000 - before);

        double worst = 0;
        for (int frame = 0; frame < recorder.length(); ++frame) {
            const double share = std::pow(0.001, std::max(0, frame + 1 - before) / 4410.0);
            const double wanted = share * static_cast<double>(steady.left[frame]);
            worst = std::max(worst, std::abs(wanted - static_cast<double>(recorder.left[frame])));
        }
        CHECK(worst < 1e-4);
    }
}

TEST_CASE("a glide begins and ends on its exact sample, wherever the note is in its tick")
{
    // The whole wave is worked out by hand, so a late glide shows.
    const double framesPerStep = iconsequence::framesPerStep(Tempo{249}, sampleRate);
    const double slideFrames = framesPerStep / 4; // 664.2, so the glide ends halfway through a tick.
    for (int offset = 0; offset < 16; ++offset) {
        CAPTURE(offset);
        Recorder recorder({{{"waveform", sineWave}, {"glide_time", 0.25}}});
        recorder.framesPerStep = framesPerStep;
        recorder.start(noteOf(60));
        const int before = 2625 + offset;
        recorder.record(before);
        recorder.start(noteOf(108, true, 64));
        recorder.record(2000);

        double phase = 0;
        double worst = 0;
        for (int frame = 0; frame < recorder.length(); ++frame) {
            const double slid = std::clamp((frame + 1 - before) / slideFrames, 0.0, 1.0);
            phase += std::lerp(hertzOf(Pitch{60}), hertzOf(Pitch{108}), slid) / sampleRate;
            const double loudness = std::lerp(1.0, 64 / 127.0, slid) * std::min(1.0, (frame + 1) / 44.1);
            const double wanted = std::sqrt(0.5) * loudness * std::sin(2 * std::numbers::pi * phase);
            worst = std::max(worst, std::abs(wanted - static_cast<double>(recorder.left[frame])));
        }
        CHECK(worst < 0.003);
    }
}

TEST_CASE("a glide follows a change of tempo on the way")
{
    Recorder recorder({{{"waveform", sineWave}, {"glide_time", 16}}});
    recorder.start(noteOf(84));
    recorder.recordSeconds(0.1);
    recorder.start(noteOf(96, true));
    recorder.record(static_cast<int>(8 * stepFrames));
    recorder.framesPerStep = 2 * stepFrames; // Half the speed.
    recorder.record(static_cast<int>(8 * 2 * stepFrames) + 10000);

    const double low = hertzOf(Pitch{84});
    const auto hertzAfterSteps = [&](double slowSteps, double share) {
        const double seconds = 0.1 + (8 + 2 * slowSteps) * stepFrames / sampleRate;
        return hertzNear(recorder.sound(seconds - 0.02, 0.04), low * (1 + share));
    };
    CHECK(hertzAfterSteps(0, 0.5) == doctest::Approx(1.5 * low).epsilon(0.005));
    CHECK(hertzAfterSteps(4, 0.75) == doctest::Approx(1.75 * low).epsilon(0.0005));
    CHECK(hertzAfterSteps(7, 0.9375) == doctest::Approx(1.9375 * low).epsilon(0.0005));
    CHECK(hertzNear(std::span(recorder.left).last(8000), 2 * low) == doctest::Approx(2 * low).epsilon(0.0001));
}

TEST_CASE("a glide during a glide starts from where the pitch has got to")
{
    Recorder recorder({{{"waveform", sineWave}, {"glide_time", 8}}});
    recorder.start(noteOf(96));
    recorder.recordSeconds(0.1);
    recorder.start(noteOf(108, true));
    recorder.recordSeconds(0.5); // Halfway.
    recorder.start(noteOf(96, true));
    recorder.recordSeconds(1.2);
    const double low = hertzOf(Pitch{96});
    CHECK(hertzNear(recorder.sound(0.58, 0.04), 1.5 * low) == doctest::Approx(1.49 * low).epsilon(0.005));
    CHECK(hertzNear(recorder.sound(1.08, 0.04), 1.25 * low) == doctest::Approx(1.25 * low).epsilon(0.005));
    CHECK(hertzNear(recorder.sound(1.65), low) == doctest::Approx(low).epsilon(0.0001));
}

TEST_CASE("a glide carries the sound on instead of starting it again")
{
    // The second instrument is silent, so it would be heard at once if the glide switched to it.
    Recorder recorder({{{"waveform", sineWave}, {"decay", 200}, {"sustain", 25}}, {{"volume", 0}}});
    recorder.start(noteOf(84));
    recorder.recordSeconds(0.5);
    const double before = powerOf(recorder.sound(0.4, 0.1));
    Note second = noteOf(91, true);
    second.instrument = InstrumentNumber{2};
    recorder.start(second);
    recorder.recordSeconds(0.5);
    CHECK(powerOf(recorder.sound(0.5, 0.1)) == doctest::Approx(before).epsilon(0.02));
    CHECK(powerOf(recorder.sound(0.9, 0.1)) == doctest::Approx(before).epsilon(0.02));
}

TEST_CASE("a glide also moves the loudness to the new velocity")
{
    Recorder recorder({sine});
    recorder.start(noteOf(96));
    recorder.recordSeconds(0.1);
    recorder.start(noteOf(96, true, 64));
    recorder.recordSeconds(0.3);
    const double half = stepFrames / 2 / sampleRate;
    const double soft = 64 / 127.0;
    CHECK(powerOf(recorder.sound(0.1 + half - 0.005, 0.01)) / 0.5 == doctest::Approx((1 + soft) / 2).epsilon(0.01));
    CHECK(powerOf(recorder.sound(0.3, 0.1)) / 0.5 == doctest::Approx(soft).epsilon(0.01));
}

TEST_CASE("a glide with nothing held starts like any other note")
{
    Recorder plain;
    plain.start(noteOf(60));
    plain.record(4000);
    Recorder glided;
    glided.start(noteOf(60, true));
    glided.record(4000);
    CHECK(plain.left == glided.left);

    Recorder afterStop;
    afterStop.start(noteOf(72));
    afterStop.record(4000);
    afterStop.release();
    afterStop.record(1000);
    afterStop.start(noteOf(60, true));
    afterStop.record(8000);
    CHECK(std::abs(centsBetween(hertzNear(std::span(afterStop.left).last(4000), 261.6), hertzOf(Pitch{60}))) < 1);
}

TEST_CASE("nothing that happens to a note makes a click")
{
    const auto sineWith = [](const char* control, double value) { return Settings{{"waveform", sineWave}, {control, value}}; };
    Recorder recorder({sine});
    recorder.start(noteOf(60));
    recorder.recordSeconds(0.0987);
    double measuredFrom = 0.05;

    SUBCASE("starting")
    {
        recorder = Recorder({sine});
        recorder.record(1000);
        recorder.start(noteOf(60));
        measuredFrom = 0;
    }
    SUBCASE("letting go") { recorder.release(); }
    SUBCASE("letting go during the attack")
    {
        recorder.start(noteOf(60));
        recorder.record(20);
        recorder.release();
    }
    SUBCASE("a new note") { recorder.start(noteOf(67)); }
    SUBCASE("a glide") { recorder.start(noteOf(67, true)); }
    SUBCASE("a glide to a much softer note") { recorder.start(noteOf(67, true, 1)); }
    SUBCASE("the shortest glide, over a wide range")
    {
        recorder.set(1, sineWith("glide_time", 0.25));
        recorder.start(noteOf(84, true));
    }
    SUBCASE("volume down") { recorder.set(1, sineWith("volume", 0)); }
    SUBCASE("volume up") { recorder.set(1, sineWith("volume", 2)); }
    SUBCASE("pan") { recorder.set(1, sineWith("pan", 100)); }
    SUBCASE("sustain") { recorder.set(1, sineWith("sustain", 0)); }
    SUBCASE("the instrument is removed") { recorder.removeInstruments(); }
    SUBCASE("a shorter release while fading")
    {
        recorder.set(1, sineWith("release", 2000));
        recorder.release();
        recorder.recordSeconds(0.1);
        recorder.set(1, sineWith("release", 10));
    }
    recorder.recordSeconds(0.3);
    CHECK(clickIn(recorder.sound(measuredFrom)) < highestClick);
}

TEST_CASE("changing the wave while it sounds does not click")
{
    // The square wave has high sound of its own, so only the moment of leaving it can be measured here.
    Recorder recorder({sine});
    recorder.start(noteOf(36));
    recorder.recordSeconds(0.1);
    const double before = peakOf(recorder.left);
    recorder.set(1, {{"waveform", squareWave}});
    recorder.recordSeconds(0.1);
    const std::span<const float> after = recorder.sound(0.1);
    double steepest = 0;
    for (std::size_t frame = 1; frame < 200; ++frame)
        steepest = std::max(steepest, std::abs(static_cast<double>(after[frame]) - static_cast<double>(after[frame - 1])));
    CHECK(steepest < 0.02 * before);
}

TEST_CASE("notes that pile up are cut off without a click")
{
    Recorder recorder({{{"waveform", sineWave}, {"release", 10000}}});
    recorder.record(500);
    constexpr int shortestStep = 1181; // 280 beats a minute, with full shuffle.
    for (int note = 0; note < 40; ++note) {
        recorder.start(noteOf(48 + note % 12));
        recorder.record(shortestStep);
    }
    CHECK(clickIn(recorder.left) < highestClick * 2);
    CHECK(peakOf(recorder.left) < 6);
}

TEST_CASE("the note that is cut off is the one that is heard least")
{
    // The second instrument is silent. Its notes fade at the same speed, but there is nothing to hear.
    Recorder recorder({{{"waveform", sineWave}, {"release", 10000}}, {{"volume", 0}, {"release", 10000}}});
    recorder.start(noteOf(60));
    recorder.record(4000);
    Note silent = noteOf(60);
    silent.instrument = InstrumentNumber{2};
    for (int note = 0; note < 8; ++note) {
        recorder.start(silent);
        recorder.record(5512);
    }
    CHECK(powerOf(std::span(recorder.left).last(2000)) > 0.1);
}

TEST_CASE("a silent instrument stays silent when it is removed")
{
    Recorder recorder({{{"volume", 0}}});
    recorder.start(noteOf(60));
    recorder.record(4000);
    recorder.removeInstruments();
    recorder.record(4000);
    CHECK(peakOf(recorder.left) == 0);
    CHECK(recorder.isSilent());
}

TEST_CASE("notes that come faster than voices can end leave nothing behind")
{
    Recorder recorder({{{"release", 10000}}});
    for (int note = 0; note < 500; ++note) {
        recorder.start(noteOf(36 + note % 85));
        recorder.record(1);
    }
    CHECK(peakOf(recorder.left) < 5);
    recorder.recordSeconds(0.1);
    recorder.release();
    recorder.recordSeconds(17);
    CHECK(recorder.isSilent());
}

TEST_CASE("a note for a missing instrument lets the old one go and is silent")
{
    Recorder recorder;
    recorder.start(noteOf(60));
    recorder.recordSeconds(0.1);
    Note missing = noteOf(60);
    missing.instrument = InstrumentNumber{99};
    recorder.start(missing);
    recorder.recordSeconds(0.1);
    CHECK(recorder.isSilent());
}

TEST_CASE("pan keeps the power and moves it fully to one side")
{
    Recorder recorder({{{"waveform", sineWave}, {"pan", -100}}});
    recorder.start(noteOf(72));
    recorder.recordSeconds(0.5);
    CHECK(powerOf(recorder.left) == doctest::Approx(0.5 * std::sqrt(2.0)).epsilon(0.02));
    CHECK(peakOf(recorder.right) < 1e-6);
}

TEST_CASE("the sound does not depend on how it is cut into blocks")
{
    const auto play = [](int blockFrames) {
        Recorder recorder({{{"release", 200}, {"glide_time", 2}}});
        int untilEvent = 0;
        for (int event = 0; event < 12; ++event) {
            recorder.start(noteOf(60 + event, event % 3 == 2));
            untilEvent += 3001;
            while (recorder.length() < untilEvent)
                recorder.record(std::min(blockFrames, untilEvent - recorder.length()));
        }
        return recorder.left;
    };
    const std::vector<float> whole = play(100000);
    for (const int blockFrames : {1, 7, 16, 441, 512})
        CHECK(play(blockFrames) == whole);
}

TEST_CASE("voices allocate no memory while they play")
{
    Recorder recorder;
    recorder.left.reserve(100000);
    recorder.right.reserve(100000);
    const std::size_t before = allocationsOnThisThread();
    for (int note = 0; note < 20; ++note) {
        recorder.start(noteOf(40 + note * 4, note % 3 == 1));
        recorder.record(2000);
    }
    recorder.release();
    recorder.record(2000);
    CHECK(allocationsOnThisThread() == before);
}
