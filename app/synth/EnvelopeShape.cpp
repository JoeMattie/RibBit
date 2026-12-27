#include "EnvelopeShape.h"

#include <cmath>

namespace iconsequence {

namespace {
// Of all the other parts together.
constexpr double partThatIsHeld = 0.17;

double heldWithoutLength(const InstrumentSound& sound)
{
    const double toSustain = sound[Control::attack] + sound[Control::decay];
    const bool canBeHeld = sound[Control::sustain] > 0;
    return toSustain + (canBeHeld ? partThatIsHeld * (toSustain + sound[Control::release]) : 0);
}
} // namespace

float EnvelopeShape::heightAt(float place) const
{
    return heights[static_cast<size_t>(std::lround(place * static_cast<float>(heights.size() - 1)))];
}

EnvelopeShape envelopeShape(const InstrumentSound& sound, double msPerStep, int points)
{
    NoteLoudness loudness{sound, msPerStep};
    if (std::isinf(loudness.letGoTime()))
        loudness.letGoAt(heldWithoutLength(sound));

    EnvelopeShape shape{.heights = {}, .letGo = loudness.letGoTime(), .whole = 0};
    shape.whole = shape.letGo + sound[Control::release];
    for (int point = 0; point < points; ++point)
        shape.heights.push_back(loudness.heightAt(shape.whole * point / (points - 1)));
    return shape;
}

} // namespace iconsequence
