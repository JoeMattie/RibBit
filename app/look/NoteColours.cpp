namespace iconsequence::look {

namespace {
// The lower half of the notes is dark and the upper half is light. To make a half darker or lighter, change its
// brightness here. All its fills follow.
struct Half {
    int lowest, noteCount;
    double brightness; // CIE L*, from 0 for black to 100 for white.
    double mostChroma; // In OKLCH. A hue that the screen cannot show this strong gets as much as it can.
    juce::Colour text;
};
constexpr int allNotes = Pitch::highest - Pitch::lowest + 1, darkNotes = allNotes / 2;
const Half darkHalf{.lowest = Pitch::lowest,
                    .noteCount = darkNotes,
                    .brightness = 46.0,
                    .mostChroma = 0.17,
                    .text = colour::textOnBright};
const Half lightHalf{.lowest = Pitch::lowest + darkNotes,
                     .noteCount = allNotes - darkNotes,
                     .brightness = 68.0,
                     .mostChroma = 0.20,
                     .text = colour::textOnDark};

const Half& halfOf(Pitch pitch)
{
    return pitch.value() < lightHalf.lowest ? darkHalf : lightHalf;
}

// Red, green and blue without the curve of the screen, which can show 0 to 1.
using Light = std::array<double, 3>;

double luminance(const Light& light)
{
    return 0.2126 * light[0] + 0.7152 * light[1] + 0.0722 * light[2];
}

// From OKLCH, in which hues that are equally far apart also look so. The numbers are from OKLab (Ottosson, 2020).
Light lightOf(double lightness, double chroma, double hue)
{
    const auto a = chroma * std::cos(hue), b = chroma * std::sin(hue);
    const auto cube = [](double value) { return value * value * value; };
    const auto l = cube(lightness + 0.3963377774 * a + 0.2158037573 * b);
    const auto m = cube(lightness - 0.1055613458 * a - 0.0638541728 * b);
    const auto s = cube(lightness - 0.0894841775 * a - 1.2914855480 * b);
    return {4.0767416621 * l - 3.3077115913 * m + 0.2309699292 * s,
            -1.2684380046 * l + 2.6097574011 * m - 0.3413193965 * s,
            -0.0041960863 * l - 0.7034186147 * m + 1.7076147010 * s};
}

// The largest value up to `most` that passes, if all smaller ones do too.
template <typename Test>
double largest(double most, Test passes)
{
    auto good = 0.0;
    for (int halving = 0; halving < 24; ++halving) {
        const auto middle = (good + most) / 2;
        if (passes(middle))
            good = middle;
        else
            most = middle;
    }
    return good;
}

Light withBrightness(double brightness, double chroma, double hue)
{
    const auto wanted = std::pow((brightness + 16) / 116, 3); // The luminance that has this CIE L*.
    const auto isDarker = [&](double lightness) { return luminance(lightOf(lightness, chroma, hue)) < wanted; };
    return lightOf(largest(1.0, isDarker), chroma, hue);
}

juce::Colour onScreen(const Light& light)
{
    const auto channel = [](double share) {
        const auto curved = share <= 0.0031308 ? 12.92 * share : 1.055 * std::pow(share, 1 / 2.4) - 0.055;
        return static_cast<juce::uint8>(juce::roundToInt(255 * juce::jlimit(0.0, 1.0, curved)));
    };
    return {channel(light[0]), channel(light[1]), channel(light[2])};
}

// Each half goes once round the colour wheel, from a red at 25 degrees.
juce::Colour evenlyBrightFill(Pitch pitch)
{
    const auto& half = halfOf(pitch);
    const auto share = static_cast<double>(pitch.value() - half.lowest) / half.noteCount;
    const auto hue = juce::degreesToRadians(25.0 + 360.0 * share);
    const auto canBeShown = [&](double chroma) {
        constexpr double tolerance = 0.0001;
        return std::ranges::all_of(withBrightness(half.brightness, chroma, hue), [](double channel) {
            return channel >= -tolerance && channel <= 1 + tolerance;
        });
    };
    return onScreen(withBrightness(half.brightness, largest(half.mostChroma, canBeShown), hue));
}

// The contrast ratio of the WCAG 2 accessibility guidelines, from 1 to 21.
double contrast(juce::Colour a, juce::Colour b)
{
    const auto luminanceOf = [](juce::Colour colour) {
        const auto linear = [](float channel) {
            return channel <= 0.04045f ? channel / 12.92 : std::pow((channel + 0.055) / 1.055, 2.4);
        };
        return luminance({linear(colour.getFloatRed()), linear(colour.getFloatGreen()), linear(colour.getFloatBlue())});
    };
    const auto [darker, lighter] = std::minmax({luminanceOf(a), luminanceOf(b)});
    return (lighter + 0.05) / (darker + 0.05);
}

// Hue in degrees, saturation and lightness from 0 to 1.
struct Hsl {
    float hue, saturation, lightness;
    juce::Colour colour() const { return juce::Colour::fromHSL(hue / 360.0f, saturation, lightness, 1.0f); }
};
} // namespace

juce::Colour pitchColour(Pitch pitch)
{
    static const auto fills = [] {
        std::array<juce::Colour, allNotes> all;
        for (int note = 0; note < allNotes; ++note)
            all[static_cast<size_t>(note)] = evenlyBrightFill(Pitch{Pitch::lowest + note});
        return all;
    }();
    return fills[static_cast<size_t>(pitch.value() - Pitch::lowest)];
}

juce::Colour textOnNote(Pitch pitch)
{
    return halfOf(pitch).text;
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
