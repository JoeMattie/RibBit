#include "Oklab.h"

namespace iconsequence::look {

namespace {
struct Section {
    double brightness;
    double mostSaturation; // Or as much as the screen can show, when that is less.
};

// How the colours of the notes follow from the pitch, and those of the instruments from their numbers. Everything to
// tune is here. Hues are degrees in OKLCH, saturation is its chroma, and brightness is CIE L*, from 0 for black to 100
// for white.
struct Rule {
    // The notes come in sections of two octaves, from the lowest up. Each goes from green on its first C through blue,
    // purple and red to yellow on its last B. The first section has only its upper octave, and the last only C-7.
    std::array<Section, 5> sections{{{35.0, 0.185}, {51.0, 0.215}, {67.0, 0.19}, {83.0, 0.19}, {90.0, 0.19}}};
    double hueOfFirstC = 134.0, hueOfLastB = 464.0; // 104 + 360.

    // The instruments come in rows of 11: a light, a mid and a dark one, and then the same with less saturation. Each
    // row goes from green through blue, purple and red to yellow.
    double lowestInstrumentHue = 147.0, highestInstrumentHue = 458.0; // 98 + 360.
    std::array<double, 3> instrumentBrightness{74.0, 51.5, 29.0};
    std::array<double, 3> instrumentSaturation{1.0, 0.5, 0.2}; // Shares of the full one.
    double fullSaturation = 0.235;                             // The same as for a section.
};
constexpr Rule rule{};

double between(double lowest, double highest, double place)
{
    return lowest + (highest - lowest) * place;
}

double luminance(const Light& light)
{
    return 0.2126 * light[0] + 0.7152 * light[1] + 0.0722 * light[2];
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

// In OKLCH, hues that are equally far apart also look so.
Light lightWith(double lightness, double chroma, Direction hue)
{
    return lightOf(Oklab{.lightness = lightness, .a = chroma * hue.a, .b = chroma * hue.b});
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
    const auto isDarker = [&](double lightness) { return luminance(lightWith(lightness, chroma, hue)) < wanted; };
    return lightWith(largest(1.0, isDarker), chroma, hue);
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

std::array<juce::Colour, Pitch::highest - Pitch::lowest + 1> workOutNoteFills()
{
    constexpr size_t octave = 12, notesInSection = 2 * octave;
    std::array<juce::Colour, Pitch::highest - Pitch::lowest + 1> fills;
    for (size_t note = 0; note < fills.size(); ++note) {
        const auto place = note + octave; // Counts the octave that the first section does not have.
        const auto& section = rule.sections[place / notesInSection];
        const auto share = static_cast<double>(place % notesInSection) / (notesInSection - 1);
        const auto hue = directionOf(between(rule.hueOfFirstC, rule.hueOfLastB, share));
        const auto chroma = mostChromaOnScreen(section.brightness, hue, section.mostSaturation);
        fills[note] = onScreen(withBrightness(section.brightness, chroma, hue));
    }
    return fills;
}

// 99 hues in even steps. Each row of 11 goes the whole way round, and the 9 rows share out the steps, so that no two
// instruments have the same hue.
InstrumentColours workOutInstrumentColours()
{
    InstrumentColours colours;
    for (size_t index = 0; index < colours.size(); ++index) {
        const auto inRow = index % 11, row = index / 11;
        const auto kind = row % 3, round = row / 3; // Light, mid or dark, and how often all three have been there.
        const auto step = 9 * inRow + 3 * ((kind + 2) % 3) + round;
        const auto hue = directionOf(
            between(rule.lowestInstrumentHue, rule.highestInstrumentHue, static_cast<double>(step) / 98.0));
        const auto brightness = rule.instrumentBrightness[kind];
        const auto chroma =
            mostChromaOnScreen(brightness, hue, rule.fullSaturation) * rule.instrumentSaturation[round];
        colours[index] = onScreen(withBrightness(brightness, chroma, hue));
    }
    return colours;
}

std::vector<int> arpOf(const Instrument& instrument)
{
    const auto valueOf = [&](const ControlInfo& info) {
        const auto stored = instrument.controls.find(std::string{info.id});
        const auto known = stored == instrument.controls.end() ? std::nullopt : valueFrom(info, stored->second);
        return known.value_or(info.defaultValue);
    };
    if (valueOf(controlInfo(Control::arpeggio)) == 0)
        return {};
    std::vector<int> pitches;
    for (const auto box :
         {Control::arpeggio1, Control::arpeggio2, Control::arpeggio3, Control::arpeggio4, Control::arpeggio5})
        if (const auto& info = controlInfo(box); !isOff(info, valueOf(info)))
            pitches.push_back(juce::roundToInt(valueOf(info)));
    return pitches.empty() ? std::vector{0} : pitches;
}
} // namespace

juce::Colour noteFill(Pitch pitch)
{
    static const auto fills = workOutNoteFills();
    return fills[static_cast<size_t>(pitch.value() - Pitch::lowest)];
}

juce::Colour instrumentColour(int instrumentNumber)
{
    static const auto colours = workOutInstrumentColours();
    return colours[static_cast<size_t>(InstrumentNumber{instrumentNumber}.value() - 1)];
}

juce::Colour instrumentColour(const Song& song, InstrumentNumber number)
{
    const auto* instrument = song.findInstrument(number);
    if (instrument == nullptr || !instrument->colour)
        return instrumentColour(number.value());
    const auto [red, green, blue] = *instrument->colour;
    return {red, green, blue};
}

InstrumentColours instrumentColours(const Song& song)
{
    InstrumentColours colours;
    for (int number = InstrumentNumber::lowest; number <= InstrumentNumber::highest; ++number)
        colours[static_cast<size_t>(number - 1)] = instrumentColour(song, InstrumentNumber{number});
    return colours;
}

InstrumentArps instrumentArps(const Song& song)
{
    InstrumentArps arps;
    for (int number = InstrumentNumber::lowest; number <= InstrumentNumber::highest; ++number)
        if (const auto* instrument = song.findInstrument(InstrumentNumber{number}))
            arps[static_cast<size_t>(number - 1)] = arpOf(*instrument);
    return arps;
}

juce::Colour textOn(juce::Colour background)
{
    constexpr double leastForDarkText = 68.0;
    return brightnessOf(background) >= leastForDarkText ? colour::textOnBright : colour::textOnDark;
}

} // namespace iconsequence::look
