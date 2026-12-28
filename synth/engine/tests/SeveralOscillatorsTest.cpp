// Sounds with several oscillators in everything that the engine does with notes. Each oscillator has to sound there as it
// does alone, so one engine plays the whole sound and four others play one oscillator each.

#include "synth/engine/LiveEngine.h"
#include "tests/support/AllocationCount.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace iconsequence;

namespace {

constexpr double sampleRate = 48000;
constexpr int track = 2;
constexpr std::size_t oscillatorCount = 4;

/// They differ in all that is heard, but fade in the same way. A track cuts off its quietest note when it has too many,
/// and only so that is the same note for each of them.
ControlValues oscillator(std::size_t number, double release)
{
    const std::array<std::string, oscillatorCount> waves{"saw", "pulse", "organ", "hiss"}, filters{"low", "band", "high", "low"};
    const double step = static_cast<double>(number);
    return {{"waveform", waves[number]}, {"tune", 5 * step - 7}, {"filter_type", filters[number]}, {"cutoff", 700 + 900 * step},
        {"resonance", 20 * step}, {"sub_level", 25 * step}, {"lfo_amount", 30.0}, {"lfo_hz", 3 + step}, {"pan", 60 * step - 90},
        {"attack", 4.0}, {"decay", 300.0}, {"sustain", 50.0}, {"release", release}, {"volume", 0.2}};
}

/// Two sounds with four oscillators each.
Song songWithTwoSounds(double release)
{
    Song song = songWithFourPatterns();
    song.instruments.resize(2, song.instruments.front());
    for (std::size_t index = 0; index < song.instruments.size(); ++index) {
        Instrument& instrument = song.instruments[index];
        instrument.sound = Identity();
        const auto next = [&](std::size_t number) { return oscillator((number + index) % oscillatorCount, release); };
        instrument.controls = next(0);
        instrument.controls["glide_time"] = 1.0;
        for (std::size_t other = 1; other < oscillatorCount; ++other)
            instrument.otherOscillators[other - 1] = next(other);
    }
    return song;
}

Song withOnly(std::size_t number, Song song)
{
    for (Instrument& instrument : song.instruments) {
        if (number > 0) {
            instrument.controls = instrument.otherOscillators[number - 1];
            instrument.controls["glide_time"] = 1.0;
        }
        instrument.otherOscillators = {};
    }
    return song;
}

/// Faster than any note fades, with glides and stops.
Song busySong(double release)
{
    Song song = songWithTwoSounds(release);
    song.tempo = Tempo{240};
    for (const int each : {0, track})
        for (int step = 0; step < stepCount; ++step)
            slotIn(song, 0, {each, step}) = step % 11 == 10
                ? Slot{Stop{}}
                : Slot{Note{.pitch = Pitch{40 + (step * 5 + each) % 24}, .instrument = InstrumentNumber{1 + step / 3 % 2},
                      .glide = step % 5 == 4}};
    return song;
}

class Engines {
public:
    explicit Engines(const Song& song)
    {
        for (LiveEngine& engine : engines)
            engine.prepare(sampleRate, 480);
        send(song);
    }

    void send(const Song& song)
    {
        whole().setSong(std::make_shared<const Song>(song));
        for (std::size_t number = 0; number < oscillatorCount; ++number)
            engines[number].setSong(std::make_shared<const Song>(withOnly(number, song)));
    }

    void tell(const std::function<void(LiveEngine&)>& action) { std::ranges::for_each(engines, action); }

    void hear(double seconds)
    {
        const auto frames = static_cast<std::size_t>(std::lround(seconds * sampleRate));
        std::vector<float> left(frames), right(frames);
        std::vector<double> sum(2 * frames);
        const auto play = [&](LiveEngine& engine) {
            const std::size_t before = allocationsOnThisThread();
            engine.process(left.data(), right.data(), static_cast<int>(frames));
            CHECK(allocationsOnThisThread() == before);
        };
        for (std::size_t number = 0; number < oscillatorCount; ++number) {
            play(engines[number]);
            for (std::size_t frame = 0; frame < frames; ++frame) {
                sum[2 * frame] += static_cast<double>(left[frame]);
                sum[2 * frame + 1] += static_cast<double>(right[frame]);
            }
        }
        play(whole());
        for (std::size_t frame = 0; frame < frames; ++frame)
            for (const auto& [heard, wanted] : {std::pair(left[frame], sum[2 * frame]), {right[frame], sum[2 * frame + 1]}}) {
                largestGap = std::max(largestGap, std::abs(static_cast<double>(heard) - wanted));
                loudest = std::max(loudest, std::abs(heard));
            }
        level = 0;
        for (std::size_t frame = frames - std::min<std::size_t>(frames, 480); frame < frames; ++frame)
            level = std::max({level, std::abs(left[frame]), std::abs(right[frame])});
    }

    /// The limiter would make the sum of the oscillators quieter, but not each of them.
    void checkThatAllSoundsAsAlone() const
    {
        CHECK(largestGap < 1e-5);
        CHECK(loudest > 0.05f);
        CHECK(loudest < 0.7f);
    }

    float level = 0; ///< Of the last hundredth of a second that was heard.

private:
    LiveEngine& whole() { return engines.back(); }

    std::array<LiveEngine, oscillatorCount + 1> engines;
    double largestGap = 0;
    float loudest = 0;
};

} // namespace

TEST_CASE("fast notes with a long Release take over the voices of all oscillators together")
{
    Engines engines(busySong(2000));
    engines.tell([](LiveEngine& engine) { engine.play({0, 0}); });
    engines.hear(3);
    engines.tell([](LiveEngine& engine) { engine.stop(); });
    engines.hear(5);
    CHECK(engines.level == 0);
    engines.checkThatAllSoundsAsAlone();
}

TEST_CASE("another song is opened while several oscillators ring, and they ring on until they have faded")
{
    Engines engines(busySong(1500));
    engines.tell([](LiveEngine& engine) { engine.play({0, 0}); });
    engines.hear(1.23);
    engines.tell([](LiveEngine& engine) { engine.stop(); });
    Song other = busySong(50);
    for (Instrument& instrument : other.instruments)
        instrument.controls["tune"] = -12.0;
    engines.send(other);
    engines.hear(0.2);
    CHECK(engines.level > 0.001f);
    engines.tell([](LiveEngine& engine) { engine.play({0, 3}); });
    engines.hear(1.1);
    engines.tell([](LiveEngine& engine) { engine.stop(); });
    engines.hear(2);
    CHECK(engines.level == 0);
    engines.checkThatAllSoundsAsAlone();
}

TEST_CASE("live keys, recorded keys and notes that are tried out sound with all oscillators, also at half speed")
{
    for (const bool isSlow : {false, true}) {
        CAPTURE(isSlow);
        Engines engines(busySong(600));
        engines.tell([&](LiveEngine& engine) {
            engine.setHalfSpeed(isSlow);
            engine.play({0, 0});
        });
        const double step = isSlow ? 0.125 : 0.0625;
        engines.hear(0.8 * step);
        const Note high{.pitch = Pitch{67}}, low{.pitch = Pitch{38}, .instrument = InstrumentNumber{2}};
        engines.tell([&](LiveEngine& engine) { engine.keyDown(track, high, 2); }); // In place of the note of step 2.
        engines.hear(2 * step);
        engines.tell([&](LiveEngine& engine) { engine.keyUp(track, 4); });
        engines.hear(2 * step);
        engines.tell([&](LiveEngine& engine) {
            engine.previewDown(track, low);
            engine.keyDown(5, low);
        });
        engines.hear(3.3 * step);
        engines.tell([&](LiveEngine& engine) {
            engine.previewUp(track);
            engine.setHalfSpeed(!isSlow);
        });
        engines.hear(4 * step);
        engines.tell([](LiveEngine& engine) {
            engine.keyUp(5);
            engine.stop();
        });
        engines.hear(2);
        CHECK(engines.level == 0);
        engines.checkThatAllSoundsAsAlone();
    }
}
