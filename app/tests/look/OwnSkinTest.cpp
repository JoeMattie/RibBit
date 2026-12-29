// A skin that somebody made from one that comes with the app: its colours, and its text in a file.

#include "../Contrast.h"
#include "../OtherSkin.h"
#include "look/Oklab.h"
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

const juce::Colour nearlyWhite{0xfff4f1ea}, nearlyBlack{0xff15120d}, pink{0xffff7ac8}, orange{0xffff8c00},
    blue{0xff1e3a8a};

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
            .automation = orange,
            .automationPage = blue,
            .firstHue = 0,
            .lastHue = 359,
            .darkest = 10,
            .brightest = 95,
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
                                      .record = colour,
                                      .automation = colour,
                                      .automationPage = colour});
            for (const auto picked :
                 {&look::Skin::page, &look::Skin::panel, &look::Skin::control, &look::Skin::text,
                  &look::Skin::ribbitGreen, &look::Skin::active, &look::Skin::ribbitRed, &look::Skin::automation,
                  &look::Skin::backBright})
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
    CHECK(contrast(skin.text, skin.groupOutline) >= readable);
    CHECK(contrast(skin.muteOnGroup, skin.groupOutline) >= 2.0);
    CHECK(contrast(skin.textOnMuteOnGroup, skin.muteOnGroup) >= readable);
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

TEST_CASE("SOLO on an own skin takes whichever of the two yellows has more contrast with its buttons")
{
    const auto yellow = look::Skin{};
    const auto& daylightSkin = look::readyMadeSkin("Daylight")->skin;
    for (const auto* madeFrom : {"RibBit", "Daylight"})
        for (const auto button : {juce::Colour{0xff282828}, juce::Colour{0xff888888}, juce::Colour{0xff909090},
                                  juce::Colours::white}) {
            CAPTURE(madeFrom);
            CAPTURE(button.toString());
            const auto skin = skinOf({.name = "Mine", .madeFrom = madeFrom, .buttons = button});
            const auto amberIsClearer =
                contrast(daylightSkin.soloOn, skin.control) > contrast(yellow.soloOn, skin.control);
            CHECK(skin.soloOn == (amberIsClearer ? daylightSkin.soloOn : yellow.soloOn));
            CHECK(skin.textOnSolo == (amberIsClearer ? daylightSkin.textOnSolo : yellow.textOnSolo));
            CHECK(contrast(skin.soloOn, skin.control) >= contrast(yellow.soloOn, skin.control));
            CHECK(contrast(skin.soloOn, skin.control) >= contrast(daylightSkin.soloOn, skin.control));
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
                const auto lit = juce::Colour::fromHSV(static_cast<float>(hue) / 360, 0.9f, brightness, 1.0f);
                const auto skin = skinOf({.name = "Mine", .madeFrom = name, .on = lit, .automation = lit});
                CHECK(contrast(skin.textOnActive, skin.active) >= readableOnAnyColour);
                CHECK(contrast(skin.textOnHeldDarkKey, skin.heldDarkKey) >= readableOnAnyColour);
                CHECK(contrast(skin.textOnAutomation, skin.automation) >= readableOnAnyColour);
            }
    // Nobody has touched MUTE, so its words must not turn over with a small change of others.
    const auto usual = look::Skin{};
    CHECK(skinOf({.name = "Mine", .madeFrom = "RibBit", .words = usual.text.darker(0.02f)}).textOnMute ==
          usual.textOnMute);
}

TEST_CASE("the empty slots of the grids follow the panels and the buttons, and never the words")
{
    const juce::Colour panels{0xff10241c}, buttons{0xff2c5a48};
    for (const auto& [name, usual] : readyMadeSkins())
        for (const auto words : {nearlyWhite, nearlyBlack, pink}) {
            CAPTURE(name);
            CAPTURE(words.toString());
            const auto onlyWords = skinOf({.name = "Mine", .madeFrom = name, .words = words});
            CHECK(onlyWords.slotBright == usual.slotBright);
            CHECK(onlyWords.slotDark == usual.slotDark);

            OwnSkin own{.name = "Mine", .madeFrom = name, .panels = panels, .buttons = buttons};
            const auto before = skinOf(own);
            CHECK(before.slotBright != usual.slotBright);
            CHECK(before.slotDark != usual.slotDark);
            own.words = words;
            CHECK(skinOf(own).slotBright == before.slotBright);
            CHECK(skinOf(own).slotDark == before.slotDark);
        }
}

TEST_CASE("the two shades of the empty slots can be told apart, whatever panels and buttons somebody picks")
{
    constexpr double toldApart = 1.14;
    constexpr std::array picked{0xff000000u, 0xff161616u, 0xff303030u, 0xffd9d7cfu,
                                0xfff1efe8u, 0xffffffffu, 0xff0000ffu};
    for (const auto& [name, usual] : readyMadeSkins())
        for (const auto panels : picked)
            for (const auto buttons : picked) {
                CAPTURE(name);
                CAPTURE(panels);
                CAPTURE(buttons);
                const auto skin = skinOf({.name = "Mine",
                                          .madeFrom = name,
                                          .panels = juce::Colour{panels},
                                          .buttons = juce::Colour{buttons}});
                CHECK(contrast(skin.slotBright, skin.slotDark) >= toldApart);
            }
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
                                  .record = aLittle(usual.ribbitRed),
                                  .automation = aLittle(usual.automation),
                                  .automationPage = aLittle(usual.backBright)});
        for (size_t index = 0; index < test::everyColour.size(); ++index) {
            CAPTURE(index);
            const auto before = usual.*test::everyColour[index], after = skin.*test::everyColour[index];
            CHECK(std::abs(before.getRed() - after.getRed()) <= 8);
            CHECK(std::abs(before.getGreen() - after.getGreen()) <= 8);
            CHECK(std::abs(before.getBlue() - after.getBlue()) <= 8);
        }
    }
}

TEST_CASE("the colours for automation and for its page change their own places, and nothing else")
{
    using Colours = std::vector<look::ColourName>;
    const auto checkChanges = [](const OwnSkin& own, const Colours& changed, const Colours& perhaps) {
        const auto skin = skinOf(own);
        const auto& usual = look::readyMadeSkin(own.madeFrom)->skin;
        for (size_t index = 0; index < test::everyColour.size(); ++index) {
            CAPTURE(index);
            const auto colour = test::everyColour[index];
            if (std::ranges::find(perhaps, colour) == perhaps.end())
                CHECK((skin.*colour != usual.*colour) == (std::ranges::find(changed, colour) != changed.end()));
        }
    };
    for (const auto& [name, usual] : readyMadeSkins()) {
        CAPTURE(name);
        checkChanges({.name = "Mine", .madeFrom = name, .automation = orange},
                     {&look::Skin::automation, &look::Skin::automationEdge}, {&look::Skin::textOnAutomation});
        checkChanges({.name = "Mine", .madeFrom = name, .automationPage = blue},
                     {&look::Skin::backBright, &look::Skin::backDark}, {});
    }
}

TEST_CASE("the edge of an automation note and the second shade of its page are mixed from the picked colours")
{
    for (const auto& [name, usual] : readyMadeSkins()) {
        CAPTURE(name);
        const auto skin = skinOf({.name = "Mine", .madeFrom = name, .automation = orange, .automationPage = blue});
        CHECK(std::abs(skin.automationEdge.getHue() - orange.getHue()) < 0.03f);
        CHECK(std::abs(skin.backDark.getHue() - blue.getHue()) < 0.03f);
    }
}

TEST_CASE("the second shade of the automation page stays the lighter or the darker one when somebody picks the first")
{
    const auto isSecondLighter = [](const OwnSkin& own) {
        const auto skin = skinOf(own);
        return look::cieLightness(skin.backDark) > look::cieLightness(skin.backBright);
    };
    for (const auto& [name, usual] : readyMadeSkins())
        for (const auto panels : {usual.panel, juce::Colour{0xfff1efe8}, juce::Colour{0xff0f0f0f}}) {
            CAPTURE(name);
            CAPTURE(panels.toString());
            OwnSkin own{.name = "Mine", .madeFrom = name, .panels = panels};
            const auto wasLighter = isSecondLighter(own);
            for (const auto picked : {skinOf(own).backBright.darker(0.02f), juce::Colour{0xff303030}, blue, orange}) {
                CAPTURE(picked.toString());
                own.automationPage = picked;
                CHECK(isSecondLighter(own) == wasLighter);
            }
        }
}

TEST_CASE("the two shades of the automation page can be told apart, whatever colour somebody picks")
{
    constexpr double toldApart = 1.14;
    for (const auto& [name, usual] : readyMadeSkins())
        for (const auto panels : {usual.panel, juce::Colour{0xfff1efe8}})
            for (const auto picked : {0xff000000u, 0xff080808u, 0xff0a0a0au, 0xff161616u, 0xfff4f4f4u, 0xffffffffu,
                                      0xff0000ffu, 0xffffff00u}) {
                CAPTURE(name);
                CAPTURE(panels.toString());
                CAPTURE(picked);
                const auto skin = skinOf({.name = "Mine",
                                          .madeFrom = name,
                                          .panels = panels,
                                          .automationPage = juce::Colour{picked}});
                CHECK(skin.backBright == juce::Colour{picked});
                CHECK(contrast(skin.backBright, skin.backDark) >= toldApart);
            }
}

TEST_CASE("an own skin of before keeps its colours for automation, and its page still goes along with the panels")
{
    // As the app had them before people could pick them.
    const std::array pages{std::pair{0xffe8d4eeu, 0xfff1e0efu}, std::pair{0xfffdd6d2u, 0xffffe1d7u},
                           std::pair{0xffb7dfffu, 0xffbdecffu}, std::pair{0xffe5dae7u, 0xffefe4ecu},
                           std::pair{0xffd9d1ebu, 0xffccc1e2u}};
    REQUIRE(pages.size() == readyMadeSkins().size());
    for (size_t index = 0; index < pages.size(); ++index) {
        const auto& [name, usual] = readyMadeSkins()[index];
        CAPTURE(name);
        auto own = lightOne();
        own.madeFrom = name;
        const auto skin = skinOf(own);
        for (const auto colour : {&look::Skin::automation, &look::Skin::automationEdge, &look::Skin::textOnAutomation})
            CHECK(skin.*colour == usual.*colour);
        CHECK(skin.backBright == juce::Colour{pages[index].first});
        CHECK(skin.backDark == juce::Colour{pages[index].second});
        CHECK(filledIn(own).automation == usual.automation);
        CHECK(filledIn(own).automationPage == skin.backBright);

        own.automation = orange;
        CHECK(skinOf(own).backBright == skin.backBright);
        CHECK(skinOf(own).backDark == skin.backDark);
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
    CHECK(one.hueOfFirstC == one.hueOfLastB);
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

TEST_CASE("only a file with a colour for automation says that it is of a newer version")
{
    const auto isIn = [](const OwnSkin& skin, const char* line) {
        return skinToText(skin).find(line) != std::string::npos;
    };
    auto own = withEverything();
    CHECK(isIn(own, "\"formatVersion\": 2,"));
    CHECK(isIn(own, "\"oldestReader\": 1,"));
    own.automation.reset();
    CHECK(isIn(own, "\"formatVersion\": 2,"));
    own.automationPage.reset();
    CHECK(isIn(own, "\"formatVersion\": 1,"));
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

    auto withoutPage = withEverything();
    withoutPage.automationPage.reset();
    CHECK(open(replaced(text, "#1e3a8a", "blue")).skin == withoutPage);

    expected.saturation = 100;
    CHECK(open(replaced(text, "\"saturation\": 40", "\"saturation\": 4000")).skin == expected);

    // The notes get brighter as they get higher in every skin.
    expected = withEverything();
    expected.darkest = 95;
    expected.brightest = 99;
    CHECK(open(replaced(text, "\"darkest\": 10", "\"darkest\": 99")).skin == expected);
}

TEST_CASE("of a skin from a newer version, what this one knows counts, and its file stays")
{
    const auto text = skinToText(withEverything());
    const auto withMore = replaced(replaced(text, "\"formatVersion\": 2", "\"formatVersion\": 3"), "\"strength\": 5",
                                   "\"strength\": 5,\n\"glow\": 7");
    const auto opened = open(withMore);
    CHECK(opened.skin == withEverything());
    CHECK(opened.report.newer);
    CHECK(opened.report.losesParts);
    CHECK(opened.report.keepOriginal());

    const auto fromLater = open(replaced(text, "\"madeFrom\": \"Candy\"", "\"madeFrom\": \"Pond\""));
    CHECK(fromLater.skin.madeFrom == "Pond");
    CHECK(fromLater.report.newer);

    const auto muchLater = replaced(text, "\"formatVersion\": 2", "\"formatVersion\": 1000");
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
