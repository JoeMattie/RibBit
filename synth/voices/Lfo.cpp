#include "synth/voices/Lfo.h"

#include "synth/voices/Smooth.h"

#include <cmath>
#include <cstdint>
#include <numbers>

namespace iconsequence {

namespace {

double amountFor(const InstrumentSound& sound, std::size_t target)
{
    return target == sound.choice<std::size_t>(Control::lfoTarget) ? sound[Control::lfoAmount] / 100.0 : 0.0;
}

} // namespace

void Lfo::start(const InstrumentSound& sound, RandomStream randomToUse)
{
    random = randomToUse;
    cycles.start();
    value = shapeAt(sound.choice<LfoShape>(Control::lfoShape), 0);
    for (std::size_t target = 0; target < amounts.size(); ++target)
        amounts[target] = amountFor(sound, target);
}

void Lfo::setSpeed(const InstrumentSound& sound, double framesPerStep)
{
    const bool followsTempo = sound[Control::lfoSync] > 0;
    cycles.setSpeed(followsTempo ? 1 / (sound.chosenAmount(Control::lfoSteps) * framesPerStep)
                                 : sound[Control::lfoHz] / sampleRate);
}

int Lfo::framesUntilJump(const InstrumentSound& sound) const
{
    switch (sound.choice<LfoShape>(Control::lfoShape)) {
    case LfoShape::ramp:
    case LfoShape::random:
        return cycles.framesUntil(cycles.passed() + 1);
    case LfoShape::square: {
        const double middle = cycles.passed() + 0.5;
        const int framesToMiddle = cycles.framesUntil(middle);
        return cycles.after(0.5) < middle ? framesToMiddle : cycles.framesUntil(middle + 0.5);
    }
    case LfoShape::sine:
    case LfoShape::count:
        break;
    }
    return longestTick;
}

void Lfo::move(const InstrumentSound& sound, int frames)
{
    constexpr double jumpSeconds = 0.001;
    constexpr double amountSeconds = 0.005;
    const double wanted = shapeAt(sound.choice<LfoShape>(Control::lfoShape), cycles.after(frames / 2.0));
    value = moved(value, wanted, shareOfWay(frames, jumpSeconds, sampleRate));
    const double share = shareOfWay(frames, amountSeconds, sampleRate);
    for (std::size_t target = 0; target < amounts.size(); ++target)
        amounts[target] = moved(amounts[target], amountFor(sound, target), share);
    cycles.move(frames);
}

double Lfo::shapeAt(LfoShape shape, double place) const
{
    const double whole = std::floor(place);
    const double part = place - whole;
    switch (shape) {
    case LfoShape::sine:
        return std::sin(2 * std::numbers::pi * part);
    case LfoShape::ramp:
        return 1 - 2 * part;
    case LfoShape::square:
        return part < 0.5 ? 1 : -1;
    case LfoShape::random:
        return random.at(static_cast<std::uint64_t>(std::max(0.0, whole)));
    case LfoShape::count:
        break;
    }
    return 0;
}

double Lfo::semitones() const
{
    constexpr double most = 12;
    const double share = amount(LfoTarget::pitch);
    return most * share * share * share * value; // Finer for small amounts, as suits vibrato.
}

double Lfo::octaves() const
{
    constexpr double most = 4;
    return most * amount(LfoTarget::cutoff) * value;
}

double Lfo::loudness() const
{
    const double share = amount(LfoTarget::volume);
    return 1 - (std::abs(share) - share * value) / 2;
}

double Lfo::pan() const
{
    return amount(LfoTarget::pan) * value;
}

} // namespace iconsequence
