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

TEST_CASE("every note has the fill that was chosen for it, with each of the 99 instruments")
{
    REQUIRE(everyPitch().size() == test::chosenFills.size());
    REQUIRE(static_cast<int>(test::chosenFills.front().size()) == InstrumentNumber::highest);
    int roundedOtherwise = 0;
    for (const auto pitch : everyPitch())
        for (int number = 1; number <= InstrumentNumber::highest; ++number) {
            CAPTURE(pitch.value());
            CAPTURE(number);
            const auto chosen = test::chosenFills[static_cast<size_t>(pitch.value() - Pitch::lowest)]
                                                 [static_cast<size_t>(number - 1)];
            const auto difference = channelDifference(look::noteFill(pitch, look::instrumentColour(number)),
                                                      juce::Colour{0xff000000 | chosen});
            CHECK(difference <= 1);
            roundedOtherwise += difference;
        }
    CHECK(roundedOtherwise <= 220); // Of 8,415 fills. The table is from another program, which rounds some otherwise.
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
        Example{0xff000000, withoutHue},
        Example{0xff8b8680, {0xff215f51, 0xff2362ae, 0xffa558c3, 0xffee727f, 0xfff2d355}}, // A saturation of 8%,
        Example{0xff8ca0b0, {0xff1e5f4c, 0xff23688e, 0xff7b65df, 0xffe171c5, 0xfff9cbb7}}, // just below 20%
        Example{0xffbca0b0, {0xff1e5e5e, 0xff245acd, 0xffa258c9, 0xfff16d96, 0xfff8cd9d}}, // and just above
        Example{0xffaacd3c, {0xff065b7b, 0xff7b3cd3, 0xffd23a97, 0xfffd6b3f, 0xffe7d81b}}, // Yellow-green, hue 122.3
        Example{0xffafd72d, {0xff156302, 0xff046c78, 0xff0574f2, 0xffc177fe, 0xffffc6ca}}, // and 122.7
        Example{0xffff0000, {0xff005e68, 0xff484ce3, 0xffbb45c6, 0xffff647c, 0xffffcd72}},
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

TEST_CASE("an instrument colour with more than 98.5% of the saturation there can be counts as having all of it")
{
    // With all of it, C-2 is as saturated as the screen can show. For these colours, that is with no red at all.
    const Pitch c2{Pitch::lowest + 24};
    CHECK(look::noteFill(c2, juce::Colour{0xff0ba0b0}).getRed() == 0); // 98.6%
    CHECK(look::noteFill(c2, juce::Colour{0xff0ea0b0}).getRed() > 0);  // 98.2%
}

TEST_CASE("the instrument changes a note as much as asked for, from not at all to all the way")
{
    struct Example {
        juce::uint32 instrument;
        double share;
        std::array<juce::uint32, 5> fills; // Of the example notes.
    };
    const std::array examples{
        Example{0xffff0000, 0.5, {0xff283edb, 0xff942dc3, 0xffd2389b, 0xffff6570, 0xffffca9a}},
        Example{0xffff0000, 1.0, {0xffae0000, 0xffc70000, 0xffe33427, 0xffff6856, 0xffffc7be}},
        Example{0xff8b8680, 0.5, {0xff315b5f, 0xff4f5ab3, 0xffa85da5, 0xffdd7e7c, 0xffeed37a}},
        Example{0xff8b8680, 1.0, {0xff445573, 0xff705a7b, 0xff966d7d, 0xffb79086, 0xffdfd3b7}},
        Example{0xff808080, 0.5, {0xff335e39, 0xff3b6780, 0xff8b68ba, 0xffda7e8e, 0xffe6d580}},
        Example{0xff808080, 1.0, {0xff4b584c, 0xff57646c, 0xff7e748f, 0xffb19195, 0xffdad5ba}},
    };
    for (const auto& example : examples) {
        const juce::Colour instrument{example.instrument};
        CAPTURE(instrument.toDisplayString(false).toStdString());
        CAPTURE(example.share);
        for (size_t i = 0; i < exampleSemitones.size(); ++i) {
            CAPTURE(exampleSemitones[i]);
            const auto fill = look::noteFill(Pitch{Pitch::lowest + exampleSemitones[i]}, instrument, example.share);
            CHECK(channelDifference(fill, juce::Colour{example.fills[i]}) <= 1);
        }
        for (const auto pitch : everyPitch()) { // Shares outside the range count as its ends.
            CAPTURE(pitch.value());
            CHECK(look::noteFill(pitch, instrument, -0.5) == look::noteFill(pitch, instrument, 0.0));
            CHECK(look::noteFill(pitch, instrument, 1.5) == look::noteFill(pitch, instrument, 1.0));
        }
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
        for (int number = 1; number <= InstrumentNumber::highest; ++number) {
            CAPTURE(number);
            CHECK(look::noteFill(pitch, look::instrumentColour(number), 0.0) == fill);
        }
    }
}

TEST_CASE("the brightness of a fill rises with the pitch and never depends on the instrument")
{
    std::vector<juce::Colour> instruments{juce::Colour{0xff808080}, juce::Colour{0xff8b8680}, juce::Colour{0xffb0a890},
                                          juce::Colour{0xffaacd3c}, juce::Colour{0xffafd72d}, juce::Colours::black,
                                          juce::Colours::white,     juce::Colours::red,       juce::Colours::lime,
                                          juce::Colours::blue};
    for (int number = 1; number <= InstrumentNumber::highest; ++number)
        instruments.push_back(look::instrumentColour(number));

    // A screen shows whole steps of red, green and blue. Rounding to them moves the brightness by up to 0.2 either way,
    // and low notes hardly differ by more, so one can get a little darker than the note below. Nobody sees 0.3, and
    // these limits lie just above what rounding does, so that a real mistake still fails.
    const auto mostDarkerThanBelow = [](size_t note) { return note < 10 ? 0.3 : note < 16 ? 0.12 : 0.0; };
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
            if (note >= 6)
                CHECK(brightness[note] > brightness[note - 6]);
        }
    }
}

TEST_CASE("the text on a note is white, which only high notes make hard to read")
{
    CHECK(look::colour::textOnNote == juce::Colours::white);
    const auto lowestUpTo = [](int semitones) {
        auto lowest = 21.0;
        for (int note = 0; note <= semitones; ++note)
            for (int number = 1; number <= InstrumentNumber::highest; ++number) {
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
    // too many for all of them to differ by more, so the number of the instrument is on every note. The first 33, which
    // songs use most, differ by much more. Each limit lies just below what the closest colours have.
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
