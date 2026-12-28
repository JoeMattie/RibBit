#include "synth/instruments/Chords.h"
#include "synth/instruments/OldChords.h"
#include "synth/voices/TrackVoices.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <random>
#include <string>
#include <tuple>
#include <vector>

using namespace iconsequence;

namespace {

struct Recording {
    std::vector<float> left;
    std::vector<float> right;
};

/// A note, a glide note, a pause and another note, with the end of its release.
Recording play(const Instrument& instrument)
{
    constexpr double rate = 44100;
    constexpr double framesPerStep = rate / 8;
    const std::array sounds{InstrumentSound(instrument)};
    TrackVoices track;
    track.prepare(rate, 0);
    Recording recording;
    const auto record = [&](double seconds) {
        const std::size_t before = recording.left.size();
        recording.left.resize(before + static_cast<std::size_t>(seconds * rate));
        recording.right.resize(recording.left.size());
        track.addTo({std::span(recording.left).subspan(before), std::span(recording.right).subspan(before)}, sounds,
                    framesPerStep);
    };
    track.start({{.pitch = Pitch{50}}, framesPerStep, 0}, sounds);
    record(0.25);
    track.start({{.pitch = Pitch{57}, .glide = true}, framesPerStep, 2}, sounds);
    record(0.25);
    track.release();
    record(0.05);
    track.start({{.pitch = Pitch{62}, .velocity = Velocity{80}}, framesPerStep, 5}, sounds);
    record(0.1);
    track.release();
    record(0.3);
    return recording;
}

double largestGap(const Recording& one, const Recording& other)
{
    double largest = 0;
    for (std::size_t frame = 0; frame < one.left.size(); ++frame)
        largest = std::max({largest, std::abs(static_cast<double>(one.left[frame] - other.left[frame])),
                            std::abs(static_cast<double>(one.right[frame] - other.right[frame]))});
    return largest;
}

const Instrument majorPad{.name = "Major Pad",
                          .controls = {{"waveform", "saw"}, {"chord", "major"}, {"cutoff", 2500.0},
                                       {"sweep_to_cutoff", -2.0}, {"attack", 300.0}, {"release", 150.0}}};

Instrument with(Instrument sound, const std::string& id, const ControlValue& value)
{
    sound.controls[id] = value;
    return sound;
}

} // namespace

TEST_CASE("a sound with an old chord sounds the same from oscillators, sample for sample")
{
    std::mt19937 dice(24);
    for (const ControlChoice& chord : controlInfo(Control::chord).choices)
        for (int round = 0; round < 12; ++round) {
            Instrument before{.name = "Chord", .controls = {}};
            for (const ControlInfo& info : controlTable())
                before.controls[std::string(info.id)] =
                    toStore(info, valueAt(info, static_cast<double>(dice() % 1001) / 1000));
            before.controls["chord"] = std::string(chord.id);
            before.controls["roll"] = "off";
            before.controls["arpeggio"] = "off"; // No sound with an old chord has one.
            before.controls["arpeggio_speed"] = "3_per_step"; // All at once takes the place of a chord.
            before.controls["wave_start"] = 0.0;
            before.controls["tune"] = static_cast<double>(static_cast<int>(dice() % 49)) - 24;
            before.controls["sub_level"] = static_cast<double>(dice() % 51);
            before.controls["release"] = 100.0;
            CAPTURE(chord.id);
            CAPTURE(round);

            const Instrument after = withOscillatorsForChord(before);
            CHECK(after.controls.at("chord") == ControlValue("off"));
            CHECK(largestGap(play(before), play(after)) < 0.0001);
            CHECK(withOscillatorsForChord(after) == after);
        }
}

TEST_CASE("a pad gets one oscillator for each note of its chord")
{
    const Instrument pad = withOscillatorsForChord(majorPad);
    CHECK(pad.name == "Major Pad");
    CHECK(pad.sound == majorPad.sound);
    CHECK(isOn(pad.otherOscillators[0]));
    CHECK(isOn(pad.otherOscillators[1]));
    CHECK(pad.otherOscillators[2].empty());
    CHECK(pad.otherOscillators[0].at("tune") == ControlValue(4.0));
    CHECK(pad.otherOscillators[1].at("tune") == ControlValue(7.0));
    CHECK(pad.otherOscillators[1].at("waveform") == ControlValue("saw"));
    CHECK_FALSE(pad.otherOscillators[0].contains("chord"));
    const Instrument later = withOscillatorsForChord(with(majorPad, "from_the_future", UnknownValue{"[1]"}));
    CHECK(later.controls.contains("from_the_future"));
    CHECK(later.otherOscillators == pad.otherOscillators);
    CHECK(withOscillatorsForChord(with(majorPad, "chord", "minor_7")).otherOscillators[2].at("tune")
        == ControlValue(10.0));

    const Instrument noise = withOscillatorsForChord(with(majorPad, "waveform", "hiss"));
    CHECK_FALSE(hasOtherOscillators(noise)); // It never made a chord.
    CHECK(noise.controls.at("chord") == ControlValue("off"));
}

TEST_CASE("each oscillator from the chord of a drawn wave plays the drawing, and the sound is the same")
{
    const ControlValue hills = DrawnWave{"Hills", {0, 9'000, 2'000, 7'000, 0, -4'000, 0}};
    const Instrument before = with(with(majorPad, "waveform", "drawn"), "drawn_wave", hills);
    const Instrument after = withOscillatorsForChord(before);
    CHECK(after.controls.at("chord") == ControlValue("off"));
    CHECK(after.controls.at("drawn_wave") == hills);
    for (const std::size_t other : {0, 1}) {
        REQUIRE(isOn(after.otherOscillators[other]));
        CHECK(after.otherOscillators[other].at("waveform") == ControlValue("drawn"));
        CHECK(after.otherOscillators[other].at("drawn_wave") == hills);
    }
    CHECK(largestGap(play(before), play(after)) < 0.0001);
}

TEST_CASE("a sound that would not come out the same stays as it is")
{
    CHECK(withOscillatorsForChord(with(majorPad, "roll", "4_per_step")) == with(majorPad, "roll", "4_per_step"));
    CHECK(withOscillatorsForChord(with(majorPad, "tune", 29.0)) != with(majorPad, "tune", 29.0));
    CHECK(withOscillatorsForChord(with(majorPad, "tune", 30.0)) == with(majorPad, "tune", 30.0));
    CHECK(withOscillatorsForChord(with(majorPad, "sub_level", 57.0)) != with(majorPad, "sub_level", 57.0));
    CHECK(withOscillatorsForChord(with(majorPad, "sub_level", 58.0)) == with(majorPad, "sub_level", 58.0));
    CHECK(withOscillatorsForChord(with(majorPad, "chord", "off")) == with(majorPad, "chord", "off"));
    CHECK(withOscillatorsForChord(with(majorPad, "chord", "later")) == with(majorPad, "chord", "later"));
    CHECK(withOscillatorsForChord(with(majorPad, "waveform", "painted")) == with(majorPad, "waveform", "painted"));
    const Instrument together = with(majorPad, "arpeggio_speed", "all_at_once");
    CHECK(withOscillatorsForChord(together) == together);
    CHECK(withOscillatorsForChord(with(majorPad, "arpeggio_speed", "1_per_step")).controls.at("chord") == ControlValue("off"));

    Instrument withMore = majorPad;
    withMore.otherOscillators[2] = {{"oscillator", "off"}};
    CHECK(withOscillatorsForChord(withMore) == withMore);
}

TEST_CASE("automation notes change every oscillator that came from the chord, at its own pitch and loudness")
{
    Song song = makeNewSong();
    song.instruments = {with(majorPad, "volume", 0.6), majorPad};
    song.savedSounds = {majorPad};
    ControlChanges& changes = song.patterns.at(0).automation[{0, 4}].changes;
    changes = {{"instrument.1.cutoff", 700.0},  {"instrument.1.tune", 2.0},    {"instrument.1.volume", 1.2},
               {"instrument.1.glide_time", 2.0}, {"instrument.12.cutoff", 1.0}, {"track.1.volume", 5.0}};
    const ControlChanges before = changes;

    const Song after = withOscillatorsForChords(song);
    CHECK(after.instruments[0] == withOscillatorsForChord(song.instruments[0]));
    CHECK(after.instruments[1] == withOscillatorsForChord(majorPad));
    CHECK(after.savedSounds.at(0) == withOscillatorsForChord(majorPad));
    ControlChanges expected = before;
    expected["instrument.1.oscillator.2.cutoff"] = 700.0;
    expected["instrument.1.oscillator.3.cutoff"] = 700.0;
    expected["instrument.1.oscillator.2.tune"] = 6.0;
    expected["instrument.1.oscillator.3.tune"] = 9.0;
    const auto twiceOf = [&](const ControlValues& settings) {
        return doctest::Approx(2 * std::get<double>(settings.at("volume")));
    };
    ControlChanges found = after.patterns.at(0).automation.at({0, 4}).changes;
    CHECK(std::get<double>(found.at("instrument.1.volume")) == twiceOf(after.instruments[0].controls));
    for (const std::size_t other : {2, 3}) {
        const std::string name = "instrument.1.oscillator." + std::to_string(other) + ".volume";
        REQUIRE(found.contains(name));
        CHECK(std::get<double>(found.at(name)) == twiceOf(after.instruments[0].otherOscillators[other - 2]));
        found.erase(name);
    }
    found.erase("instrument.1.volume");
    expected.erase("instrument.1.volume");
    CHECK(found == expected);
    CHECK(withOscillatorsForChords(after) == after);
}

TEST_CASE("a chord stays as it is when its oscillators could not follow an automation note")
{
    Song song = songWithFourPatterns();
    song.instruments = {majorPad};
    song.order.resize(1);
    song.order[0] = {};
    song.order[0].at(0) = song.patterns.at(0).id;
    ControlChanges& changes = song.patterns.at(0).automation[{0, 4}].changes;
    const auto becomesOscillators = [&] {
        const Song after = withOscillatorsForChords(song);
        const bool isConverted = after.instruments[0] != song.instruments[0];
        CHECK(isConverted == (after != song));
        return isConverted;
    };
    changes = {{"instrument.1.tune", 29.0}};
    CHECK(becomesOscillators());
    changes = {{"instrument.1.tune", 30.0}};
    CHECK_FALSE(becomesOscillators());
    changes = {{"instrument.1.sub_level", 58.0}};
    CHECK_FALSE(becomesOscillators());
    changes = {{"instrument.1.waveform", "hiss"}};
    CHECK_FALSE(becomesOscillators());
    changes = {{"instrument.1.chord", "off"}}; // Has no name, and never did anything.
    CHECK(becomesOscillators());

    changes = {{"own_instrument.1.cutoff", 700.0}};
    CHECK(becomesOscillators());
    CHECK(withOscillatorsForChords(song).patterns.at(0).automation.at({0, 4}).changes.contains(
        "own_instrument.1.oscillator.3.cutoff"));
    song.order[0].at(1) = song.patterns.at(0).id; // There it means instrument 5.
    CHECK_FALSE(becomesOscillators());

    song.order[0].at(1) = std::nullopt;
    ControlChanges& later = song.patterns.at(0).automation[{0, 8}].changes;
    changes = {{"instrument.1.volume", 0.0}};
    CHECK(becomesOscillators());
    later = {{"instrument.1.sub_level", 30.0}}; // It must not bring back the volume that the first note took away.
    CHECK_FALSE(becomesOscillators());
    later["instrument.1.volume"] = 0.0;
    CHECK_FALSE(becomesOscillators());
    changes["instrument.1.sub_level"] = 10.0;
    CHECK(becomesOscillators());
    later = {{"own_instrument.1.sub_level", 30.0}};
    CHECK_FALSE(becomesOscillators());
    song.patterns.at(0).automation.erase(SlotPosition{0, 8});

    changes.clear();
    for (int number = 0; number < mostChangesInNote - 2; ++number)
        changes["later." + std::to_string(number)] = 1.0;
    changes["instrument.1.cutoff"] = 700.0;
    CHECK_FALSE(becomesOscillators());
}

TEST_CASE("a noise loses a chord that is never heard, but not when an automation note gives it a wave that plays one")
{
    Song song = songWithFourPatterns();
    song.instruments = {with(majorPad, "waveform", "crunch")};
    song.order.resize(1);
    song.order[0] = {};
    song.order[0].at(0) = song.patterns.at(0).id;
    ControlChanges& changes = song.patterns.at(0).automation[{0, 4}].changes;
    const auto keepsChord = [&] { return withOscillatorsForChords(song) == song; };
    CHECK_FALSE(keepsChord());
    CHECK(withOscillatorsForChords(song).instruments[0].controls.at("chord") == ControlValue("off"));
    for (const auto& [name, wave, isKept] : std::vector<std::tuple<std::string, std::string, bool>>{
             {"instrument.1.waveform", "hiss", false}, {"instrument.1.waveform", "saw", true},
             {"instrument.1.waveform", "pulse", true}, {"instrument.1.waveform", "of a newer app", true},
             {"instrument.1.waveform", "drawn", true},
             {"instrument.2.waveform", "saw", false}, {"own_instrument.1.waveform", "saw", true},
             {"own_instrument.2.waveform", "saw", false}, {"instrument.1.cutoff", "saw", false}}) {
        CAPTURE(name);
        CAPTURE(wave);
        changes = {{name, wave}};
        CHECK(keepsChord() == isKept);
    }
    changes = {{"own_instrument.1.waveform", "saw"}};
    song.order[0].at(0) = std::nullopt;
    song.order[0].at(1) = song.patterns.at(0).id; // There it means instrument 5.
    CHECK_FALSE(keepsChord());
}
