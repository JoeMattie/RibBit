// A skin that somebody made from one that comes with the app: its colours, and its text in a file.

#include "../Contrast.h"
#include "../OtherSkin.h"
#include "look/OwnSkin.h"
#include "look/Skins.h"

#include <doctest/doctest.h>

using namespace iconsequence;
using look::filledIn;
using look::OwnSkin;
using look::readyMadeSkins;
using look::skinOf;
using test::contrast;

namespace {
constexpr double easyToSee = 3.0;
constexpr double readable = 4.5;
constexpr double readableOnAnyColour = 4.3; // No more is possible on every colour, with the dark words of RibBit.

const juce::Colour nearlyWhite{0xfff4f1ea}, nearlyBlack{0xff15120d}, pink{0xffff7ac8};

void checkSame(const look::Skin& one, const look::Skin& other)
{
    for (size_t index = 0; index < test::everyColour.size(); ++index) {
        CAPTURE(index);
        CHECK(one.*test::everyColour[index] == other.*test::everyColour[index]);
    }
    const look::Palette first{one}, second{other};
    for (int pitch = Pitch::lowest; pitch <= Pitch::highest; ++pitch)
        CHECK(first.noteFill(Pitch{pitch}) == second.noteFill(Pitch{pitch}));
    for (int number = InstrumentNumber::lowest; number <= InstrumentNumber::highest; ++number)
        CHECK(first.instrumentColour(number) == second.instrumentColour(number));
}

// The same as RibBit, but light.
OwnSkin lightOne()
{
    return {.name = "Paper",
            .madeFrom = "RibBit",
            .background = juce::Colour{0xffdedcd5},
            .panels = juce::Colour{0xfff1efe8},
            .buttons = juce::Colour{0xffd9d7cf},
            .words = nearlyBlack};
}

OwnSkin withEverything()
{
    return {.name = juce::String::fromUTF8("N\xc3\xa4"
                                           "chte \"am\" Teich"),
            .madeFrom = "Candy",
            .background = juce::Colour{0xff010203},
            .panels = juce::Colour{0xff111213},
            .buttons = juce::Colour{0xff212223},
            .words = juce::Colour{0xfff1f2f3},
            .on = juce::Colour{0xff00ff80},
            .record = juce::Colour{0xffff0010},
            .firstHue = 0,
            .lastHue = 359,
            .darkest = 10,
            .brightest = 89,
            .saturation = 40,
            .strength = 5};
}

float saturationOf(juce::Colour colour)
{
    return colour.getSaturation();
}

look::OpenedSkin open(const std::string& text)
{
    const auto opened = look::skinFromText(text);
    REQUIRE(opened);
    return opened.value();
}

std::string replaced(std::string text, const std::string& what, const std::string& with)
{
    const auto place = text.find(what);
    REQUIRE(place != std::string::npos);
    return text.replace(place, what.size(), with);
}
} // namespace

TEST_CASE("a skin in which nobody has changed anything is the one that it was made from")
{
    for (const auto& [name, skin] : readyMadeSkins()) {
        CAPTURE(name);
        checkSame(skinOf({.name = "Mine", .madeFrom = name}), skin);
    }
    checkSame(skinOf({.name = "Mine", .madeFrom = "One of a later version"}), readyMadeSkins().front().skin);
}

TEST_CASE("the app takes every colour as it was picked, also when nobody can read its words any more")
{
    for (const auto& [name, usual] : readyMadeSkins())
        for (const auto colour : {juce::Colours::white, juce::Colours::black, pink}) {
            CAPTURE(name);
            CAPTURE(colour.toString());
            const auto skin = skinOf({.name = "Mine",
                                      .madeFrom = name,
                                      .background = colour,
                                      .panels = colour,
                                      .buttons = colour,
                                      .words = colour,
                                      .on = colour,
                                      .record = colour});
            for (const auto picked : {&look::Skin::page, &look::Skin::panel, &look::Skin::control, &look::Skin::text,
                                      &look::Skin::ribbitGreen, &look::Skin::active, &look::Skin::ribbitRed})
                CHECK(skin.*picked == colour);
        }
}

TEST_CASE("a skin that is turned from dark to light has edges, quiet words and signs that show on it")
{
    const auto skin = skinOf(lightOne());
    for (const auto surface : {skin.page, skin.panel, skin.control}) {
        CHECK(contrast(skin.textQuiet, surface) >= readable);
        CHECK(contrast(skin.warning, surface) >= readable);
        CHECK(contrast(skin.focus, surface) >= easyToSee);
    }
    CHECK(contrast(skin.playhead, skin.page) >= easyToSee);
    CHECK(contrast(skin.outline, skin.panel) >= 2.0);
    CHECK(contrast(skin.mixerWord, skin.control) >= readable);
    CHECK(contrast(skin.textOnHotkey, skin.hotkey) >= readable);
    CHECK(contrast(skin.soloOn, skin.control) >= easyToSee);
    CHECK(contrast(skin.pattern, skin.emptyPlace) >= 1.5);
}

TEST_CASE("in a light own skin, SOLO stays easy to see on the buttons, whatever skin it was made from")
{
    for (const auto& [name, usual] : readyMadeSkins()) {
        CAPTURE(name);
        auto own = lightOne();
        own.madeFrom = name;
        const auto skin = skinOf(own);
        CHECK(contrast(skin.soloOn, skin.control) >= easyToSee);
        CHECK(contrast(skin.textOnSolo, skin.soloOn) >= readable);
    }
}

TEST_CASE("the words in the boxes of the Mixer can be read on the filled part too")
{
    for (const auto& [name, usual] : readyMadeSkins()) {
        CAPTURE(name);
        auto light = lightOne();
        light.madeFrom = name;
        const OwnSkin dark{
            .name = "Night", .madeFrom = name, .background = nearlyBlack, .words = nearlyWhite, .on = pink};
        for (const auto& skin : {skinOf(light), skinOf(dark)})
            CHECK(contrast(skin.text, skin.boxFill) >= readable);
    }
}

TEST_CASE("the keys of the keyboards stay black and white in a light skin")
{
    for (const auto& [name, usual] : readyMadeSkins()) {
        CAPTURE(name);
        auto own = lightOne();
        own.madeFrom = name;
        const auto skin = skinOf(own);
        for (const auto dark : {skin.blackKey, skin.rowKeyDark, skin.behindKeys, skin.behindSmallKeys})
            CHECK(contrast(dark, juce::Colours::white) >= 10.0);
        for (const auto white : {&look::Skin::whiteKey, &look::Skin::topKeyLight, &look::Skin::bottomKeyLight})
            CHECK(skin.*white == usual.*white);
        CHECK(contrast(skin.textOnBlackKey, skin.blackKey) >= readable);
    }
}

TEST_CASE("words on what is lit are dark or light, whichever is easier to read")
{
    for (const auto& [name, usual] : readyMadeSkins())
        for (int hue = 0; hue < 360; hue += 30)
            for (const auto brightness : {0.1f, 0.4f, 0.7f, 1.0f}) {
                CAPTURE(name);
                CAPTURE(hue);
                CAPTURE(brightness);
                const auto on = juce::Colour::fromHSV(static_cast<float>(hue) / 360, 0.9f, brightness, 1.0f);
                const auto skin = skinOf({.name = "Mine", .madeFrom = name, .on = on});
                CHECK(contrast(skin.textOnActive, skin.active) >= readableOnAnyColour);
                CHECK(contrast(skin.textOnHeldDarkKey, skin.heldDarkKey) >= readableOnAnyColour);
            }
    // Nobody has touched MUTE, so its words must not turn over with a small change of others.
    const auto usual = look::Skin{};
    CHECK(skinOf({.name = "Mine", .madeFrom = "RibBit", .words = usual.text.darker(0.02f)}).textOnMute ==
          usual.textOnMute);
}

TEST_CASE("what follows a colour moves little when the colour moves little")
{
    for (const auto& [name, usual] : readyMadeSkins()) {
        CAPTURE(name);
        const auto aLittle = [](juce::Colour colour) {
            const auto red = colour.getRed() < 128 ? colour.getRed() + 2 : colour.getRed() - 2;
            return juce::Colour{static_cast<juce::uint8>(red), colour.getGreen(), colour.getBlue()};
        };
        const auto skin = skinOf({.name = "Mine",
                                  .madeFrom = name,
                                  .background = aLittle(usual.page),
                                  .panels = aLittle(usual.panel),
                                  .buttons = aLittle(usual.control),
                                  .words = aLittle(usual.text),
                                  .on = aLittle(usual.ribbitGreen),
                                  .record = aLittle(usual.ribbitRed)});
        for (size_t index = 0; index < test::everyColour.size(); ++index) {
            CAPTURE(index);
            const auto before = usual.*test::everyColour[index], after = skin.*test::everyColour[index];
            CHECK(std::abs(before.getRed() - after.getRed()) <= 8);
            CHECK(std::abs(before.getGreen() - after.getGreen()) <= 8);
            CHECK(std::abs(before.getBlue() - after.getBlue()) <= 8);
        }
    }
}

TEST_CASE("the hues of the notes go up from the first to the last, once around if need be")
{
    const auto rule =
        skinOf({.name = "Mine", .madeFrom = "RibBit", .firstHue = 200, .lastHue = 20}).notesAndInstruments;
    CHECK(rule.hueOfFirstC == 200.0);
    CHECK(rule.hueOfLastB == 380.0);
    const auto onlyLast = skinOf({.name = "Mine", .madeFrom = "RibBit", .lastHue = 180}).notesAndInstruments;
    CHECK(onlyLast.hueOfFirstC == look::ColourRule{}.hueOfFirstC);
    CHECK(onlyLast.hueOfLastB == 180.0);
    const auto one = skinOf({.name = "Mine", .madeFrom = "RibBit", .firstHue = 50, .lastHue = 50}).notesAndInstruments;
    CHECK(one.hueOfLastB - one.hueOfFirstC == doctest::Approx(360.0));
}

TEST_CASE("when the hues meet, the notes keep the whole circle, and a step of either end changes the span little")
{
    const auto spanOf = [](std::optional<int> first, std::optional<int> last) {
        const auto rule =
            skinOf({.name = "Mine", .madeFrom = "RibBit", .firstHue = first, .lastHue = last}).notesAndInstruments;
        return rule.hueOfLastB - rule.hueOfFirstC;
    };
    CHECK(spanOf(104, {}) == doctest::Approx(360.0)); // First at the last hue of RibBit.
    CHECK(spanOf({}, 134) == doctest::Approx(360.0)); // Last at the first hue of RibBit.
    const auto checkSteps = [&](bool sweepFirst, std::optional<int> picked) {
        const auto fixed = picked.value_or(sweepFirst ? 104 : 134);
        for (int value = 0; value < 359; ++value) {
            // At the picked end the span goes once around the circle, so the one step there is the wrap itself.
            if (value == fixed || value + 1 == fixed)
                continue;
            const auto here = sweepFirst ? spanOf(value, picked) : spanOf(picked, value);
            const auto next = sweepFirst ? spanOf(value + 1, picked) : spanOf(picked, value + 1);
            CAPTURE(sweepFirst);
            CAPTURE(fixed);
            CAPTURE(value);
            CAPTURE(here);
            CAPTURE(next);
            CHECK(std::abs(next - here) <= 2.0);
        }
    };
    for (const std::optional<int> picked : {std::optional<int>{}, std::optional<int>{0}, std::optional<int>{50},
                                            std::optional<int>{104}, std::optional<int>{134},
                                            std::optional<int>{200}, std::optional<int>{359}}) {
        checkSteps(true, picked);
        checkSteps(false, picked);
    }
}

TEST_CASE("brightness above the brightest ready-made note is brought down to it, in a skin and in a file")
{
    const auto text = skinToText(OwnSkin{.name = "Mine", .madeFrom = "RibBit", .brightest = 99});
    const auto opened = open(text);
    CHECK(opened.skin.brightest == 89);
    const auto rule = skinOf(OwnSkin{.name = "Mine", .madeFrom = "RibBit", .brightest = 99}).notesAndInstruments;
    CHECK(rule.sections.back().brightness <= doctest::Approx(89.0));
}

TEST_CASE("the brightness of the notes goes evenly from the darkest to the brightest")
{
    const auto brightnessOf = [](std::optional<int> darkest, std::optional<int> brightest) {
        const OwnSkin own{.name = "Mine", .madeFrom = "RibBit", .darkest = darkest, .brightest = brightest};
        std::vector<double> all;
        for (const auto& section : skinOf(own).notesAndInstruments.sections)
            all.push_back(section.brightness);
        return all;
    };
    const auto all = brightnessOf(20, 80);
    CHECK(all.front() == doctest::Approx(20.0));
    CHECK(all.back() == doctest::Approx(80.0));
    CHECK(std::ranges::is_sorted(all));
    CHECK(brightnessOf(20, {}).back() == doctest::Approx(90.0));
    CHECK(brightnessOf({}, 80).front() == doctest::Approx(35.0));
    for (const auto same : brightnessOf(60, 60))
        CHECK(same == doctest::Approx(60.0));
}

TEST_CASE("without saturation all notes are grey, and without strength all instruments")
{
    const look::Palette grey{skinOf({.name = "Mine", .madeFrom = "Candy", .saturation = 0, .strength = 0})};
    const look::Palette strong{skinOf({.name = "Mine", .madeFrom = "Lavender", .saturation = 100, .strength = 100})};
    const look::Palette lavender{skinOf({.name = "Mine", .madeFrom = "Lavender"})};
    for (const auto pitch : {Pitch{Pitch::lowest}, Pitch{50}, Pitch{Pitch::highest}}) {
        CHECK(saturationOf(grey.noteFill(pitch)) < 0.02f);
        CHECK(saturationOf(strong.noteFill(pitch)) > saturationOf(lavender.noteFill(pitch)));
    }
    for (const int number : {1, 20, 50, 99}) {
        CHECK(saturationOf(grey.instrumentColour(number)) < 0.02f);
        CHECK(saturationOf(strong.instrumentColour(number)) > saturationOf(lavender.instrumentColour(number)));
    }
}

TEST_CASE("a skin shows the values of the one that it was made from, and those give the same colours")
{
    const auto candy = filledIn({.name = "Mine", .madeFrom = "Candy"});
    CHECK(candy.firstHue == 190);
    CHECK(candy.lastHue == 50);
    CHECK(candy.darkest == 38);
    CHECK(candy.brightest == 89);
    CHECK(candy.saturation == 100);
    CHECK(candy.strength == 100);
    CHECK(candy.background == look::readyMadeSkin("Candy")->skin.page);
    checkSame(skinOf(candy), look::readyMadeSkin("Candy")->skin);
    const auto all = withEverything();
    CHECK(filledIn(all) == all);
}

TEST_CASE("a skin comes back from its text as it was")
{
    for (const auto& own : {OwnSkin{.name = "Mine", .madeFrom = "Daylight"}, lightOne(), withEverything(),
                            OwnSkin{.name = "Mine", .madeFrom = "Gunmetal", .darkest = 0, .strength = 0}}) {
        const auto text = skinToText(own);
        const auto opened = open(text);
        CHECK(opened.skin == own);
        CHECK_FALSE(opened.report.keepOriginal());
        CHECK_FALSE(opened.report.losesParts);
        CHECK(skinToText(opened.skin) == text);
    }
}

TEST_CASE("a value that makes no sense is as in the skin that this one was made from, and the rest counts")
{
    const auto text = skinToText(withEverything());
    auto expected = withEverything();
    expected.on.reset();
    auto opened = open(replaced(text, "#00ff80", "green"));
    CHECK(opened.skin == expected);
    CHECK(opened.report.keepOriginal()); // So Save leaves this file alone.

    expected = withEverything();
    expected.saturation.reset();
    opened = open(replaced(text, "\"saturation\": 40", "\"saturation\": \"much\""));
    CHECK(opened.skin == expected);
    CHECK(opened.report.keepOriginal());

    expected.saturation = 100;
    CHECK(open(replaced(text, "\"saturation\": 40", "\"saturation\": 4000")).skin == expected);

    // The notes get brighter as they get higher in every skin.
    expected = withEverything();
    expected.darkest = 5;
    expected.brightest = 10;
    CHECK(open(replaced(text, "\"brightest\": 89", "\"brightest\": 5")).skin == expected);
}

TEST_CASE("of a skin from a newer version, what this one knows counts, and its file stays")
{
    const auto text = skinToText(withEverything());
    const auto withMore = replaced(replaced(text, "\"formatVersion\": 1", "\"formatVersion\": 2"), "\"strength\": 5",
                                   "\"strength\": 5,\n\"glow\": 7");
    const auto opened = open(withMore);
    CHECK(opened.skin == withEverything());
    CHECK(opened.report.newer);
    CHECK(opened.report.losesParts);
    CHECK(opened.report.keepOriginal());

    const auto fromLater = open(replaced(text, "\"madeFrom\": \"Candy\"", "\"madeFrom\": \"Pond\""));
    CHECK(fromLater.skin.madeFrom == "Pond");
    CHECK(fromLater.report.newer);

    const auto muchLater = replaced(text, "\"formatVersion\": 1", "\"formatVersion\": 1000");
    CHECK_FALSE(look::skinFromText(replaced(muchLater, "\"oldestReader\": 1", "\"oldestReader\": 1000")));
}

TEST_CASE("a damaged file is refused with a reason, wherever it was cut off")
{
    const auto text = skinToText(withEverything());
    const auto whole = text.find_last_of('}') + 1;
    for (size_t length = 0; length < whole; ++length) {
        const auto opened = look::skinFromText(std::string_view{text}.substr(0, length));
        CHECK_FALSE(opened);
        if (!opened)
            CHECK_FALSE(opened.error().message.empty());
    }
    for (const auto* other : {"[]", "7", "{}", "{\"format\": \"pattern-sound\", \"formatVersion\": 1}", "GIF89a",
                              "{\"format\": \"pattern-skin\", \"formatVersion\": 1, \"oldestReader\": 1}"})
        CHECK_FALSE(look::skinFromText(other));
}
