#pragma once

#include "synth/mix/Headroom.h"
#include "synth/mix/HeardValue.h"
#include "synth/mix/TrackBuffers.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstddef>
#include <functional>
#include <numbers>
#include <numeric>
#include <random>
#include <span>
#include <vector>

/// What the tests need for effects that every track goes through by itself, and how they listen to what comes out.
namespace iconsequence::throughtracks {

using Amounts = std::array<HeardValue, trackCount>;
using Sound = std::vector<float>;

constexpr double usualRate = 48000;
constexpr float all = 1;

inline Amounts allTracks(float amount)
{
    Amounts amounts;
    amounts.fill({amount});
    return amounts;
}

inline Amounts onlyTrack(std::size_t track, float amount = all)
{
    Amounts amounts{};
    amounts[track] = {amount};
    return amounts;
}

/// Sixteen tracks that stay when a block is over.
class Tracks {
public:
    explicit Tracks(int frameCount) : frames(frameCount), buffers(frameCount) {}

    TrackBlocks blocks() { return buffers.blocks(frames); }
    std::span<float> left(std::size_t track) { return blocks()[track].left; }
    std::span<float> right(std::size_t track) { return blocks()[track].right; }

    TrackBlocks part(int start, int count)
    {
        TrackBlocks result = blocks();
        for (StereoBlock& block : result)
            block = block.part(start, count);
        return result;
    }

    void put(std::size_t track, std::span<const float> sound)
    {
        std::ranges::copy(sound, left(track).begin());
        std::ranges::copy(sound, right(track).begin());
    }

    /// Each side of each track has a noise of its own.
    void fillWithNoise(float level)
    {
        std::mt19937 dice(1);
        for (const StereoBlock& block : blocks())
            for (const std::span<float> side : {block.left, block.right})
                for (float& sample : side)
                    sample = level * (static_cast<float>(dice() % 2001) / 1000 - 1);
    }

    Sound everything()
    {
        Sound result;
        for (const StereoBlock& block : blocks())
            for (const std::span<float> side : {block.left, block.right})
                result.insert(result.end(), side.begin(), side.end());
        return result;
    }

    int frames;

private:
    TrackBuffers buffers;
};

/// Lets everything through in blocks. `follow` gets the first frame of each.
template <typename Effect>
void run(Effect& effect, Tracks& tracks, const std::function<void(int)>& follow, int block = 480)
{
    for (int done = 0; done < tracks.frames; done += block) {
        follow(done);
        effect.letThrough(tracks.part(done, std::min(block, tracks.frames - done)));
    }
}

/// What is left of a sound that goes through alone. `follow` gets the first frame of each block.
template <typename Effect>
Sound soundThrough(const Sound& sound, const std::function<void(Effect&, int)>& follow, double rate = usualRate)
{
    Effect effect(rate);
    Tracks tracks(static_cast<int>(sound.size()));
    tracks.put(0, sound);
    run(effect, tracks, [&](int frame) { follow(effect, frame); });
    return {tracks.left(0).begin(), tracks.left(0).end()};
}

inline double inDecibels(double level)
{
    return 20 * std::log10(level);
}

enum class Wave { sine, square, saw };

/// Goes through its whole way `times` in each stretch of `stretch` frames. Has no harmonics that the rate cannot hold.
/// Its mean power is that of a sine that reaches this many decibels.
inline Sound tone(Wave wave, int times, int stretch, double decibels, int stretches = 100)
{
    std::vector<double> once(static_cast<std::size_t>(stretch));
    for (int harmonic = 1; harmonic * times < 0.45 * stretch; ++harmonic) {
        const bool isIn = wave == Wave::saw || harmonic == 1 || (wave == Wave::square && harmonic % 2 == 1);
        for (int frame = 0; isIn && frame < stretch; ++frame)
            once[static_cast<std::size_t>(frame)]
                += std::sin(2 * std::numbers::pi * harmonic * times * frame / stretch) / harmonic;
    }
    const double power = std::inner_product(once.begin(), once.end(), once.begin(), 0.0) / stretch;
    const double level = fullLevel * std::pow(10, decibels / 20) / std::sqrt(2 * power);
    Sound sound;
    for (int n = 0; n < stretches; ++n)
        for (const double sample : once)
            sound.push_back(static_cast<float>(level * sample));
    return sound;
}

/// How loud each tone in the last stretch is, and in which phase. The first of them is what stands still.
inline std::vector<std::complex<double>> tonesOf(const Sound& sound, int stretch)
{
    const std::span<const float> last = std::span(sound).last(static_cast<std::size_t>(stretch));
    std::vector<std::complex<double>> tones;
    for (int number = 0; number < stretch / 2; ++number) {
        std::complex<double> sum;
        for (int frame = 0; frame < stretch; ++frame)
            sum += static_cast<double>(last[static_cast<std::size_t>(frame)])
                * std::polar(1.0, -2 * std::numbers::pi * ((number * frame) % stretch) / stretch);
        tones.push_back(sum * (number == 0 ? 1.0 : 2.0) / static_cast<double>(stretch));
    }
    return tones;
}

/// The harmonics of such a tone, from the first one on, in decibels against the first one.
inline std::vector<double> harmonicsOf(const Sound& sound, int times, int stretch, int count)
{
    const auto tones = tonesOf(sound, stretch);
    std::vector<double> levels;
    for (int harmonic = 1; harmonic <= count; ++harmonic)
        levels.push_back(inDecibels(std::abs(tones.at(static_cast<std::size_t>(harmonic * times))))
            - inDecibels(std::abs(tones.at(static_cast<std::size_t>(times)))));
    return levels;
}

/// The loudest tone below 18 kHz that is no harmonic, against the loudest harmonic.
inline double falseTones(const Sound& sound, int times, int stretch, double rate)
{
    const auto tones = tonesOf(sound, stretch);
    double own = 0;
    double wrong = 0;
    for (std::size_t number = 1; number < tones.size(); ++number) {
        const bool isHarmonic = number % static_cast<std::size_t>(times) == 0;
        if (isHarmonic)
            own = std::max(own, std::abs(tones[number]));
        else if (static_cast<double>(number) * rate / stretch < 18000)
            wrong = std::max(wrong, std::abs(tones[number]));
    }
    return inDecibels(wrong / own);
}

inline double loudnessOf(std::span<const float> sound)
{
    const std::span<const float> end = sound.last(sound.size() / 2);
    double sum = 0;
    for (const float sample : end)
        sum += static_cast<double>(sample) * sample;
    return 10 * std::log10(sum / static_cast<double>(end.size()));
}

inline float loudest(std::span<const float> sound)
{
    float most = 0;
    for (const float sample : sound)
        most = std::max(most, std::abs(sample));
    return most;
}

/// How sharp the sharpest corner is. A jump has one that is as large as the jump.
inline float sharpest(std::span<const float> sound)
{
    float most = 0;
    for (std::size_t frame = 2; frame < sound.size(); ++frame)
        most = std::max(most, std::abs(sound[frame] - 2 * sound[frame - 1] + sound[frame - 2]));
    return most;
}

} // namespace iconsequence::throughtracks
