#include "OwnSkin.h"
#include "Oklab.h"
#include "Skins.h"

namespace iconsequence::look {

namespace {
constexpr double wholeCircle = 360.0;
constexpr double mostSaturation = 0.26; // Of the notes in Candy.

struct Picked {
    std::optional<juce::Colour> OwnSkin::* value;
    ColourName colour;
};
constexpr std::array pickedColours{
    Picked{&OwnSkin::background, &Skin::page}, Picked{&OwnSkin::panels, &Skin::panel},
    Picked{&OwnSkin::buttons, &Skin::control}, Picked{&OwnSkin::words, &Skin::text},
    Picked{&OwnSkin::on, &Skin::ribbitGreen},  Picked{&OwnSkin::record, &Skin::ribbitRed},
    Picked{&OwnSkin::automation, &Skin::automation}};

// The other colours of a skin follow the picked ones in one of these ways, and what is in no list stays: names on
// notes, SOLO, the light keys of the keyboards and their signs.

// Lies as far from one to the other as in the skin that this one was made from.
struct BetweenTwo {
    ColourName colour, one, other;
};
constexpr std::array betweenTwo{BetweenTwo{&Skin::outline, &Skin::control, &Skin::text},
                                BetweenTwo{&Skin::divider, &Skin::control, &Skin::text},
                                BetweenTwo{&Skin::textQuiet, &Skin::control, &Skin::text},
                                BetweenTwo{&Skin::muteOn, &Skin::control, &Skin::text},
                                BetweenTwo{&Skin::mixerWhite, &Skin::control, &Skin::text},
                                BetweenTwo{&Skin::stopFill, &Skin::control, &Skin::text},
                                BetweenTwo{&Skin::stopBorder, &Skin::control, &Skin::text},
                                BetweenTwo{&Skin::pattern, &Skin::control, &Skin::text},
                                BetweenTwo{&Skin::boxFill, &Skin::page, &Skin::ribbitGreen},
                                BetweenTwo{&Skin::armed, &Skin::panel, &Skin::ribbitRed},
                                BetweenTwo{&Skin::backBright, &Skin::panel, &Skin::backTint},
                                BetweenTwo{&Skin::backDark, &Skin::panel, &Skin::backTint}};

// Changes in the same way as its leader.
struct Follower {
    ColourName colour, leader;
};
constexpr std::array followers{Follower{&Skin::active, &Skin::ribbitGreen},
                               Follower{&Skin::mixerGreen, &Skin::ribbitGreen},
                               Follower{&Skin::heldDarkKey, &Skin::ribbitGreen},
                               Follower{&Skin::focus, &Skin::text},
                               Follower{&Skin::playhead, &Skin::text},
                               Follower{&Skin::mixerWord, &Skin::text},
                               Follower{&Skin::hotkey, &Skin::text},
                               Follower{&Skin::warning, &Skin::text},
                               Follower{&Skin::automationEdge, &Skin::automation},
                               Follower{&Skin::emptyPlace, &Skin::page},
                               Follower{&Skin::behindSongPicture, &Skin::page}};

// The same, but it stays dark: black keys, and what is between the white ones.
constexpr std::array darkFollowers{Follower{&Skin::blackKey, &Skin::page}, Follower{&Skin::rowKeyDark, &Skin::page},
                                   Follower{&Skin::behindKeys, &Skin::page},
                                   Follower{&Skin::behindSmallKeys, &Skin::panel}};
constexpr double brightestOfDark = 0.3; // Lightness in OKLab

struct Words {
    ColourName words, behind;
};
constexpr std::array wordsOnColours{Words{&Skin::textOnActive, &Skin::active},
                                    Words{&Skin::textOnHeldDarkKey, &Skin::heldDarkKey},
                                    Words{&Skin::textOnMute, &Skin::muteOn},
                                    Words{&Skin::textOnMuteOnGroup, &Skin::muteOnGroup},
                                    Words{&Skin::textOnHotkey, &Skin::hotkey},
                                    Words{&Skin::textOnAutomation, &Skin::automation}};

Oklab operator+(const Oklab& one, const Oklab& other)
{
    return {one.lightness + other.lightness, one.a + other.a, one.b + other.b};
}
Oklab operator*(double share, const Oklab& colour)
{
    return {share * colour.lightness, share * colour.a, share * colour.b};
}
Oklab operator-(const Oklab& one, const Oklab& other)
{
    return one + -1.0 * other;
}
double product(const Oklab& one, const Oklab& other)
{
    return one.lightness * other.lightness + one.a * other.a + one.b * other.b;
}

juce::Colour toColour(const Oklab& colour)
{
    return onScreen(lightOf(colour));
}

double contrastOf(juce::Colour one, juce::Colour other)
{
    const auto luminanceOf = [](juce::Colour colour) {
        const auto [red, green, blue] = lightOf(colour);
        return 0.2126 * red + 0.7152 * green + 0.0722 * blue;
    };
    const auto [darker, lighter] = std::minmax({luminanceOf(one), luminanceOf(other)});
    return (lighter + 0.05) / (darker + 0.05);
}

// The colour between the two of this skin, which lies there as it does between those of the usual one.
juce::Colour asFarBetween(const BetweenTwo& between, const Skin& skin, const Skin& usual)
{
    const auto& [colour, one, other] = between;
    const auto from = oklabOf(usual.*one), way = oklabOf(usual.*other) - from, before = oklabOf(usual.*colour);
    const auto share = product(before - from, way) / product(way, way);
    const auto besideTheWay = before - (from + share * way);
    const auto newFrom = oklabOf(skin.*one);
    return toColour(newFrom + share * (oklabOf(skin.*other) - newFrom) + besideTheWay);
}

void mixForGroups(Skin& skin)
{
    const Skin mixed{.panel = skin.panel, .outline = skin.outline, .text = skin.text, .muteOn = skin.muteOn};
    skin.groupOutline = mixed.groupOutline;
    skin.muteOnGroup = mixed.muteOnGroup;
}

// While somebody drags a colour, everything goes along with it without a jump. The only exception are words on a
// colour, which are either dark or light.
void followPicked(Skin& skin, const Skin& usual)
{
    const auto isChanged = [&](ColourName colour) { return skin.*colour != usual.*colour; };

    for (const auto& way : betweenTwo)
        if (isChanged(way.one) || isChanged(way.other))
            skin.*way.colour = asFarBetween(way, skin, usual);

    const auto follow = [&](const Follower& follower, double brightest) {
        if (!isChanged(follower.leader))
            return;
        const auto before = oklabOf(usual.*follower.colour);
        auto moved = before + oklabOf(skin.*follower.leader) - oklabOf(usual.*follower.leader);
        moved.lightness = std::min(moved.lightness, std::max(brightest, before.lightness));
        skin.*follower.colour = toColour(moved);
    };
    for (const auto& follower : followers)
        follow(follower, 1.0);
    for (const auto& follower : darkFollowers)
        follow(follower, brightestOfDark);
    mixForGroups(skin);

    for (const auto& [words, behind] : wordsOnColours) {
        const auto isDark =
            contrastOf(usual.*words, juce::Colours::black) < contrastOf(usual.*words, juce::Colours::white);
        const auto opposite = isDark ? skin.textOnDark : skin.textOnBright;
        if (isChanged(behind) && contrastOf(opposite, skin.*behind) > contrastOf(usual.*words, skin.*behind))
            skin.*words = opposite;
    }
}

// Lies on this way from the first one, and further if need be, until both can be told apart. Where the way ends before
// that, such as from black to something darker, it lies on the other side.
juce::Colour secondShade(juce::Colour first, const Oklab& way)
{
    constexpr double smallestContrast = 1.15; // The pages of the ready-made skins have 1.17 to 1.25.
    constexpr double step = 0.005;
    for (const auto side : {1.0, -1.0}) {
        const Oklab further{.lightness = std::copysign(step, side * way.lightness)};
        for (auto shade = oklabOf(first) + side * way; shade.lightness >= 0 && shade.lightness <= 1;
             shade = shade + further)
            if (contrastOf(toColour(shade), first) >= smallestContrast)
                return toColour(shade);
    }
    return first; // Never, because one of the two sides always has room.
}

// Until somebody picks it, the page of the automation notes follows the panels. The other shade stays on the side where
// it was, so that light beats stay light.
void changeAutomationPage(Skin& skin, juce::Colour picked)
{
    const auto way = oklabOf(skin.backDark) - oklabOf(skin.backBright);
    skin.backBright = picked;
    skin.backDark = secondShade(picked, way);
}

// The bright one lies a little from the buttons towards the words of the usual skin, so the words of this one change
// nothing. On light panels in a skin that was dark, the two shades would become the same that way.
void changeSlots(Skin& skin, const Skin& usual)
{
    if (skin.panel == usual.panel && skin.control == usual.control)
        return;
    skin.slotDark = Skin{.panel = skin.panel, .control = skin.control}.slotDark;
    auto withUsualWords = skin;
    withUsualWords.text = usual.text;
    const auto bright = asFarBetween({&Skin::slotBright, &Skin::control, &Skin::text}, withUsualWords, usual);
    skin.slotBright = secondShade(skin.slotDark, oklabOf(bright) - oklabOf(skin.slotDark));
}

int degreesOf(double hue)
{
    return juce::roundToInt(hue) % static_cast<int>(wholeCircle);
}

double mostSaturationIn(const ColourRule& rule)
{
    return std::ranges::max(rule.sections, {}, &ColourRule::Section::mostSaturation).mostSaturation;
}

void changeRule(ColourRule& rule, const OwnSkin& own)
{
    if (own.firstHue || own.lastHue) {
        const auto first = own.firstHue ? *own.firstHue : rule.hueOfFirstC;
        const auto way = std::fmod((own.lastHue ? *own.lastHue : rule.hueOfLastB) - first, wholeCircle);
        rule.hueOfFirstC = first;
        rule.hueOfLastB = first + (way < 0 ? way + wholeCircle : way);
    }
    if (own.darkest || own.brightest) {
        const auto lowest = rule.sections.front().brightness, highest = rule.sections.back().brightness;
        const auto newLowest = own.darkest ? *own.darkest : lowest;
        const auto newHighest = own.brightest ? *own.brightest : highest;
        for (auto& section : rule.sections)
            section.brightness =
                newLowest + (section.brightness - lowest) / (highest - lowest) * (newHighest - newLowest);
    }
    if (own.saturation) {
        const auto change = *own.saturation / 100.0 * mostSaturation / mostSaturationIn(rule);
        for (auto& section : rule.sections)
            section.mostSaturation *= change;
    }
    if (own.strength) {
        const auto change = *own.strength / 100.0 / rule.instrumentSaturation.front();
        for (auto& saturation : rule.instrumentSaturation)
            saturation *= change;
    }
}

// One that only a newer version of the app has looks like RibBit.
const Skin& skinItWasMadeFrom(const OwnSkin& own)
{
    const auto* found = readyMadeSkin(own.madeFrom);
    return found != nullptr ? found->skin : readyMadeSkins().front().skin;
}
} // namespace

Skin skinOf(const OwnSkin& own)
{
    const auto& usual = skinItWasMadeFrom(own);
    auto skin = usual;
    for (const auto& [value, colour] : pickedColours)
        skin.*colour = (own.*value).value_or(usual.*colour);
    followPicked(skin, usual);
    changeSlots(skin, usual);
    if (own.automationPage)
        changeAutomationPage(skin, *own.automationPage);
    const auto& yellow = Skin{};
    const auto& daylight = readyMadeSkin("Daylight")->skin;
    const auto amberIsClearer =
        contrastOf(daylight.soloOn, skin.control) > contrastOf(yellow.soloOn, skin.control);
    skin.soloOn = amberIsClearer ? daylight.soloOn : yellow.soloOn;
    skin.textOnSolo = amberIsClearer ? daylight.textOnSolo : yellow.textOnSolo;
    changeRule(skin.notesAndInstruments, own);
    return skin;
}

OwnSkin filledIn(OwnSkin own)
{
    const auto& usual = skinItWasMadeFrom(own);
    for (const auto& [value, colour] : pickedColours)
        own.*value = (own.*value).value_or(usual.*colour);
    own.automationPage = skinOf(own).backBright;

    const auto& rule = usual.notesAndInstruments;
    const auto fill = [](std::optional<int>& value, double usualValue) {
        value = value.value_or(juce::roundToInt(usualValue));
    };
    fill(own.firstHue, degreesOf(rule.hueOfFirstC));
    fill(own.lastHue, degreesOf(rule.hueOfLastB));
    fill(own.darkest, rule.sections.front().brightness);
    fill(own.brightest, rule.sections.back().brightness);
    fill(own.saturation, 100 * mostSaturationIn(rule) / mostSaturation);
    fill(own.strength, 100 * rule.instrumentSaturation.front());
    return own;
}

} // namespace iconsequence::look
