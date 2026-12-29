#include "../Contrast.h"
#include "../OtherSkin.h"
#include "look/Oklab.h"
#include "look/Skins.h"

#include <doctest/doctest.h>

#include <set>

using namespace iconsequence;
using look::readyMadeSkins;
using test::contrast;

namespace {
constexpr double easyToRead = 7.0;
constexpr double nearlyAsEasy = 6.9; // What the automation notes of RibBit have
constexpr double readable = 4.5;
constexpr double easyToSee = 3.0;

double hueOf(juce::Colour colour)
{
    const auto place = look::oklabOf(colour);
    return juce::radiansToDegrees(std::atan2(place.b, place.a));
}

double shorterWay(double fromHue, double toHue)
{
    return std::remainder(toHue - fromHue, 360.0);
}
} // namespace

TEST_CASE("the first skin is the look of RibBit, and each has a name and a page of its own")
{
    CHECK(readyMadeSkins().front().name == "RibBit");
    for (const auto colour : test::everyColour)
        CHECK(readyMadeSkins().front().skin.*colour == look::Skin{}.*colour);
    std::set<juce::String> names;
    std::set<juce::uint32> pages;
    for (const auto& [name, skin] : readyMadeSkins()) {
        CHECK(names.insert(name).second);
        CHECK(pages.insert(skin.page.getARGB()).second);
    }
}

TEST_CASE("in every skin, all words are easy to read")
{
    for (const auto& [name, skin] : readyMadeSkins()) {
        CAPTURE(name);
        for (const auto surface : {skin.page, skin.panel, skin.control}) {
            CHECK(contrast(skin.text, surface) >= easyToRead);
            CHECK(contrast(skin.textQuiet, surface) >= easyToRead);
            CHECK(contrast(skin.warning, surface) >= easyToRead);
        }
        CHECK(contrast(skin.textOnActive, skin.active) >= easyToRead);
        CHECK(contrast(skin.text, skin.boxFill) >= easyToRead);
        CHECK(contrast(skin.textOnMute, skin.muteOn) >= readable);
        CHECK(contrast(skin.textOnMuteOnGroup, skin.muteOnGroup) >= readable);
        CHECK(contrast(skin.text, skin.groupOutline) >= readable);
        CHECK(contrast(skin.textOnSolo, skin.soloOn) >= easyToRead);
        CHECK(contrast(skin.mixerWord, skin.control) >= easyToRead);
        CHECK(contrast(skin.textOnAutomation, skin.automation) >= nearlyAsEasy);
        CHECK(contrast(skin.automation, skin.backDark) >= readable); // The words of a note that changes nothing yet
        CHECK(contrast(skin.text, skin.armed) >= easyToRead);
        CHECK(contrast(skin.textOnWhiteKey, skin.whiteKey) >= easyToRead);
        CHECK(contrast(skin.textOnBlackKey, skin.blackKey) >= easyToRead);
        CHECK(contrast(skin.textOnHeldDarkKey, skin.heldDarkKey) >= easyToRead);
        CHECK(contrast(skin.textOnBright, skin.topKeyLight) >= easyToRead);
        CHECK(contrast(skin.textOnBright, skin.bottomKeyLight) >= easyToRead);
        CHECK(contrast(skin.textOnDark, skin.rowKeyDark) >= easyToRead);
        CHECK(contrast(skin.textOnHotkey, skin.hotkey) >= easyToRead);
    }
}

TEST_CASE("in every skin, controls and what is lit stand out from what is behind them")
{
    for (const auto& [name, skin] : readyMadeSkins()) {
        CAPTURE(name);
        for (const auto behind : {skin.panel, skin.control})
            for (const auto seen : {skin.outline, skin.active, skin.focus})
                CHECK(contrast(seen, behind) >= easyToSee);
        for (const auto whenOn : {skin.muteOn, skin.soloOn})
            CHECK(contrast(whenOn, skin.control) >= easyToSee);
        for (const auto onGroup : {skin.muteOnGroup, skin.soloOn, skin.control, skin.active, skin.panel})
            CHECK(contrast(onGroup, skin.groupOutline) >= 2.0);
        for (const auto beside : {skin.page, skin.boxFill}) // The line under the filled part of a box
            CHECK(contrast(skin.active, beside) >= easyToSee);
        CHECK(contrast(skin.ribbitRed, skin.control) >= easyToSee);
        CHECK(contrast(skin.playhead, skin.page) >= easyToSee);
        CHECK(contrast(skin.automation, skin.panel) >= easyToSee);
        CHECK(contrast(skin.whiteKey, skin.behindKeys) >= easyToSee);
        CHECK(contrast(skin.whiteKey, skin.behindSmallKeys) >= easyToSee);
        for (const auto atRest : {skin.blackKey, skin.rowKeyDark})
            CHECK(contrast(skin.heldDarkKey, atRest) >= easyToSee);
        for (const auto face : {skin.backDark, skin.backBright})
            CHECK(contrast(skin.ribbitRed, face) >= easyToSee); // The edge of an armed note that changes nothing yet
    }
}

TEST_CASE("in every skin, MUTE and SOLO also differ in lightness, for people who cannot tell their colours apart")
{
    for (const auto& [name, skin] : readyMadeSkins()) {
        CAPTURE(name);
        CHECK(contrast(skin.muteOn, skin.soloOn) >= 2.0);
    }
}

TEST_CASE("in every skin, higher notes are brighter, and white names on them are at least as clear as in RibBit")
{
    const look::Palette usual{{}};
    const auto lightness = [](juce::Colour colour) { return contrast(colour, juce::Colours::black); };
    for (const auto& [name, skin] : readyMadeSkins()) {
        CAPTURE(name);
        const look::Palette palette{skin};
        CHECK(skin.textOnNote == juce::Colours::white);
        const auto& sections = skin.notesAndInstruments.sections;
        for (size_t higher = 1; higher < sections.size(); ++higher)
            CHECK(sections[higher].brightness > sections[higher - 1].brightness);
        for (int semitones = 12; semitones + 12 <= Pitch::highest - Pitch::lowest; semitones += 24)
            CHECK(lightness(palette.noteFill(Pitch{Pitch::lowest + semitones + 12})) >
                  0.9 * lightness(palette.noteFill(Pitch{Pitch::lowest + semitones})));
        const Pitch highest{Pitch::highest};
        CHECK(contrast(skin.textOnNote, palette.noteFill(highest)) >=
              contrast(skin.textOnNote, usual.noteFill(highest)) - 0.05);
    }
}

TEST_CASE("the app begins with the skin that was chosen last, and an unknown one stays in the settings")
{
    const test::SkinForATest usual{{}};
    juce::PropertySet settings;
    juce::Component window;
    CHECK(look::chosenSkin(settings).name == "RibBit");
    const auto& candy = *std::ranges::find(readyMadeSkins(), juce::String{"Candy"}, &look::NamedSkin::name);
    look::choose(candy, settings, window);
    CHECK(look::colour::page == candy.skin.page);
    CHECK(look::chosenSkin(settings).name == "Candy");

    const auto key = settings.getAllProperties().getAllKeys()[0];
    settings.setValue(key, "A skin of a later version");
    CHECK(look::chosenSkin(settings).name == "RibBit");
    CHECK(settings.getValue(key) == "A skin of a later version");
}

TEST_CASE("the app begins with an own skin from its settings alone, and with a ready-made one when that is damaged")
{
    const test::SkinForATest usual{{}};
    juce::PropertySet settings;
    juce::Component window;
    const look::OwnSkin own{.name = "Night", .madeFrom = "Candy", .panels = juce::Colours::navy, .darkest = 12};
    look::choose(look::OwnSkinWithFile{own, std::nullopt}, settings, window);
    CHECK(look::colour::panel == juce::Colours::navy);
    CHECK(look::chosenOwnSkin(settings) == look::OwnSkinWithFile{own, std::nullopt});
    CHECK(look::chosenSkin(settings).name == "Night");
    CHECK(look::chosenSkin(settings).skin.panel == juce::Colours::navy);

    const auto whole = settings;
    for (const auto& key : juce::StringArray{settings.getAllProperties().getAllKeys()})
        for (const auto* damaged : {"", "Candy", "{\"format\": \"pattern-skin\""}) {
            CAPTURE(key);
            settings = whole;
            settings.setValue(key, damaged);
            CHECK_FALSE(look::chosenOwnSkin(settings));
            CHECK(look::readyMadeSkin(look::chosenSkin(settings).name) != nullptr);
        }

    settings = whole;
    look::choose(readyMadeSkins()[1], settings, window);
    CHECK_FALSE(look::chosenOwnSkin(settings));
    CHECK(look::chosenSkin(settings).name == readyMadeSkins()[1].name);
}

TEST_CASE("the settings know which file an own skin has, and what was in it")
{
    const test::SkinForATest usual{{}};
    juce::PropertySet settings;
    juce::Component window;
    const look::OwnSkinWithFile own{
        {.name = "Night", .madeFrom = "Candy"},
        look::FileOfSkin{juce::String::fromUTF8("Späte Nacht 2.skin"), checksumOf("Night")}};
    look::choose(own, settings, window);
    CHECK(look::chosenOwnSkin(settings) == own);
    const auto keys = juce::StringArray{settings.getAllProperties().getAllKeys()};

    // Without the skin itself, or with a damaged file, there is no wrong one.
    const auto whole = settings;
    look::choose(look::OwnSkinWithFile{own.skin, std::nullopt}, settings, window);
    CHECK_FALSE(look::chosenOwnSkin(settings)->file);
    juce::String key;
    for (const auto& each : keys)
        if (!settings.containsKey(each))
            key = each;
    REQUIRE(key.isNotEmpty());
    for (const auto* damaged : {"", " ", "Night.skin", "5-12 Night.skin"}) {
        CAPTURE(damaged);
        settings = whole;
        settings.setValue(key, damaged);
        REQUIRE(look::chosenOwnSkin(settings));
        CHECK(look::chosenOwnSkin(settings)->skin == own.skin);
        CHECK_FALSE(look::chosenOwnSkin(settings)->file);
    }
    settings = whole;
    look::choose(readyMadeSkins()[1], settings, window);
    CHECK_FALSE(settings.containsKey(key));
}

TEST_CASE("an instrument in the notes moves each hue a quarter of the way to its own, and changes no brightness")
{
    constexpr double fromRounding = 3.0, hardlyBrighter = 0.6;
    const std::array instruments{juce::Colours::red,  juce::Colours::orange, juce::Colours::green, juce::Colours::cyan,
                                 juce::Colours::blue, juce::Colours::purple, juce::Colours::pink};
    for (const auto& [name, skin] : readyMadeSkins()) {
        CAPTURE(name);
        const look::Palette without{skin}, with{look::withInstrumentInNotes(skin, true)};
        for (int number = Pitch::lowest; number <= Pitch::highest; ++number) {
            CAPTURE(number);
            const Pitch pitch{number};
            const auto plain = without.noteFill(pitch);
            for (const auto instrument : instruments) {
                CAPTURE(instrument.toDisplayString(false));
                CHECK(without.noteFill(pitch, instrument) == plain);
                const auto mixed = with.noteFill(pitch, instrument);
                CHECK(std::abs(look::cieLightness(mixed) - look::cieLightness(plain)) <= hardlyBrighter);
                const auto wholeWay = shorterWay(hueOf(plain), hueOf(instrument));
                if (std::abs(wholeWay) < 180 - fromRounding) // Else both ways are as long.
                    CHECK(std::abs(shorterWay(hueOf(plain), hueOf(mixed)) - wholeWay / 4) <= fromRounding);
            }
            for (const auto grey : {juce::Colours::white, juce::Colours::grey, juce::Colours::black})
                CHECK(with.noteFill(pitch, grey) == plain);
        }
    }
}

TEST_CASE("the instruments stay out of the notes at first, and the switch counts for every skin and after a new start")
{
    const test::SkinForATest usual{{}};
    juce::PropertySet settings;
    juce::Component window;
    const look::OwnSkinWithFile own{{.name = "Night", .madeFrom = "Candy", .darkest = 12}, std::nullopt};
    const auto checkEverySkin = [&](bool isMixed) {
        CHECK(look::isInstrumentInNotes(settings) == isMixed);
        const auto checkNotes = [&] {
            CHECK((look::noteFill(Pitch{40}, juce::Colours::orange) != look::noteFill(Pitch{40}) ||
                   look::noteFill(Pitch{50}, juce::Colours::orange) != look::noteFill(Pitch{50})) == isMixed);
        };
        const auto check = [&](const auto& skin) {
            look::choose(skin, settings, window);
            checkNotes();
            look::changeSkin({});
            look::changeSkin(look::chosenSkin(settings).skin); // As at the start.
            checkNotes();
        };
        for (const auto& skin : readyMadeSkins())
            check(skin);
        check(own);
    };
    checkEverySkin(false);
    look::setInstrumentInNotes(true, settings, window);
    CHECK(look::noteFill(Pitch{40}, juce::Colours::orange) != look::noteFill(Pitch{40})); // At once.
    CHECK(look::chosenOwnSkin(settings) == own);
    checkEverySkin(true);
    look::setInstrumentInNotes(false, settings, window);
    CHECK(look::noteFill(Pitch{40}, juce::Colours::orange) == look::noteFill(Pitch{40}));
    checkEverySkin(false);
}
