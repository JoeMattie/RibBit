#include "synth/voices/tests/Measure.h"
#include "synth/voices/tests/Reference.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <functional>
#include <map>
#include <ostream>
#include <utility>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::measure;

namespace {

/// Plays the same thing on the real voice and on the reference, and compares both sides.
class Comparison {
public:
    Comparison(const Values& settings, const Note& note)
        : recorder({settings.settings()}), reference(settings, note, 0)
    {
        recorder.start(note);
    }

    void set(const Values& settings)
    {
        recorder.set(1, settings.settings());
        reference.set(settings);
    }

    void glideTo(Note note)
    {
        note.glide = true;
        recorder.start(note);
        reference.glideTo(note);
    }

    void release()
    {
        recorder.release();
        reference.release();
    }

    void multiplyStep(double factor) { recorder.framesPerStep *= factor; }

    void play(int frames)
    {
        const auto before = static_cast<std::size_t>(recorder.length());
        recorder.record(frames);
        for (std::size_t index = before; index < recorder.left.size(); ++index) {
            const auto [left, right] = reference.next(recorder.framesPerStep);
            worst = std::max({worst, std::abs(left - static_cast<double>(recorder.left[index])),
                std::abs(right - static_cast<double>(recorder.right[index]))});
        }
    }

    double worstError() const { return worst; }

private:
    Recorder recorder;
    Reference reference;
    double worst = 0;
};

Note noteOf(int pitch, int velocity = 127)
{
    return {.pitch = Pitch{pitch}, .velocity = Velocity{velocity}};
}

Note arpNote(Note note, const std::vector<int>& pitches)
{
    note.arp.emplace();
    for (std::size_t place = 0; place < pitches.size(); ++place)
        note.arp->set(place, pitches[place]);
    return note;
}

struct Change {
    Control control;
    double from;
    double to;
    std::map<Control, double> with = {}; ///< Other settings, without which it would not be heard.
};

constexpr double pulse = static_cast<double>(Waveform::pulse);
constexpr int wavesWithWidth = static_cast<int>(Waveform::hiss); ///< They come first.

/// The place of a speed in its list.
double speedOf(std::string_view id)
{
    return *valueFrom(controlInfo(Control::arpeggioSpeed), std::string(id));
}

/// Three pitches, 8 of them in a step. And the same three at once. The Release is so short that the reference needs no
/// limit of voices.
const std::map<Control, double> quickArpeggio{
    {Control::arpeggio, 1}, {Control::arpeggio2, 4}, {Control::arpeggio3, 7},
    {Control::arpeggioSpeed, speedOf("8_per_step")}, {Control::release, 20}};
const std::map<Control, double> allAtOnce{
    {Control::arpeggio, 1}, {Control::arpeggio2, 4}, {Control::arpeggio3, 7},
    {Control::arpeggioSpeed, speedOf("all_at_once")}, {Control::release, 20}};

/// Every control must be here, in the order of the Control list.
const std::array<Change, controlCount> changes{{
    {Control::waveform, 0, 3},
    {Control::soundVolume, 1.6, 0.3},
    {Control::glideTime, 0.25, 4},
    {Control::arpeggio, 0, 1,
        {{Control::arpeggio2, 5}, {Control::arpeggio3, 9}, {Control::arpeggioSpeed, speedOf("8_per_step")},
            {Control::release, 20}}},
    {Control::arpeggio1, 0, 3, quickArpeggio}, // Only a number in files.
    {Control::arpeggio2, 4, -25, quickArpeggio}, // Off.
    {Control::arpeggio3, 7, 2, quickArpeggio},
    {Control::arpeggio4, -25, 5, quickArpeggio},
    {Control::arpeggio5, 11, 12, quickArpeggio},
    {Control::arpeggioSpeed, speedOf("4_per_3_steps"), speedOf("8_per_step"), quickArpeggio},
    {Control::tune, -3, 9},
    {Control::fineTune, -70, 90, {{Control::tune, 2}, {Control::sweepToPitch, 5}, {Control::lfoAmount, 30}}},
    {Control::subLevel, 10, 90},
    {Control::subOctave, 1, 2, {{Control::subLevel, 80}}},
    {Control::width, 25, 37, {{Control::waveform, pulse}}},
    {Control::waveStart, 0, 40}, // From the next note.
    {Control::filterType, 0, 2, {{Control::cutoff, 500}}},
    {Control::cutoff, 200, 4000},
    {Control::resonance, 5, 95, {{Control::cutoff, 400}}},
    {Control::sweepToPitch, -12, 12},
    {Control::sweepToCutoff, -1, 3, {{Control::cutoff, 300}}},
    {Control::sweepTime, 40, 400, {{Control::sweepToPitch, 7}, {Control::sweepToCutoff, 2}, {Control::cutoff, 500}}},
    {Control::attack, 100, 5},
    {Control::decay, 200, 20},
    {Control::sustain, 90, 20},
    {Control::release, 200, 20},
    {Control::lengthSync, 0, 1, {{Control::lengthMs, 30}, {Control::lengthSteps, 2}}}, // 0.3 steps are 37.5 ms.
    {Control::lengthMs, 30, 10500}, // Off.
    {Control::lengthSteps, 2, 27, {{Control::lengthSync, 1}}}, // 27 is Off.
    {Control::chord, 0, 9}, // From the next note.
    {Control::lfoShape, 0, 2, {{Control::lfoTarget, 2}, {Control::lfoAmount, 60}}},
    {Control::lfoSync, 0, 1, {{Control::lfoTarget, 2}, {Control::lfoAmount, 60}}},
    {Control::lfoHz, 3, 18, {{Control::lfoTarget, 3}, {Control::lfoAmount, -70}}},
    {Control::lfoSteps, 1, 11, {{Control::lfoSync, 1}, {Control::lfoTarget, 1}, {Control::lfoAmount, 50}, {Control::cutoff, 600}}},
    {Control::lfoTarget, 0, 3, {{Control::lfoAmount, 45}, {Control::lfoHz, 12}}},
    {Control::lfoAmount, -40, 60, {{Control::lfoShape, 1}, {Control::lfoHz, 15}}},
    {Control::roll, 0, 6}, // Only a word in old files.
    {Control::volume, 0.4, 1.8},
    {Control::pan, -70, 90},
}};

bool movesPitch(Control control)
{
    return control == Control::tune || control == Control::fineTune || control == Control::sweepToPitch
        || control == Control::lfoAmount;
}

constexpr int glideAt = 1200;
constexpr int releaseAt = 3000;

struct Notes {
    Note first = noteOf(60);
    Note second = noteOf(84, 90);
};

/// A note that glides and is let go, with one setting changed on the way. The tempo changes a little later.
double worstErrorOf(
    const Change& change, double from, double to, int changeAt, int framesUntilTempo, const Notes& notes = {})
{
    Values settings;
    for (const auto& [control, value] : std::map<Control, double>{{Control::waveform, 0}, {Control::decay, 80},
             {Control::sustain, 60}, {Control::release, 60}, {Control::glideTime, 0.5}})
        settings[control] = value;
    for (const auto& [control, value] : change.with)
        settings[control] = value;
    settings[change.control] = from;

    // The table of a wave that is rich in harmonics changes on the way, so with one the pitch stays.
    const bool isRich = settings[Control::waveform] != 0 || settings[Control::subLevel] > 0;
    const bool staysOnPitch = isRich || change.control == Control::waveform;
    Comparison comparison(settings, notes.first);
    settings[change.control] = to;

    const int tempoAt = changeAt + framesUntilTempo;
    std::map<int, std::vector<std::function<void()>>> events;
    // First the glide. It slides from the pitches that were heard before, also when one changes on the same sample.
    if (!staysOnPitch)
        events[glideAt].push_back([&] { comparison.glideTo(notes.second); });
    // The same with a run that ends, because its last pitch stays where it was.
    events[releaseAt].push_back([&] { comparison.release(); });
    events[changeAt].push_back([&] { comparison.set(settings); });
    events[tempoAt].push_back([&] { comparison.multiplyStep(2.5); });
    events[changeAt + 1500];

    int now = 0;
    for (const auto& [moment, actions] : events) {
        comparison.play(moment - now);
        now = moment;
        for (const auto& act : actions)
            act();
    }
    return comparison.worstError();
}

} // namespace

TEST_CASE("one width fades into the next in 10 ms, and what comes in the meantime waits for the end of that")
{
    for (int wave = 0; wave < wavesWithWidth; ++wave)
        for (const int between : {1, 16, 100, 440, 441, 442, 700}) {
            CAPTURE(wave);
            CAPTURE(between);
            Values settings;
            settings[Control::waveform] = wave;
            settings[Control::width] = 50;
            Comparison comparison(settings, noteOf(60));
            comparison.play(1003);
            for (const double width : {25.0, 30.0, 12.5, 12.5, 5.0, 44.0}) {
                settings[Control::width] = width;
                comparison.set(settings);
                comparison.play(between);
            }
            comparison.play(2000);
            CHECK(comparison.worstError() < largestGapOfOneMove);
        }
}

TEST_CASE("Width is heard at once when a wave comes in, and does not change while that wave goes out")
{
    for (int wave = 1; wave < wavesWithWidth; ++wave)
        for (const int between : {30, 200, 400, 900}) {
            CAPTURE(wave);
            CAPTURE(between);
            Values settings;
            settings[Control::waveform] = 0;
            settings[Control::width] = 20;
            Comparison comparison(settings, noteOf(60));
            comparison.play(1003);
            for (const auto& [next, width] :
                {std::pair(wave, 30.0), std::pair(0, 7.0), std::pair(wave, 12.5), std::pair(wave, 40.0)}) {
                settings[Control::waveform] = next;
                settings[Control::width] = width;
                comparison.set(settings);
                comparison.play(between);
            }
            comparison.play(2000);
            CHECK(comparison.worstError() < largestGapOfOneMove);
        }
}

TEST_CASE("every setting takes hold on its exact sample, also when the tempo changes")
{
    for (std::size_t index = 0; index < changes.size(); ++index) {
        const Change& change = changes[index];
        REQUIRE(change.control == static_cast<Control>(index));
        CAPTURE(controlInfo(change.control).id);
        const double limit = isOfArpeggiator(change.control) ? largestGapWhileArpeggioRuns
            : movesPitch(change.control)                     ? largestGapWhilePitchMoves
                                                             : largestGapOfOneMove;
        // While the note begins, when the glide begins, on its way, when the note is let go, and as it fades.
        for (const int moment : {20, glideAt, glideAt + 257, releaseAt, releaseAt + 300})
            for (const int offset : {0, 1, 7, 15})
                for (const int framesUntilTempo : {0, 5}) {
                    CAPTURE(moment + offset);
                    CAPTURE(framesUntilTempo);
                    CHECK(worstErrorOf(change, change.from, change.to, moment + offset, framesUntilTempo) < limit);
                    CHECK(worstErrorOf(change, change.to, change.from, moment + offset, framesUntilTempo) < limit);
                }
    }
}

TEST_CASE("pitches that sound at once and the chord of an arp note take hold on their exact sample, in a glide as well")
{
    std::map<Control, double> withChord = allAtOnce;
    withChord[Control::chord] = static_cast<double>(Chord::minor7);
    const std::vector<Change> between{{Control::arpeggio, 0, 1, allAtOnce},
        {Control::arpeggioSpeed, speedOf("all_at_once"), speedOf("8_per_step"), allAtOnce},
        {Control::arpeggioSpeed, speedOf("all_at_once"), speedOf("4_per_step"), withChord},
        {Control::arpeggio2, 4, -25, allAtOnce}, {Control::arpeggio5, -25, 12, allAtOnce}};
    const Note low = noteOf(60);
    const Note high = noteOf(79, 90);
    const std::vector<Notes> performances{{low, high}, {arpNote(low, {0, 7}), arpNote(high, {3, 8, -12, 5, 1})},
        {arpNote(low, {0, 4, 9}), high}, {low, arpNote(high, {-5, 2})}, {arpNote(low, {}), arpNote(high, {0, 7})}};
    for (std::size_t index = 0; index < between.size(); ++index)
        for (std::size_t kind = 0; kind < performances.size(); ++kind)
            for (const int moment : {20, glideAt - 100, glideAt + 7, glideAt + 260, releaseAt + 1}) {
                const Change& change = between[index];
                CAPTURE(index);
                CAPTURE(kind);
                CAPTURE(moment);
                const Notes& notes = performances[kind];
                // Each pitch that jumps adds its gap. With ticks of one sample there would be none at all. A setting
                // that takes hold one sample too late gives up to 0.047 while the note is held. In a glide, a chord that
                // turns into five other pitches gives nearly as much without any mistake.
                const bool isChordInGlide = change.with == withChord && moment > glideAt;
                const double limit = moment < releaseAt && !isChordInGlide ? 0.025 : 0.045;
                CHECK(worstErrorOf(change, change.from, change.to, moment, 5, notes) < limit);
                CHECK(worstErrorOf(change, change.to, change.from, moment, 5, notes) < limit);
            }
}

TEST_CASE("in a run, the envelope and the Length count from the next pitch on, and everything else at once")
{
    for (const Change& change : changes) {
        if (isOfArpeggiator(change.control))
            continue;
        CAPTURE(controlInfo(change.control).id);
        Change inRun = change;
        inRun.with.insert(quickArpeggio.begin(), quickArpeggio.end());
        if (change.control == Control::release)
            inRun.from = 25; // As short as the others in a run.
        // In the first pitch, just before and just after the second one, in the glide, and in the last one as it fades.
        for (const int moment : {21, 688, 690, glideAt + 257, releaseAt + 100}) {
            CAPTURE(moment);
            CHECK(worstErrorOf(inRun, inRun.from, inRun.to, moment, 5) < largestGapWhileArpeggioRuns);
            CHECK(worstErrorOf(inRun, inRun.to, inRun.from, moment, 5) < largestGapWhileArpeggioRuns);
        }
    }
}
