#include "synth/voices/Lfo.h"

#include "synth/voices/Smooth.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>

namespace iconsequence {

void Lfo::start(const PlayedControls& controls, RandomStream randomToUse)
{
    random = randomToUse;
    cycles.start();
    shape = controls.choice<LfoShape>(Control::lfoShape);
    valueForPitch = valueForOthers = shapeAt(0);
    chooseAmounts(controls);
    amounts = wantedAmounts;
}

void Lfo::aimAt(const PlayedControls& controls, double framesPerStep)
{
    shape = controls.choice<LfoShape>(Control::lfoShape);
    chooseAmounts(controls);
    const bool followsTempo = controls[Control::lfoSync] > 0;
    const auto length = controls.choice<std::size_t>(Control::lfoSteps);
    cycles.setSpeed(followsTempo ? 1 / (controlInfo(Control::lfoSteps).choices[length].amount * framesPerStep)
                                 : controls[Control::lfoHz] / sampleRate);
}

void Lfo::chooseAmounts(const PlayedControls& controls)
{
    wantedAmounts.fill(0);
    wantedAmounts[controls.choice<std::size_t>(Control::lfoTarget)] = controls[Control::lfoAmount] / 100;
}

int Lfo::framesUntilJump() const
{
    switch (shape) {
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

void Lfo::moveOn(int frames)
{
    constexpr double pitchSeconds = 0.001;
    constexpr double otherSeconds = 0.005;
    const double wanted = shapeAt(cycles.after(frames / 2.0));
    valueForPitch = moved(valueForPitch, wanted,
        pitchShare.of(frames, [this](double count) { return shareOfWay(count, pitchSeconds, sampleRate); }));
    const double share =
        otherShare.of(frames, [this](double count) { return shareOfWay(count, otherSeconds, sampleRate); });
    valueForOthers = moved(valueForOthers, wanted, share);
    for (std::size_t target = 0; target < amounts.size(); ++target)
        amounts[target] = moved(amounts[target], wantedAmounts[target], share);
    cycles.move(frames);
}

double Lfo::shapeAt(double place) const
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
    return most * share * share * share * valueForPitch; // Finer for small amounts, as suits vibrato.
}

double Lfo::octaves() const
{
    constexpr double most = 4;
    return most * amount(LfoTarget::cutoff) * valueForOthers;
}

double Lfo::loudness() const
{
    const double share = amount(LfoTarget::volume);
    return 1 - (std::abs(share) - share * valueForOthers) / 2;
}

double Lfo::pan() const
{
    return amount(LfoTarget::pan) * valueForOthers;
}

} // namespace iconsequence
