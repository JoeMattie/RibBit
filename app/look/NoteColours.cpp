namespace iconsequence::look {

namespace {
// How the colours of the notes follow from the pitch and from the colour of the instrument. Everything to tune is
// here. What changes from the lowest note to the highest has a value for both. Hues are degrees in OKLCH, and
// brightness is CIE L*, from 0 for black to 100 for white.
struct Rule {
    double lowestHue = 147.0, highestHue = 458.0; // From green through blue, purple and red to yellow, 98 + 360.
    double lowestBrightness = 36.0, highestBrightness = 85.0;
    double brightnessCurve = 1.75; // With 1 it rises evenly, and with more it rises later.
    double lowestSaturation = 0.235, highestSaturation = 0.19; // OKLCH chroma, or as much as the screen can show.
    double instrumentShare = 0.25; // Of the hue: 0 is that of the pitch alone, 1 that of the instrument alone.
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

// The same the other way round. White and greys have no hue.
std::optional<double> hueOf(juce::Colour colour)
{
    const auto [red, green, blue] = lightOf(colour);
    const auto l = std::cbrt(0.4122214708 * red + 0.5363325363 * green + 0.0514459929 * blue);
    const auto m = std::cbrt(0.2119034982 * red + 0.6806995451 * green + 0.1073969566 * blue);
    const auto s = std::cbrt(0.0883024619 * red + 0.2817188376 * green + 0.6299787005 * blue);
    const auto a = 1.9779984951 * l - 2.4285922050 * m + 0.4505937099 * s;
    const auto b = 0.0259040371 * l + 0.7827717662 * m - 0.8086757660 * s;
    constexpr double leastChroma = 0.02;
    if (std::hypot(a, b) < leastChroma)
        return std::nullopt;
    return juce::radiansToDegrees(std::atan2(b, a));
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
juce::Colour workOutFill(Pitch pitch, std::optional<double> instrumentHue, double instrumentShare)
{
    constexpr double steps = Pitch::highest - Pitch::lowest;
    const auto place = (pitch.value() - Pitch::lowest) / steps;
    const auto brightness =
        between(rule.lowestBrightness, rule.highestBrightness, std::pow(place, rule.brightnessCurve));
    const auto ownHue = between(rule.lowestHue, rule.highestHue, place);
    const auto wanted = between(rule.lowestSaturation, rule.highestSaturation, place);
    if (!instrumentHue) { // Then the instrument shows by taking saturation away.
        const auto hue = directionOf(ownHue);
        const auto chroma = mostChromaOnScreen(brightness, hue, wanted) * (1 - 0.8 * instrumentShare);
        return onScreen(withBrightness(brightness, chroma, hue));
    }
    const auto hue = directionOf(between(ownHue, nearTheMiddle(*instrumentHue), instrumentShare));
    return onScreen(withBrightness(brightness, mostChromaOnScreen(brightness, hue, wanted), hue));
}

using FillOfEachNote = std::array<juce::Colour, Pitch::highest - Pitch::lowest + 1>;

FillOfEachNote workOutFills(juce::Colour instrument)
{
    FillOfEachNote fills;
    const auto hue = hueOf(instrument);
    for (size_t note = 0; note < fills.size(); ++note)
        fills[note] = workOutFill(Pitch{Pitch::lowest + static_cast<int>(note)}, hue, rule.instrumentShare);
    return fills;
}

// CIE L*, but too low for colours that are nearly black.
double brightnessOf(juce::Colour colour)
{
    return 116 * std::cbrt(luminance(lightOf(colour))) - 16;
}
} // namespace

juce::Colour noteFill(Pitch pitch, juce::Colour instrument)
{
    // Working them out takes much longer than drawing them, so they are kept. The limit is for a day when people can
    // drag through colours: it is more than the instruments of a song.
    constexpr size_t mostKept = 200;
    static_assert(mostKept > InstrumentNumber::highest);
    static std::map<juce::uint32, FillOfEachNote> kept;

    auto fills = kept.find(instrument.getARGB());
    if (fills == kept.end()) {
        if (kept.size() == mostKept)
            kept.clear();
        fills = kept.emplace(instrument.getARGB(), workOutFills(instrument)).first;
    }
    return fills->second[static_cast<size_t>(pitch.value() - Pitch::lowest)];
}

juce::Colour noteFill(Pitch pitch, juce::Colour instrument, double instrumentShare)
{
    return workOutFill(pitch, hueOf(instrument), instrumentShare);
}

juce::Colour instrumentColour(int instrumentNumber)
{
    static constexpr std::array<juce::uint32, numInstrumentColours> colours{
        0xff85d2ff, 0xffffb378, 0xffff9ec9, 0xfffff160, 0xffc8aaff, 0xff97f68e, 0xffff9b94,
        0xffffffff, 0xff99c190, 0xff60fff6, 0xffd4ca45, 0xff00cacb, 0xfff2cafc, 0xffffe5b1,
        0xffbee1ac, 0xff1dc3ff, 0xff97d871, 0xffffcbc2, 0xffe9ab2b, 0xff32dfb2};
    const auto index = juce::negativeAwareModulo(instrumentNumber - 1, numInstrumentColours);
    return juce::Colour{colours[static_cast<size_t>(index)]};
}

juce::Colour textOn(juce::Colour background)
{
    constexpr double leastForDarkText = 68.0;
    return brightnessOf(background) >= leastForDarkText ? colour::textOnBright : colour::textOnDark;
}

} // namespace iconsequence::look
