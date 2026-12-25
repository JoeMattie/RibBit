namespace iconsequence::look {

namespace {
// How the colours of the notes follow from the pitch and from the colour of the instrument, and those of the
// instruments from their numbers. Everything to tune is here. What changes from the lowest note to the highest has a
// value for both. Hues are degrees in OKLCH, and brightness is CIE L*, from 0 for black to 100 for white.
struct Rule {
    double lowestHue = 147.0, highestHue = 458.0; // From green through blue, purple and red to yellow, 98 + 360.
    double lowestBrightness = 36.0, highestBrightness = 85.0;
    double brightnessCurve = 1.75; // With 1 it rises evenly, and with more it rises later.
    double lowestSaturation = 0.235, highestSaturation = 0.19; // OKLCH chroma, or as much as the screen can show.
    double instrumentShare = 0.25; // Of the hue: 0 is that of the pitch alone, 1 that of the instrument alone.
    double paleBelow = 0.2; // An instrument with a smaller share of the full saturation moves the hue less.

    // The instruments come in rows of 11: a light, a mid and a dark one, and then the same with less saturation.
    std::array<double, 3> instrumentBrightness{74.0, 51.5, 29.0};
    std::array<double, 3> instrumentSaturation{1.0, 0.5, 0.2}; // Shares of the full one.
    double fullSaturation = 0.235;                             // OKLCH chroma, or as much as the screen can show.
};
constexpr Rule rule{};

double between(double lowest, double highest, double place)
{
    return lowest + (highest - lowest) * place;
}

// Red, green and blue without the curve of the screen, which can show 0 to 1.
using Light = std::array<double, 3>;

double luminance(const Light& light)
{
    return 0.2126 * light[0] + 0.7152 * light[1] + 0.0722 * light[2];
}

Light lightOf(juce::Colour colour)
{
    const auto linear = [](float channel) {
        return channel <= 0.04045f ? channel / 12.92 : std::pow((channel + 0.055) / 1.055, 2.4);
    };
    return {linear(colour.getFloatRed()), linear(colour.getFloatGreen()), linear(colour.getFloatBlue())};
}

// CIE L*, but too low for colours that are nearly black.
double brightnessOf(juce::Colour colour)
{
    return 116 * std::cbrt(luminance(lightOf(colour))) - 16;
}

// Where a hue lies from grey in OKLab, for a chroma of 1.
struct Direction {
    double a, b;
};

Direction directionOf(double hue)
{
    const auto angle = juce::degreesToRadians(hue);
    return {std::cos(angle), std::sin(angle)};
}

// In OKLCH, hues that are equally far apart also look so. The numbers are from OKLab (Ottosson, 2020).
Light lightOf(double lightness, double chroma, Direction hue)
{
    const auto a = chroma * hue.a, b = chroma * hue.b;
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

Light withBrightness(double brightness, double chroma, Direction hue)
{
    const auto wanted = std::pow((brightness + 16) / 116, 3); // The luminance that has this CIE L*.
    const auto isDarker = [&](double lightness) { return luminance(lightOf(lightness, chroma, hue)) < wanted; };
    return lightOf(largest(1.0, isDarker), chroma, hue);
}

double mostChromaOnScreen(double brightness, Direction hue, double wanted)
{
    return largest(wanted, [&](double chroma) {
        constexpr double tolerance = 0.0001;
        return std::ranges::all_of(withBrightness(brightness, chroma, hue), [](double channel) {
            return channel >= -tolerance && channel <= 1 + tolerance;
        });
    });
}

juce::Colour onScreen(const Light& light)
{
    const auto channel = [](double share) {
        const auto curved = share <= 0.0031308 ? 12.92 * share : 1.055 * std::pow(share, 1 / 2.4) - 0.055;
        return static_cast<juce::uint8>(juce::roundToInt(255 * juce::jlimit(0.0, 1.0, curved)));
    };
    return {channel(light[0]), channel(light[1]), channel(light[2])};
}

// What an instrument's colour does to its notes.
struct Tint {
    double hue = 0.0;
    double saturation = 0.0; // From 0 for white, grey and black to 1 for as much as there can be at this brightness.
};

Tint tintOf(juce::Colour colour)
{
    const auto [red, green, blue] = lightOf(colour);
    const auto l = std::cbrt(0.4122214708 * red + 0.5363325363 * green + 0.0514459929 * blue);
    const auto m = std::cbrt(0.2119034982 * red + 0.6806995451 * green + 0.1073969566 * blue);
    const auto s = std::cbrt(0.0883024619 * red + 0.2817188376 * green + 0.6299787005 * blue);
    const auto a = 1.9779984951 * l - 2.4285922050 * m + 0.4505937099 * s;
    const auto b = 0.0259040371 * l + 0.7827717662 * m - 0.8086757660 * s;
    const auto chroma = std::hypot(a, b);
    constexpr double leastChroma = 0.001; // Any less is only from rounding.
    if (chroma < leastChroma)
        return {};
    const auto hue = juce::radiansToDegrees(std::atan2(b, a));
    const auto saturation = chroma / mostChromaOnScreen(brightnessOf(colour), directionOf(hue), rule.fullSaturation);
    constexpr double full = 0.985; // The whole steps of a screen can take a little away.
    return {hue, saturation > full ? 1.0 : saturation};
}

// From one hue to another there are two ways round. The hues of the pitches run past 360, so the hue of the instrument
// counts as the one within half a turn of their middle.
double nearTheMiddle(double hue)
{
    constexpr auto middle = (rule.lowestHue + rule.highestHue) / 2;
    while (hue < middle - 180)
        hue += 360;
    return hue;
}

// The brightness comes from the pitch alone, so that low notes are dark and high ones light with every instrument.
juce::Colour workOutFill(Pitch pitch, Tint instrument, double instrumentShare)
{
    constexpr double steps = Pitch::highest - Pitch::lowest;
    const auto place = (pitch.value() - Pitch::lowest) / steps;
    const auto brightness =
        between(rule.lowestBrightness, rule.highestBrightness, std::pow(place, rule.brightnessCurve));
    const auto ownHue = between(rule.lowestHue, rule.highestHue, place);
    const auto wanted = between(rule.lowestSaturation, rule.highestSaturation, place);
    const auto hueShare = instrumentShare * std::min(1.0, instrument.saturation / rule.paleBelow);
    const auto hue = directionOf(between(ownHue, nearTheMiddle(instrument.hue), hueShare));
    // The less of a hue the instrument has, the more it shows by taking saturation away.
    const auto saturationShare = 1 - 0.8 * instrumentShare * (1 - instrument.saturation);
    return onScreen(withBrightness(brightness, mostChromaOnScreen(brightness, hue, wanted) * saturationShare, hue));
}

// What is known so far about the notes of an instrument's colour.
struct FillOfEachNote {
    Tint tint;
    std::array<std::optional<juce::Colour>, Pitch::highest - Pitch::lowest + 1> fills;
};

// The hues of the pitches in 99 even steps. Each row of 11 goes the whole way round, and the 9 rows share out the
// steps, so that no two instruments have the same hue.
std::array<juce::Colour, InstrumentNumber::highest> workOutInstrumentColours()
{
    std::array<juce::Colour, InstrumentNumber::highest> colours;
    for (size_t index = 0; index < colours.size(); ++index) {
        const auto inRow = index % 11, row = index / 11;
        const auto kind = row % 3, round = row / 3; // Light, mid or dark, and how often all three have been there.
        const auto step = 9 * inRow + 3 * ((kind + 2) % 3) + round;
        const auto hue = directionOf(between(rule.lowestHue, rule.highestHue, static_cast<double>(step) / 98.0));
        const auto brightness = rule.instrumentBrightness[kind];
        const auto chroma =
            mostChromaOnScreen(brightness, hue, rule.fullSaturation) * rule.instrumentSaturation[round];
        colours[index] = onScreen(withBrightness(brightness, chroma, hue));
    }
    return colours;
}
} // namespace

juce::Colour noteFill(Pitch pitch, juce::Colour instrument)
{
    // Working one out takes much longer than drawing it, so each is kept from the first time on. The limit is for a day
    // when people can drag through colours: it is more than the instruments of a song.
    constexpr size_t mostKept = 200;
    static_assert(mostKept > InstrumentNumber::highest);
    static std::map<juce::uint32, FillOfEachNote> kept;

    auto found = kept.find(instrument.getARGB());
    if (found == kept.end()) {
        if (kept.size() == mostKept)
            kept.clear();
        found = kept.emplace(instrument.getARGB(), FillOfEachNote{tintOf(instrument), {}}).first;
    }
    auto& [tint, fills] = found->second;
    auto& fill = fills[static_cast<size_t>(pitch.value() - Pitch::lowest)];
    if (!fill)
        fill = workOutFill(pitch, tint, rule.instrumentShare);
    return *fill;
}

juce::Colour noteFill(Pitch pitch, juce::Colour instrument, double instrumentShare)
{
    return workOutFill(pitch, tintOf(instrument), juce::jlimit(0.0, 1.0, instrumentShare));
}

juce::Colour instrumentColour(int instrumentNumber)
{
    static const auto colours = workOutInstrumentColours();
    return colours[static_cast<size_t>(InstrumentNumber{instrumentNumber}.value() - 1)];
}

juce::Colour textOn(juce::Colour background)
{
    constexpr double leastForDarkText = 68.0;
    return brightnessOf(background) >= leastForDarkText ? colour::textOnBright : colour::textOnDark;
}

} // namespace iconsequence::look
