#include "synth/mix/AmpEffect.h"
#include "synth/mix/tests/ThroughTracks.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <span>

using namespace iconsequence;
using namespace iconsequence::throughtracks;

namespace {

using Model = Amp::Model;
constexpr std::initializer_list<Model> models{Model::britishCrunch, Model::acoustic, Model::metal, Model::bass,
    Model::tinyRadio, Model::americanClean, Model::americanTweed, Model::britishChime};

HeardAmp amp(Model model, int gain = 50)
{
    return asHeard(Amp{.gain = AmpGain{gain}, .model = model});
}

Sound afterwards(const Sound& sound, const HeardAmp& settings)
{
    return soundThrough<AmpEffect>(
        sound, [&](AmpEffect& effect, int) { effect.follow(settings, allTracks(all)); });
}

/// The harmonics of a tone of 400 Hz together, in decibels against the tone itself.
double dirtOf(Model model, int gain, double decibels)
{
    double sum = 0;
    for (const double level : harmonicsOf(afterwards(tone(Wave::sine, 4, 480, decibels), amp(model, gain)), 4, 480, 9))
        sum += std::pow(10, level / 10);
    const double dirt = 10 * std::log10(sum - 1);
    MESSAGE("values: model ", static_cast<int>(model), ", Gain ", gain, ", ", decibels, " dB: dirt ", dirt, " dB");
    return dirt;
}

/// How loud a quiet tone comes out against one of 1 kHz.
double against1kHz(Model model, int hundreds)
{
    const auto loudnessAt = [&](int times) {
        return loudnessOf(afterwards(tone(Wave::sine, times, 960, -40), amp(model, 0)));
    };
    const double difference = loudnessAt(2 * hundreds) - loudnessAt(20);
    MESSAGE("values: model ", static_cast<int>(model), ", ", 100 * hundreds, " Hz: ", difference, " dB");
    return difference;
}

} // namespace

TEST_CASE("each model of the amp breaks up in its own way")
{
    for (const int gain : {0, 50, 100})
        CHECK(dirtOf(Model::acoustic, gain, -6) < -40); // It stays clean.
    CHECK(dirtOf(Model::britishCrunch, 0, -6) < -15);
    CHECK(dirtOf(Model::bass, 0, -6) < -15);
    CHECK(dirtOf(Model::bass, 100, -6) > -10); // It growls when it is pushed.
    CHECK(dirtOf(Model::metal, 0, -6) > -5);   // It is never clean.
    CHECK(dirtOf(Model::metal, 50, -30) > dirtOf(Model::britishCrunch, 50, -30) + 12);
    CHECK(dirtOf(Model::tinyRadio, 0, -6) > -12);
    CHECK(dirtOf(Model::americanClean, 50, -6) < -15); // Stays clean for long.
    CHECK(dirtOf(Model::americanClean, 100, -6) > -8);
    CHECK(dirtOf(Model::americanTweed, 0, -6) > -15); // Breaks up early and softly.
    CHECK(dirtOf(Model::americanTweed, 100, -6) < -4);
    CHECK(dirtOf(Model::britishChime, 0, -6) < -15);
    CHECK(dirtOf(Model::britishChime, 100, -6) > -6);
}

TEST_CASE("each model of the amp has a loudspeaker of its own")
{
    CHECK(against1kHz(Model::britishCrunch, 1) > -4);
    CHECK(against1kHz(Model::britishCrunch, 100) < -30);
    CHECK(against1kHz(Model::acoustic, 100) > -4); // It is wide and clear.
    CHECK(against1kHz(Model::acoustic, 1) > 2);
    CHECK(against1kHz(Model::bass, 1) > 5);
    CHECK(against1kHz(Model::bass, 60) < -25);
    CHECK(against1kHz(Model::tinyRadio, 2) < -30);
    CHECK(against1kHz(Model::tinyRadio, 60) < -30);
    CHECK(against1kHz(Model::metal, 30) > 6);
    CHECK(against1kHz(Model::americanClean, 5) < -3);  // Scooped mids.
    CHECK(against1kHz(Model::americanClean, 46) > 5);  // Glassy highs.
    CHECK(against1kHz(Model::americanTweed, 1) < -12); // Small warm box.
    CHECK(against1kHz(Model::americanTweed, 23) < -6);
    CHECK(against1kHz(Model::britishChime, 1) < -18);  // Tight low end, bright jangle.
    CHECK(against1kHz(Model::britishChime, 23) > 3);
}

TEST_CASE("Gain in the acoustic amp evens out loud and quiet notes, and at 0% it leaves them alone")
{
    const auto distanceAt = [](int gain) {
        const auto loudnessAt = [&](double decibels) {
            return loudnessOf(afterwards(tone(Wave::sine, 4, 480, decibels), amp(Model::acoustic, gain)));
        };
        const double distance = loudnessAt(-6) - loudnessAt(-36);
        MESSAGE("values: Gain ", gain, ": notes 30 dB apart come out ", distance, " dB apart");
        return distance;
    };
    CHECK(std::abs(distanceAt(0) - 30) < 0.5);
    CHECK(distanceAt(50) < 23);
    CHECK(distanceAt(100) < 14);
    CHECK(distanceAt(100) > 9);
}

TEST_CASE("the acoustic amp releases a loud note smoothly across 200 ms of silence")
{
    const auto quietLevel = [](int gap) {
        Sound sound = tone(Wave::sine, 4, 480, 0);
        sound.resize(sound.size() + static_cast<std::size_t>(gap));
        const Sound quiet = tone(Wave::sine, 4, 480, -40);
        sound.insert(sound.end(), quiet.begin(), quiet.end());
        const Sound after = afterwards(sound, amp(Model::acoustic, 100));
        return loudnessOf(std::span(after).last(quiet.size()));
    };
    CHECK(std::abs(quietLevel(9840) - quietLevel(9360)) < 1.0);
}

TEST_CASE("the acoustic amp leaves a sound where it is between the two sides")
{
    const Sound sound = tone(Wave::saw, 2, 480, -6);
    AmpEffect effect(usualRate);
    Tracks tracks(static_cast<int>(sound.size()));
    tracks.put(0, sound);
    for (float& sample : tracks.right(0))
        sample *= 0.1f;
    run(effect, tracks, [&](int) { effect.follow(amp(Model::acoustic, 100), allTracks(all)); });
    CHECK(std::abs(loudnessOf(tracks.left(0)) - loudnessOf(tracks.right(0)) - 20) < 0.1);
}

TEST_CASE("Gain changes the loudness of no model by much")
{
    for (const Model model : models)
        for (const int times : {2, 4}) {
            const Sound sound = tone(Wave::saw, times, 480, -8);
            const double before = loudnessOf(sound);
            for (const int gain : {0, 25, 50, 75, 100}) {
                const double change = loudnessOf(afterwards(sound, amp(model, gain))) - before;
                MESSAGE("values: model ", static_cast<int>(model), ", ", 100 * times, " Hz, Gain ", gain, ": ", change);
                CHECK(std::abs(change) < 12); // The makeup fits our own sounds best, and not each plain wave.
            }
        }
}

TEST_CASE("no model brings up false tones or a direct current")
{
    for (const Model model : models) {
        CAPTURE(static_cast<int>(model));
        for (const int hundreds : {11, 23}) {
            const double most = falseTones(
                afterwards(tone(Wave::saw, hundreds, 480, -6), amp(model, 100)), hundreds, 480, usualRate);
            MESSAGE("values: model ", static_cast<int>(model), ", ", 100 * hundreds, " Hz: ", most, " dB");
            CHECK(most < -55);
        }
        const Sound after = afterwards(tone(Wave::saw, 1, 480, 0, 200), amp(model, 60));
        CHECK(inDecibels(std::abs(tonesOf(after, 480)[0]) / fullLevel) < -80);
    }
}

TEST_CASE("a model that comes in while a note sounds is soon the only one")
{
    const Sound sound = tone(Wave::saw, 2, 480, -6);
    for (const Model model : models) {
        CAPTURE(static_cast<int>(model));
        const Model before = model == Model::metal ? Model::bass : Model::metal;
        // The last choice counts, also when it comes while two of them sound.
        const Sound changed = soundThrough<AmpEffect>(sound, [&](AmpEffect& effect, int frame) {
            effect.follow(amp(frame < 9600 ? before : frame < 10080 ? Model::tinyRadio : model), allTracks(all));
        });
        const Sound always = afterwards(sound, amp(model));
        double most = 0;
        for (std::size_t frame = sound.size() - 4800; frame < sound.size(); ++frame)
            most = std::max(most, std::abs(static_cast<double>(changed[frame]) - always[frame]));
        CHECK(most < 0.001 * loudest(always));
    }
}
