#include "synth/mix/AmpEffect.h"

#include "synth/mix/Headroom.h"
#include "synth/mix/tests/ThroughTracks.h"
#include "tests/support/AllocationCount.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <functional>
#include <limits>
#include <numbers>
#include <random>
#include <span>
#include <string>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::throughtracks;

namespace {

/// A test names only the settings that it is about.
using Model = Amp::Model;

struct Settings {
    HeardValue gain{50};
    HeardValue bass{50};
    HeardValue mid{50};
    HeardValue treble{50};
    HeardValue volume{0};
    HeardValue sweetSpot{525};
    Amp::Model model = Amp::Model::britishCrunch;

    operator HeardAmp() const
    {
        return {.gain = gain,
            .bass = bass,
            .mid = mid,
            .treble = treble,
            .volume = volume,
            .sweetSpot = sweetSpot,
            .model = model};
    }
};

void run(AmpEffect& effect, Tracks& tracks, const Settings& settings, const Amounts& amounts)
{
    run(effect, tracks, [&](int) { effect.follow(settings, amounts); });
}

Sound afterwards(const Sound& sound, const std::function<void(AmpEffect&, int)>& follow, double rate = usualRate)
{
    return soundThrough(sound, follow, rate);
}

Sound afterwards(const Sound& sound, const Settings& settings, float amount = all, double rate = usualRate)
{
    const auto follow = [&](AmpEffect& effect, int) { effect.follow(settings, allTracks(amount)); };
    return afterwards(sound, follow, rate);
}

} // namespace

TEST_CASE("the amp hears its sliders as the song has them, and the volume in whole decibels")
{
    const Amp amp{
        .gain{10}, .bass{20}, .mid{30}, .treble{40}, .volume{-7}, .sweetSpot = AmpSweetSpot{800}, .model = Model::bass,
        .isOn = false};
    CHECK(asHeard(amp)
        == HeardAmp{.gain = {10},
            .bass = {20},
            .mid = {30},
            .treble = {40},
            .volume = {-3.5f},
            .sweetSpot = {800},
            .model = Model::bass,
            .isOn = false});
    CHECK(asHeard(Amp{}) == HeardAmp(Settings{}));
}

TEST_CASE("a track that does not go through the amps keeps its exact samples")
{
    AmpEffect effect(usualRate);
    Tracks tracks(9600);
    tracks.fillWithNoise(0.3f);
    const Sound before = tracks.everything();
    const auto isAsBefore = [&](std::size_t track) {
        const std::size_t place = 2 * track * static_cast<std::size_t>(tracks.frames);
        const std::span<const float> old = std::span(before).subspan(place, 2 * tracks.left(track).size());
        return std::ranges::equal(tracks.left(track), old.first(tracks.left(track).size()))
            && std::ranges::equal(tracks.right(track), old.last(tracks.left(track).size()));
    };

    SUBCASE("because its amount is 0")
    {
        run(effect, tracks, Settings{}, onlyTrack(5));
        CHECK_FALSE(isAsBefore(5));
    }
    SUBCASE("because the effect is gone") { run(effect, tracks, [&](int) { effect.leave(); }); }

    for (const std::size_t track : {0, 4, 6, 7, 15}) {
        CAPTURE(track);
        CHECK(isAsBefore(track));
    }
}

TEST_CASE("each track goes through by itself")
{
    const Sound sound = tone(Wave::saw, 2, 480, -6);
    const auto thirdTrack = [&](float levelOfOthers) {
        AmpEffect effect(usualRate);
        Tracks tracks(static_cast<int>(sound.size()));
        tracks.fillWithNoise(levelOfOthers);
        tracks.put(2, sound);
        run(effect, tracks, Settings{.gain{100}}, allTracks(all));
        return Sound(tracks.left(2).begin(), tracks.left(2).end());
    };
    CHECK(thirdTrack(0) == thirdTrack(1));
}

TEST_CASE("a sound comes out as soon as it goes in")
{
    for (const double rate : {44100.0, 48000.0, 88200.0, 96000.0, 192000.0}) {
        CAPTURE(rate);
        const Sound sound(static_cast<std::size_t>(rate / 10), 0.5f * fullLevel);
        const Sound after = afterwards(sound, Settings{}, all, rate);
        const float heard = 0.05f * loudest(after);
        const auto first = std::ranges::find_if(after, [=](float sample) { return std::abs(sample) > heard; });
        const auto late = static_cast<double>(first - after.begin()) / rate;
        MESSAGE("values: ", rate, " Hz, ", 1000 * late, " ms late");
        CHECK(late < 0.0002);
    }
}

TEST_CASE("Gain goes from clean to really dirty")
{
    const auto harmonicsAt = [](double decibels, float gain) {
        return harmonicsOf(afterwards(tone(Wave::sine, 4, 480, decibels), {.gain{gain}}), 4, 480, 9);
    };
    const auto values = [](const std::vector<double>& levels) {
        std::string text;
        for (const double level : levels)
            text += std::to_string(std::lround(level)) + " ";
        return text;
    };
    for (const double decibels : {-20.0, -6.0})
        for (const float gain : {0.0f, 25.0f, 50.0f, 75.0f, 100.0f})
            MESSAGE("values: ", decibels, " dB, Gain ", gain, ": ", values(harmonicsAt(decibels, gain)));

    const auto clean = harmonicsAt(-20, 0);
    CHECK(clean[1] < -30);
    CHECK(clean[2] < -55);
    const auto dirty = harmonicsAt(-6, 100);
    CHECK(dirty[1] > -14);
    CHECK(dirty[2] > -12);
    CHECK(dirty[4] > -14);
}

TEST_CASE("with the same Gain, a loud note is dirtier than a soft one")
{
    const auto thirdAt = [](double decibels) {
        return harmonicsOf(afterwards(tone(Wave::sine, 4, 480, decibels), Settings{}), 4, 480, 3)[2];
    };
    CHECK(thirdAt(-24) < thirdAt(-6) - 12);
}

TEST_CASE("Bass, Mid and Treble act on each other")
{
    // How much louder a quiet tone comes out than with all of them at 50%.
    const auto change = [](int hundreds, Settings settings) {
        settings.gain = {0};
        const Sound sound = tone(Wave::sine, hundreds, 480, -40);
        const double difference
            = loudnessOf(afterwards(sound, settings)) - loudnessOf(afterwards(sound, {.gain{0}}));
        MESSAGE("values: ", 100 * hundreds, " Hz, Bass ", settings.bass.now, ", Mid ", settings.mid.now, ", Treble ",
            settings.treble.now, ": ", difference, " dB");
        return difference;
    };
    CHECK(change(1, {.bass{100}}) > 3);
    CHECK(change(30, {.bass{100}}) < -1);
    CHECK(change(1, {.bass{0}}) < -6);
    CHECK(change(4, {.mid{0}}) < -5);
    CHECK(change(4, {.mid{100}}) > 3);
    CHECK(change(30, {.treble{100}}) > 5);
    CHECK(change(1, {.treble{100}}) < -1.5);
    CHECK(change(30, {.treble{0}}) < -6);

    for (const int hundreds : {1, 4, 30}) { // Something is left of everything.
        const double least = change(hundreds, {.bass{0}, .mid{0}, .treble{0}});
        CHECK(least < -10);
        CHECK(least > -40);
    }
}

TEST_CASE("Sweet spot says which tones Mid takes away or lifts")
{
    for (const double rate : {44100.0, 48000.0, 96000.0}) {
        CAPTURE(rate);
        // How much louder a quiet tone comes out than with Mid at 50%.
        const auto change = [&](int hundreds, float mid, float sweetSpot) {
            const Sound sound = tone(Wave::sine, hundreds, static_cast<int>(rate / 100), -40);
            const auto loudnessWith = [&](const Settings& settings) {
                return loudnessOf(afterwards(sound, settings, all, rate));
            };
            const double difference
                = loudnessWith({.gain{0}, .mid{mid}, .sweetSpot{sweetSpot}}) - loudnessWith({.gain{0}});
            MESSAGE("values: ", rate, " Hz, Mid ", mid, ", Sweet spot ", sweetSpot, " Hz, a tone of ", 100 * hundreds,
                " Hz: ", difference, " dB");
            return difference;
        };
        CHECK(change(2, 0, 200) < -8);
        CHECK(change(5, 0, 525) < -8);
        CHECK(change(20, 0, 2000) < -8);
        CHECK(change(5, 0, 2000) > -2);
        CHECK(change(20, 0, 525) > -2);
        CHECK(change(20, 0, 200) > -2);

        CHECK(change(2, 100, 200) > 6);
        CHECK(change(20, 100, 2000) > 6);
        CHECK(change(2, 100, 2000) < 0);
        CHECK(change(20, 100, 200) < 0);
    }
}

TEST_CASE("with Mid at 50%, Sweet spot changes not one sample")
{
    const Sound sound = tone(Wave::saw, 2, 480, -6, 20);
    const Sound usual = afterwards(sound, {.gain{80}, .bass{70}, .treble{30}});
    for (const float sweetSpot : {150.0f, 1000.0f, 4000.0f}) {
        CAPTURE(sweetSpot);
        CHECK(afterwards(sound, {.gain{80}, .bass{70}, .treble{30}, .sweetSpot{sweetSpot}}) == usual);
    }
}

TEST_CASE("the loudspeaker sounds the same at every sample rate")
{
    struct Place {
        double hertz;
        double decibels;
    };
    for (const double rate : {44100.0, 48000.0, 88200.0, 96000.0, 192000.0}) {
        CAPTURE(rate);
        const Loudspeaker::Filters filters = Loudspeaker::filtersFor(designOf(Model::britishCrunch).speaker, rate);
        for (const auto& [hertz, decibels] : {Place{40, -10.2}, {100, 3.8}, {400, -3.4}, {1000, 0.3}, {3000, 5.2},
                 {4000, 3.6}, {7000, -11.4}, {10000, -23.7}}) {
            double gain = 0;
            for (const EqCoefficients& filter : filters)
                gain += gainAt(filter, hertz, rate);
            MESSAGE("values: ", rate, " Hz, a tone of ", hertz, " Hz: ", gain, " dB");
            CHECK(std::abs(gain - decibels) < 0.3);

            Loudspeaker speaker;
            std::vector<Lanes> frames(static_cast<std::size_t>(rate / 2));
            for (std::size_t frame = 0; frame < frames.size(); ++frame)
                frames[frame][3]
                    = static_cast<float>(std::sin(2 * std::numbers::pi * hertz * static_cast<double>(frame) / rate));
            speaker.letThrough(frames, filters);
            Sound sound;
            for (const Lanes& frame : frames)
                sound.push_back(frame[3]);
            CHECK(std::abs(loudnessOf(sound) - 10 * std::log10(0.5) - gain) < 0.1);
        }
    }
}

TEST_CASE("high notes bring up next to no false tones, also with all Gain")
{
    double rate = 0;
    double more = 0; // At a high rate, the tubes work at two times that and no longer at four times.
    double highest = 0; // The highest note of all has the most of them.
    double highestAndLoudest = 0;
    SUBCASE("44.1 kHz") { rate = 44100, highest = -40, highestAndLoudest = -38; }
    SUBCASE("48 kHz") { rate = 48000, highest = -50, highestAndLoudest = -44; }
    SUBCASE("88.2 kHz") { rate = 88200, more = 10, highest = -38, highestAndLoudest = -31; }
    SUBCASE("96 kHz") { rate = 96000, more = 10, highest = -44, highestAndLoudest = -34; }
    const int stretch = static_cast<int>(rate / 100);
    const auto worst = [&](int hundreds, double decibels, float gain = 100) {
        double most = -200;
        for (const Wave wave : {Wave::sine, Wave::square, Wave::saw})
            for (const float bright : {50.0f, 100.0f}) {
                const Sound note = tone(wave, hundreds, stretch, decibels, 60);
                const Sound after = afterwards(note, {.gain{gain}, .treble{bright}}, all, rate);
                most = std::max(most, falseTones(after, hundreds, stretch, rate));
            }
        MESSAGE("values: ", rate, " Hz, Gain ", gain, ", a note of ", 100 * hundreds, " Hz at ", decibels,
            " dB: ", most, " dB");
        return most;
    };
    CHECK(worst(11, -6) < -70 + more);
    CHECK(worst(23, -6) < -65 + more);
    CHECK(worst(41, -6) < -60 + more);
    CHECK(worst(83, -6) < highest);
    CHECK(worst(23, 0) < -60 + more);
    CHECK(worst(83, 0) < highestAndLoudest);
    CHECK(worst(23, -6, 50) < -75 + more);
    CHECK(worst(83, -6, 50) < -80 + more);
}

TEST_CASE("Gain changes the sound and hardly the loudness")
{
    for (const Wave wave : {Wave::square, Wave::saw})
        for (const int times : {1, 2, 4, 9}) { // From 100 to 900 Hz.
            const Sound before = tone(wave, times, 480, -8, 60);
            for (const float gain : {0.0f, 25.0f, 50.0f, 75.0f, 100.0f}) {
                const double change = loudnessOf(afterwards(before, {.gain{gain}})) - loudnessOf(before);
                MESSAGE("values: wave ", static_cast<int>(wave), " ", 100 * times, " Hz, Gain ", gain, ": ", change);
                CHECK(std::abs(change) < 6); // The makeup fits our own sounds best, and not each plain wave.
            }
        }
}

TEST_CASE("more Gain never makes a quiet sound quieter by much")
{
    for (const double decibels : {-20.0, -30.0, -40.0}) {
        CAPTURE(decibels);
        const Sound before = tone(Wave::saw, 2, 480, decibels, 60);
        double loudestSoFar = -200;
        for (const float gain : {0.0f, 20.0f, 40.0f, 60.0f, 80.0f, 100.0f}) {
            CAPTURE(gain);
            const double loudness = loudnessOf(afterwards(before, {.gain{gain}})) - loudnessOf(before);
            MESSAGE("values: ", decibels, " dB, Gain ", gain, ": ", loudness);
            CHECK(loudness > -2);
            CHECK(loudness > loudestSoFar - 8);
            loudestSoFar = std::max(loudestSoFar, loudness);
        }
    }
}

TEST_CASE("Volume makes what goes through louder or quieter")
{
    const Sound sound = tone(Wave::sine, 4, 480, -6);
    const double usual = loudnessOf(afterwards(sound, Settings{}));
    for (const float volume : {-12.0f, 12.0f, 24.0f}) {
        CAPTURE(volume);
        CHECK(std::abs(loudnessOf(afterwards(sound, {.volume{volume}})) - usual - volume) < 0.01);
    }
}

TEST_CASE("no direct current comes out")
{
    for (const Wave wave : {Wave::sine, Wave::saw})
        for (const float gain : {20.0f, 60.0f, 100.0f}) {
            CAPTURE(static_cast<int>(wave));
            CAPTURE(gain);
            const Sound after = afterwards(tone(wave, 1, 480, 0, 200), {.gain{gain}});
            CHECK(inDecibels(std::abs(tonesOf(after, 480)[0]) / fullLevel) < -80);
        }
}

TEST_CASE("it says how loud the loudest of the amps is, without what goes past it, and that changes nothing")
{
    const Sound sound = tone(Wave::saw, 2, 480, -12, 20);
    const auto loudestWith = [&](const Amounts& amounts) {
        AmpEffect effect(usualRate), unseen(usualRate);
        Tracks tracks(static_cast<int>(sound.size())), same(tracks.frames);
        for (const std::size_t track : {2u, 9u}) {
            tracks.put(track, sound);
            same.put(track, sound);
        }
        float most = 0;
        for (int done = 0; done < tracks.frames; done += 480) {
            effect.follow(Settings{}, amounts);
            effect.letThrough(tracks.part(done, 480), &most);
            unseen.follow(Settings{}, amounts);
            unseen.letThrough(same.part(done, 480));
        }
        CHECK((tracks.everything() == same.everything()));
        return most;
    };
    const float alone = loudest(afterwards(sound, Settings{}));
    CHECK(loudestWith(onlyTrack(2)) == doctest::Approx(alone));
    CHECK(loudestWith(onlyTrack(2, 0.25f)) == doctest::Approx(0.25f * alone));
    Amounts both = onlyTrack(2, 0.25f);
    both[9] = {0.5f};
    CHECK(loudestWith(both) == doctest::Approx(0.5f * alone));
    CHECK(loudestWith({}) == 0);

    // The track beside it was turned down to nothing, and does not count for this one.
    AmpEffect effect(usualRate);
    Tracks tracks(static_cast<int>(sound.size()));
    tracks.put(9, sound);
    std::array<float, trackCount> gains;
    gains.fill(1);
    gains[8] = 0;
    effect.turnDown(gains);
    effect.follow(Settings{}, onlyTrack(9));
    float most = 0;
    effect.letThrough(tracks.part(0, tracks.frames), &most);
    CHECK(most == doctest::Approx(alone));
}

TEST_CASE("nothing comes out of silence, and it is silent again soon after the last sound")
{
    AmpEffect effect(usualRate);
    CHECK(effect.isSilent());
    Tracks nothing(480);
    int block = 0;
    const auto turnEverything = [&](int) {
        const float value = static_cast<float>(++block % 2 * 100);
        effect.follow(Settings{.gain{value}, .bass{100 - value}, .treble{value}, .volume{value / 10}}, allTracks(all));
    };
    run(effect, nothing, turnEverything);
    CHECK(loudest(nothing.everything()) == 0.0f);
    CHECK(effect.isSilent());

    Tracks tracks(4800);
    tracks.fillWithNoise(1);
    run(effect, tracks, Settings{.gain{100}}, allTracks(all));
    CHECK_FALSE(effect.isSilent());
    double seconds = 0;
    while (!effect.isSilent() && seconds < 10) {
        nothing = Tracks(480);
        run(effect, nothing, turnEverything);
        seconds += 0.01;
    }
    CHECK(seconds < 0.3);
    CHECK(loudest(nothing.left(0)) < 0.0001f); // Nobody hears where the last sound is cut off.
    run(effect, nothing = Tracks(480), turnEverything);
    CHECK(loudest(nothing.everything()) == 0.0f);
}

TEST_CASE("after a silence, a sound comes out as from a new amp")
{
    Sound sound = tone(Wave::saw, 3, 480, -3, 10);
    sound.erase(sound.begin()); // Its first sample is silent, and a new amp has to be ready for a loud one.
    Sound twice = sound;
    twice.resize(sound.size() + 14400);
    twice.insert(twice.end(), sound.begin(), sound.end());
    const Sound after = afterwards(twice, {.gain{90}, .mid{0}, .sweetSpot{2000}});
    CHECK(std::ranges::equal(std::span(after).first(sound.size()), std::span(after).last(sound.size())));
}

TEST_CASE("a track that leaves and comes back soon brings nothing along of what it played before")
{
    // Nothing has time to die away by itself.
    const Sound sound = tone(Wave::saw, 3, 480, -3, 10);
    const auto soundAfter = [&](float levelBefore) {
        Sound both(7200, 0.0f);
        for (std::size_t frame = 0; frame < both.size(); ++frame)
            both[frame] = levelBefore * sound[frame % sound.size()];
        both.insert(both.end(), sound.begin(), sound.end());
        const Sound after = afterwards(both, [](AmpEffect& effect, int frame) {
            const bool isIn = frame < 4800 || frame >= 7200;
            effect.follow(Settings{.gain{90}, .mid{0}, .sweetSpot{2000}}, allTracks(isIn ? all : 0.0f));
        });
        return Sound(after.end() - static_cast<std::ptrdiff_t>(sound.size()), after.end());
    };
    CHECK(soundAfter(1) == soundAfter(0));
}

TEST_CASE("nothing rings on in amps that all tracks have left")
{
    AmpEffect effect(usualRate);
    Tracks tracks(4800);
    tracks.fillWithNoise(1);
    run(effect, tracks, Settings{}, allTracks(all));
    Tracks more(1440);
    more.fillWithNoise(1);
    run(effect, more, [&](int) { effect.leave(); });
    CHECK(effect.isSilent());
}

TEST_CASE("nothing jumps when an amount or a setting changes, or when the effect is put in or taken out")
{
    Settings usual;
    Settings changed = usual;
    std::function<void(AmpEffect&, bool)> change = [&](AmpEffect& effect, bool isAfter) {
        effect.follow(isAfter ? changed : usual, allTracks(all));
    };

    float cornerOfSlide = 0.002f; // A straight slide of 20 ms has a small one where it begins and where it ends.
    SUBCASE("Gain up")
    {
        usual.gain = {0};
        changed.gain = {100};
    }
    SUBCASE("Gain down")
    {
        usual.gain = {100};
        changed.gain = {0};
    }
    SUBCASE("Bass, Mid and Treble")
    {
        usual = {.gain{80}, .bass{0}, .mid{100}, .treble{0}};
        changed = {.gain{80}, .bass{100}, .mid{0}, .treble{100}};
    }
    SUBCASE("Sweet spot")
    {
        usual = {.gain{80}, .mid{0}, .sweetSpot{150}};
        changed = {.gain{80}, .mid{0}, .sweetSpot{4000}};
    }
    SUBCASE("the model")
    {
        usual = {.gain{80}, .model = Model::bass};
        changed = {.gain{80}, .model = Model::metal};
    }
    SUBCASE("the model, twice within its fade")
    {
        usual = {.model = Model::tinyRadio};
        changed = {.model = Model::acoustic};
        change = [&](AmpEffect& effect, bool isAfter) {
            if (isAfter)
                effect.follow(Settings{.model = Model::metal}, allTracks(all));
            effect.follow(isAfter ? changed : usual, allTracks(all));
        };
    }
    SUBCASE("Volume")
    {
        changed.volume = {24};
        cornerOfSlide = 0.006f; // It gets a lot louder.
    }
    SUBCASE("everything")
    {
        usual = {.gain{10}, .bass{0}, .mid{100}, .treble{0}, .volume{-12}, .sweetSpot{4000}};
        changed = {.gain{90}, .bass{100}, .mid{0}, .treble{100}, .volume{24}, .sweetSpot{150}};
    }
    SUBCASE("the amount up")
    {
        change = [&](AmpEffect& effect, bool isAfter) {
            effect.follow(usual, allTracks(isAfter ? 1.0f : 0.0f));
        };
    }
    SUBCASE("the amount down")
    {
        change = [&](AmpEffect& effect, bool isAfter) {
            effect.follow(usual, allTracks(isAfter ? 0.0f : 1.0f));
        };
    }
    SUBCASE("a small amount")
    {
        change = [&](AmpEffect& effect, bool isAfter) {
            effect.follow(usual, allTracks(isAfter ? 0.02f : 0.0f));
        };
    }
    SUBCASE("put in")
    {
        change = [&](AmpEffect& effect, bool isAfter) {
            if (isAfter)
                effect.follow(usual, allTracks(all));
            else
                effect.leave();
        };
    }
    SUBCASE("taken out")
    {
        change = [&](AmpEffect& effect, bool isAfter) {
            if (isAfter)
                effect.leave();
            else
                effect.follow(usual, allTracks(all));
        };
    }

    // The change comes at different moments of the wave.
    const Sound sound = tone(Wave::sine, 1, 480, -6, 40);
    for (const int when : {4800, 4920, 5040, 5160}) {
        CAPTURE(when);
        AmpEffect effect(usualRate);
        Tracks tracks(static_cast<int>(sound.size()));
        tracks.put(0, sound);
        run(effect, tracks, [&](int frame) { change(effect, frame >= when); }, 120);
        const std::span<const float> after = tracks.left(0);
        const float usualCorner = std::max(sharpest(after.subspan(3000, 1000)), sharpest(after.last(4800)));
        const float cornerWithin = sharpest(after.subspan(4000, 4800));
        MESSAGE("values: corner ", cornerWithin / fullLevel, ", usually ", usualCorner / fullLevel);
        CHECK(cornerWithin < 1.5f * usualCorner + cornerOfSlide * fullLevel);
    }
}

TEST_CASE("a loud low note does not thump when Gain falls far in one step, and the new loudness is there soon")
{
    Settings usual{.gain{100}};
    Sound sound = tone(Wave::sine, 1, 480, -6, 40); // 100 Hz.
    SUBCASE("from all Gain") {}
    SUBCASE("from half of it")
    {
        usual.gain = {50};
    }
    SUBCASE("with a lot of Bass, and an even lower note")
    {
        usual = {.gain{100}, .bass{85}, .mid{40}, .treble{15}};
        sound = tone(Wave::sine, 1, 960, 0, 20);
    }
    Settings changed = usual;
    changed.gain = {0};

    for (int when = 4800; when < 5760; when += 120) { // At different moments of the wave.
        CAPTURE(when);
        AmpEffect effect(usualRate);
        Tracks tracks(static_cast<int>(sound.size()));
        tracks.put(0, sound);
        run(effect, tracks, [&](int frame) { effect.follow(frame < when ? usual : changed, allTracks(all)); }, 120);
        const auto loudestIn = [&](int start, int frames) {
            return loudest(tracks.left(0).subspan(static_cast<std::size_t>(start), static_cast<std::size_t>(frames)));
        };
        const float before = loudestIn(when - 1920, 1920);
        const float after = loudestIn(tracks.frames - 4800, 4800);
        const double thump = inDecibels(loudestIn(when, 4800) / std::max(before, after));
        const double soonAfter = inDecibels(loudestIn(when + 1440, 960) / after);
        MESSAGE("values: ", inDecibels(before / fullLevel), " dB before, ", inDecibels(after / fullLevel),
            " dB after, thump ", thump, " dB, soon after ", soonAfter, " dB");
        CHECK(thump < 2);
        CHECK(soonAfter > -1);
    }
}

TEST_CASE("what automation slides has arrived soon after its last value, and what a person moves takes longer")
{
    const auto soundAfter = [](int pieces, bool slides) {
        AmpEffect effect(usualRate);
        Settings settings;
        Amounts amounts{};
        for (int piece = 0; piece <= pieces; ++piece) { // In silence, so that only where it has got to is heard later.
            const float way = pieces == 0 ? 1 : static_cast<float>(piece) / static_cast<float>(pieces);
            settings = {.gain{80 * way, slides}, .bass{100 - 60 * way, slides}, .mid{70 * way, slides},
                .treble{20 + 60 * way, slides}, .volume{-6 * way, slides}, .sweetSpot{4000 - 3000 * way, slides}};
            amounts.fill({0.2f + 0.7f * way, slides});
            Tracks nothing(framesPerSlide);
            run(effect, nothing, [&](int) { effect.follow(settings, amounts); });
        }
        Tracks tracks(2400);
        tracks.fillWithNoise(0.3f);
        run(effect, tracks, [&](int) { effect.follow(settings, amounts); });
        return tracks.everything();
    };
    const Sound atRest = soundAfter(0, false);
    CHECK(soundAfter(100, true) == atRest);
    CHECK(soundAfter(100, false) != atRest);
}

TEST_CASE("while automation slides all sliders without a pause, the sound changes evenly")
{
    constexpr int slideFrames = 9600; // 200 ms up, and as long down again.
    const Sound sound = tone(Wave::sine, 1, 480, -6);
    const auto settingsAt = [](float way) {
        const bool slides = true;
        return Settings{.gain{100 * way, slides}, .bass{100 * way, slides}, .mid{100 - 100 * way, slides},
            .treble{100 * way, slides}, .volume{6 * way - 6, slides},
            .sweetSpot{150 * std::exp2(4.5f * way), slides}};
    };
    const auto soundIn = [&](int cut) { // Each piece of a slide comes in two blocks when there is a cut.
        AmpEffect effect(usualRate);
        Tracks tracks(static_cast<int>(sound.size()));
        tracks.put(0, sound);
        for (int done = 0; done < tracks.frames; done += framesPerSlide) {
            const int in = (done + framesPerSlide) % (2 * slideFrames);
            const float way = static_cast<float>(in < slideFrames ? in : 2 * slideFrames - in) / slideFrames;
            const int frames = std::min(framesPerSlide, tracks.frames - done);
            const int first = std::min(cut, frames);
            effect.follow(settingsAt(way), allTracks(all));
            if (first > 0)
                effect.letThrough(tracks.part(done, first));
            effect.follow(settingsAt(way), allTracks(all));
            if (first < frames)
                effect.letThrough(tracks.part(done + first, frames - first));
        }
        return Sound(tracks.left(0).begin(), tracks.left(0).end());
    };
    const Sound moving = soundIn(0);
    CHECK(moving == soundIn(17));

    float cornerAtRest = 0;
    for (const float way : {0.0f, 0.25f, 0.5f, 0.75f, 1.0f}) {
        const Sound still = afterwards(sound, settingsAt(way));
        cornerAtRest = std::max(cornerAtRest, sharpest(std::span(still).last(4800)));
    }
    CHECK(sharpest(moving) < 1.1f * cornerAtRest);
}

TEST_CASE("settings that change while no track goes through count at once")
{
    const auto soundAfter = [](const Settings& start) {
        AmpEffect effect(usualRate);
        Tracks tracks(19200);
        tracks.fillWithNoise(0.3f);
        run(effect, tracks, [&](int frame) {
            const bool isIn = frame < 4800 || frame >= 14400;
            effect.follow(frame < 9600 ? start : Settings{.gain{70}}, isIn ? allTracks(all) : Amounts{});
        });
        const std::span<const float> end = tracks.left(0).last(4800);
        return Sound(end.begin(), end.end());
    };
    CHECK(soundAfter({.gain{0}, .bass{0}, .mid{0}, .treble{0}, .volume{12}, .sweetSpot{4000}, .model = Model::metal})
        == soundAfter({.gain{70}}));
}

TEST_CASE("when a track gets quieter, the amps make it as dirty as before, and the track beside it does not change")
{
    constexpr float quieter = 0.25f; // A power of two, so that not even the last digit is another one.
    const Sound sound = tone(Wave::saw, 2, 480, -3, 20);
    const auto soundWith = [&](bool isQuieter) {
        AmpEffect effect(usualRate);
        Tracks tracks(static_cast<int>(sound.size()));
        tracks.put(0, sound);
        tracks.put(1, sound);
        const int half = tracks.frames / 2;
        effect.follow(Settings{.gain{90}}, allTracks(all));
        effect.letThrough(tracks.part(0, half));
        if (isQuieter) {
            std::array<float, trackCount> gains;
            gains.fill(1);
            gains[0] = quieter;
            effect.turnDown(gains);
            for (float& sample : tracks.part(half, half)[0].left)
                sample *= quieter;
        }
        effect.letThrough(tracks.part(half, half));
        const auto endOf = [&](int track) {
            const std::span<const float> end = tracks.left(track).last(static_cast<std::size_t>(half));
            return Sound(end.begin(), end.end());
        };
        return std::array{endOf(0), endOf(1)};
    };
    auto expected = soundWith(false);
    REQUIRE(loudest(expected[1]) > 0);
    for (float& sample : expected[0])
        sample *= quieter;
    CHECK(soundWith(true) == expected);

    AmpEffect effect(usualRate);
    Tracks tracks(480);
    effect.turnDown({});
    run(effect, tracks, Settings{}, allTracks(all));
    CHECK(loudest(tracks.everything()) == 0.0f);
}

TEST_CASE("a broken sample leaves nothing behind")
{
    float broken = 0;
    SUBCASE("infinite") { broken = std::numeric_limits<float>::infinity(); }
    SUBCASE("infinite below 0") { broken = -std::numeric_limits<float>::infinity(); }
    SUBCASE("not a number") { broken = std::numeric_limits<float>::quiet_NaN(); }
    SUBCASE("as large as a number can be") { broken = std::numeric_limits<float>::max(); }

    AmpEffect effect(usualRate);
    Tracks tracks(4800);
    tracks.fillWithNoise(0.3f);
    tracks.left(0)[1000] = broken;
    run(effect, tracks, Settings{.gain{100}}, allTracks(all));
    CHECK(std::ranges::all_of(tracks.everything(), [](float sample) { return std::abs(sample) < 4; }));
}

TEST_CASE("a setting outside of its range counts as the end of the range")
{
    constexpr float notANumber = std::numeric_limits<float>::quiet_NaN();
    constexpr float infinite = std::numeric_limits<float>::infinity();
    const Sound sound = tone(Wave::saw, 2, 480, -6, 10);
    const auto isTheSame = [&](const Settings& wrong, const Settings& right) {
        return afterwards(sound, wrong) == afterwards(sound, right);
    };
    for (const float low : {-100.0f, -infinite, notANumber}) {
        CAPTURE(low);
        CHECK(isTheSame({.gain{low}}, {.gain{0}}));
        CHECK(isTheSame({.bass{low}}, {.bass{0}}));
        CHECK(isTheSame({.mid{low}}, {.mid{0}}));
        CHECK(isTheSame({.treble{low}}, {.treble{0}}));
        CHECK(isTheSame({.volume{low}}, {.volume{-12}}));
        CHECK(isTheSame({.mid{0}, .sweetSpot{low}}, {.mid{0}, .sweetSpot{150}}));
    }
    for (const float high : {500.0f, infinite}) {
        CAPTURE(high);
        CHECK(isTheSame({.gain{high}}, {.gain{100}}));
        CHECK(isTheSame({.bass{high}}, {.bass{100}}));
        CHECK(isTheSame({.mid{high}}, {.mid{100}}));
        CHECK(isTheSame({.treble{high}}, {.treble{100}}));
        CHECK(isTheSame({.volume{high}}, {.volume{24}}));
        CHECK(isTheSame({.mid{0}, .sweetSpot{10 * high}}, {.mid{0}, .sweetSpot{4000}}));
    }
}

TEST_CASE("an amount outside of its range counts as the end of the range, and does not stay")
{
    const Sound sound = tone(Wave::saw, 2, 480, -6, 20);
    const auto soundWith = [&](float amount, bool isFirst) { // From the start or from the middle on, and then half.
        const auto follow = [&](AmpEffect& effect, int frame) {
            const bool isOut = isFirst ? frame < 4800 : frame >= 2400 && frame < 4800;
            effect.follow(Settings{.gain{80}}, allTracks(isOut ? amount : 0.5f));
        };
        return afterwards(sound, follow);
    };
    constexpr float infinite = std::numeric_limits<float>::infinity();
    for (const bool isFirst : {true, false}) {
        CAPTURE(isFirst);
        for (const float low : {-3.0f, -infinite, std::numeric_limits<float>::quiet_NaN()}) {
            CAPTURE(low);
            CHECK(soundWith(low, isFirst) == soundWith(0, isFirst));
        }
        for (const float high : {5.0f, infinite}) {
            CAPTURE(high);
            CHECK(soundWith(high, isFirst) == soundWith(1, isFirst));
        }
    }
}

TEST_CASE("the loudest sounds stay within bounds at every sample rate")
{
    for (const double rate : {8000.0, 22050.0, 44100.0, 96000.0, 192000.0}) {
        CAPTURE(rate);
        std::mt19937 dice(1);
        AmpEffect effect(rate);
        Tracks tracks(static_cast<int>(rate / 2));
        tracks.fillWithNoise(1);
        const auto somewhere = [&](int) {
            const auto any = [&](int most) { return static_cast<float>(dice() % static_cast<unsigned>(most + 1)); };
            const Settings settings{.gain{any(100)}, .bass{any(100)}, .mid{any(100)}, .treble{any(100)},
                .volume{any(36) - 12}, .sweetSpot{150 + any(3850)},
                .model = static_cast<Model>(any(Amp::modelCount - 1))};
            effect.follow(settings, allTracks(any(4) / 4));
        };
        run(effect, tracks, somewhere, static_cast<int>(rate / 100));
        CHECK(loudest(tracks.everything()) < 32);
    }
}

TEST_CASE("blocks of any size give the same sound, also while everything changes")
{
    const auto soundIn = [](const std::function<int()>& blockSize) {
        std::mt19937 dice(3);
        AmpEffect effect(usualRate);
        Tracks tracks(96000);
        tracks.fillWithNoise(0.4f);
        std::size_t track = 0;
        for (const StereoBlock& block : tracks.blocks()) { // With pauses, long enough for some to fall silent.
            const int shift = static_cast<int>(track++) * 1777;
            for (int start = 6000 + shift; start + 18000 < tracks.frames; start += 40000)
                block.part(start, 18000).clear();
        }
        int done = 0;
        while (done < tracks.frames) {
            const auto any = [&](int most) { return static_cast<float>(dice() % static_cast<unsigned>(most + 1)); };
            const Settings settings{.gain{any(100)}, .bass{any(100)}, .mid{any(100)}, .treble{any(100)},
                .volume{any(36) - 12}, .sweetSpot{150 + any(3850)},
                .model = static_cast<Model>(any(Amp::modelCount - 1))};
            Amounts amounts{};
            const bool isUsed = dice() % 3 != 0;
            for (HeardValue& amount : amounts)
                amount.now = isUsed && dice() % 2 == 0 ? any(100) / 100 : 0.0f;
            const bool leaves = dice() % 4 == 0;
            const int next = std::min(tracks.frames, done + 1 + static_cast<int>(dice() % 3000));
            while (done < next) {
                const int frames = std::min(blockSize(), next - done);
                if (leaves)
                    effect.leave();
                else
                    effect.follow(settings, amounts);
                effect.letThrough(tracks.part(done, frames));
                done += frames;
            }
        }
        return tracks.everything();
    };
    const Sound inLargeBlocks = soundIn([] { return 4096; });
    CHECK(inLargeBlocks == soundIn([] { return 1; }));
    CHECK(inLargeBlocks == soundIn([dice = std::mt19937(5)]() mutable { return 1 + static_cast<int>(dice() % 700); }));
}

TEST_CASE("the amps take no memory on the sound thread")
{
    AmpEffect effect(usualRate);
    Tracks tracks(4800);
    tracks.fillWithNoise(0.3f);
    const TrackBlocks blocks = tracks.blocks();
    const std::size_t before = allocationsOnThisThread();
    effect.follow(Settings{}, allTracks(0.5f));
    effect.letThrough(blocks);
    effect.follow(Settings{.gain{100}, .treble{0}, .model = Model::acoustic}, allTracks(all));
    effect.letThrough(blocks);
    const AmpEffect copy = effect;
    effect.leave();
    effect.letThrough(blocks);
    CHECK(effect.isSilent());
    CHECK(allocationsOnThisThread() == before);
    CHECK_FALSE(copy.isSilent());
}
