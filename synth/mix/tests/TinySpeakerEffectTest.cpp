#include "synth/mix/TinySpeakerEffect.h"
#include "synth/mix/tests/ThroughTracks.h"
#include "tests/support/AllocationCount.h"

#include <doctest/doctest.h>

using namespace iconsequence;
using namespace iconsequence::throughtracks;

namespace {

using Speaker = TinySpeaker::Speaker;
constexpr std::array speakers{Speaker::phone, Speaker::pocketRadio, Speaker::toy, Speaker::oldTv, Speaker::megaphone};

Sound heard(const Sound& input, HeardTinySpeaker settings, double rate = usualRate, int block = 480)
{
    TinySpeakerEffect effect(rate, fullLevel);
    Tracks tracks(static_cast<int>(input.size()));
    tracks.put(0, input);
    effect.follow(settings, onlyTrack(0));
    effect.arrive();
    const auto before = allocationsOnThisThread();
    for (int frame = 0; frame < tracks.frames; frame += block)
        effect.letThrough(tracks.part(frame, std::min(block, tracks.frames - frame)));
    CHECK(allocationsOnThisThread() == before);
    return {tracks.left(0).begin(), tracks.left(0).end()};
}

double energy(const Sound& sound)
{
    return std::inner_product(sound.begin(), sound.end(), sound.begin(), 0.0);
}

} // namespace

TEST_CASE("Tiny speaker voicings have distinct impulse responses without latency and switch smoothly")
{
    for (const int rate : {44100, 48000, 88200, 96000, 176400, 192000}) {
        CAPTURE(rate);
        Sound impulse(4096);
        impulse[0] = fullLevel;
        std::vector<Sound> responses;
        Tracks tracks(rate / 4);
        tracks.put(0, tone(Wave::sine, 1, rate / 100, -10, 25));
        TinySpeakerEffect effect(rate, fullLevel);
        for (auto speaker : speakers) {
            auto response = heard(impulse, {.speaker = speaker}, rate);
            CHECK(response.front() != 0);
            for (const auto& other : responses) {
                Sound difference = response;
                std::ranges::transform(response, other, difference.begin(), std::minus{});
                CHECK(energy(difference) > 0.04 * energy(other));
            }
            responses.push_back(response);
            const int start = static_cast<int>(speaker) * (rate / 20);
            effect.follow({.speaker = speaker}, onlyTrack(0));
            effect.letThrough(tracks.part(start, rate / 20));
        }
        CHECK(sharpest(tracks.left(0)) < 0.002f);
    }
}

TEST_CASE("Tiny speaker Size lowers the passband, Dirt adds harmonics and Volume trims output")
{
    auto bass = tone(Wave::sine, 2, 480, -12, 12);
    CHECK(energy(heard(bass, {.size{100}})) > 4 * energy(heard(bass, {.size{0}})));
    auto note = tone(Wave::sine, 9, 480, -4, 12);
    const auto clean = heard(note, {.dirt{0}});
    CHECK(harmonicsOf(heard(note, {.dirt{100}}), 9, 480, 3)[2] > -30);
    CHECK(harmonicsOf(clean, 9, 480, 3)[2] < -70);
    CHECK(energy(heard(note, {.dirt{0}, .volume{-20}})) == doctest::Approx(0.01 * energy(clean)));
}

TEST_CASE("Tiny speaker battery sags under load and sputters on a fading note")
{
    auto input = tone(Wave::sine, 10, 480, -3, 60);
    for (std::size_t i = 9600; i < input.size(); ++i)
        input[i] *= 0.12f * static_cast<float>(input.size() - i) / 19200;
    const auto dying = heard(input, {.battery{0}});
    const auto fresh = heard(input, {.battery{100}});
    auto peak = [](const Sound& sound, std::size_t start) { return loudest(std::span(sound).subspan(start, 480)); };
    CHECK(peak(dying, 8000) < 0.8f * peak(dying, 480));
    CHECK(peak(dying, 8000) < peak(fresh, 8000));
    bool choked = false;
    bool returned = false;
    for (std::size_t start = 12000; start < 24000; start += 480) {
        if (peak(dying, start) < 0.05f * peak(fresh, start))
            choked = true;
        if (choked && peak(dying, start) > 0.3f * peak(fresh, start))
            returned = true;
    }
    CHECK(returned);
}

TEST_CASE("Tiny speaker Noise follows input and reaches exact silence regardless of buffer length")
{
    Sound input(24000);
    CHECK(heard(input, {.noise{100}}) == input);
    input[200] = fullLevel;
    const auto noisy = heard(input, {.noise{100}});
    CHECK(noisy == heard(input, {.noise{100}}, usualRate, 17));
    CHECK_FALSE(std::ranges::equal(noisy, heard(input, {})));
    CHECK(loudest(std::span(noisy).last(12000)) == 0);
}

TEST_CASE("Tiny speaker voicings stay within one decibel on an equal-time-per-octave sweep")
{
    Sound sweep(48000);
    double phase = 0;
    for (std::size_t frame = 0; frame < sweep.size(); ++frame) {
        const double frequency = 30 * std::exp2(9.0 * static_cast<double>(frame) / usualRate);
        phase += 2 * std::numbers::pi * frequency / usualRate;
        sweep[frame] = 0.05f * static_cast<float>(std::sin(phase));
    }
    std::vector<double> levels;
    for (auto speaker : speakers)
        levels.push_back(energy(heard(sweep, {.speaker = speaker, .dirt{0}})));
    const auto [quiet, loud] = std::ranges::minmax(levels);
    CHECK(10 * std::log10(loud / quiet) < 1);
}
