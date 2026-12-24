namespace iconsequence::look {

namespace {
// The contrast ratio of the WCAG 2 accessibility guidelines, from 1 to 21.
float contrast(juce::Colour a, juce::Colour b)
{
    const auto luminance = [](juce::Colour colour) {
        const auto linear = [](float channel) {
            return channel <= 0.04045f ? channel / 12.92f : std::pow((channel + 0.055f) / 1.055f, 2.4f);
        };
        return 0.2126f * linear(colour.getFloatRed()) + 0.7152f * linear(colour.getFloatGreen()) +
               0.0722f * linear(colour.getFloatBlue());
    };
    const auto [darker, lighter] = std::minmax({luminance(a), luminance(b)});
    return (lighter + 0.05f) / (darker + 0.05f);
}
} // namespace

Hsl pitchColour(Pitch pitch)
{
    constexpr int noteCount = Pitch::highest - Pitch::lowest + 1, darkCount = noteCount / 2;
    const auto note = pitch.value() - Pitch::lowest;
    const auto hue = [](int index, int count) {
        return 360.0f * static_cast<float>(index) / static_cast<float>(count);
    };
    if (note < darkCount)
        return {hue(note, darkCount), 0.74f, 0.2775f};
    return {hue(note - darkCount, noteCount - darkCount), 0.82f, 0.54f};
}

juce::Colour instrumentColour(int instrumentNumber)
{
    // Found by a search that keeps any two of them far apart, for people with full colour vision and with each kind of
    // colour blindness. The first nine are the furthest apart, because most songs need no more. None is near the aqua
    // of the selection.
    static constexpr std::array<Hsl, numInstrumentColours> colours{{
        {204, 0.70f, 0.52f}, // Blue
        {36, 1.00f, 0.52f},  // Orange
        {336, 1.00f, 0.68f}, // Pink
        {66, 1.00f, 0.52f},  // Lime
        {264, 1.00f, 0.60f}, // Violet
        {120, 0.50f, 0.36f}, // Green
        {0, 1.00f, 0.48f},   // Red
        {324, 0.30f, 0.80f}, // Mauve
        {18, 0.30f, 0.56f},  // Tan
        {12, 0.85f, 0.80f},  // Peach
        {348, 0.30f, 0.48f}, // Rosewood
        {54, 0.30f, 0.52f},  // Olive
        {318, 1.00f, 0.40f}, // Magenta
        {300, 1.00f, 0.64f}, // Fuchsia
        {228, 0.30f, 0.72f}, // Steel blue
        {0, 0.00f, 0.55f},   // Grey
        {36, 0.50f, 0.88f},  // Cream
        {42, 1.00f, 0.72f},  // Gold
        {192, 1.00f, 0.64f}, // Cyan
        {246, 0.30f, 0.56f}, // Slate violet
    }};
    const auto index = juce::negativeAwareModulo(instrumentNumber - 1, numInstrumentColours);
    return colours[static_cast<size_t>(index)].colour();
}

juce::Colour textOn(juce::Colour background)
{
    return contrast(colour::textOnDark, background) > contrast(colour::textOnBright, background) ? colour::textOnDark
                                                                                                 : colour::textOnBright;
}

} // namespace iconsequence::look
