#include "../Contrast.h"
#include "ChosenFills.h"
#include "synth/TextField.h"

#include <doctest/doctest.h>

#include <numeric>

using namespace iconsequence;
using test::contrast;
using test::linear;

namespace {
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

int channelDifference(juce::Colour a, juce::Colour b)
{
    return std::max({std::abs(a.getRed() - b.getRed()), std::abs(a.getGreen() - b.getGreen()),
                     std::abs(a.getBlue() - b.getBlue())});
}

constexpr double easyToRead = 7.0;
constexpr double readable = 4.5;  // The least for small text in the WCAG 2 guidelines
constexpr double easyToSee = 3.0; // For edges and shapes rather than text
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
    CHECK(contrast(text, boxFill) >= easyToRead);
    CHECK(contrast(textOnMuteAndSolo, muteOn) >= readable);
    CHECK(contrast(textOnMuteAndSolo, soloOn) >= easyToRead);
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
    for (const auto whenOn : {active, muteOn, soloOn})
        CHECK(contrast(whenOn, control) >= easyToSee);
}

TEST_CASE("what is on, chosen or being typed in has the green of the frog, and nothing the blue of JUCE")
{
    using namespace look::colour;
    CHECK(active == ribbitGreen);
    const look::AppLookAndFeel appLook;
    for (const auto id : {static_cast<int>(juce::TextButton::buttonOnColourId),
                          static_cast<int>(juce::PopupMenu::highlightedBackgroundColourId),
                          static_cast<int>(juce::Slider::trackColourId),
                          static_cast<int>(juce::Slider::rotarySliderFillColourId),
                          static_cast<int>(juce::Slider::textBoxHighlightColourId),
                          static_cast<int>(juce::TextEditor::highlightColourId),
                          static_cast<int>(juce::CaretComponent::caretColourId)}) {
        CAPTURE(id);
        CHECK(appLook.findColour(id).withAlpha(1.0f) == ribbitGreen);
    }
}

TEST_CASE("MUTE and SOLO also differ in lightness, for people who cannot tell grey from yellow")
{
    CHECK(contrast(look::colour::muteOn, look::colour::soloOn) >= 2.0);
}

TEST_CASE("every note has the fill that was chosen for it")
{
    REQUIRE(test::chosenFills.size() == static_cast<size_t>(Pitch::highest - Pitch::lowest + 1));
    for (size_t semitones = 0; semitones < test::chosenFills.size(); ++semitones) {
        CAPTURE(semitones);
        const auto fill = look::noteFill(Pitch{Pitch::lowest + static_cast<int>(semitones)});
        CHECK(channelDifference(fill, juce::Colour{0xff000000 | test::chosenFills[semitones]}) <= 1);
    }
}

TEST_CASE("the text on a note is white")
{
    CHECK(look::colour::textOnNote == juce::Colours::white);
}

TEST_CASE("the number on an instrument's colour is near black from a brightness of 68 up, and white below")
{
    CHECK(look::textOn(juce::Colour{0xffa5a5a5}) == look::colour::textOnDark);   // CIE L* 67.7
    CHECK(look::textOn(juce::Colour{0xffa6a6a6}) == look::colour::textOnBright); // 68.1
    for (const juce::uint32 dark : {0xff000000, 0xff0000ff, 0xffcb5a00, 0xffcd2538, 0xff7fad6f, 0xffa192ff}) {
        CAPTURE(dark);
        CHECK(look::textOn(juce::Colour{dark}) == look::colour::textOnDark);
    }
    for (const juce::uint32 bright : {0xffff81c1, 0xffffa048, 0xff8fe854, 0xffffffff}) {
        CAPTURE(bright);
        CHECK(look::textOn(juce::Colour{bright}) == look::colour::textOnBright);
    }
}

TEST_CASE("each instrument has the colour that was chosen for it, with a black number on the light ones")
{
    REQUIRE(static_cast<int>(test::chosenColours.size()) == InstrumentNumber::highest);
    for (int number = 1; number <= InstrumentNumber::highest; ++number) {
        CAPTURE(number);
        const auto colour = look::instrumentColour(number);
        CHECK(colour == juce::Colour{0xff000000 | test::chosenColours[static_cast<size_t>(number - 1)]});
        const auto isLight = (number - 1) / 11 % 3 == 0;
        CHECK(look::textOn(colour) == (isLight ? look::colour::textOnBright : look::colour::textOnDark));
    }
}

TEST_CASE("the instrument colours differ from each other and from the green of the frame around a selected note")
{
    // Distances in the CIELAB colour space, where about 2 is the smallest that people see side by side. 99 colours are
    // too many for all of them to differ by more. The first 33, which songs use most, differ by much more. Each limit
    // lies just below what the closest colours have.
    constexpr double different = 1.9, differentInFirst33 = 13.0, clearFromGreen = 18.0;
    for (int number = 1; number <= InstrumentNumber::highest; ++number) {
        CAPTURE(number);
        const auto colour = look::instrumentColour(number);
        for (int other = 1; other < number; ++other) {
            CAPTURE(other);
            CHECK(distance(colour, look::instrumentColour(other), Sight::full) >
                  (number <= 33 ? differentInFirst33 : different));
        }
        CHECK(distance(colour, look::colour::active, Sight::full) > clearFromGreen);
    }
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
