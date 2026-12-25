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

// C-0, C-2, F#3, C-5 and C-7. Their fills in the tests are from the script that worked out the table.
constexpr std::array<int, 5> exampleSemitones{0, 24, 42, 60, 84};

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
        std::array<juce::uint32, 5> fills; // Of the example notes.
    };
    constexpr std::array<juce::uint32, 5> withoutHue{0xff22612d, 0xff28688a, 0xff925fd0, 0xffed728b, 0xffedd459};
    // Two nearly equal yellow-greens can give very different fills. The hue of the instrument then lies half a turn
    // from the middle of the hues of the pitches, and the way to it changes direction.
    const std::array examples{
        Example{0xffffffff, withoutHue},
        Example{0xff808080, withoutHue},
        Example{0xff8b8680, withoutHue}, // A grey with so little of a hue that it counts as none
        Example{0xffb0a890, {0xff005d74, 0xff6e40dc, 0xffcd3ba8, 0xffff6855, 0xfff7d200}}, // and one with a little more
        Example{0xffaacd3c, {0xff005c7b, 0xff7c3ad6, 0xffd43798, 0xffff6a3b, 0xffe8d800}}, // Yellow-green, hue 122.3
        Example{0xffafd72d, {0xff136300, 0xff006c78, 0xff0074f4, 0xffc277ff, 0xffffc6ca}}, // and 122.7
    };
    for (const auto& example : examples)
        for (size_t i = 0; i < exampleSemitones.size(); ++i) {
            const juce::Colour instrument{example.instrument};
            CAPTURE(instrument.toDisplayString(false).toStdString());
            CAPTURE(exampleSemitones[i]);
            const auto fill = look::noteFill(Pitch{Pitch::lowest + exampleSemitones[i]}, instrument);
            CHECK(channelDifference(fill, juce::Colour{example.fills[i]}) <= 1);
        }
}

TEST_CASE("without any of the instrument's hue, a note keeps its own hue and saturation with every instrument")
{
    constexpr std::array<juce::uint32, 5> fills{0xff006320, 0xff006994, 0xff9a54e6, 0xffff6287, 0xfff4d300};
    for (size_t i = 0; i < exampleSemitones.size(); ++i) {
        CAPTURE(exampleSemitones[i]);
        const auto fill = look::noteFill(Pitch{Pitch::lowest + exampleSemitones[i]}, juce::Colours::red, 0.0);
        CHECK(channelDifference(fill, juce::Colour{fills[i]}) <= 1);
    }
    for (const auto pitch : everyPitch()) {
        CAPTURE(pitch.value());
        const auto fill = look::noteFill(pitch, juce::Colours::red, 0.0);
        CHECK(look::noteFill(pitch, juce::Colour{0xff808080}, 0.0) == fill);
        for (int number = 1; number <= look::numInstrumentColours; ++number) {
            CAPTURE(number);
            CHECK(look::noteFill(pitch, look::instrumentColour(number), 0.0) == fill);
        }
    }
}

TEST_CASE("the brightness of a fill rises with the pitch and never depends on the instrument")
{
    std::vector<juce::Colour> instruments{juce::Colour{0xff808080}, juce::Colour{0xff8b8680}, juce::Colour{0xffb0a890},
                                          juce::Colour{0xffaacd3c}, juce::Colour{0xffafd72d}, juce::Colours::black,
                                          juce::Colours::red,       juce::Colours::lime,      juce::Colours::blue};
    for (int number = 1; number <= look::numInstrumentColours; ++number)
        instruments.push_back(look::instrumentColour(number));

    // A screen shows whole steps of red, green and blue. Rounding to them moves the brightness by up to 0.2 either way,
    // and low notes hardly differ by more, so one can get a little darker than the note below. Nobody sees 0.3, and
    // these limits lie just above what rounding does, so that a real mistake still fails.
    const auto mostDarkerThanBelow = [](size_t note) { return note < 10 ? 0.3 : note < 12 ? 0.06 : 0.0; };
    for (const auto instrument : instruments) {
        CAPTURE(instrument.toDisplayString(false).toStdString());
        std::vector<double> brightness;
        for (const auto pitch : everyPitch())
            brightness.push_back(cielab(look::noteFill(pitch, instrument), Sight::full)[0]);
        for (size_t note = 0; note < brightness.size(); ++note) {
            CAPTURE(note);
            const auto place = static_cast<double>(note) / static_cast<double>(brightness.size() - 1);
            CHECK(std::abs(brightness[note] - (36 + 49 * std::pow(place, 1.75))) <= 0.3);
            if (note >= 1)
                CHECK(brightness[note] > brightness[note - 1] - mostDarkerThanBelow(note));
            if (note >= 5)
                CHECK(brightness[note] > brightness[note - 5]);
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

TEST_CASE("each instrument's number has the colour that was chosen for it")
{
    for (int number = 1; number <= look::numInstrumentColours; ++number) {
        CAPTURE(number);
        CHECK(look::textOn(look::instrumentColour(number)) == look::colour::textOnBright);
    }
}

TEST_CASE("the instrument colours are the ones that were chosen")
{
    constexpr std::array<juce::uint32, 20> chosen{
        0xff85d2ff, 0xffffb378, 0xffff9ec9, 0xfffff160, 0xffc8aaff, 0xff97f68e, 0xffff9b94,
        0xffffffff, 0xff99c190, 0xff60fff6, 0xffd4ca45, 0xff00cacb, 0xfff2cafc, 0xffffe5b1,
        0xffbee1ac, 0xff1dc3ff, 0xff97d871, 0xffffcbc2, 0xffe9ab2b, 0xff32dfb2};
    REQUIRE(static_cast<int>(chosen.size()) == look::numInstrumentColours);
    for (size_t i = 0; i < chosen.size(); ++i) {
        CAPTURE(i + 1);
        CHECK(look::instrumentColour(static_cast<int>(i) + 1) == juce::Colour{chosen[i]});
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
