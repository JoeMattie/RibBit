#include "synth/instruments/Chords.h"
#include "synth/instruments/OldChords.h"
#include "synth/voices/NoteLoudness.h"
#include "synth/voices/tests/Measure.h"
#include "tests/support/AllocationCount.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::measure;

namespace {

constexpr double secondsInStep = stepFrames / sampleRate;
constexpr int typed = 96; ///< High, so that a short piece of it is enough to tell two pitches apart.
const std::array<std::string, 5> boxNames{"arpeggio_1", "arpeggio_2", "arpeggio_3", "arpeggio_4", "arpeggio_5"};

using Pitches = std::vector<int>;

Note noteOf(int pitch, bool glide = false)
{
    return {.pitch = Pitch{pitch}, .glide = glide};
}

/// An arp note. What is not in the list is off.
Note withChord(Note note, const Pitches& pitches)
{
    note.arp.emplace();
    for (std::size_t place = 0; place < pitches.size(); ++place)
        note.arp->set(place, pitches[place]);
    return note;
}

Settings with(Settings settings, const Settings& more)
{
    for (const auto& [id, value] : more)
        settings[id] = value;
    return settings;
}

/// What is not in the list is off. It begins with the root, which is always 0.
Settings arpeggio(const char* speed, const Pitches& pitches)
{
    Settings settings{{"arpeggio", "on"}, {"arpeggio_speed", speed}};
    for (std::size_t index = 0; index < boxNames.size(); ++index)
        settings[boxNames[index]] = index < pitches.size() ? Setting(pitches[index]) : Setting("off");
    return settings;
}

/// A clean tone that ends quickly.
Settings sineWith(const Settings& more)
{
    return with({{"waveform", "sine"}, {"release", 10.0}}, more);
}

/// Which pitch is loudest in each part of a step, in semitones from the typed note.
Pitches heard(const Recorder& recorder, int partsInStep = 1)
{
    const double seconds = secondsInStep / partsInStep;
    Pitches found;
    for (int part = 0; (part + 1) * seconds < recorder.length() / sampleRate + 0.001; ++part) {
        const auto sound = recorder.sound((part + 0.35) * seconds, 0.6 * seconds);
        const auto level = [&](int semitones) {
            return levelAt(sound, hertzOf(Pitch{typed}) * std::exp2(semitones / 12.0));
        };
        int loudest = -40;
        for (int semitones = -40; semitones <= 36; ++semitones)
            if (level(semitones) > level(loudest))
                loudest = semitones;
        found.push_back(loudest);
    }
    return found;
}

/// Which of these pitches is loudest between two moments, which count in steps.
int loudestOf(const Pitches& pitches, const Recorder& recorder, double from, double to)
{
    const auto sound = recorder.sound(from * secondsInStep, (to - from) * secondsInStep);
    return *std::ranges::max_element(pitches, {}, [&](int semitones) {
        return levelAt(sound, hertzOf(Pitch{typed}) * std::exp2(semitones / 12.0));
    });
}

void recordSteps(Recorder& recorder, double steps)
{
    recorder.record(static_cast<int>(std::lround(steps * recorder.framesPerStep)));
}

Pitches heardInNote(const Settings& settings, int steps, int partsInStep = 1, const Note& note = noteOf(typed))
{
    Recorder recorder({sineWith(settings)});
    recorder.start(note);
    recordSteps(recorder, steps);
    return heard(recorder, partsInStep);
}

double largestGap(const std::vector<float>& one, const std::vector<float>& other)
{
    REQUIRE(one.size() == other.size());
    double largest = 0;
    for (std::size_t index = 0; index < one.size(); ++index)
        largest = std::max(largest, std::abs(static_cast<double>(one[index]) - static_cast<double>(other[index])));
    return largest;
}

/// How loud each of these is, in semitones from the typed note, against a note that plays nothing else.
std::vector<double> loudnessOf(const Pitches& pitches, const Recorder& recorder, double fromStep)
{
    Recorder alone({sineWith({})});
    alone.start(noteOf(typed));
    recordSteps(alone, 1);
    const double whole = levelAt(alone.sound(0.35 * secondsInStep, 0.6 * secondsInStep), hertzOf(Pitch{typed}));
    const auto sound = recorder.sound((fromStep + 0.35) * secondsInStep, 0.6 * secondsInStep);
    std::vector<double> found;
    for (const int semitones : pitches)
        found.push_back(levelAt(sound, hertzOf(Pitch{typed}) * std::exp2(semitones / 12.0)) / whole);
    return found;
}

/// Whether all of these sound equally loud at once and as loud together as one alone, and none of the others.
bool isTogether(const Pitches& pitches, const Pitches& others, const Recorder& recorder, double fromStep)
{
    const double each = 1 / std::sqrt(static_cast<double>(pitches.size()));
    const auto are = [&](const Pitches& list, double wanted) {
        return std::ranges::all_of(
            loudnessOf(list, recorder, fromStep), [=](double level) { return std::abs(level - wanted) < 0.02; });
    };
    return are(pitches, each) && are(others, 0);
}

/// A note, a glide note, another tempo and the way out.
std::vector<float> performed(
    const Settings& settings, const Note& first = noteOf(60), const Note& next = noteOf(67, true))
{
    Recorder recorder({settings});
    recorder.start(first);
    recordSteps(recorder, 2.3);
    recorder.start(next);
    recordSteps(recorder, 1.1);
    recorder.framesPerStep *= 1.7;
    recordSteps(recorder, 1.4);
    recorder.release();
    recordSteps(recorder, 1);
    std::vector<float> sound = recorder.left;
    sound.insert(sound.end(), recorder.right.begin(), recorder.right.end());
    return sound;
}

} // namespace

TEST_CASE("the arpeggiator plays the note and then its pitches in the order of the boxes, over and over, without those that "
          "are off")
{
    CHECK(heardInNote(arpeggio("1_per_step", {0, 4, 7, 12, 16}), 11) == Pitches{0, 4, 7, 12, 16, 0, 4, 7, 12, 16, 0});
    CHECK(heardInNote(arpeggio("1_per_step", {0, 12, 7, -5}), 5) == Pitches{0, 12, 7, -5, 0});
    CHECK(heardInNote(arpeggio("1_per_step", {0, -24, 24}), 4) == Pitches{0, -24, 24, 0});

    Settings gap = arpeggio("1_per_step", {0, 12, 3, -7});
    gap["arpeggio_2"] = "off";
    CHECK(heardInNote(gap, 5) == Pitches{0, 3, -7, 0, 3});
}

TEST_CASE("the note itself always comes first, whatever a sound says about it")
{
    for (const Setting& root : {Setting(5), Setting("off"), Setting(-24)}) {
        Settings settings = arpeggio("1_per_step", {0, 4, 7});
        settings["arpeggio_1"] = root;
        CHECK(heardInNote(settings, 4) == Pitches{0, 4, 7, 0});
    }
}

TEST_CASE("an arp note plays its own chord, whether Arp is on or off, and takes only the speed from its instrument")
{
    const Note chord = withChord(noteOf(typed), {0, 3, 10});
    Settings boxes = arpeggio("1_per_step", {0, 5, -7});
    CHECK(heardInNote(boxes, 5, 1, chord) == Pitches{0, 3, 10, 0, 3});
    boxes["arpeggio"] = "off";
    CHECK(heardInNote(boxes, 5, 1, chord) == Pitches{0, 3, 10, 0, 3});
    boxes["arpeggio_speed"] = "2_per_step";
    CHECK(heardInNote(boxes, 2, 2, chord) == Pitches{0, 3, 10, 0});
    CHECK(heardInNote({{"arpeggio_speed", "1_per_step"}}, 3, 1, withChord(noteOf(typed - 30), {30})) == Pitches(3, 0));

    // Also with nothing but the note left, it stays an arp note, and the boxes are nothing to it.
    CHECK(heardInNote(arpeggio("1_per_step", {0, 5, -7}), 3, 1, withChord(noteOf(typed), {})) == Pitches{0, 0, 0});
}

TEST_CASE("Speed is how many pitches there are in how many steps, counted from the start of the note")
{
    constexpr int turns = 7;
    constexpr double beside = 0.01; // In steps, as is the next one.
    constexpr double piece = 0.06;
    const Pitches pitches{0, 12, 5, -7, 9};
    for (const ControlChoice& speed : controlInfo(Control::arpeggioSpeed).choices) {
        if (speed.amount == 0)
            continue;
        CAPTURE(speed.id);
        Recorder recorder({sineWith(arpeggio(std::string(speed.id).c_str(), pitches))});
        recorder.start(noteOf(typed));
        recordSteps(recorder, turns / speed.amount);
        for (int turn = 0; turn < turns; ++turn) {
            CAPTURE(turn);
            const double from = turn / speed.amount + beside;
            const double to = (turn + 1) / speed.amount - beside;
            const int wanted = pitches[static_cast<std::size_t>(turn) % pitches.size()];
            CHECK(loudestOf(pitches, recorder, from, from + piece) == wanted);
            CHECK(loudestOf(pitches, recorder, to - piece, to) == wanted);
        }
    }
}

TEST_CASE("with Arp off, without a pitch or with nothing but the note itself, one hears exactly the plain note")
{
    const Settings plain{
        {"waveform", "saw"}, {"sub_level", 40.0}, {"lfo_amount", 30.0}, {"decay", 200.0}, {"sustain", 40.0}};
    const std::vector<float> sound = performed(plain);
    for (const char* speed : {"4_per_step", "all_at_once"}) {
        CAPTURE(speed);
        Settings off = arpeggio(speed, {0, -7, 12, 24, 5});
        off["arpeggio"] = "off";
        CHECK(performed(with(plain, off)) == sound);
        CHECK(performed(with(plain, arpeggio(speed, {}))) == sound);
        CHECK(performed(with(plain, arpeggio(speed, {0}))) == sound);
        CHECK(performed(with(plain, arpeggio(speed, {0, 5}))) != sound);
        for (const Pitches& pitches : {Pitches{}, Pitches{0}})
            CHECK(performed(with(plain, {{"arpeggio_speed", speed}}), withChord(noteOf(60), pitches),
                      withChord(noteOf(67, true), pitches)) == sound);
    }
}

TEST_CASE("All at once plays the pitches together as one voice, as loud as one note, and in place of a chord")
{
    const Pitches chord{0, 4, 7, 11, -12};
    Recorder recorder({sineWith(with(arpeggio("all_at_once", chord), {{"chord", "sus_4"}}))});
    recorder.start(noteOf(typed));
    recordSteps(recorder, 2);
    CHECK(recorder.activeVoices() == 1);
    CHECK(isTogether(chord, {5, 9, 12}, recorder, 0));
    CHECK(isTogether(chord, {5, 9, 12}, recorder, 1));
    Recorder own({sineWith({{"arpeggio_speed", "all_at_once"}})});
    own.start(withChord(noteOf(typed), {0, 3, 9}));
    recordSteps(own, 1);
    CHECK(isTogether({0, 3, 9}, {4, 7}, own, 0));
}

TEST_CASE("Speed can go to All at once and back in a note that sounds, and then the run begins with the first pitch")
{
    const Pitches chord{0, 3, 8};
    Recorder recorder({sineWith(arpeggio("1_per_step", chord))});
    recorder.start(noteOf(typed));
    recordSteps(recorder, 2);
    recorder.set(1, sineWith(arpeggio("all_at_once", chord)));
    recordSteps(recorder, 1);
    CHECK(isTogether(chord, {5, 12}, recorder, 2));
    recorder.set(1, sineWith(arpeggio("1_per_step", chord)));
    recordSteps(recorder, 2);
    const Pitches found = heard(recorder);
    CHECK(Pitches(found.begin(), found.begin() + 2) == Pitches{0, 3});
    CHECK(Pitches(found.end() - 2, found.end()) == Pitches{0, 3});
}

TEST_CASE("in a glide each pitch goes to the one in its place, and a note without a chord takes no part of it along")
{
    const Settings sound = sineWith({{"arpeggio_speed", "all_at_once"}, {"glide_time", 0.25}});
    Recorder recorder({sound});
    recorder.start(withChord(noteOf(typed), {0, 4, 7}));
    recordSteps(recorder, 1);
    recorder.start(withChord(noteOf(typed - 2, true), {0, 5}));
    recordSteps(recorder, 1);
    recorder.start(noteOf(typed - 1, true));
    recordSteps(recorder, 1);
    recorder.start(withChord(noteOf(typed - 5, true), {0, 3, 7, 10, 14}));
    recordSteps(recorder, 1);
    CHECK(isTogether({0, 4, 7}, {-2, 3}, recorder, 0));
    CHECK(isTogether({-2, 3}, {0, 4, 7, 5}, recorder, 1));
    CHECK(isTogether({-1}, {-2, 3, 4}, recorder, 2));
    CHECK(isTogether({-5, -2, 2, 5, 9}, {-1, 4}, recorder, 3));

    // Half of the way in the middle of a slow slide: from 0 to 0 and from 12 to 24, on a note that stays where it is.
    Recorder slow({with(sound, {{"glide_time", 2.0}})});
    slow.start(withChord(noteOf(typed - 12), {0, 12}));
    recordSteps(slow, 1);
    slow.start(withChord(noteOf(typed - 12, true), {0, 24}));
    recordSteps(slow, 2);
    const auto middle = slow.sound(1.98 * secondsInStep, 0.04 * secondsInStep);
    CHECK(levelAt(middle, hertzOf(Pitch{typed + 6})) > 2 * levelAt(middle, hertzOf(Pitch{typed})));
    CHECK(levelAt(middle, hertzOf(Pitch{typed + 6})) > 2 * levelAt(middle, hertzOf(Pitch{typed + 12})));
}

TEST_CASE("each new note begins with the first pitch, and a glide note takes the run along without starting it again")
{
    Recorder recorder({sineWith(with(arpeggio("1_per_step", {0, 4, 7, 12}), {{"glide_time", 0.25}}))});
    recorder.start(noteOf(typed));
    recordSteps(recorder, 2);
    recorder.start(noteOf(typed));
    recordSteps(recorder, 1);
    recorder.start(noteOf(typed - 5, true));
    recordSteps(recorder, 4);
    CHECK(heard(recorder) == Pitches{0, 4, 0, 4 - 5, 7 - 5, 12 - 5, 0 - 5});
}

TEST_CASE("keys that are added to a held note change its chord, and its first pitch does not start again")
{
    const auto chord = [](const Pitches& pitches) { return *withChord(noteOf(typed), pitches).arp; };
    Recorder recorder({sineWith({{"arpeggio_speed", "1_per_step"}})});
    recorder.start(noteOf(typed));
    recordSteps(recorder, 1);
    recorder.changeChord(chord({0, 4}));
    recordSteps(recorder, 2);
    recorder.changeChord(chord({-5, 0, 7}));
    recordSteps(recorder, 3);
    CHECK(heard(recorder) == Pitches{0, 0, 4, 7, -5, 0});
    CHECK(recorder.activeVoices() == 1);

    Recorder together({sineWith({{"arpeggio_speed", "all_at_once"}})});
    together.start(noteOf(typed));
    recordSteps(together, 1);
    together.changeChord(chord({-5, 0, 4}));
    recordSteps(together, 1);
    CHECK(isTogether({0}, {-5, 4}, together, 0));
    CHECK(isTogether({-5, 0, 4}, {}, together, 1));
}

TEST_CASE("a note that was let go keeps its chord, whatever keys come")
{
    const auto played = [](bool changes) {
        Recorder recorder({with(sineWith({}), {{"release", 500.0}})});
        recorder.start(noteOf(typed));
        recordSteps(recorder, 1);
        recorder.release();
        if (changes)
            recorder.changeChord(*withChord(noteOf(typed), {0, 4}).arp);
        recordSteps(recorder, 2);
        return recorder.left;
    };
    CHECK(played(true) == played(false));
}

TEST_CASE("the run ends when the note is let go, and only the pitch of that moment rings out")
{
    Recorder recorder({with(sineWith(arpeggio("1_per_step", {0, 4, 7, 12})), {{"release", 5000.0}})});
    recorder.start(noteOf(typed));
    recordSteps(recorder, 1.5);
    recorder.release();
    recordSteps(recorder, 4.5);
    CHECK(heard(recorder) == Pitches{0, 4, 4, 4, 4, 4});
}

TEST_CASE("switched on in a note that sounds, it begins with the first pitch, and a turned pitch is heard at once")
{
    Recorder recorder({sineWith({})});
    recorder.start(noteOf(typed));
    recordSteps(recorder, 1);
    const Settings running = sineWith(arpeggio("1_per_step", {0, 3, 7, 12}));
    recorder.set(1, running);
    recordSteps(recorder, 2);
    recorder.set(1, with(running, {{"arpeggio_3", -2.0}}));
    recordSteps(recorder, 1);
    recorder.set(1, with(running, {{"arpeggio", "off"}}));
    recordSteps(recorder, 2);
    recorder.set(1, running);
    recordSteps(recorder, 2);
    CHECK(heard(recorder) == Pitches{0, 0, 3, -2, 0, 0, 0, 3});
}

TEST_CASE("all oscillators and their subs run together")
{
    Recorder recorder({sineWith(with(arpeggio("1_per_step", {0, 5, -3}), {{"sub_level", 60.0}}))});
    recorder.setOscillator(3, Settings{{"waveform", "sine"}, {"tune", 7.0}, {"sub_level", 60.0}, {"sub_octave", 2.0}});
    recorder.start(noteOf(typed));
    recordSteps(recorder, 3);
    for (int step = 0; step < 3; ++step) {
        CAPTURE(step);
        const auto sound = recorder.sound((step + 0.2) * secondsInStep, 0.7 * secondsInStep);
        const int now = std::array{0, 5, -3}[static_cast<std::size_t>(step)];
        for (const int part : {0, -12, 7, 7 - 24})
            CHECK(levelAt(sound, hertzOf(Pitch{typed}) * std::exp2((part + now) / 12.0)) > 0.1);
    }
}

TEST_CASE("with All at once each sub plays below the first pitch only")
{
    Recorder recorder({sineWith(with(arpeggio("all_at_once", {0, 5, 9}), {{"sub_level", 60.0}}))});
    recorder.start(noteOf(typed));
    recordSteps(recorder, 1);
    const std::vector<double> subs = loudnessOf({0 - 12, 5 - 12, 9 - 12}, recorder, 0);
    CHECK(subs[0] > 0.3);
    CHECK(subs[1] < 0.02);
    CHECK(subs[2] < 0.02);
}

TEST_CASE("one pitch of a chord alone sounds as if the note had been typed there, with every wave and with its sub")
{
    for (const ControlChoice& wave : controlInfo(Control::waveform).choices) {
        CAPTURE(wave.id);
        const Settings plain{{"waveform", std::string(wave.id).c_str()}, {"sub_level", 50.0}, {"width", 30.0}};
        const auto played = [&](const Note& note) {
            Recorder recorder({plain});
            recorder.start(note);
            recorder.recordSeconds(0.4);
            return recorder.left;
        };
        CHECK(largestGap(played(withChord(noteOf(48), {12})), played(noteOf(60))) < 0.0001);
    }
}

TEST_CASE("an old sound with Roll still plays the notes of its chord in turn, with every chord and speed")
{
    const auto& chords = controlInfo(Control::chord).choices;
    for (std::size_t chord = 1; chord < chords.size(); ++chord)
        for (const ControlChoice& speed : controlInfo(Control::roll).choices) {
            if (speed.amount == 0)
                continue;
            CAPTURE(chords[chord].id);
            CAPTURE(speed.id);
            const Instrument old{.name = "Old", .controls = {{"waveform", "sine"}, {"release", 10.0},
                {"chord", std::string(chords[chord].id)}, {"roll", std::string(speed.id)}}};
            Settings settings;
            for (const auto& [id, value] : withArpeggiatorForRoll(old).controls)
                settings[id].value = value;
            Recorder recorder({settings});
            recorder.start(noteOf(typed));
            recordSteps(recorder, 2);

            const auto notes = chordNotes(static_cast<Chord>(chord));
            Pitches expected;
            for (std::size_t index = 0; index < static_cast<std::size_t>(2 * speed.amount); ++index)
                expected.push_back(notes[index % notes.size()]);
            CHECK(heard(recorder, static_cast<int>(speed.amount)) == expected);
        }
}

TEST_CASE("All at once changes nothing in how loud a note is and when it ends, and no speed does for one pitch alone")
{
    const auto loudnessWith = [](const char* isOn, const char* speed) {
        const Instrument sound{.name = "Test", .controls = {{"attack", 30.0}, {"decay", 200.0}, {"sustain", 40.0},
            {"release", 300.0}, {"length_ms", 700.0}, {"arpeggio", std::string(isOn)}, {"arpeggio_2", 7.0},
            {"arpeggio_speed", std::string(speed)}}};
        return NoteLoudness(InstrumentSound(sound), 125);
    };
    const NoteLoudness plain = loudnessWith("off", "4_per_step");
    for (const char* speed : {"8_per_step", "all_at_once"}) {
        const NoteLoudness running = loudnessWith("on", speed);
        CHECK(running.letGoTime() == plain.letGoTime());
        for (int ms = 0; ms < 1500; ms += 10)
            CHECK(running.at(ms) == plain.at(ms));
    }
    Recorder recorder({with(sineWith(arpeggio("all_at_once", {0, 7})), {{"length_ms", 300.0}})});
    recorder.start(noteOf(typed));
    recorder.recordSeconds(0.29);
    CHECK_FALSE(recorder.isSilent());
    recorder.recordSeconds(0.05);
    CHECK(recorder.isSilent());
}

TEST_CASE("the arpeggiator allocates and frees no memory, also while its controls are turned")
{
    Recorder recorder({arpeggio("8_per_step", {0, 4, 7, 12, 16})});
    recorder.left.reserve(200000);
    recorder.right.reserve(200000);
    recorder.start(noteOf(60));
    const Note next = withChord(noteOf(62, true), {0, 3, 7, 10, 14});
    for (const char* speed : {"8_per_step", "all_at_once", "4_per_step"})
        for (const Pitches& pitches : std::vector<Pitches>{{0, 4, 7, 12, 16}, {0, -24, 24}, {}}) {
            recorder.set(1, arpeggio(speed, pitches));
            const std::size_t allocated = allocationsOnThisThread();
            const std::size_t freed = releasesOnThisThread();
            recorder.record(3000);
            recorder.start(next);
            recorder.record(3000);
            recorder.changeChord(*next.arp);
            recorder.record(3000);
            CHECK(allocationsOnThisThread() == allocated);
            CHECK(releasesOnThisThread() == freed);
        }
}
