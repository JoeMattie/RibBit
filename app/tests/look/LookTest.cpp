#include "../Contrast.h"
#include "ChosenFills.h"
#include "synth/TextField.h"

#include <doctest/doctest.h>

#include <numeric>
#include <vector>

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

std::vector<Pitch> everyPitch()
{
    std::vector<Pitch> all;
    for (int value = Pitch::lowest; value <= Pitch::highest; ++value)
        all.emplace_back(value);
    return all;
}

constexpr double easyToRead = 7.0;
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
    CHECK(contrast(textOnMuteAndSolo, muteOn) >= easyToRead);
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

TEST_CASE("MUTE and SOLO also differ in lightness, for people who cannot tell red from yellow")
{
    CHECK(contrast(look::colour::muteOn, look::colour::soloOn) >= 2.0);
}

TEST_CASE("every note has the fill that was chosen for it, with each of the default instrument colours")
{
    REQUIRE(everyPitch().size() == test::chosenFills.size());
    REQUIRE(static_cast<int>(test::chosenFills.front().size()) == look::numInstrumentColours);
    int roundedOtherwise = 0;
    for (const auto pitch : everyPitch())
        for (int number = 1; number <= look::numInstrumentColours; ++number) {
            CAPTURE(pitch.value());
            CAPTURE(number);
            const auto chosen = test::chosenFills[static_cast<size_t>(pitch.value() - Pitch::lowest)]
                                                 [static_cast<size_t>(number - 1)];
            const auto difference = channelDifference(look::noteFill(pitch, look::instrumentColour(number)),
                                                      juce::Colour{0xff000000 | chosen});
            CHECK(difference <= 1);
            roundedOtherwise += difference;
        }
    CHECK(roundedOtherwise <= 5); // Of 1,700 fills.
}

TEST_CASE("the fills follow the same rule for an instrument colour that is not a default")
{
    struct Example {
        juce::uint32 instrument;
        std::array<juce::uint32, 5> fills; // C-0, C-2, F#3, C-5 and C-7, from the script that worked out the table.
    };
    constexpr std::array<int, 5> semitones{0, 24, 42, 60, 84};
    constexpr std::array<juce::uint32, 5> withoutHue{0xff335e39, 0xff3b6780, 0xff8b68ba, 0xffda7e8e, 0xffe6d580};
    // Two nearly equal yellow-greens can give very different fills. The hue of the instrument then lies half a turn
    // from the middle of the hues of the pitches, and the way to it changes direction.
    const std::array examples{
        Example{0xffffffff, withoutHue},
        Example{0xff808080, withoutHue},
        Example{0xff8b8680, withoutHue}, // A grey with so little of a hue that it counts as none
        Example{0xffb0a890, {0xff751ecb, 0xffb80589, 0xffe32f50, 0xfff47400, 0xfffad100}}, // and one with a little more
        Example{0xffaacd3c, {0xff8c04b6, 0xffc00067, 0xffe23616, 0xffdb8500, 0xffdbdc00}}, // Yellow-green, hue 122.3
        Example{0xffafd72d, {0xff306000, 0xff006f60, 0xff008498, 0xff009ffc, 0xffd5cfff}}, // and 122.7
    };
    for (const auto& example : examples)
        for (size_t i = 0; i < semitones.size(); ++i) {
            const juce::Colour instrument{example.instrument};
            CAPTURE(instrument.toDisplayString(false).toStdString());
            CAPTURE(semitones[i]);
            const auto fill = look::noteFill(Pitch{Pitch::lowest + semitones[i]}, instrument);
            CHECK(channelDifference(fill, juce::Colour{example.fills[i]}) <= 1);
        }
}

TEST_CASE("the brightness of a fill rises with the pitch and never depends on the instrument")
{
    std::vector<juce::Colour> instruments{juce::Colour{0xff808080}, juce::Colour{0xff8b8680}, juce::Colour{0xffb0a890},
                                          juce::Colour{0xffaacd3c}, juce::Colour{0xffafd72d}, juce::Colours::black,
                                          juce::Colours::red,       juce::Colours::lime,      juce::Colours::blue};
    for (int number = 1; number <= look::numInstrumentColours; ++number)
        instruments.push_back(look::instrumentColour(number));

    constexpr size_t nearlyEven = 9; // At the bottom the steps are smaller than what a screen can show.
    for (const auto instrument : instruments) {
        CAPTURE(instrument.toDisplayString(false).toStdString());
        std::vector<double> brightness;
        for (const auto pitch : everyPitch())
            brightness.push_back(cielab(look::noteFill(pitch, instrument), Sight::full)[0]);
        for (size_t note = 0; note < brightness.size(); ++note) {
            CAPTURE(note);
            const auto place = static_cast<double>(note) / static_cast<double>(brightness.size() - 1);
            CHECK(std::abs(brightness[note] - (36 + 49 * std::pow(place, 1.75))) <= 0.3);
            if (note >= nearlyEven)
                CHECK(brightness[note] > brightness[note - 1]);
            else if (note >= 4)
                CHECK(brightness[note] > brightness[note - 4]);
        }
    }
}

TEST_CASE("the text on a note is white, which only high notes make hard to read")
{
    CHECK(look::colour::textOnNote == juce::Colours::white);
    const auto lowestUpTo = [](int semitones) {
        auto lowest = 21.0;
        for (int note = 0; note <= semitones; ++note)
            for (int number = 1; number <= look::numInstrumentColours; ++number) {
                const auto fill = look::noteFill(Pitch{Pitch::lowest + note}, look::instrumentColour(number));
                lowest = std::min(lowest, contrast(look::colour::textOnNote, fill));
            }
        return lowest;
    };
    CHECK(lowestUpTo(24) >= 6.0);  // C-2
    CHECK(lowestUpTo(48) >= 3.8);  // C-4
    CHECK(lowestUpTo(60) >= 2.8);  // C-5
    CHECK(lowestUpTo(72) >= 2.0);  // C-6
    CHECK(lowestUpTo(84) >= 1.45); // C-7
}

TEST_CASE("the text on any other colour is white or near black, whichever is easier to read")
{
    CHECK(look::textOn(juce::Colours::black) == look::colour::textOnDark);
    CHECK(look::textOn(juce::Colours::white) == look::colour::textOnBright);
    for (int number = 1; number <= look::numInstrumentColours; ++number) {
        CAPTURE(number);
        const auto colour = look::instrumentColour(number);
        const auto whiteIsEasier =
            contrast(look::colour::textOnDark, colour) > contrast(look::colour::textOnBright, colour);
        CHECK(look::textOn(colour) == (whiteIsEasier ? look::colour::textOnDark : look::colour::textOnBright));
    }
}

TEST_CASE("the instrument colours differ from each other and stand out from the grid, also for colour-blind players")
{
    // Distances in the CIELAB colour space, where about 2 is the smallest that people see side by side. Colour-blind
    // players cannot tell some of these colours apart, so the number of the instrument is on every note.
    constexpr double different = 11.5, clear = 40.0;
    for (int number = 1; number <= look::numInstrumentColours; ++number) {
        CAPTURE(number);
        const auto colour = look::instrumentColour(number);
        for (int other = 1; other < number; ++other) {
            CAPTURE(other);
            CHECK(distance(colour, look::instrumentColour(other), Sight::full) > different);
        }
        for (const auto sight : {Sight::full, Sight::withoutRed, Sight::withoutGreen, Sight::withoutBlue})
            for (const auto behind : {look::colour::divider, look::colour::control, look::colour::panel})
                CHECK(distance(colour, behind, sight) > clear);
        CHECK(contrast(colour, look::colour::panel) >= easyToSee);
        CHECK(contrast(look::textOn(colour), colour) >= easyToRead); // The number in the synth strip.
        CHECK(distance(colour, look::colour::active, Sight::full) > 20.0); // The frame around a selected note.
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
