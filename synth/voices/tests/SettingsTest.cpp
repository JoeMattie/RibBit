#include "synth/instruments/WaveTable.h"
#include "synth/voices/tests/Measure.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <set>
#include <string>

using namespace iconsequence;
using namespace iconsequence::measure;

namespace {

/// Every setting, in the order of the Control list. Choices are counted from 0.
using Values = std::array<double, controlCount>;

double& in(Values& values, Control control)
{
    return values[static_cast<std::size_t>(control)];
}

Settings settingsOf(const Values& values)
{
    Settings settings;
    for (const ControlInfo& info : controlTable()) {
        const ControlValue stored = toStore(info, values[static_cast<std::size_t>(info.control)]);
        if (const auto* choice = std::get_if<std::string>(&stored))
            settings[std::string(info.id)] = Setting(choice->c_str());
        else
            settings[std::string(info.id)] = Setting(std::get<double>(stored));
    }
    return settings;
}

/// Works out one note sample by sample, as the design describes it. It knows no ticks, so whatever takes
/// hold on another sample in the voice shows.
class Reference {
public:
    Reference(const Values& settings, int pitch)
        : wanted(settings), played(settings), hertzFrom(hertzOf(Pitch{pitch})), hertzTo(hertzFrom)
    {
    }

    void set(const Values& settings) { wanted = settings; }
    void release() { released = true; }

    void glideTo(int pitch, int velocity)
    {
        hertzFrom = hertz();
        velocityFrom = std::lerp(velocityFrom, velocityTo, slid);
        hertzTo = hertzOf(Pitch{pitch});
        velocityTo = velocity / 127.0;
        slid = 0;
    }

    struct Sample {
        double left;
        double right;
    };

    Sample next(double framesPerStep)
    {
        moveSettings();
        slid = std::min(1.0, slid + 1 / (in(played, Control::glideTime) * framesPerStep));
        cycles += hertz() / sampleRate;
        const double gain = std::lerp(velocityFrom, velocityTo, slid) * in(played, Control::volume) * nextLevel() * nextWave();
        const double angle = (in(played, Control::pan) / 100 + 1) * std::numbers::pi / 4;
        return {std::numbers::sqrt2 * gain * std::cos(angle), std::numbers::sqrt2 * gain * std::sin(angle)};
    }

private:
    static constexpr double framesPerMs = sampleRate / 1000;

    double hertz() const { return std::lerp(hertzFrom, hertzTo, slid); }

    void moveSettings()
    {
        static const double share = 1 - std::exp(-1 / (5 * framesPerMs));
        for (std::size_t index = 0; index < played.size(); ++index) {
            const auto control = static_cast<Control>(index);
            const bool isSmooth = control == Control::sustain || control == Control::volume || control == Control::pan;
            played[index] += (isSmooth ? share : 1) * (wanted[index] - played[index]);
        }
    }

    double nextLevel()
    {
        const auto factor = [&](Control time) { return std::pow(0.001, 1 / (in(played, time) * framesPerMs)); };
        if (released)
            fade *= factor(Control::release);
        else if (rise < 1)
            rise = std::min(1.0, rise + 1 / (in(played, Control::attack) * framesPerMs));
        else
            fall *= factor(Control::decay);
        return rise * std::lerp(fall, 1.0, in(played, Control::sustain) / 100) * fade;
    }

    /// The old wave fades out over 5 ms, and then the new one fades in.
    double nextWave()
    {
        const double step = 1 / (5 * framesPerMs);
        if (dip == 0)
            wave = in(played, Control::waveform);
        dip = std::clamp(dip + (wave == in(played, Control::waveform) ? step : -step), 0.0, 1.0);

        if (wave == 0)
            return dip * std::sqrt(0.5) * std::sin(2 * std::numbers::pi * cycles);
        const WaveLayer& layer = waveTable(Waveform::square).layerFor(hertz() / sampleRate);
        return dip * static_cast<double>(layer.at(cycles - std::floor(cycles)));
    }

    Values wanted;
    Values played;
    double wave = in(played, Control::waveform);
    double dip = 1;
    double hertzFrom;
    double hertzTo;
    double velocityFrom = 1;
    double velocityTo = 1;
    double slid = 1;
    double cycles = 0;
    bool released = false;
    double rise = 0;
    double fall = 1;
    double fade = 1;
};

struct Change {
    Control control;
    double from;
    double to;

    Change back() const { return {control, to, from}; }
};

/// Every control must be here, in the order of the Control list.
constexpr std::array<Change, controlCount> changes{{
    {Control::waveform, 0, 1},
    {Control::attack, 100, 5},
    {Control::decay, 200, 20},
    {Control::sustain, 90, 20},
    {Control::release, 200, 20},
    {Control::volume, 0.4, 1.8},
    {Control::pan, -70, 90},
    {Control::glideTime, 0.25, 4},
}};

constexpr Values usualValues{0, 1, 80, 60, 60, 1, 0, 0.5};

constexpr int glideAt = 1200;
constexpr int releaseAt = 3000;

/// A note that glides and is let go, with one setting changed on the way. The tempo changes a little later.
/// Returns the largest difference from the reference, on either side.
double worstErrorOf(const Change& change, int changeAt, int framesUntilTempo)
{
    Values settings = usualValues;
    in(settings, change.control) = change.from;
    Recorder recorder({settingsOf(settings)});
    Reference reference(settings, 60);
    recorder.start({.pitch = Pitch{60}, .velocity = Velocity{127}});

    double worst = 0;
    int frame = 0;
    const auto playUntil = [&](int end) {
        recorder.record(end - frame);
        for (; frame < end; ++frame) {
            const auto [left, right] = reference.next(recorder.framesPerStep);
            const auto index = static_cast<std::size_t>(frame);
            worst = std::max({worst, std::abs(left - static_cast<double>(recorder.left[index])),
                std::abs(right - static_cast<double>(recorder.right[index]))});
        }
    };
    const int tempoAt = changeAt + framesUntilTempo;
    for (const int moment : std::set{changeAt, tempoAt, glideAt, releaseAt, changeAt + 1500}) {
        playUntil(moment);
        if (moment == changeAt) {
            in(settings, change.control) = change.to;
            recorder.set(1, settingsOf(settings));
            reference.set(settings);
        }
        // The two waves leave out different harmonics on their way, so with them the pitch stays.
        if (moment == glideAt && change.control != Control::waveform) {
            recorder.start({.pitch = Pitch{84}, .velocity = Velocity{90}, .glide = true});
            reference.glideTo(84, 90);
        }
        if (moment == releaseAt) {
            recorder.release();
            reference.release();
        }
        if (moment == tempoAt)
            recorder.framesPerStep *= 2.5;
    }
    return worst;
}

} // namespace

TEST_CASE("every setting takes hold on its exact sample, also when the tempo changes")
{
    for (std::size_t index = 0; index < changes.size(); ++index) {
        const Change& change = changes[index];
        REQUIRE(change.control == static_cast<Control>(index));
        CAPTURE(index);
        // While the note begins, when the glide begins, on its way, and just before the note is let go.
        for (const int moment : {20, glideAt, glideAt + 257, releaseAt - 100})
            for (const int offset : {0, 1, 7, 15})
                for (const int framesUntilTempo : {0, 5}) {
                    CAPTURE(moment + offset);
                    CAPTURE(framesUntilTempo);
                    CHECK(worstErrorOf(change, moment + offset, framesUntilTempo) < largestGapOfOneMove);
                    CHECK(worstErrorOf(change.back(), moment + offset, framesUntilTempo) < largestGapOfOneMove);
                }
    }
}
