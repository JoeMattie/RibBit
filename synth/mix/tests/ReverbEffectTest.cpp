#include "synth/mix/ReverbEffect.h"

#include "core/playback/Timing.h"
#include "tests/support/AllocationCount.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstddef>
#include <iterator>
#include <numbers>
#include <random>
#include <span>
#include <string>
#include <utility>
#include <vector>

using namespace iconsequence;

namespace {

constexpr double sampleRate = 48000;
constexpr double usualStep = 6000; ///< In frames, at 120 beats per minute.

/// As loud as the sound itself, and no tones are taken away.
constexpr Reverb plain{.gap = ReverbGap{0},
    .lowCut = LowCut{LowCut::lowest},
    .highCut = HighCut{HighCut::highest},
    .volume = Volume{100}};

struct Sound {
    explicit Sound(std::size_t frames) : left(frames), right(frames) {}

    void append(const Sound& more)
    {
        left.insert(left.end(), more.left.begin(), more.left.end());
        right.insert(right.end(), more.right.begin(), more.right.end());
    }

    std::vector<float> left;
    std::vector<float> right;
};

std::size_t framesIn(double seconds, double rate = sampleRate)
{
    return static_cast<std::size_t>(std::lround(seconds * rate));
}

Sound silent(double seconds, double rate = sampleRate)
{
    return Sound(framesIn(seconds, rate));
}

Sound tone(double hertz, double seconds, float loudness = 1, double rate = sampleRate)
{
    Sound sound(framesIn(seconds, rate));
    for (std::size_t frame = 0; frame < sound.left.size(); ++frame)
        sound.left[frame] = sound.right[frame] = loudness
            * static_cast<float>(std::sin(2 * std::numbers::pi * hertz * static_cast<double>(frame) / rate));
    return sound;
}

/// The same on both sides. Its samples lie between -1 and 1.
Sound noise(double seconds, double rate = sampleRate)
{
    std::mt19937 dice(1);
    Sound sound(framesIn(seconds, rate));
    for (std::size_t frame = 0; frame < sound.left.size(); ++frame)
        sound.left[frame] = sound.right[frame] = static_cast<float>(dice() % 2001) / 1000 - 1;
    return sound;
}

/// What comes back from this sound, in blocks of this size.
Sound reverbOf(
    ReverbEffect& effect, const Reverb& reverb, Sound sound, int block = 512, double stepFrames = usualStep)
{
    Sound heard(sound.left.size());
    const StereoBlock in{sound.left, sound.right};
    const StereoBlock out{heard.left, heard.right};
    for (int done = 0; done < in.frames(); done += block) {
        const int frames = std::min(block, in.frames() - done);
        effect.follow(asHeard(reverb), stepFrames);
        effect.addTo(out.part(done, frames), in.part(done, frames));
    }
    return heard;
}

Sound reverbOf(const Reverb& reverb, Sound sound)
{
    ReverbEffect effect(sampleRate);
    return reverbOf(effect, reverb, std::move(sound));
}

float loudest(std::span<const float> sound)
{
    float most = 0;
    for (const float sample : sound)
        most = std::max(most, std::abs(sample));
    return most;
}

float loudest(const Sound& sound)
{
    return std::max(loudest(sound.left), loudest(sound.right));
}

float steepest(std::span<const float> sound)
{
    float most = 0;
    for (std::size_t frame = 1; frame < sound.size(); ++frame)
        most = std::max(most, std::abs(sound[frame] - sound[frame - 1]));
    return most;
}

std::span<const float> between(const std::vector<float>& sound, double from, double to, double rate = sampleRate)
{
    return std::span(sound).subspan(framesIn(from, rate), framesIn(to, rate) - framesIn(from, rate));
}

/// The usual measure of level, in decibels. A sample of 1 that does not move has 0.
double level(std::span<const float> sound)
{
    double sum = 0;
    for (const float sample : sound)
        sum += static_cast<double>(sample) * sample;
    return 10 * std::log10(sum / static_cast<double>(sound.size()));
}

/// The same with high tones much louder than low ones: 12 dB for each octave.
double brightness(std::span<const float> sound)
{
    std::vector<float> steps;
    for (std::size_t frame = 2; frame < sound.size(); ++frame)
        steps.push_back(sound[frame] - 2 * sound[frame - 1] + sound[frame - 2]);
    return level(steps);
}

/// How loud the tones next to this one are, in decibels.
double levelAround(double hertz, std::span<const float> sound)
{
    const std::size_t window = framesIn(0.025);
    std::vector<std::complex<double>> sums(1);
    for (std::size_t frame = 0; frame < sound.size(); ++frame)
        sums.push_back(sums.back() + static_cast<double>(sound[frame])
                * std::polar(1.0, -2 * std::numbers::pi * hertz * static_cast<double>(frame) / sampleRate));
    double energy = 0;
    for (std::size_t frame = window; frame < sums.size(); ++frame)
        energy += std::norm((sums[frame] - sums[frame - window]) / static_cast<double>(window));
    return 10 * std::log10(2 * energy / static_cast<double>(sums.size() - window));
}

Reverb frozen(Reverb reverb)
{
    reverb.isFrozen = true;
    return reverb;
}

/// Where the first sample is that is not 0, in seconds.
double startOf(const std::vector<float>& sound)
{
    const auto first = std::ranges::find_if(sound, [](float sample) { return sample != 0; });
    return static_cast<double>(first - sound.begin()) / sampleRate;
}

} // namespace

TEST_CASE("nothing comes without a sound, and the end of a reverb is silent to the last sample")
{
    ReverbEffect effect(sampleRate);
    CHECK(effect.isSilent());
    CHECK(loudest(reverbOf(effect, plain, silent(0.5))) == 0.0f);
    CHECK(loudest(reverbOf(effect, plain, tone(200, 0.5, 0.000009f))) == 0.0f); // Nobody can hear that.
    CHECK(effect.isSilent());

    Reverb reverb = plain;
    reverb.length = ReverbLength{300};
    CHECK(loudest(reverbOf(effect, reverb, noise(0.1))) > 0.1f);
    CHECK_FALSE(effect.isSilent());
    const Sound tail = reverbOf(effect, reverb, silent(1.5));
    CHECK(effect.isSilent());
    CHECK(loudest(between(tail.left, 1, 1.5)) == 0.0f);
    CHECK(loudest(between(tail.right, 1, 1.5)) == 0.0f);
}

TEST_CASE("Gap is the time before the reverb, and it is not silent in between")
{
    Reverb reverb = plain;
    for (const int length : {ReverbLength::lowest, 1800, ReverbLength::highest}) {
        CAPTURE(length);
        reverb.length = ReverbLength{length};
        for (const int gap : {25, 100, ReverbGap::highest}) {
            reverb.gap = ReverbGap{gap};
            CHECK(startOf(reverbOf(reverb, noise(0.4)).left) == doctest::Approx(gap / 1000.0).epsilon(0.0001));
        }
        reverb.gap = ReverbGap{0};
        CHECK(startOf(reverbOf(reverb, noise(0.4)).left) < 0.023); // As soon as it can.
    }

    reverb.length = plain.length;
    reverb.gap = ReverbGap{250};
    ReverbEffect effect(sampleRate);
    Sound click = silent(0.24);
    click.left[0] = 1;
    CHECK(loudest(reverbOf(effect, reverb, click)) == 0.0f);
    CHECK_FALSE(effect.isSilent());
    CHECK(loudest(reverbOf(effect, reverb, silent(0.1))) > 0.0f);
}

TEST_CASE("with Gap sync, the gap is so many steps and follows the tempo")
{
    Reverb reverb = plain;
    reverb.gapSteps = ReverbGapSteps{15};
    const auto startAt = [&](double stepFrames) {
        ReverbEffect effect(sampleRate);
        return startOf(reverbOf(effect, reverb, noise(2), 512, stepFrames).left);
    };
    const double start = startAt(usualStep);
    CHECK(startAt(2 * usualStep) == start); // Gap sync is off.
    reverb.gapSync = true;
    CHECK(startAt(usualStep) == doctest::Approx(0.1875).epsilon(0.0001));
    CHECK(startAt(2 * usualStep) == doctest::Approx(0.375).epsilon(0.0001));
    const double slowest = 2 * framesPerStep(Tempo{Tempo::lowest}, sampleRate); // At half speed.
    reverb.gapSteps = ReverbGapSteps{ReverbGapSteps::highest};
    CHECK(startAt(slowest) == doctest::Approx(1.5).epsilon(0.0001));
}

TEST_CASE("Length is the time in which it gets 60 dB quieter")
{
    const std::vector<std::pair<int, double>> all{{ReverbLength::lowest, sampleRate}, {600, sampleRate},
        {1800, sampleRate}, {ReverbLength::highest, sampleRate}, {600, 44100}, {600, 96000}};
    for (const auto& [milliseconds, rate] : all) {
        CAPTURE(milliseconds);
        CAPTURE(rate);
        Reverb reverb = plain;
        reverb.length = ReverbLength{milliseconds};
        const double seconds = milliseconds / 1000.0;
        ReverbEffect effect(rate);
        reverbOf(effect, reverb, noise(std::min(1.0, seconds), rate));
        const std::vector<float> tail = reverbOf(effect, reverb, silent(seconds, rate)).left;
        const double early = level(between(tail, 0.1 * seconds, 0.3 * seconds, rate));
        const double late = level(between(tail, 0.6 * seconds, 0.8 * seconds, rate));
        CHECK(early - late == doctest::Approx(30).epsilon(0.13)); // Half of the length lies between them.
    }
}

TEST_CASE("the longest reverb after a loud sound has ended before an export stops waiting for it")
{
    Reverb reverb = plain;
    reverb.length = ReverbLength{ReverbLength::highest};
    reverb.gapSync = true;
    reverb.gapSteps = ReverbGapSteps{ReverbGapSteps::highest};
    const double slowest = framesPerStep(Tempo{Tempo::lowest}, sampleRate);
    ReverbEffect effect(sampleRate);
    reverbOf(effect, reverb, noise(2), 512, slowest);
    reverbOf(effect, reverb, silent(6), 512, slowest);
    CHECK_FALSE(effect.isSilent());
    reverbOf(effect, reverb, silent(4), 512, slowest);
    CHECK(effect.isSilent());
}

TEST_CASE("a steady sound comes back about as loud as it is, with every Length, and Volume makes it quieter")
{
    const Sound steady = noise(3);
    for (const int milliseconds : {ReverbLength::lowest, 600, 1800, ReverbLength::highest}) {
        CAPTURE(milliseconds);
        Reverb reverb = plain;
        reverb.length = ReverbLength{milliseconds};
        const Sound heard = reverbOf(reverb, steady);
        CHECK(level(between(heard.left, 2, 3)) - level(steady.left) == doctest::Approx(-3).epsilon(0.7));
        CHECK(level(between(heard.right, 2, 3)) - level(steady.right) == doctest::Approx(-3).epsilon(0.7));
    }

    Reverb half = plain;
    half.volume = Volume{50};
    const Sound whole = reverbOf(plain, noise(0.2));
    const Sound quieter = reverbOf(half, noise(0.2));
    CHECK(loudest(quieter) == doctest::Approx(loudest(whole) / 2).epsilon(0.0001));
    half.volume = Volume{0};
    CHECK(loudest(reverbOf(half, noise(0.2))) == 0.0f);
}

TEST_CASE("it says how loud it is without what it is added to, and sounds the same as when nobody asks")
{
    Reverb quieter = plain;
    quieter.volume = Volume{40};
    Sound sound = noise(0.3);
    const Sound alone = reverbOf(quieter, sound);
    for (const float before : {0.0f, 5.0f}) {
        ReverbEffect effect(sampleRate);
        effect.follow(asHeard(quieter), usualStep);
        Sound heard(sound.left.size());
        std::ranges::fill(heard.left, before);
        std::ranges::fill(heard.right, before);
        float most = 0;
        effect.addTo({heard.left, heard.right}, {sound.left, sound.right}, {}, &most);
        CHECK(most > 0.01f);
        CHECK(most == loudest(alone));
        if (before == 0) {
            CHECK(heard.left == alone.left);
            CHECK(heard.right == alone.right);
        }
    }
}

TEST_CASE("Low cut takes low tones away, High cut high ones, and neither changes much for the others")
{
    const auto levelOf = [](double hertz, int lowCut, int highCut) {
        Reverb reverb = plain;
        reverb.length = ReverbLength{600};
        reverb.lowCut = LowCut{lowCut};
        reverb.highCut = HighCut{highCut};
        return level(between(reverbOf(reverb, tone(hertz, 1.5)).left, 0.5, 1.5));
    };
    const double low = levelOf(60, 20, 20000);
    CHECK(levelOf(60, 200, 20000) < low - 9);
    CHECK(levelOf(60, 1000, 20000) < low - 22);
    CHECK(levelOf(60, 20, 2000) > low - 1);

    const double high = levelOf(8000, 20, 20000);
    CHECK(levelOf(8000, 20, 6000) < high - 4);
    CHECK(levelOf(8000, 20, 1000) < high - 18);
    CHECK(levelOf(8000, 200, 20000) > high - 1);
}

TEST_CASE("high tones end sooner than low ones")
{
    const auto lossIn = [](double hertz) {
        Reverb reverb = plain;
        reverb.length = ReverbLength{1000};
        reverb.highCut = HighCut{4000};
        ReverbEffect effect(sampleRate);
        reverbOf(effect, reverb, tone(hertz, 0.5));
        const std::vector<float> tail = reverbOf(effect, reverb, silent(0.6)).left;
        return level(between(tail, 0.05, 0.15)) - level(between(tail, 0.35, 0.45));
    };
    CHECK(lossIn(300) < 26);
    CHECK(lossIn(4000) > 28);
}

TEST_CASE("it says how fast a tone ends, as it is in the sound")
{
    constexpr double played = 0.5; // In seconds, like all that follows.
    constexpr double begin = 0.05;
    constexpr double piece = 0.1;
    // One tone alone gets louder and quieter in a room. Many beside each other end evenly.
    const auto tonesAround = [](double hertz) {
        constexpr int count = 24;
        Sound sum = silent(played);
        for (int number = 0; number < count; ++number) {
            const double away = 0.1 * (number / (count - 1.0) - 0.5);
            const Sound one = tone(hertz * (1 + away), played, 1.0f / count);
            for (std::size_t frame = 0; frame < sum.left.size(); ++frame) {
                sum.left[frame] += one.left[frame];
                sum.right[frame] += one.right[frame];
            }
        }
        return sum;
    };
    for (const double hertz : {250.0, 1200.0, 3500.0, 7000.0}) {
        const Sound sound = tonesAround(hertz);
        for (const int length : {500, 1800, 5000})
            for (const int highCut : {2000, 6300}) {
                CAPTURE(hertz);
                CAPTURE(length);
                CAPTURE(highCut);
                Reverb reverb = plain;
                reverb.length = ReverbLength{length};
                reverb.highCut = HighCut{highCut};
                const double said = decibelsLostPerSecond(reverb, hertz, sampleRate);
                const double apart = std::min(length / 1000.0, 40 / said) / 2; // While it is loud enough.
                Sound withEnd = sound;
                withEnd.append(silent(begin + apart + 2 * piece));
                const Sound heard = reverbOf(reverb, std::move(withEnd));
                const auto levelAt = [&](double seconds) { // Of both sides together.
                    const double from = played + seconds;
                    std::vector<float> both;
                    for (const auto& side : {heard.left, heard.right})
                        std::ranges::copy(between(side, from, from + piece), std::back_inserter(both));
                    return level(both);
                };
                CHECK((levelAt(begin) - levelAt(begin + apart)) / apart == doctest::Approx(said).epsilon(0.2));
            }
    }
}

TEST_CASE("a sound on one side comes back on both, and the two sides are different")
{
    for (const bool isLeft : {true, false}) {
        Sound sound = noise(1);
        std::ranges::fill(isLeft ? sound.right : sound.left, 0.0f);
        const Sound heard = reverbOf(plain, sound);
        const double left = level(between(heard.left, 0.5, 1));
        const double right = level(between(heard.right, 0.5, 1));
        CHECK(left > -20);
        CHECK(left == doctest::Approx(right).epsilon(0.15));
    }

    const Sound middle = reverbOf(plain, noise(1));
    double together = 0;
    double alone = 0;
    for (std::size_t frame = framesIn(0.2); frame < middle.left.size(); ++frame) {
        together += static_cast<double>(middle.left[frame]) * middle.right[frame];
        alone += static_cast<double>(middle.left[frame]) * middle.left[frame];
    }
    CHECK(std::abs(together / alone) < 0.1);
}

TEST_CASE("nothing that changes while it sounds makes a jump")
{
    const Reverb start{.length = ReverbLength{1500}, .volume = Volume{100}};
    struct Change {
        std::string name;
        std::vector<Reverb> settings;
    };
    const auto with = [&](auto change) {
        Reverb reverb = start;
        change(reverb);
        return reverb;
    };
    const auto held = [](const Reverb& last, int turns) {
        std::vector<Reverb> settings(static_cast<std::size_t>(turns), frozen(last));
        settings.push_back(last);
        return settings;
    };
    std::vector<Reverb> dragged;
    for (int turn = 0; turn < 60; ++turn)
        dragged.push_back(with([&](Reverb& reverb) {
            reverb.length = ReverbLength{200 + turn * 80};
            reverb.gap = ReverbGap{turn * 4};
        }));
    const std::vector<Change> all{
        {"longer", {with([](Reverb& reverb) { reverb.length = ReverbLength{5000}; })}},
        {"shorter", {with([](Reverb& reverb) { reverb.length = ReverbLength{200}; })}},
        {"gap", {with([](Reverb& reverb) { reverb.gap = ReverbGap{200}; })}},
        {"gap sync", {with([](Reverb& reverb) { reverb.gapSync = true; })}},
        {"low cut", {with([](Reverb& reverb) { reverb.lowCut = LowCut{1000}; })}},
        {"high cut", {with([](Reverb& reverb) { reverb.highCut = HighCut{200}; })}},
        {"volume", {with([](Reverb& reverb) { reverb.volume = Volume{0}; })}},
        {"held", {frozen(start)}},
        {"let go", {frozen(start), start}},
        {"let go after a while", held(start, 60)},
        {"let go with another Length", held(with([](Reverb& reverb) { reverb.length = ReverbLength{5000}; }), 60)},
        {"dragged", dragged},
        {"dragged back", {dragged.rbegin(), dragged.rend()}},
    };
    for (const double rate : {44100.0, 48000.0, 96000.0}) {
        CAPTURE(rate);
        const auto steady = [&](double seconds) { return tone(100, seconds, 0.5f, rate); };
        ReverbEffect still(rate);
        const float usual = steepest(reverbOf(still, start, steady(1)).left);
        REQUIRE(usual > 0.001f);
        for (const Change& each : all) {
            CAPTURE(each.name);
            ReverbEffect effect(rate);
            Sound heard = reverbOf(effect, start, steady(0.5));
            for (const Reverb& reverb : each.settings)
                heard.append(reverbOf(effect, reverb, steady(0.01)));
            heard.append(reverbOf(effect, each.settings.back(), steady(0.5)));
            CHECK(steepest(heard.left) < 2 * usual);
            CHECK(steepest(heard.right) < 2 * usual);
        }
    }
}

TEST_CASE("a Volume that automation slides is never later than one of its values")
{
    const Sound sound = noise(0.5);
    const auto inPieces = [&](auto volumeOf) {
        ReverbEffect effect(sampleRate);
        HeardReverb reverb = asHeard(plain);
        Sound in = sound;
        Sound heard(in.left.size());
        const StereoBlock from{in.left, in.right};
        const StereoBlock to{heard.left, heard.right};
        for (int done = 0; done + framesPerSlide <= from.frames(); done += framesPerSlide) {
            reverb.volume = {volumeOf(done), true};
            effect.follow(reverb, usualStep);
            effect.addTo(to.part(done, framesPerSlide), from.part(done, framesPerSlide));
        }
        return heard.left;
    };
    const auto end = static_cast<float>(framesIn(0.5));
    const auto fading = [end](int frame) { return 100 - 100 * static_cast<float>(frame) / end; };
    const std::vector<float> full = inPieces([](int) { return 100.0f; });
    const std::vector<float> faded = inPieces(fading);
    float furthest = 0;
    for (std::size_t frame = framesPerSlide - 1; frame < full.size() - framesPerSlide; frame += framesPerSlide) {
        const float wanted = full[frame] * fading(static_cast<int>(frame) - framesPerSlide + 1) / 100;
        furthest = std::max(furthest, std::abs(faded[frame] - wanted));
    }
    CHECK(loudest(full) > 0.1f);
    CHECK(furthest < 0.0001f);
}

/// What comes back while `settingsAt` says for each piece of a slide how the reverb is now.
template <typename SettingsAt>
Sound reverbInPieces(double rate, Sound sound, SettingsAt settingsAt)
{
    ReverbEffect effect(rate);
    Sound heard(sound.left.size());
    const StereoBlock in{sound.left, sound.right};
    const StereoBlock out{heard.left, heard.right};
    for (int done = 0; done < in.frames(); done += framesPerSlide) {
        const int frames = std::min(framesPerSlide, in.frames() - done);
        effect.follow(settingsAt(done / rate), usualStep);
        effect.addTo(out.part(done, frames), in.part(done, frames));
    }
    return heard;
}

TEST_CASE("nothing that automation slides makes a jump, in a short time or a long one")
{
    constexpr double seconds = 2;
    for (const auto& [rate, way] : {std::pair(44100.0, 0.05), {48000.0, 0.05}, {48000.0, 1.0}, {96000.0, 0.05}}) {
        CAPTURE(rate);
        CAPTURE(way);
        const Sound held = tone(100, seconds, 0.5f, rate);
        const HeardReverb start = asHeard(Reverb{.length = ReverbLength{1500}, .volume = Volume{100}});
        for (const std::string which : {"Length", "Length, down", "Low cut", "High cut", "all"}) {
            CAPTURE(which);
            const Sound heard = reverbInPieces(rate, held, [&](double second) {
                const double share = std::clamp((second - 0.5) / way, 0.0, 1.0);
                const auto onTheWay = [&](double from, double to) {
                    return HeardValue{static_cast<float>(from * std::pow(to / from, share)), share > 0};
                };
                HeardReverb now = start;
                if (which == "Length, down")
                    now.length = onTheWay(1500, ReverbLength::lowest);
                if (which == "Length" || which == "all")
                    now.length = onTheWay(1500, ReverbLength::highest);
                if (which == "Low cut" || which == "all")
                    now.lowCut = onTheWay(LowCut::lowest, 1000);
                if (which == "High cut" || which == "all")
                    now.highCut = onTheWay(8000, HighCut::lowest);
                return now;
            });
            // The tone gets louder and quieter on the way, and is no steeper than that at any time.
            const double steepness = 2 * std::numbers::pi * 100 / rate;
            for (const auto* side : {&heard.left, &heard.right})
                for (double from = 0.4; from < seconds - 0.05; from += 0.05) {
                    const auto sound = between(*side, from, from + 0.05, rate);
                    CHECK(steepest(sound) < 1.5 * steepness * std::max(loudest(sound), 0.02f));
                }
        }
    }
}

TEST_CASE("what a person moves while another setting slides takes as long as at any other time")
{
    const auto heard = [](bool lengthSlides) {
        return reverbInPieces(sampleRate, noise(0.5), [&](double second) {
            HeardReverb reverb = asHeard(Reverb{.volume = Volume{100}});
            reverb.length.slides = lengthSlides;
            if (second > 0.2)
                reverb.highCut = {static_cast<float>(HighCut::lowest)};
            return reverb;
        });
    };
    CHECK((heard(true).left == heard(false).left));
}

TEST_CASE("sixteen gains arrive in time for the next value of a slide, but never cut a longer way short")
{
    Sixteen one{};
    one.fill(1);
    Sixteen two{};
    two.fill(2);
    const auto framesToArrive = [](SmoothSixteen& gains, const Sixteen& target) {
        int frames = 1;
        while (gains.next() != target && frames < 5000)
            ++frames;
        return frames;
    };
    SmoothSixteen gains;
    gains.follow(one, false, 960);
    CHECK(framesToArrive(gains, one) == 960);
    gains.follow(two, true, 960);
    CHECK(framesToArrive(gains, two) == framesPerSlide);

    gains.follow(one, false, 960);
    gains.next();
    gains.follow(one, false, 960); // It is on its way there already.
    gains.follow(two, true, 960);
    CHECK(framesToArrive(gains, two) == 959);
}

TEST_CASE("another tempo moves a gap in steps without a jump")
{
    const Reverb reverb{.gapSync = true, .gapSteps = ReverbGapSteps{10}, .volume = Volume{100}};
    ReverbEffect still(sampleRate);
    const Sound steady = reverbOf(still, reverb, tone(100, 1, 0.5f));
    const float usual = std::max(steepest(steady.left), steepest(steady.right));
    ReverbEffect effect(sampleRate);
    Sound heard = reverbOf(effect, reverb, tone(100, 0.5, 0.5f));
    for (const double stepFrames : {9000.0, 3000.0, 6500.0})
        heard.append(reverbOf(effect, reverb, tone(100, 0.2, 0.5f), 512, stepFrames));
    CHECK(steepest(heard.left) < 2 * usual);
    CHECK(steepest(heard.right) < 2 * usual);
}

TEST_CASE("a Length that goes up and down all the time under a loud sound never makes it grow")
{
    ReverbEffect effect(sampleRate);
    const Sound loud = noise(0.02);
    float most = 0;
    for (int turn = 0; turn < 500; ++turn) {
        Reverb reverb = plain;
        reverb.length = ReverbLength{turn % 2 == 0 ? ReverbLength::highest : 3000};
        most = std::max(most, loudest(reverbOf(effect, reverb, loud)));
    }
    CHECK(most > 0.5f);
    CHECK(most < 6);
}

TEST_CASE("a Gap that gets much shorter while nothing is heard yet ends that reverb, and the next sound has one")
{
    Reverb reverb = plain;
    reverb.length = ReverbLength{200};
    reverb.gap = ReverbGap{250};
    ReverbEffect effect(sampleRate);
    reverbOf(effect, reverb, noise(0.01));
    CHECK(loudest(reverbOf(effect, reverb, silent(0.1))) == 0.0f);
    reverb.gap = ReverbGap{0};
    CHECK(loudest(reverbOf(effect, reverb, silent(0.1))) < 0.00001f);
    CHECK(effect.isSilent());
    CHECK(loudest(reverbOf(effect, reverb, noise(0.05))) > 0.1f);
}

TEST_CASE("freezing again after the turns fade gives the same sound at every block size")
{
    const auto twice = [](int block) {
        ReverbEffect effect(sampleRate);
        reverbOf(effect, plain, noise(0.2), block);
        reverbOf(effect, frozen(plain), silent(0.123), block);
        reverbOf(effect, plain, noise(1.5), block);
        return reverbOf(effect, frozen(plain), silent(0.5), block).left;
    };
    CHECK(twice(512) == twice(1));
}

TEST_CASE("blocks of any size give the same samples, however sounds, pauses and settings follow each other")
{
    struct Piece {
        Reverb reverb;
        double stepFrames;
        double seconds;
        bool isPause;
    };
    std::mt19937 dice(7);
    const auto roll = [&](int from, int to) { return from + static_cast<int>(dice() % (to - from + 1)); };
    std::vector<Piece> pieces;
    for (int number = 0; number < 80; ++number) {
        const double seconds = roll(1, 60) / 1000.0;
        const bool isPause = roll(0, 2) > 0;
        pieces.push_back({{.length = ReverbLength{roll(200, number % 2 == 0 ? 300 : 900)},
                              .gapSync = roll(0, 3) == 0,
                              .gap = ReverbGap{roll(0, 3) * 60},
                              .gapSteps = ReverbGapSteps{roll(1, 20)},
                              .lowCut = LowCut{roll(20, 1000)},
                              .highCut = HighCut{roll(200, 9000)},
                              .volume = Volume{roll(0, 100)},
                              .shimmer = ShimmerAmount{number % 3 == 0 ? 0 : number},
                              .isFrozen = number % 7 == 3},
            roll(2000, 7000) * 1.0, isPause && number % 10 == 0 ? 1.2 : seconds, isPause});
    }
    const auto inBlocksOf = [&](int block, double rate) {
        ReverbEffect effect(rate);
        Sound all(0);
        int ends = 0;
        for (const Piece& piece : pieces) {
            const bool wasSilent = effect.isSilent();
            const Sound sound = piece.isPause ? silent(piece.seconds, rate) : noise(piece.seconds, rate);
            all.append(reverbOf(effect, piece.reverb, sound, block, piece.stepFrames));
            ends += !wasSilent && effect.isSilent() ? 1 : 0;
        }
        CHECK(ends > 3);
        return std::pair(all.left, all.right);
    };
    const auto whole = inBlocksOf(1 << 20, sampleRate);
    CHECK(loudest(whole.first) > 0.1f);
    for (const int block : {1, 77, 512})
        CHECK(inBlocksOf(block, sampleRate) == whole);
    for (const double rate : {44100.0, 96000.0})
        CHECK(inBlocksOf(77, rate) == inBlocksOf(1 << 20, rate));
}

TEST_CASE("after an end it is like a new one, so that Play and an export give the same")
{
    ReverbEffect used(sampleRate);
    SUBCASE("of a sound") { reverbOf(used, plain, noise(0.3)); }
    SUBCASE("of one with Shimmer")
    {
        Reverb bright = plain;
        bright.shimmer = ShimmerAmount{100};
        reverbOf(used, bright, noise(0.5));
    }
    SUBCASE("of one that is held")
    {
        reverbOf(used, plain, noise(0.3));
        reverbOf(used, frozen(plain), noise(0.3));
    }
    SUBCASE("while Freeze keeps a sound out") { reverbOf(used, frozen(plain), noise(0.3)); }
    used.clear();
    CHECK(used.isSilent());
    CHECK(loudest(reverbOf(used, plain, silent(0.3))) == 0.0f);
    const Sound again = reverbOf(used, plain, noise(0.3));
    const Sound first = reverbOf(plain, noise(0.3));
    CHECK(again.left == first.left);
    CHECK(again.right == first.right);
}

TEST_CASE("a held reverb is as loud and as bright after 30 seconds as after one")
{
    Reverb reverb{.highCut = HighCut{HighCut::highest}};
    SUBCASE("with a middle Length") {}
    SUBCASE("in the smallest room") { reverb.length = ReverbLength{ReverbLength::lowest}; }
    SUBCASE("with Shimmer") { reverb.shimmer = ShimmerAmount{100}; }
    ReverbEffect effect(sampleRate);
    reverbOf(effect, reverb, noise(1));
    const Sound sound = reverbOf(effect, frozen(reverb), silent(31));
    for (const auto* side : {&sound.left, &sound.right}) {
        const auto early = between(*side, 1, 2), late = between(*side, 30, 31);
        CHECK(level(early) > -40);
        CHECK(std::abs(level(late) - level(early)) < 1);
        CHECK(std::abs(brightness(late) - brightness(early)) < 1);
    }
}

TEST_CASE("while a reverb is held, nothing new gets one, but what came before still does after its Gap")
{
    Reverb reverb = plain;
    reverb.gap = ReverbGap{ReverbGap::highest};
    ReverbEffect one(sampleRate), other(sampleRate);
    for (ReverbEffect* effect : {&one, &other}) {
        CHECK(loudest(reverbOf(*effect, reverb, noise(0.1))) == 0.0f);
        CHECK(loudest(reverbOf(*effect, frozen(reverb), silent(0.1))) == 0.0f);
    }
    const Sound held = reverbOf(one, frozen(reverb), silent(1));
    const Sound withMore = reverbOf(other, frozen(reverb), noise(1));
    CHECK(level(between(held.left, 0.5, 1)) > -40);
    CHECK(withMore.left == held.left);
    CHECK(withMore.right == held.right);
}

TEST_CASE("a held reverb takes no notice of Length, Gap and the cuts, and rings out with them when it is let go")
{
    const Reverb start{.length = ReverbLength{3000}};
    const Reverb wanted{.length = ReverbLength{500},
        .gap = ReverbGap{100},
        .lowCut = LowCut{900},
        .highCut = HighCut{900}};
    ReverbEffect one(sampleRate), other(sampleRate);
    for (ReverbEffect* effect : {&one, &other}) {
        reverbOf(*effect, start, noise(1));
        reverbOf(*effect, frozen(start), silent(0.1));
    }
    const Sound held = reverbOf(one, frozen(start), silent(1));
    CHECK(reverbOf(other, frozen(wanted), silent(1)).left == held.left);
    const Sound tail = reverbOf(other, wanted, silent(0.6));
    CHECK(level(between(tail.left, 0, 0.05)) - level(between(tail.left, 0.25, 0.3)) > 25);
    CHECK(level(between(tail.left, 0.5, 0.6)) < level(held.left) - 50);
}

TEST_CASE("a zero crossing while an empty reverb opens does not cut short the fade")
{
    const auto released = [](int block) {
        ReverbEffect effect(sampleRate);
        reverbOf(effect, frozen(plain), noise(0.1));
        Sound input = noise(0.2);
        input.left.front() = input.right.front() = 0;
        return reverbOf(effect, plain, input, block).left;
    };
    CHECK(released(1) == released(512));
}

TEST_CASE("a reverb that is held while it is empty stays silent, and has its reverb again when it is let go")
{
    ReverbEffect effect(sampleRate);
    CHECK(loudest(reverbOf(effect, frozen(plain), tone(100, 0.5))) == 0.0f);
    CHECK(effect.isSilent());
    const Sound sound = reverbOf(effect, plain, tone(100, 0.5)); // It goes on in the middle of the tone.
    const Sound usual = reverbOf(plain, tone(100, 0.5));
    CHECK(level(between(sound.right, 0.2, 0.5)) > -10);
    CHECK(std::abs(level(between(sound.left, 0.2, 0.5)) - level(between(usual.left, 0.2, 0.5))) < 1);
    CHECK(std::abs(level(between(sound.right, 0.2, 0.5)) - level(between(usual.right, 0.2, 0.5))) < 1);
    CHECK(steepest(sound.left) < 2 * steepest(usual.left));
    CHECK(steepest(sound.right) < 2 * steepest(usual.right));
}

TEST_CASE("with Shimmer a tone comes back an octave higher too, and High cut also works on what has risen")
{
    const auto riseOf = [](int shimmer, int highCut) {
        Reverb reverb = plain;
        reverb.shimmer = ShimmerAmount{shimmer};
        reverb.highCut = HighCut{highCut};
        Sound sound = tone(1000, 1);
        sound.append(silent(0.6));
        const Sound heard = reverbOf(reverb, std::move(sound));
        const auto tail = between(heard.left, 1.2, 1.6);
        return levelAround(2000, tail) - levelAround(1000, tail);
    };
    const double none = riseOf(0, HighCut::highest);
    const double some = riseOf(30, HighCut::highest);
    const double all = riseOf(100, HighCut::highest);
    CHECK(none < some - 10);
    CHECK(some < all - 3);
    CHECK(all > -10);
    CHECK(riseOf(100, 1000) < all - 10);
}

TEST_CASE("Shimmer at 100% never gets louder and louder, and ends with every Length")
{
    for (const int milliseconds : {200, 1800, 5000}) {
        CAPTURE(milliseconds);
        Reverb reverb = plain;
        reverb.length = ReverbLength{milliseconds};
        reverb.shimmer = ShimmerAmount{100};
        const double length = milliseconds / 1000.0;
        Sound sound = noise(9);
        sound.append(silent(2 * length + 0.2));
        const Sound heard = reverbOf(reverb, std::move(sound));
        for (const auto* side : {&heard.left, &heard.right}) {
            const double steady = level(between(*side, 8, 9));
            CHECK(steady > -15);
            CHECK(steady < level(between(*side, 3, 4)) + 1);
            CHECK(level(between(*side, 9 + length / 2, 9 + length / 2 + 0.1)) < steady - 15);
            CHECK(level(between(*side, 9 + 2 * length, 9 + 2 * length + 0.1)) < steady - 60);
        }
    }
}

TEST_CASE("Shimmer rests while a reverb is held")
{
    Reverb bright = plain;
    bright.shimmer = ShimmerAmount{100};
    ReverbEffect one(sampleRate), other(sampleRate);
    for (ReverbEffect* effect : {&one, &other}) {
        reverbOf(*effect, plain, noise(0.5));
        reverbOf(*effect, frozen(plain), silent(0.1));
    }
    CHECK(reverbOf(other, frozen(bright), silent(1)).left == reverbOf(one, frozen(plain), silent(1)).left);
    CHECK(reverbOf(other, bright, silent(1)).left != reverbOf(one, plain, silent(1)).left);
}

TEST_CASE("Shimmer comes and goes without a jump")
{
    Reverb without = plain;
    without.volume = Volume{70};
    Reverb bright = without;
    bright.shimmer = ShimmerAmount{100};
    ReverbEffect still(sampleRate);
    const Sound usual = reverbOf(still, bright, tone(100, 2, 0.5f));
    ReverbEffect effect(sampleRate);
    Sound heard = reverbOf(effect, without, tone(100, 0.5, 0.5f));
    for (const Reverb& reverb : {bright, without, frozen(bright), bright})
        heard.append(reverbOf(effect, reverb, tone(100, 0.5, 0.5f)));
    CHECK(steepest(heard.left) < 1.5f * steepest(usual.left));
    CHECK(steepest(heard.right) < 1.5f * steepest(usual.right));
}

TEST_CASE("turning Shimmer up to 100% on a short reverb never makes numbers that are not numbers")
{
    const auto allFinite = [](const Sound& sound) {
        const auto isFinite = [](float sample) { return std::isfinite(sample); };
        return std::ranges::all_of(sound.left, isFinite) && std::ranges::all_of(sound.right, isFinite);
    };
    for (const int start : {95, 96, 97, 98, 99}) {
        CAPTURE(start);
        Reverb reverb = plain;
        reverb.length = ReverbLength{500};
        reverb.shimmer = ShimmerAmount{start};
        ReverbEffect effect(sampleRate);
        reverbOf(effect, reverb, noise(0.1));
        reverb.shimmer = ShimmerAmount{100};
        CHECK(allFinite(reverbOf(effect, reverb, noise(0.1))));
    }
    Reverb reverb = plain;
    reverb.length = ReverbLength{2000};
    reverb.shimmer = ShimmerAmount{100};
    ReverbEffect effect(sampleRate);
    reverbOf(effect, reverb, noise(0.1));
    reverb.length = ReverbLength{500};
    CHECK(allFinite(reverbOf(effect, reverb, noise(0.1))));
}

TEST_CASE("the longest settings fit at every sample rate")
{
    const Reverb longest{.length = ReverbLength{ReverbLength::highest},
        .gapSync = true,
        .gapSteps = ReverbGapSteps{ReverbGapSteps::highest},
        .shimmer = ShimmerAmount{100}};
    for (const double rate : {8000.0, 44100.0, 96000.0, 192000.0}) {
        CAPTURE(rate);
        ReverbEffect effect(rate);
        const double slowestStep = 2 * framesPerStep(Tempo{Tempo::lowest}, rate); // At half speed.
        const auto due = static_cast<std::size_t>(1.5 * rate);
        std::vector<float> in(2 * due);
        in[0] = 1;
        std::vector<float> left(in.size());
        std::vector<float> right(in.size());
        effect.follow(asHeard(longest), slowestStep);
        effect.addTo({left, right}, {in, in});
        CHECK(loudest(std::span(left).first(due)) == 0.0f);
        CHECK(loudest(std::span(left).subspan(due)) > 0.001f);
        CHECK(loudest(std::span(left).subspan(due)) < 1);
    }
}

TEST_CASE("only the constructor takes memory")
{
    ReverbEffect effect(sampleRate);
    Sound in = noise(0.1);
    Sound out = silent(0.1);
    const std::size_t before = allocationsOnThisThread();
    for (const int milliseconds : {200, 5000, 1000}) {
        const Reverb reverb{.length = ReverbLength{milliseconds},
            .gap = ReverbGap{milliseconds / 20},
            .shimmer = ShimmerAmount{milliseconds / 50}};
        effect.follow(asHeard(reverb), usualStep);
        effect.addTo({out.left, out.right}, {in.left, in.right});
    }
    effect.clear();
    CHECK(allocationsOnThisThread() == before);
}
