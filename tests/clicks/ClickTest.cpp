// Nothing that happens to a sound may click. How to measure it, and the limit of -50 dBFS, come from
// "Measuring clicks" in docs/spec/synth-proposal.md.

#include "tests/clicks/Turn.h"
#include "tests/sound/Measuring.h"
#include "tests/sound/Tape.h"
#include "tests/sound/ThreadCheck.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace iconsequence;

namespace {

constexpr Note c2{.pitch = Pitch{60}};
constexpr double limit = -50;

/// How thoroughly to look for clicks. Each change comes a little later in every run, so at other places in the wave.
struct Search {
    int runs;
    double secondsBefore; ///< From the start of the note to the change.
    std::vector<int> pitches;
    int framesLater = 17;
    double sampleRate = 44100;
};
const Search ordinary{8, 0.03, {60, 108}}; // C-2 and C-6.
const Search shortest{1, 0.03, {108}};
const Search quick = IS_THREAD_CHECK ? shortest : ordinary;
const Search thorough{24, 0.25, {60, 96, 108}}; // As the spec asks for. It takes too long for every run.

/// The loudest sample above 8 kHz on either side.
double loudestAbove8kHz(const Tape& tape, int from, int until)
{
    double loudest = 0;
    for (const std::vector<float>* side : {&tape.left, &tape.right}) {
        if (side == &tape.right && std::ranges::equal(tape.left, tape.right))
            break; // It has been measured already.
        const std::vector<double> rest = above8kHz(*side, tape.sampleRate);
        for (int frame = from; frame < until; ++frame)
            loudest = std::max(loudest, std::abs(rest[static_cast<std::size_t>(frame)]));
    }
    return loudest;
}

/// The worst click, in dBFS, when this happens to a held sine.
double worstClick(const Search& search, const Change& change, const Settings& settings = {{"release", 100.0}},
    const Note& note = c2)
{
    double worst = 0;
    for (int run = 0; run < search.runs; ++run) {
        Tape tape(songWith({sine(settings), sine(settings)}), search.sampleRate);
        tape.player.sound(0, note);
        tape.record(tape.framesIn(search.secondsBefore) + search.framesLater * run);
        const int from = tape.length() - tape.framesIn(0.005);
        change(tape);
        const int until = tape.length() + tape.framesIn(0.06);
        tape.recordSeconds(0.07);
        worst = std::max(worst, loudestAbove8kHz(tape, from, until));
    }
    return decibels(worst);
}

Change whileItFades(const Change& change)
{
    return [=](Tape& tape) {
        tape.player.letGo(0);
        tape.recordSeconds(0.02);
        change(tape);
    };
}

/// The control is turned while a note is held and while it fades. The way back is tried too.
double worstClick(const Search& search, const Turn& turn, const Note& note)
{
    double worst = -1000;
    for (const auto& [from, to] : {std::pair(turn.from, turn.to), std::pair(turn.to, turn.from)}) {
        Settings settings = turn.others;
        settings["release"] = 2000.0;
        settings[turn.control] = from;
        const Change change = setControl(turn.control, to);
        worst = std::max({worst, worstClick(search, change, settings, note),
            worstClick(search, whileItFades(change), settings, note)});
    }
    return worst;
}

Change turnFader(int percent)
{
    return [=](Tape& tape) {
        Song song = tape.song;
        song.tracks[0].volume = Volume{percent};
        tape.change(song);
    };
}

Change tenNotes(double secondsApart, int pitch)
{
    return [=](Tape& tape) {
        for (int press = 0; press < 10; ++press) {
            tape.player.sound(0, {.pitch = Pitch{pitch - press % 3}});
            tape.recordSeconds(secondsApart);
        }
    };
}

Change soundNote(const Note& note)
{
    return [=](Tape& tape) { tape.player.sound(0, note); };
}

void checkNotes(const Search& search)
{
    const auto letGo = [](Tape& tape) { tape.player.letGo(0); };
    const Settings usual{{"release", 100.0}};
    const Settings quickest{{"release", 10.0}};
    for (const int pitch : search.pitches) {
        CAPTURE(pitch);
        const Note held{.pitch = Pitch{pitch}};
        const Note soft{.pitch = Pitch{pitch - 12}, .velocity = Velocity{20}};
        const Note softGlide{.pitch = Pitch{pitch - 24}, .velocity = Velocity{1}, .glide = true};
        const Note missing{.pitch = Pitch{pitch}, .instrument = InstrumentNumber{9}};
        CHECK(worstClick(search, [](Tape&) {}, usual, held) < limit);
        CHECK(worstClick(search, letGo, usual, held) < limit);
        CHECK(worstClick(search, letGo, quickest, held) < limit);
        CHECK(worstClick(search, soundNote(held), usual, held) < limit);
        CHECK(worstClick(search, soundNote({.pitch = Pitch{pitch - 7}}), quickest, held) < limit);
        CHECK(worstClick(search, soundNote(soft), usual, held) < limit);
        CHECK(worstClick(search, soundNote(softGlide), usual, held) < limit);
        CHECK(worstClick(search, soundNote(missing), usual, held) < limit);
    }
}

void checkFastNotes(const Search& search)
{
    for (const int pitch : search.pitches)
        for (const double secondsApart : {0.001, 0.002}) {
            CAPTURE(pitch);
            CAPTURE(secondsApart);
            const Change change = tenNotes(secondsApart, pitch);
            CHECK(worstClick(search, change, {{"release", 2000.0}}, {.pitch = Pitch{pitch}}) < limit);
        }
}

void checkFadersAndControls(const Search& search)
{
    for (const int percent : {0, 1, 40, 100}) {
        CAPTURE(percent);
        CHECK(worstClick(search, turnFader(percent)) < limit);
    }
    for (const Turn& turn : std::vector<Turn>{{"volume", 1.0, 0.0}, {"volume", 1.0, 1.5}, {"pan", 0.0, -100.0},
             {"pan", -100.0, 100.0}, {"sustain", 100.0, 0.0}, {"attack", 1.0, 5000.0}, {"decay", 300.0, 10.0},
             {"release", 100.0, 10000.0}, {"glide_time", 1.0, 16.0}, {"tune", 0.0, -3.0},
             {"tune", 0.0, -36.0}, {"tune", 0.0, 36.0},
             {"cutoff", 18000.0, 20.0}, {"filter_type", "low", "high"}, {"filter_type", "low", "band"},
             {"sweep_to_pitch", 0.0, -12.0, {{"sweep_time", 1000.0}}},
             {"sweep_to_cutoff", 0.0, -8.0, {{"sweep_time", 1000.0}}},
             {"sweep_time", 10.0, 10000.0, {{"sweep_to_pitch", -12.0}}}})
        for (const int pitch : search.pitches) {
            CAPTURE(turn.control);
            CAPTURE(pitch);
            if (turn.control == "tune" && turn.to == ControlValue{36.0} && pitch == 96)
                continue; // That is a tone of 17 kHz, so what is above 8 kHz is no click.
            CHECK(worstClick(search, turn, {.pitch = Pitch{pitch}}) < limit);
        }
}

void checkResonance(const Search& search)
{
    for (const int pitch : {60, 96, 108}) {
        CAPTURE(pitch);
        const Settings cutoff{{"cutoff", hertzOfNote(pitch)}};
        CHECK(worstClick(search, Turn{"resonance", 0.0, 100.0, cutoff}, {.pitch = Pitch{pitch}}) < limit);
    }
}

void checkLfo(const Search& search)
{
    for (const std::string target : {"pitch", "cutoff", "volume", "pan"})
        for (const std::string shape : {"ramp", "square", "random"}) {
            CAPTURE(target);
            CAPTURE(shape);
            const Settings fast{{"lfo_target", target}, {"lfo_shape", shape}, {"lfo_hz", 20.0}};
            Settings full = fast;
            full["lfo_amount"] = 100.0;
            const Note high{.pitch = Pitch{target == "pitch" ? 96 : 108}}; // So that nothing goes above C-6.
            CHECK(worstClick(search, Turn{"lfo_amount", 0.0, 100.0, fast}, high) < limit);
            CHECK(worstClick(search, Turn{"lfo_shape", shape, "sine", full}, high) < limit);
            if (shape == "square") {
                CHECK(worstClick(search, Turn{"lfo_hz", 20.0, 0.05, full}, high) < limit);
                CHECK(worstClick(search, Turn{"lfo_sync", "off", "on", full}, high) < limit);
                Settings synced = full;
                synced["lfo_sync"] = "on";
                CHECK(worstClick(search, Turn{"lfo_steps", "0.5_steps", "32_steps", synced}, high) < limit);
            }
        }
    for (const std::string target : {"cutoff", "volume", "pan"}) {
        CAPTURE(target);
        const Settings full{{"lfo_amount", 100.0}, {"lfo_shape", "square"}};
        CHECK(worstClick(search, Turn{"lfo_target", "pitch", target, full}, {.pitch = Pitch{96}}) < limit);
    }
}

void checkArpeggiator(const Search& search)
{
    const Settings chord{{"arpeggio", "on"}, {"arpeggio_2", 4.0}, {"arpeggio_3", 7.0}, {"arpeggio_4", 12.0}};
    for (const std::string speed : {"8_per_step", "all_at_once"}) {
        CAPTURE(speed);
        Settings running = chord;
        running["arpeggio_speed"] = speed;
        for (const Turn& turn :
            std::vector<Turn>{{"arpeggio", "off", "on", running}, {"arpeggio_3", 7.0, -24.0, running},
                {"arpeggio_2", 4.0, "off", running}, {"arpeggio_4", 12.0, -12.0, running},
                {"arpeggio_5", "off", 9.0, running}}) {
            CAPTURE(turn.control);
            CHECK(worstClick(search, turn, {.pitch = Pitch{96}}) < limit); // So that nothing goes above C-6.
        }
    }
    CHECK(worstClick(search, Turn{"arpeggio_speed", "8_per_step", "all_at_once", chord}, {.pitch = Pitch{96}}) < limit);

    // Each pitch takes the place of one that is still loud.
    Settings ringing = chord;
    ringing["arpeggio_speed"] = "8_per_step";
    ringing["release"] = 10000.0;
    CHECK(worstClick(search, [](Tape&) {}, ringing, {.pitch = Pitch{96}}) < limit);
}

void checkStartAndStop(const Search& search)
{
    const auto start = [](Tape& tape) { tape.player.play(startOfSong(tape.song)); };
    const auto startTwice = [&](Tape& tape) {
        start(tape);
        tape.recordSeconds(0.001);
        start(tape);
    };
    CHECK(worstClick(search, start) < limit);
    CHECK(worstClick(search, startTwice) < limit);
    const auto stop = [](Tape& tape) { tape.player.stop(); };
    const auto playThenStop = [&](Tape& tape) {
        tape.player.play(startOfSong(tape.song));
        tape.recordSeconds(0.03);
        stop(tape);
    };
    CHECK(worstClick(search, stop) < limit);
    CHECK(worstClick(search, playThenStop) < limit);
    CHECK(worstClick(search, [](Tape& tape) {
        Song song = tape.song;
        song.instruments.clear();
        tape.change(song);
    }) < limit);
}

/// A sine of about 17 kHz that goes over the highest pitch, or comes back from there. Its settings alone do that, or
/// a change does.
struct Crossing {
    std::string name;
    Settings settings;
    Change change = {};
    bool isSilentThen = true; ///< Nothing is left to hear above the highest pitch.
};

std::vector<Crossing> allCrossings(double tune)
{
    std::vector<Crossing> all;
    // This amount moves the pitch by 6 semitones. That is above the limit for long enough to fade out, and still never
    // below 10 kHz.
    for (const std::string shape : {"sine", "ramp", "square", "random"})
        all.push_back({"LFO, " + shape, {{"lfo_shape", shape}, {"lfo_hz", 20.0}, {"lfo_amount", 80.0}}});
    all.push_back({"sweep down", {{"sweep_to_pitch", 12.0}, {"sweep_time", 300.0}}});
    all.push_back({"sweep up", {{"tune", tune + 6}, {"sweep_to_pitch", -14.0}, {"sweep_time", 300.0}}});
    const Note above{.pitch = Pitch{120}, .glide = true};
    const Note below{.pitch = Pitch{108}, .glide = true};
    for (const double steps : {0.25, 4.0}) {
        const Settings glide{{"glide_time", steps}};
        all.push_back({"glide up", glide, soundNote(above)});
        all.push_back({"glide up and down", glide, [=](Tape& tape) {
            soundNote(above)(tape);
            tape.recordSeconds(steps * 0.06); // Halfway. A step lasts 125 ms.
            soundNote(below)(tape);
        }});
    }
    all.push_back({"arpeggiator", {{"arpeggio", "on"}, {"arpeggio_2", 4.0}, {"arpeggio_3", 7.0}, {"arpeggio_4", 12.0},
                                   {"arpeggio_speed", "8_per_step"},
                                   {"release", 10.0}}}); // The pitches that are too high must be silent.
    const Settings together{
        {"arpeggio", "on"}, {"arpeggio_2", -4.0}, {"arpeggio_3", -7.0}, {"arpeggio_speed", "all_at_once"}};
    all.push_back({"arpeggiator, all at once and up", together, setControl("tune", tune + 12)});
    all.push_back({"chord up", {{"chord", "major"}, {"tune", tune - 5}}, setControl("tune", tune), false});
    all.push_back({"chord down", {{"chord", "major"}}, setControl("tune", tune - 5), false});
    all.push_back({"Tune over and back", {}, [=](Tape& tape) {
        setControl("tune", tune + 12)(tape);
        tape.recordSeconds(0.002);
        setControl("tune", tune)(tape);
    }, false});
    return all;
}

/// All of it stays above 10 kHz, so anything below 8 kHz is a click.
void checkTopFrequency(const Search& search)
{
    const double tune = search.sampleRate == 48000 ? 25 : 24;
    for (const Crossing& crossing : allCrossings(tune))
        for (int run = 0; run < (crossing.change ? search.runs : 1); ++run) {
            CAPTURE(crossing.name);
            CAPTURE(run);
            Settings settings = sine(crossing.settings);
            settings.insert({"tune", tune});
            Tape tape(songWith({settings}), search.sampleRate);
            tape.player.sound(0, {.pitch = Pitch{108}});
            tape.record(tape.framesIn(0.05) + search.framesLater * run);
            if (crossing.change)
                crossing.change(tape);
            tape.recordSeconds(0.55);

            CHECK(std::ranges::equal(tape.left, tape.right)); // The sound is in the middle, so one side is enough.
            const std::vector<double> rest = below8kHz(tape.left, tape.sampleRate);
            const int start = tape.framesIn(0.03); // The note's own start is over.
            const int millisecond = tape.framesIn(0.001);
            double loudest = 0;
            double quietest = 1;
            for (int from = start; from < tape.length() - 10 * millisecond; from += millisecond) {
                for (int frame = from; frame < from + millisecond; ++frame)
                    loudest = std::max(loudest, std::abs(rest[static_cast<std::size_t>(frame)]));
                quietest = std::min(quietest, loudestIn(tape.part(from, millisecond)));
            }
            CHECK(decibels(loudest) < limit);
            CHECK(loudestIn(tape.part(start, tape.length() - 10 * millisecond - start)) > 0.1);
            CHECK((quietest < 0.0000316) == crossing.isSilentThen); // -90 dBFS.
        }
}

} // namespace

TEST_CASE("starting, changing and letting go of a note does not click")
{
    checkNotes(quick);
}

TEST_CASE("ten notes one or two milliseconds apart do not click, although old ones are cut")
{
    checkFastNotes(quick);
}

TEST_CASE("turning a fader or a control does not click")
{
    checkFadersAndControls(quick);
}

TEST_CASE("turning Resonance does not click, with the cutoff on the note")
{
    checkResonance(quick);
}

TEST_CASE("the LFO does not click, whatever it moves and whichever of its controls is turned")
{
    checkLfo(quick);
}

TEST_CASE("the arpeggiator does not click, nor turning its controls")
{
    checkArpeggiator(quick);
}

TEST_CASE("start, stop, and an instrument that goes away under a held note, do not click")
{
    checkStartAndStop(quick);
}

TEST_CASE("a note that crosses the top frequency does not click, whatever moves it")
{
    checkTopFrequency({2, 0.05, {}});
}

// The same with the numbers of the spec. Run it by hand after a change to the synth, in a release build:
// clicks_tests --no-skip -tc="nothing clicks*"
TEST_CASE("when the song starts over, what automation has changed goes back without a click, while a note still rings")
{
    const std::vector<std::pair<std::string, ControlValue>> changes{
        {"master.volume", 0.0}, {"track.1.volume", 5.0}, {"track.1.mute", "on"}, {"instrument.1.volume", 0.0},
        {"instrument.1.cutoff", 300.0}, {"instrument.1.tune", 7.0}, {"instrument.1.pan", -100.0}};
    for (const auto& [control, value] : changes)
        for (const int pitch : {60, 67, 108}) {
            CAPTURE(control);
            CAPTURE(pitch);
            Song song = songWith({sine({{"release", 2000.0}})});
            song.order = {Column::with(song.patterns[0].id), Column::with(song.patterns[1].id)};
            song.patterns[0].at({3, 4}) = PatternBreak{};
            song.patterns[1].at({3, 4}) = PatternBreak{};
            song.patterns[1].at({0, 0}) = Note{.pitch = Pitch{pitch}}; // It rings on into the first column.
            song.patterns[1].automation[{0, 2}].changes[control] = value;
            Tape tape(song);
            tape.player.play({1, 0});
            const int oneColumn = tape.framesIn(4 * 0.125);
            tape.record(3 * oneColumn);
            CHECK(decibels(loudestAbove8kHz(tape, oneColumn - tape.framesIn(0.005), oneColumn + tape.framesIn(0.06)))
                < limit);
            CHECK(std::ranges::any_of(tape.part(oneColumn + tape.framesIn(0.06), 1000),
                [](float sample) { return std::abs(sample) > 0.01f; })); // It is heard again.
        }
}

TEST_CASE("nothing clicks, looked for as thoroughly as the spec asks" * doctest::skip())
{
    for (const double sampleRate : {44100.0, 48000.0}) {
        CAPTURE(sampleRate);
        Search search = thorough;
        search.sampleRate = sampleRate;
        checkNotes(search);
        checkFastNotes(search);
        checkFadersAndControls(search);
        checkResonance(search);
        checkLfo(search);
        checkArpeggiator(search);
        checkStartAndStop(search);
        checkTopFrequency(search);
        // A double-tap on Tune does this, so the spec wants 50 runs of it.
        const Search tune{50, 0.25, {}, 16, sampleRate};
        const Note c6{.pitch = Pitch{108}};
        CHECK(worstClick(tune, Turn{"tune", -3.0, 0.0}, c6) < limit);
        CHECK(worstClick(tune, Turn{"tune", 0.0, 36.0}, c6) < limit);
    }
}

TEST_CASE("an old Chord counts from the next note, so a note that sounds does not change at all")
{
    const Settings chord{{"chord", "major"}};
    const auto record = [&](const Change& change) {
        Tape tape(songWith({sine(chord)}));
        tape.player.sound(0, c2);
        tape.recordSeconds(0.1);
        change(tape);
        tape.recordSeconds(0.2);
        const auto unchanged = static_cast<std::size_t>(tape.length());
        tape.player.sound(0, c2);
        tape.recordSeconds(0.1);
        CHECK(std::ranges::equal(tape.left, tape.right)); // The sound is in the middle, so one side is enough.
        return std::pair(std::vector(tape.left.begin(), tape.left.begin() + static_cast<std::ptrdiff_t>(unchanged)),
            std::vector(tape.left.begin() + static_cast<std::ptrdiff_t>(unchanged), tape.left.end()));
    };
    const auto untouched = record([](Tape&) {});
    for (const std::string choice : {"off", "minor"}) {
        CAPTURE(choice);
        const auto turned = record(setControl("chord", choice));
        CHECK(std::ranges::equal(turned.first, untouched.first));
        CHECK_FALSE(std::ranges::equal(turned.second, untouched.second));
    }
}

TEST_CASE("the solo of an oscillator comes, moves on and goes without a click, in a held note and in one that fades")
{
    using Solo = std::optional<std::size_t>;
    const Settings settings = sine({{"release", 100.0}});
    Song song = songWith({settings});
    song.instruments[0].otherOscillators[0] = sine({{"release", 100.0}, {"tune", -7.0}});
    const auto setSolo = [&](Tape& tape, const Solo& oscillator) {
        const std::uint32_t sound = song.instruments[0].sound.tag();
        tape.player.setSolo(oscillator ? std::optional{OscillatorSolo{sound, *oscillator}} : std::nullopt);
    };
    for (const auto& [before, after] : {std::pair<Solo, Solo>{{}, 0}, {{}, 1}, {0, 1}, {1, {}}, {{}, 3}})
        for (const int pitch : quick.pitches)
            for (const bool isLetGo : {false, true}) {
                CAPTURE(pitch);
                CAPTURE(isLetGo);
                double worst = 0;
                for (int run = 0; run < quick.runs; ++run) {
                    Tape tape(song);
                    setSolo(tape, before);
                    tape.player.sound(0, {.pitch = Pitch{pitch}});
                    tape.record(tape.framesIn(quick.secondsBefore) + quick.framesLater * run);
                    if (isLetGo) {
                        tape.player.letGo(0);
                        tape.recordSeconds(0.02);
                    }
                    const int from = tape.length() - tape.framesIn(0.005);
                    setSolo(tape, after);
                    const int until = tape.length() + tape.framesIn(0.06);
                    tape.recordSeconds(0.07);
                    worst = std::max(worst, loudestAbove8kHz(tape, from, until));
                }
                CHECK(decibels(worst) < limit);
            }
}
