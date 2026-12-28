// When the pitches of an arpeggio take turns, each begins like a note of its own and rings out like one. All at once is
// a matter for ArpeggioTest.cpp, because nothing begins again there.

#include "synth/voices/TrackVoices.h"
#include "synth/voices/tests/Measure.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <span>
#include <string>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::measure;

namespace {

struct Speed {
    const char* id;
    double pitchesPerStep;
};
constexpr Speed slow{"1_per_2_steps", 0.5};
constexpr Speed fastest{"8_per_step", 8};

constexpr int root = 84;
constexpr std::array chord{0, 12, 24}; ///< So far apart that a few ms are enough to tell them from each other.

Settings with(Settings settings, const Settings& more)
{
    for (const auto& [id, value] : more)
        settings[id] = value;
    return settings;
}

Settings inTurns(const Settings& sound, const Speed& speed)
{
    return with(sound,
        {{"arpeggio", "on"}, {"arpeggio_2", chord[1]}, {"arpeggio_3", chord[2]}, {"arpeggio_speed", speed.id}});
}

Note noteOf(int pitch, bool glide = false)
{
    return {.pitch = Pitch{pitch}, .glide = glide};
}

Note withChord(Note note)
{
    note.arp.emplace();
    for (std::size_t place = 0; place < chord.size(); ++place)
        note.arp->set(place, chord[place]);
    return note;
}

int pitchOf(int turn)
{
    return chord[static_cast<std::size_t>(turn) % chord.size()];
}

int startOf(int turn, const Speed& speed)
{
    return static_cast<int>(std::ceil(turn * stepFrames / speed.pitchesPerStep));
}

/// The loudest sample between two moments, in ms from the start of a pitch.
double peakIn(const Recorder& recorder, int turn, const Speed& speed, double fromMs, double toMs)
{
    const auto from = static_cast<std::size_t>(startOf(turn, speed) + framesIn(fromMs / 1000));
    return peakOf(std::span(recorder.left).subspan(from, static_cast<std::size_t>(framesIn((toMs - fromMs) / 1000))));
}

double msOfPitch(const Speed& speed)
{
    return 1000 * stepFrames / speed.pitchesPerStep / sampleRate;
}

double largestGap(const std::vector<float>& one, const std::vector<float>& other)
{
    REQUIRE(one.size() == other.size());
    double largest = 0;
    for (std::size_t index = 0; index < one.size(); ++index)
        largest = std::max(largest, std::abs(static_cast<double>(one[index]) - static_cast<double>(other[index])));
    return largest;
}

/// With everything that starts again at a new note.
const Settings busy{{"waveform", "saw"}, {"sub_level", 40.0}, {"cutoff", 2500.0}, {"resonance", 30.0},
    {"sweep_to_pitch", -5.0}, {"sweep_to_cutoff", 2.0}, {"sweep_time", 60.0}, {"lfo_target", "pan"},
    {"lfo_amount", 50.0}, {"lfo_hz", 7.0}, {"volume", 0.3}};

} // namespace

TEST_CASE("a run sounds as if each of its pitches had been typed as a note, until the last one has died away")
{
    const Settings other{
        {"waveform", "triangle"}, {"tune", 7.0}, {"decay", 120.0}, {"sustain", 20.0}, {"release", 400.0}};
    for (const Speed& speed : {slow, fastest})
        for (const Settings& envelope : std::vector<Settings>{{{"decay", 40.0}, {"sustain", 0.0}},
                 {{"length_ms", 10.0}, {"release", 20.0}}, {{"release", 3000.0}},
                 {{"attack", 30.0}, {"decay", 100.0}, {"sustain", 50.0}, {"release", 200.0}}}) {
            CAPTURE(speed.id);
            CAPTURE(envelope.begin()->first);
            Recorder run({inTurns(with(busy, envelope), speed)});
            Recorder typed({with(busy, envelope)});
            run.setOscillator(3, other);
            typed.setOscillator(3, other);
            constexpr int turns = 11;
            run.start(noteOf(root - 24));
            run.record(startOf(turns, speed));
            for (int turn = 0; turn < turns; ++turn) {
                typed.start(noteOf(root - 24 + pitchOf(turn)));
                typed.record(startOf(turn + 1, speed) - startOf(turn, speed));
            }
            for (Recorder* recorder : {&run, &typed}) {
                recorder->release();
                recorder->recordSeconds(0.3);
            }
            CHECK(largestGap(run.left, typed.left) < 0.0001);
            CHECK(largestGap(run.right, typed.right) < 0.0001);
        }
}

TEST_CASE("a short Decay is heard in each pitch and does not end the run")
{
    for (const Speed& speed : {slow, fastest}) {
        CAPTURE(speed.id);
        Recorder recorder({inTurns({{"waveform", "sine"}, {"decay", 10.0}, {"sustain", 0.0}}, speed)});
        recorder.start(noteOf(root));
        recorder.record(startOf(9, speed));
        for (int turn = 0; turn < 9; ++turn) {
            CAPTURE(turn);
            CHECK(peakIn(recorder, turn, speed, 0, 3) > 0.4);
            CHECK(peakIn(recorder, turn, speed, msOfPitch(speed) - 1.1, msOfPitch(speed) - 0.1) < 0.001);
        }
        CHECK_FALSE(recorder.isSilent());
        recorder.release();
        recorder.recordSeconds(0.02);
        CHECK(recorder.isSilent());
    }
}

TEST_CASE("a Length counts from the start of each pitch, and leaves a gap when it is over before the next one")
{
    for (const Speed& speed : {slow, fastest}) {
        CAPTURE(speed.id);
        Recorder recorder({inTurns({{"waveform", "sine"}, {"length_ms", 10.0}, {"release", 10.0}}, speed)});
        recorder.start(noteOf(root));
        recorder.record(startOf(9, speed));
        for (int turn = 0; turn < 9; ++turn) {
            CAPTURE(turn);
            CHECK(peakIn(recorder, turn, speed, 5, 9) > 0.65);
            CHECK(peakIn(recorder, turn, speed, msOfPitch(speed) - 0.6, msOfPitch(speed) - 0.1) < 0.05);
        }
    }

    // In a gap nothing sounds, and still it is not over.
    Recorder recorder({inTurns({{"waveform", "sine"}, {"length_ms", 10.0}, {"release", 10.0}}, slow)});
    recorder.start(noteOf(root));
    recorder.recordSeconds(0.1);
    CHECK(recorder.activeVoices() == 0);
    CHECK_FALSE(recorder.isSilent());
    recorder.release();
    CHECK(recorder.isSilent());
    recorder.recordSeconds(0.5);
    CHECK(peakOf(recorder.sound(0.1)) == 0);
}

TEST_CASE("a long Release rings out under the pitches that come after it, and there are never too many voices")
{
    for (const Speed& speed : {slow, fastest}) {
        CAPTURE(speed.id);
        Recorder recorder({inTurns({{"waveform", "sine"}, {"release", 3000.0}}, speed)});
        recorder.start(noteOf(root));
        int most = 0;
        while (recorder.length() < startOf(40, speed)) {
            recorder.record(50);
            most = std::max(most, recorder.activeVoices());
        }
        CHECK(most == 5); // One of them is on its way out.
        for (const int turn : {2, 7, 30}) {
            CAPTURE(turn);
            const double from = startOf(turn, speed) / sampleRate + 0.001;
            const auto sound = recorder.sound(from, msOfPitch(speed) / 1000 - 0.001);
            for (int before = 0; before < 3; ++before)
                CHECK(levelAt(sound, hertzOf(Pitch{root + pitchOf(turn - before)})) > 0.2);
        }
    }
}

TEST_CASE("a stop and another note end the run at once, and only what sounds then rings out")
{
    for (const Speed& speed : {slow, fastest})
        for (const bool hasNextNote : {false, true}) {
            CAPTURE(speed.id);
            CAPTURE(hasNextNote);
            const Settings sound{{"waveform", "sine"}, {"release", 60.0}};
            const Settings silent{{"waveform", "sine"}, {"volume", 0.0}};
            const auto end = [&](Recorder& recorder) {
                if (hasNextNote)
                    recorder.start({.pitch = Pitch{root}, .instrument = InstrumentNumber{2}});
                else
                    recorder.release();
                recorder.recordSeconds(1.5);
            };
            const int length = startOf(4, speed) + 200;
            Recorder run({inTurns(sound, speed), silent});
            run.start(noteOf(root));
            run.record(length);
            end(run);

            Recorder typed({sound, silent});
            for (int turn = 0; turn < 5; ++turn) {
                typed.start(noteOf(root + pitchOf(turn)));
                typed.record(std::min(length, startOf(turn + 1, speed)) - startOf(turn, speed));
            }
            end(typed);
            CHECK(largestGap(run.left, typed.left) < 0.0001);
        }
}

TEST_CASE("a glide note takes a run along in a gap too, but starts like any note when it has no run to go on with")
{
    const Settings sound{{"waveform", "sine"}, {"length_ms", 20.0}, {"release", 10.0}, {"glide_time", 0.25}};
    const auto loudestAt = [](const Recorder& recorder, int step) {
        const auto part = recorder.sound(step * stepFrames / sampleRate + 0.003, 0.015);
        return std::ranges::max({root, root + 7, root + 12, root + 19, root + 24, root + 31}, {},
            [&](int pitch) { return levelAt(part, hertzOf(Pitch{pitch})); });
    };
    Recorder run({inTurns(sound, slow)});
    run.start(noteOf(root));
    run.record(framesIn(0.3)); // In the gap after the second pitch.
    run.start(noteOf(root + 7, true));
    run.record(startOf(4, slow) - run.length());
    CHECK(loudestAt(run, 2) == root + 12);
    CHECK(loudestAt(run, 4) == root + 7 + 24);
    CHECK(loudestAt(run, 6) == root + 7);

    Recorder plain({with(sound, {{"arpeggio_speed", slow.id}})});
    plain.start(withChord(noteOf(root)));
    plain.record(framesIn(0.125));
    CHECK(plain.activeVoices() == 0);
    plain.start(noteOf(root + 7, true));
    plain.recordSeconds(0.5);
    CHECK(loudestAt(plain, 1) == root + 7);
    CHECK(peakOf(plain.sound(0.2)) == 0);

    Recorder begins({with(sound, {{"arpeggio_speed", slow.id}})});
    begins.start(noteOf(root));
    begins.record(framesIn(0.125));
    begins.start(withChord(noteOf(root + 7, true)));
    begins.recordSeconds(0.5);
    CHECK(loudestAt(begins, 1) == root + 7);
    CHECK(loudestAt(begins, 3) == root + 7 + 12);
}

TEST_CASE("a glide note on the sample of a new pitch moves that one, and not the one before it")
{
    Recorder recorder({inTurns({{"waveform", "sine"}, {"release", 3000.0}, {"glide_time", 0.25}}, slow)});
    recorder.start(noteOf(root));
    recorder.record(startOf(1, slow));
    recorder.start(noteOf(root + 5, true));
    recorder.recordSeconds(0.2);
    const auto sound = recorder.sound(startOf(1, slow) / sampleRate + 0.05, 0.15);
    CHECK(levelAt(sound, hertzOf(Pitch{root})) > 0.3);
    CHECK(levelAt(sound, hertzOf(Pitch{root + 5})) < 0.02);
    CHECK(levelAt(sound, hertzOf(Pitch{root + 5 + 12})) > 0.65);
}

TEST_CASE("keys that come to one whose sound has died away start the run at once")
{
    const Settings pluck{{"waveform", "sine"}, {"decay", 10.0}, {"sustain", 0.0}, {"arpeggio_speed", slow.id}};
    Recorder recorder({pluck});
    recorder.start(noteOf(root));
    recorder.recordSeconds(0.1);
    CHECK(recorder.isSilent());
    recorder.changeChord(*withChord(noteOf(root)).arp);
    recorder.recordSeconds(0.6);
    CHECK(peakOf(recorder.sound(0.1, 0.004)) > 0.4);
    CHECK(peakOf(recorder.sound(0.2, 0.14)) < 0.001);
    CHECK(peakOf(recorder.sound(0.35, 0.004)) > 0.4);
}

TEST_CASE("each pitch of a noise is another piece of it, and the same every time")
{
    const auto played = [] {
        Recorder recorder({inTurns({{"waveform", "hiss"}, {"release", 10.0}}, slow)});
        recorder.start(noteOf(root));
        recorder.record(startOf(3, slow));
        return recorder.left;
    };
    const std::vector<float> noise = played();
    CHECK(noise == played());
    const auto pitch = [&](int turn) {
        const auto from = noise.begin() + startOf(turn, slow) + 1000;
        return std::vector<float>(from, from + 2000);
    };
    CHECK(pitch(0) != pitch(1));
    CHECK(pitch(1) != pitch(2));
}

TEST_CASE("a run is the same with blocks of any length, also with a glide and other tempos on the way")
{
    const auto played = [](int longest) {
        Recorder recorder({with(inTurns(busy, {"5_per_step", 5}), {{"length_ms", 15.0}, {"release", 90.0}})});
        const auto record = [&](int frames) {
            for (; frames > 0; frames -= longest)
                recorder.record(std::min(frames, longest));
        };
        recorder.start(noteOf(root - 24));
        record(9001);
        recorder.start(noteOf(root - 19, true));
        record(803);
        recorder.framesPerStep *= 0.83;
        record(7000);
        recorder.release();
        record(5000);
        return recorder.left;
    };
    const std::vector<float> whole = played(100000);
    for (const int longest : {1, 7, 64, 441})
        CHECK(played(longest) == whole);
}

TEST_CASE("a run that is held while another song opens goes on beside it as it was, until it is let go")
{
    const auto soundWith = [](const Settings& settings) {
        Instrument instrument{.name = "Run", .controls = {}};
        for (const auto& [id, setting] : settings)
            instrument.controls[id] = setting.value;
        return InstrumentSound(instrument);
    };
    const std::array ours{soundWith(inTurns({{"waveform", "sine"}, {"release", 100.0}}, slow))};
    const std::array theirs{soundWith({{"waveform", "saw"}})};
    TrackVoices stays, leaves;
    for (TrackVoices* track : {&stays, &leaves}) {
        track->prepare(sampleRate, 0);
        track->start({noteOf(root), stepFrames}, ours);
    }
    const auto add = [](auto play) {
        std::vector<float> left(20000), right(left.size());
        play(StereoBlock{left, right});
        return left;
    };
    const auto addStaying = [&] { return add([&](StereoBlock out) { stays.addTo(out, ours, stepFrames); }); };
    CHECK(add([&](StereoBlock out) { leaves.addTo(out, ours, stepFrames); }) == addStaying());

    leaves.leaveSong(0.5f);
    for (int part = 0; part < 3; ++part) {
        std::vector<float> wanted = addStaying();
        for (float& sample : wanted)
            sample *= 0.5f;
        CHECK(peakOf(add([&](StereoBlock out) { leaves.addTo(out, theirs, 700); })) == 0);
        CHECK(largestGap(add([&](StereoBlock out) { leaves.addEarlierSongTo(out); }), wanted) < 0.00001);
        CHECK_FALSE(leaves.isSilent());
    }
    leaves.release();
    add([&](StereoBlock out) { leaves.addEarlierSongTo(out); });
    CHECK(leaves.isSilent());
}
