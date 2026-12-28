#include "Oklab.h"

namespace iconsequence::look {

namespace {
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

// In whole degrees, so that nobody ever has to keep more fills than for each of them. Nothing for a colour that looks
// grey.
std::optional<int> hueOf(juce::Colour colour)
{
    constexpr double leastSaturation = 0.01;
    const auto place = oklabOf(colour);
    if (std::hypot(place.a, place.b) < leastSaturation)
        return std::nullopt;
    return juce::roundToInt(juce::radiansToDegrees(std::atan2(place.b, place.a)));
}

// 99 hues in even steps. Each row of 11 goes the whole way round, and the 9 rows share out the steps, so that no two
// instruments have the same hue.
InstrumentColours workOutInstrumentColours(const ColourRule& rule)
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

Palette::Palette(const Skin& newSkin)
    : skin(newSkin),
      noteFills(workOutNoteFills(newSkin.notesAndInstruments, std::nullopt)),
      defaults(workOutInstrumentColours(newSkin.notesAndInstruments))
{
}

// The instrument changes only the hue, and on the shorter way round. So a note is as bright as without it.
Palette::NoteFills Palette::workOutNoteFills(const ColourRule& rule, std::optional<int> hueOfInstrument)
{
    constexpr size_t octave = 12, notesInSection = 2 * octave;
    NoteFills fills;
    for (size_t note = 0; note < fills.size(); ++note) {
        const auto place = note + octave; // Counts the octave that the first section does not have.
        const auto& section = rule.sections[place / notesInSection];
        const auto share = static_cast<double>(place % notesInSection) / (notesInSection - 1);
        auto degrees = between(rule.hueOfFirstC, rule.hueOfLastB, share);
        if (hueOfInstrument)
            degrees += rule.instrumentInNotes * std::remainder(*hueOfInstrument - degrees, 360.0);
        const auto hue = directionOf(degrees);
        const auto chroma = mostChromaOnScreen(section.brightness, hue, section.mostSaturation);
        fills[note] = onScreen(withBrightness(section.brightness, chroma, hue));
    }
    return fills;
}

juce::Colour Palette::noteFill(Pitch pitch) const
{
    return noteFills[static_cast<size_t>(pitch.value() - Pitch::lowest)];
}

juce::Colour Palette::noteFill(Pitch pitch, juce::Colour ofInstrument) const
{
    const auto& rule = skin.notesAndInstruments;
    const auto hue = rule.instrumentInNotes > 0 ? hueOf(ofInstrument) : std::nullopt;
    if (!hue)
        return noteFill(pitch);
    const std::scoped_lock lock{mixing};
    auto fills = mixedFills.find(*hue);
    if (fills == mixedFills.end())
        fills = mixedFills.emplace(*hue, workOutNoteFills(rule, hue)).first;
    return fills->second[static_cast<size_t>(pitch.value() - Pitch::lowest)];
}

juce::Colour Palette::instrumentColour(int instrumentNumber) const
{
    return defaults[static_cast<size_t>(InstrumentNumber{instrumentNumber}.value() - 1)];
}

juce::Colour Palette::instrumentColour(const Song& song, InstrumentNumber number) const
{
    const auto* instrument = song.findInstrument(number);
    if (instrument == nullptr || !instrument->colour)
        return instrumentColour(number.value());
    const auto [red, green, blue] = *instrument->colour;
    return {red, green, blue};
}

InstrumentColours Palette::instrumentColours(const Song& song) const
{
    InstrumentColours colours;
    for (int number = InstrumentNumber::lowest; number <= InstrumentNumber::highest; ++number)
        colours[static_cast<size_t>(number - 1)] = instrumentColour(song, InstrumentNumber{number});
    return colours;
}

namespace {
std::shared_ptr<const Palette>& currentPalette()
{
    static auto current = std::make_shared<const Palette>(detail::current);
    return current;
}
} // namespace

std::shared_ptr<const Palette> palette()
{
    return currentPalette();
}

void detail::use(const Skin& skin)
{
    currentPalette() = std::make_shared<const Palette>(skin);
    current = skin;
}

juce::Colour noteFill(Pitch pitch, juce::Colour ofInstrument)
{
    return currentPalette()->noteFill(pitch, ofInstrument);
}

juce::Colour noteFill(Pitch pitch)
{
    return currentPalette()->noteFill(pitch);
}

juce::Colour instrumentColour(int instrumentNumber)
{
    return currentPalette()->instrumentColour(instrumentNumber);
}

juce::Colour instrumentColour(const Song& song, InstrumentNumber number)
{
    return currentPalette()->instrumentColour(song, number);
}

InstrumentColours instrumentColours(const Song& song)
{
    return currentPalette()->instrumentColours(song);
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
