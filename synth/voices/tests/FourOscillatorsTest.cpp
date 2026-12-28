#include "synth/voices/NoteLoudness.h"
#include "synth/voices/tests/Measure.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <random>
#include <string>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::measure;

namespace {

/// One entry for each oscillator, from the first on.
using Oscillators = std::vector<Settings>;

/// Between them, they use every wave and every control but Chord, which only the first one has. No sound ends
/// before the next note comes, because alone it would then start again with a glide note, and beside others it does not.
/// Of the fastest arpeggio, so few pitches ring out together that none has to go for another one.
Settings anyOscillator(std::mt19937& dice, const Settings& ofWholeSound)
{
    Settings settings = ofWholeSound;
    for (const ControlInfo& info : controlTable())
        if (!info.ofWholeSound)
            settings[std::string(info.id)].value =
                toStore(info, valueAt(info, static_cast<double>(dice() % 1001) / 1000));
    settings["release"] = 10.0 + static_cast<double>(dice() % 18);
    settings["sustain"] = 5.0 + static_cast<double>(dice() % 95);
    settings["length_ms"] = 300.0 + static_cast<double>(dice() % 1000);
    settings["length_steps"] = "off";
    return settings;
}

Settings anyWholeSound(std::mt19937& dice)
{
    Settings settings{{"glide_time", 0.25 + static_cast<double>(dice() % 100) / 100},
                      {"sound_volume", static_cast<double>(dice() % 201) / 100}};
    for (const ControlInfo& info : controlTable())
        if (isOfArpeggiator(info.control))
            settings[std::string(info.id)].value =
                toStore(info, valueAt(info, static_cast<double>(dice() % 1001) / 1000));
    return settings;
}

Oscillators anySound(std::mt19937& dice)
{
    const Settings whole = anyWholeSound(dice);
    Oscillators sound;
    for (std::size_t count = 0; count < mostOscillators; ++count)
        sound.push_back(anyOscillator(dice, whole));
    return sound;
}

Settings ofOscillator(Settings settings)
{
    for (const ControlInfo& info : controlTable())
        if (info.ofWholeSound)
            settings.erase(std::string(info.id));
    return settings;
}

void turnTo(Recorder& recorder, const Oscillators& sound)
{
    recorder.set(1, sound.front());
    for (std::size_t index = 1; index < sound.size(); ++index)
        recorder.setOscillator(index + 1, ofOscillator(sound[index]));
}

Note noteOf(int pitch, bool glide = false)
{
    return {.pitch = Pitch{pitch}, .glide = glide};
}

/// Two notes and a glide note, with every knob turned on the way, until all is silent.
void perform(Recorder& recorder, const Oscillators& before, const Oscillators& after)
{
    turnTo(recorder, before);
    recorder.start(noteOf(60));
    recorder.recordSeconds(0.1);
    recorder.start(noteOf(67, true));
    recorder.recordSeconds(0.05);
    turnTo(recorder, after);
    recorder.recordSeconds(0.05);
    recorder.start(noteOf(48), 4);
    recorder.recordSeconds(0.05);
    recorder.release();
    recorder.recordSeconds(0.6);
}

double largestGap(const std::vector<float>& one, const std::vector<double>& other)
{
    REQUIRE(one.size() == other.size());
    double largest = 0;
    for (std::size_t index = 0; index < one.size(); ++index)
        largest = std::max(largest, std::abs(static_cast<double>(one[index]) - other[index]));
    return largest;
}

const Settings longSine{{"waveform", "sine"}, {"release", 100.0}};
const Settings longSaw{{"waveform", "saw"}, {"release", 100.0}, {"tune", 7.0}};

} // namespace

TEST_CASE("up to four oscillators sound together as each of them does alone, whatever happens to the note")
{
    std::mt19937 dice(420);
    for (int round = 0; round < 40; ++round) {
        CAPTURE(round);
        const Oscillators before = anySound(dice);
        const Oscillators after = anySound(dice);
        const std::size_t count = 1 + dice() % mostOscillators;
        CAPTURE(count);

        Recorder together;
        perform(together, {before.begin(), before.begin() + static_cast<std::ptrdiff_t>(count)},
                {after.begin(), after.begin() + static_cast<std::ptrdiff_t>(count)});
        CHECK(together.isSilent());

        std::vector<double> left(together.left.size());
        std::vector<double> right(together.right.size());
        for (std::size_t index = 0; index < count; ++index) {
            Recorder alone;
            perform(alone, {before[index]}, {after[index]});
            for (std::size_t frame = 0; frame < left.size(); ++frame) {
                left[frame] += static_cast<double>(alone.left[frame]);
                right[frame] += static_cast<double>(alone.right[frame]);
            }
        }
        constexpr double rounding = 2e-6;
        CHECK(largestGap(together.left, left) < rounding);
        CHECK(largestGap(together.right, right) < rounding);
    }
}

TEST_CASE("a copy of the first oscillator plays exactly the same, so both together are twice as loud, noise too")
{
    for (const char* wave : {"pulse", "voice", "hiss", "clap", "crunch"}) {
        CAPTURE(wave);
        const Settings settings{{"waveform", wave}, {"lfo_amount", 50.0}, {"lfo_shape", "random"}, {"sub_level", 40.0}};
        Recorder one({settings});
        Recorder two({settings});
        two.setOscillator(3, settings);
        for (Recorder* recorder : {&one, &two}) {
            recorder->start(noteOf(50));
            recorder->recordSeconds(0.3);
        }
        std::vector<double> twice;
        for (const float sample : one.left)
            twice.push_back(2 * static_cast<double>(sample));
        CHECK(largestGap(two.left, twice) == 0);
    }
}

TEST_CASE("an oscillator that is off is not there at all")
{
    Recorder never({longSine});
    Recorder off({longSine});
    off.setOscillator(2, longSaw);
    off.setOscillator(2, std::nullopt);
    for (Recorder* recorder : {&never, &off}) {
        recorder->start(noteOf(60));
        recorder->recordSeconds(0.2);
        recorder->release();
        recorder->recordSeconds(0.3);
    }
    CHECK(off.left == never.left);
    CHECK(off.right == never.right);
}

TEST_CASE("switched off during a note, an oscillator ends within 5 ms, and switched on again it waits for the next note")
{
    Recorder one({longSine});
    Recorder two({longSine});
    two.setOscillator(2, longSine);
    for (Recorder* recorder : {&one, &two}) {
        recorder->start(noteOf(60));
        recorder->recordSeconds(0.2);
    }
    const auto same = [&](std::size_t from) {
        return std::equal(one.left.begin() + static_cast<std::ptrdiff_t>(from), one.left.end(),
                          two.left.begin() + static_cast<std::ptrdiff_t>(from));
    };
    CHECK_FALSE(same(two.left.size() - 100));

    two.setOscillator(2, std::nullopt);
    for (Recorder* recorder : {&one, &two})
        recorder->recordSeconds(0.1);
    CHECK(same(static_cast<std::size_t>(framesIn(0.2055))));
    CHECK(clickIn(two.sound(0.19, 0.03)) < 0.01);

    two.setOscillator(2, longSine);
    const std::size_t on = two.left.size();
    for (Recorder* recorder : {&one, &two})
        recorder->recordSeconds(0.1);
    CHECK(same(on));
    for (Recorder* recorder : {&one, &two}) {
        recorder->start(noteOf(60), 1);
        recorder->recordSeconds(0.1);
    }
    CHECK_FALSE(same(two.left.size() - 100));
}

TEST_CASE("each oscillator has a Length of its own, and a glide note goes on with those that are still held")
{
    Recorder recorder({longSine});
    recorder.setOscillator(2, Settings{{"waveform", "sine"}, {"tune", 24.0}, {"length_ms", 50.0}, {"release", 10.0}});
    recorder.start(noteOf(60));
    recorder.recordSeconds(0.4);
    const double high = 4 * hertzOf(Pitch{60});
    CHECK(levelAt(recorder.sound(0.01, 0.04), high) > 0.1);
    CHECK(levelAt(recorder.sound(0.1, 0.3), high) < 0.001);
    CHECK(levelAt(recorder.sound(0.1, 0.3), hertzOf(Pitch{60})) > 0.1);
    CHECK(recorder.activeVoices() == 1);

    recorder.start(noteOf(60, true));
    recorder.recordSeconds(0.4);
    CHECK(recorder.activeVoices() == 1);
    CHECK(levelAt(recorder.sound(0.42, 0.3), high) < 0.001);
}

TEST_CASE("the Volume of the whole sound works on all oscillators, and moves without a click")
{
    Recorder full({longSine});
    Settings quiet = longSine;
    quiet["sound_volume"] = 0.5;
    Recorder half({quiet});
    for (Recorder* recorder : {&full, &half}) {
        recorder->setOscillator(4, longSaw);
        recorder->start(noteOf(60));
        recorder->recordSeconds(0.3);
    }
    std::vector<double> wanted;
    for (const float sample : full.left)
        wanted.push_back(static_cast<double>(sample) / 2);
    CHECK(largestGap(half.left, wanted) == 0);

    Recorder turned({longSine});
    turned.start(noteOf(48));
    turned.recordSeconds(0.2);
    turned.set(1, quiet);
    turned.recordSeconds(0.2);
    CHECK(clickIn(turned.sound(0.1, 0.3)) < 0.001);
}

TEST_CASE("the screen shows the loudest oscillator of a note")
{
    const auto soundOf = [](const std::vector<ControlValues>& oscillators) {
        Instrument instrument{.name = "Test", .controls = oscillators[0]};
        for (std::size_t index = 1; index < oscillators.size(); ++index)
            instrument.otherOscillators[index - 1] = oscillators[index];
        return InstrumentSound(instrument);
    };
    const ControlValues click{{"attack", 1.0}, {"decay", 30.0}, {"sustain", 0.0}};
    const ControlValues pad{{"attack", 400.0}, {"release", 800.0}, {"length_ms", 700.0}};
    const ControlValues held{{"sustain", 20.0}, {"release", 100.0}};
    const double msPerStep = 125;
    const std::vector<std::vector<ControlValues>> sounds{{click, pad}, {pad, click, held}, {held, {}, {}, pad}};
    for (const auto& oscillators : sounds) {
        NoteLoudness together(soundOf(oscillators), msPerStep);
        std::vector<NoteLoudness> alone;
        for (const ControlValues& oscillator : oscillators)
            if (!oscillator.empty())
                alone.emplace_back(soundOf({oscillator}), msPerStep);
        for (int ms = 0; ms < 3000; ms += 7) {
            if (ms == 350) { // Click has died away by then.
                together.glideAt(ms);
                for (NoteLoudness& one : alone)
                    if (one.isHeldAt(ms))
                        one.glideAt(ms);
            }
            if (ms == 1400) {
                together.letGoAt(ms);
                for (NoteLoudness& one : alone)
                    one.letGoAt(ms);
            }
            CAPTURE(ms);
            const auto loudest = std::ranges::max(alone, {}, [=](const NoteLoudness& one) { return one.at(ms); });
            CHECK(together.at(ms) == loudest.at(ms));
            CHECK(together.isHeldAt(ms) == std::ranges::any_of(alone, [=](const auto& one) { return one.isHeldAt(ms); }));
            CHECK(together.isDyingAwayAt(ms)
                == std::ranges::all_of(alone, [=](const auto& one) { return one.isDyingAwayAt(ms); }));
        }
    }
}
