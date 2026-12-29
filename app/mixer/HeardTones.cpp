#include "HeardTones.h"
#include "LevelMeters.h"
#include "synth/instruments/WaveTable.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <complex>
#include <numbers>

namespace iconsequence::mixer {

namespace {
constexpr float fallPerSecond = 40; // In decibels, as for the meters of the faders.

// A piece of sound has to begin and end softly, or its edges would look like tones.
std::vector<double> softEdges(size_t size)
{
    std::vector<double> window(size);
    for (size_t index = 0; index < size; ++index)
        window[index] =
            0.5 - 0.5 * std::cos(2 * std::numbers::pi * static_cast<double>(index) / static_cast<double>(size));
    return window;
}

// The levels of tones that lie at even distances, from 0 Hz to half the sample rate.
class ToneLevels {
public:
    ToneLevels(StereoBlock sound, double sampleRate)
        : tonesPerHertz(static_cast<double>(sound.left.size()) / sampleRate), decibels(sound.left.size() / 2 + 1)
    {
        const auto size = sound.left.size();
        static const auto window = softEdges(WatchedSound::mostFrames);
        const auto stride = window.size() / size; // A shorter piece takes every second or fourth value of it, or fewer.
        jassert(stride * size == window.size());
        // Both sides go through together. Afterwards, a tone and its mirror image hold the power of both.
        std::vector<std::complex<double>> values(size);
        for (size_t index = 0; index < size; ++index)
            values[index] = window[index * stride] * std::complex<double>{sound.left[index], sound.right[index]};
        addUpHarmonics(values);
        for (size_t tone = 0; tone < decibels.size(); ++tone) {
            const double power = std::norm(values[tone]) + std::norm(values[(size - tone) % size]);
            const double ofFullScale = 4 * power / (static_cast<double>(size) * static_cast<double>(size));
            constexpr double leastPower = 1e-12;
            static_assert(HeardTones::silence == -120); // As much as that is in decibels.
            decibels[tone] = static_cast<float>(10 * std::log10(ofFullScale + leastPower));
        }
    }

    float loudestBetween(double lowHertz, double highHertz) const
    {
        const double low = lowHertz * tonesPerHertz;
        const double high = highHertz * tonesPerHertz;
        float loudest = std::max(at(low), at(high));
        const auto end = std::min(static_cast<size_t>(std::ceil(high)), decibels.size());
        for (auto tone = static_cast<size_t>(std::ceil(low)); tone < end; ++tone)
            loudest = std::max(loudest, decibels[tone]);
        return loudest;
    }

private:
    float at(double place) const
    {
        const auto below = static_cast<size_t>(place);
        if (below + 1 >= decibels.size())
            return HeardTones::silence; // Such high tones do not exist at this sample rate.
        return std::lerp(decibels[below], decibels[below + 1], static_cast<float>(place - std::floor(place)));
    }

    double tonesPerHertz;
    std::vector<float> decibels;
};

// So long that no sound falls between two pictures, and as many as the transform can take.
size_t framesOfPicture(double sampleRate)
{
    constexpr size_t fewest = 4096; // Or the bass gets coarse at a low rate, as of a headset with a microphone.
    const auto betweenPictures = static_cast<size_t>(sampleRate / meterPicturesPerSecond);
    return std::clamp(std::bit_ceil(betweenPictures), fewest, WatchedSound::mostFrames);
}

HeardTones::Levels levelsOfNewest(const WatchedSound& sound, double sampleRate)
{
    std::vector<float> left(framesOfPicture(sampleRate)), right(left.size());
    sound.copyNewest({left, right});
    const ToneLevels tones{{left, right}, sampleRate};

    const auto hertzAt = [](int column) {
        constexpr double lowest = HeardTones::lowestHertz, highest = HeardTones::highestHertz;
        return lowest * std::pow(highest / lowest, static_cast<double>(column) / HeardTones::columnCount);
    };
    HeardTones::Levels levels;
    for (int column = 0; column < HeardTones::columnCount; ++column)
        levels[static_cast<size_t>(column)] = tones.loudestBetween(hertzAt(column), hertzAt(column + 1));
    return levels;
}
} // namespace

bool HeardTones::update(const WatchedSound& sound, double sampleRate, Clock::time_point now, double delaySeconds)
{
    const auto frames = sound.framesHeard();
    if (std::exchange(framesSeen, frames) != frames) // Without new sound, the old one must not stay.
        waiting.add(levelsOfNewest(sound, sampleRate), now, delaySeconds);

    const auto keepLouder = [](Levels& levels, const Levels& others) {
        std::ranges::transform(levels, others, levels.begin(),
                               [](float one, float other) { return std::max(one, other); });
    };
    fresh.fill(silence);
    while (const auto next = waiting.next(now))
        keepLouder(fresh, *next);

    const auto before = std::exchange(lastUpdate, now).value_or(now);
    const auto fall = fallPerSecond * std::chrono::duration<float>(now - before).count();
    auto levels = shown;
    for (auto& level : levels)
        level = std::max(bottom, level - fall);
    keepLouder(levels, fresh);
    return std::exchange(shown, levels) != levels;
}

TonesOnPedal tonesOnPedal(const HeardTones::Levels& levels)
{
    constexpr int inEach = HeardTones::columnCount / static_cast<int>(std::tuple_size_v<TonesOnPedal>);
    TonesOnPedal tones;
    auto from = levels.begin();
    for (auto& tone : tones) {
        const auto loudest = std::round(*std::max_element(from, from + inEach));
        tone = std::clamp(1 - loudest / HeardTones::bottom, 0.0f, 1.0f);
        from += inEach;
    }
    return tones;
}

} // namespace iconsequence::mixer
