#include "app.h"
#include "synth/TextField.h"

#include <doctest/doctest.h>

#include <numeric>
#include <set>
#include <vector>

using namespace iconsequence;

namespace {
// The contrast ratio defined by the WCAG 2 accessibility guidelines, from 1 to 21.
double linear(float channel)
{
    return channel <= 0.04045f ? channel / 12.92 : std::pow((channel + 0.055) / 1.055, 2.4);
}

double luminance(juce::Colour colour)
{
    return 0.2126 * linear(colour.getFloatRed()) + 0.7152 * linear(colour.getFloatGreen()) +
           0.0722 * linear(colour.getFloatBlue());
}

double contrast(juce::Colour a, juce::Colour b)
{
    const auto [darker, lighter] = std::minmax({luminance(a), luminance(b)});
    return (lighter + 0.05) / (darker + 0.05);
}

enum class Sight { full, withoutRed, withoutGreen, withoutBlue };

// How a colour looks to people who lack one of the three kinds of cones: the model of Machado, Oliveira and
// Fernandes, 2009. Red, green and blue without the curve of the screen.
std::array<double, 3> seen(juce::Colour colour, Sight sight)
{
    using Rows = std::array<std::array<double, 3>, 3>;
    static constexpr std::array<Rows, 4> rowsFor{
        Rows{{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}},
        Rows{{{0.152286, 1.052583, -0.204868}, {0.114503, 0.786281, 0.099216}, {-0.003882, -0.048116, 1.051998}}},
        Rows{{{0.367322, 0.860646, -0.227968}, {0.280085, 0.672501, 0.047413}, {-0.011820, 0.042940, 0.968881}}},
        Rows{{{1.255528, -0.076749, -0.178779}, {-0.078411, 0.930809, 0.147602}, {0.004733, 0.691367, 0.303900}}}};
    const std::array light{linear(colour.getFloatRed()), linear(colour.getFloatGreen()), linear(colour.getFloatBlue())};
    std::array<double, 3> result{};
    for (size_t row = 0; row < 3; ++row)
        result[row] = juce::jlimit(
            0.0, 1.0,
            std::inner_product(light.begin(), light.end(), rowsFor[static_cast<size_t>(sight)][row].begin(), 0.0));
    return result;
}

std::array<double, 3> cielab(juce::Colour colour, Sight sight)
{
    const auto [r, g, b] = seen(colour, sight);
    const auto curve = [](double share) { return share > 0.008856 ? std::cbrt(share) : 7.787 * share + 16.0 / 116.0; };
    const auto x = curve((0.4124 * r + 0.3576 * g + 0.1805 * b) / 0.95047);
    const auto y = curve(0.2126 * r + 0.7152 * g + 0.0722 * b);
    const auto z = curve((0.0193 * r + 0.1192 * g + 0.9505 * b) / 1.08883);
    return {116 * y - 16, 500 * (x - y), 200 * (y - z)};
}

double distance(juce::Colour a, juce::Colour b, Sight sight)
{
    const auto one = cielab(a, sight), other = cielab(b, sight);
    return std::hypot(one[0] - other[0], one[1] - other[1], one[2] - other[2]);
}

std::vector<Pitch> everyPitch()
{
    std::vector<Pitch> all;
    for (int value = Pitch::lowest; value <= Pitch::highest; ++value)
        all.emplace_back(value);
    return all;
}

constexpr double easyToRead = 7.0;
constexpr double easyInLargeText = 4.4; // Bold and on a full colour. The guidelines ask for 3 there.
constexpr double easyToSee = 3.0;       // For edges and shapes rather than text
} // namespace

TEST_CASE("text is easy to read on every surface")
{
    using namespace look::colour;

    for (const auto surface : {page, panel, control}) {
        CHECK(contrast(text, surface) >= easyToRead);
        CHECK(contrast(textQuiet, surface) >= easyToRead);
        CHECK(contrast(warning, surface) >= easyToRead);
    }
    CHECK(contrast(textOnActive, active) >= easyToRead);
}

TEST_CASE("selected text is easy to read, also while another window has the focus")
{
    look::AppLookAndFeel appLook;
    TextField field{"Name"};
    field.setLookAndFeel(&appLook);
    const auto highlight = field.findColour(juce::TextEditor::highlightColourId);
    for (const float strength : {1.0f, 0.5f}) { // JUCE halves it without the focus.
        const auto behind = look::colour::page.overlaidWith(highlight.withMultipliedAlpha(strength));
        CHECK(contrast(field.findColour(juce::TextEditor::highlightedTextColourId), behind) >= easyToRead);
    }
    field.setLookAndFeel(nullptr);
}

TEST_CASE("controls stand out from the panel behind them")
{
    using namespace look::colour;
    CHECK(contrast(outline, panel) >= easyToSee);
    CHECK(contrast(outline, control) >= easyToSee);
    CHECK(contrast(active, control) >= easyToSee);
}

TEST_CASE("each half of the notes goes once round the colour wheel, dark below and bright above")
{
    const auto fill = [](int semitonesAboveTheLowest) {
        return look::pitchColour(Pitch{Pitch::lowest + semitonesAboveTheLowest}).colour();
    };
    CHECK(fill(0) == juce::Colour{0xff7b1212});  // C-0
    CHECK(fill(41) == juce::Colour{0xff7b1221}); // F-3
    CHECK(fill(42) == juce::Colour{0xffea2a2a}); // F#3
    CHECK(fill(84) == juce::Colour{0xffea2a44}); // C-7

    CHECK(everyPitch().size() == 85);
    std::set<juce::uint32> different;
    for (const auto pitch : everyPitch())
        different.insert(look::pitchColour(pitch).colour().getARGB());
    CHECK(different.size() == everyPitch().size());
}

TEST_CASE("the text on a note is white or near black, whichever is easier to read")
{
    CHECK(look::textOn(juce::Colours::black) == look::colour::textOnDark);
    CHECK(look::textOn(juce::Colours::white) == look::colour::textOnBright);
    auto lowest = 21.0;
    juce::Colour hardest;
    for (const auto pitch : everyPitch()) {
        CAPTURE(pitch.value());
        const auto fill = look::pitchColour(pitch).colour();
        const auto onDark = contrast(look::colour::textOnDark, fill);
        const auto onBright = contrast(look::colour::textOnBright, fill);
        CHECK(look::textOn(fill) == (onDark > onBright ? look::colour::textOnDark : look::colour::textOnBright));
        if (const auto better = std::max(onDark, onBright); better < lowest) {
            lowest = better;
            hardest = fill;
        }
    }
    MESSAGE("The lowest contrast is ", lowest, " to 1, on ", hardest.toDisplayString(false).toStdString());
    CHECK(lowest >= easyInLargeText);
}

TEST_CASE("the instrument colours differ clearly from each other and from the grid, also for colour-blind players")
{
    // Distances in the CIELAB colour space, where about 2 is the smallest that people see side by side.
    constexpr double clear = 18.0, clearWhenColourBlind = 10.0;
    for (const auto sight : {Sight::full, Sight::withoutRed, Sight::withoutGreen, Sight::withoutBlue}) {
        CAPTURE(static_cast<int>(sight));
        const auto enough = sight == Sight::full ? clear : clearWhenColourBlind;
        for (int number = 1; number <= look::numInstrumentColours; ++number) {
            CAPTURE(number);
            const auto colour = look::instrumentColour(number);
            for (int other = 1; other < number; ++other) {
                CAPTURE(other);
                CHECK(distance(colour, look::instrumentColour(other), sight) > enough);
            }
            for (const auto behind : {look::colour::divider, look::colour::control, look::colour::panel})
                CHECK(distance(colour, behind, sight) > enough);
        }
    }
    for (int number = 1; number <= look::numInstrumentColours; ++number) {
        CAPTURE(number);
        const auto colour = look::instrumentColour(number);
        CHECK(distance(colour, look::colour::active, Sight::full) > 2 * clear); // The frame around a selected note.
        CHECK(contrast(colour, look::colour::panel) >= easyToSee);
        CHECK(contrast(look::textOn(colour), colour) >= easyInLargeText); // The number in the synth strip.
    }
}

TEST_CASE("the instrument colours repeat after twenty")
{
    CHECK(look::numInstrumentColours == 20);
    for (int number = 1; number + 20 <= InstrumentNumber::highest; ++number)
        CHECK(look::instrumentColour(number) == look::instrumentColour(number + 20));
}

TEST_CASE("the sign for a silent track fills its area as far as its shape allows, at every size")
{
    constexpr int margin = 10;
    for (const auto& size : {juce::Point{14, 12}, juce::Point{28, 24}, juce::Point{44, 44}, juce::Point{60, 12}}) {
        CAPTURE(size.x);
        CAPTURE(size.y);
        juce::Image image{juce::Image::RGB, size.x + 2 * margin, size.y + 2 * margin, true};
        const auto area = image.getBounds().reduced(margin);
        {
            juce::Graphics g{image};
            look::drawSilentSign(g, area.toFloat(), juce::Colours::white);
        }
        juce::Rectangle<int> drawn;
        for (int y = 0; y < image.getHeight(); ++y)
            for (int x = 0; x < image.getWidth(); ++x)
                if (image.getPixelAt(x, y).getBrightness() > 0.2f)
                    drawn = drawn.getUnion({x, y, 1, 1});
        CHECK(area.contains(drawn));
        CHECK((drawn.getWidth() >= area.getWidth() - 2 || drawn.getHeight() >= area.getHeight() - 2));
        CHECK(drawn.getWidth() > drawn.getHeight());
        CHECK((drawn.getCentre() - area.getCentre()).getDistanceFromOrigin() <= 1);
    }
}
