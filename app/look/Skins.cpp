#include "Skins.h"
#include "../synth/ToText.h"
#include "songfile/format/JsonWriter.h"

namespace iconsequence::look {

namespace {
const juce::String nameSetting = "look.skin", ownSkinSetting = "look.ownSkin", fileSetting = "look.ownSkinFile";
const juce::String betweenContentAndName = " ";
const juce::String instrumentInNotesSetting = "look.instrumentInNotes";
constexpr double shareOfInstrument = 0.25;

constexpr juce::uint32 opaque = 0xff000000;
juce::Colour rgb(juce::uint32 value)
{
    return juce::Colour{opaque | value};
}

// The tests check for each skin what Skin.h asks for. What a skin does not name is as in the look of RibBit.

// Soft colours on a violet grey.
const Skin lavender{
    .page = rgb(0x130d1b),
    .panel = rgb(0x231c2b),
    .control = rgb(0x393142),
    .outline = rgb(0x8b8296),
    .divider = rgb(0x443d4e),
    .text = rgb(0xf8f7fa),
    .textQuiet = rgb(0xcdcad3),
    .ribbitGreen = rgb(0x89d5bb),
    .mixerWhite = rgb(0xedecee),
    .boxFill = rgb(0x3c5353),
    .stopFill = rgb(0x6e6678),
    .stopBorder = rgb(0xaca8b1),
    .automation = rgb(0xdf94b7),
    .automationEdge = rgb(0x9f617f),
    .textOnAutomation = rgb(0x210715),
    .backBright = rgb(0x4e2c3c),
    .backDark = rgb(0x391f2c),
    .backTint = rgb(0xdf94b7),
    .pattern = rgb(0x6b6375),
    .emptyPlace = rgb(0x150e1c),
    .behindKeys = rgb(0x130d1b),
    .whiteKey = rgb(0xf8f7fa),
    .blackKey = rgb(0x130d1b),
    .textOnBlackKey = rgb(0xcdcad3),
    .bottomKeyLight = rgb(0xe6e5e8),
    .rowKeyDark = rgb(0x1a1321),
    .rowKeyEdge = rgb(0x574f61),
    .hotkey = rgb(0xf8f7fa),
    .notesAndInstruments = {.sections = {{{38.0, 0.075}, {51.0, 0.085}, {67.0, 0.085}, {80.0, 0.075}, {87.0, 0.06}}},
                            .instrumentSaturation = {0.42, 0.21, 0.084}}};

// Berry and turquoise. The notes are as saturated as a screen can show them, and run from turquoise through pink to
// orange, without green and yellow.
const Skin candy{
    .page = rgb(0x230418),
    .panel = rgb(0x341227),
    .control = rgb(0x4d293e),
    .outline = rgb(0xa47991),
    .divider = rgb(0x5a344a),
    .text = rgb(0xfcf6f9),
    .textQuiet = rgb(0xdbc5d0),
    .ribbitGreen = rgb(0x3be1e1),
    .mixerWhite = rgb(0xf1ebee),
    .boxFill = rgb(0x2b515e),
    .stopFill = rgb(0x865d74),
    .stopBorder = rgb(0xb8a4af),
    .automation = rgb(0x9d96ff),
    .automationEdge = rgb(0x6a5ad3),
    .textOnAutomation = rgb(0x100c2b),
    .backBright = rgb(0x343062),
    .backDark = rgb(0x252249),
    .backTint = rgb(0x9d96ff),
    .pattern = rgb(0x825a70),
    .emptyPlace = rgb(0x250519),
    .behindKeys = rgb(0x230418),
    .whiteKey = rgb(0xfcf6f9),
    .blackKey = rgb(0x230418),
    .textOnBlackKey = rgb(0xdbc5d0),
    .bottomKeyLight = rgb(0xeae4e7),
    .rowKeyDark = rgb(0x2a091e),
    .rowKeyEdge = rgb(0x6d465d),
    .hotkey = rgb(0xfcf6f9),
    .notesAndInstruments = {.sections = {{{38.0, 0.26}, {51.0, 0.26}, {67.0, 0.26}, {82.0, 0.26}, {89.0, 0.2}}},
                            .hueOfFirstC = 190.0,
                            .hueOfLastB = 410.0}};

// Dark and metallic: steel, violet, copper and brass.
const Skin gunmetal{
    .page = rgb(0x0e1011),
    .panel = rgb(0x1d1f20),
    .control = rgb(0x333436),
    .outline = rgb(0x848688),
    .divider = rgb(0x3e4042),
    .text = rgb(0xf8f8f8),
    .textQuiet = rgb(0xcacbcc),
    .ribbitGreen = rgb(0xa4cce5),
    .mixerWhite = rgb(0xececed),
    .boxFill = rgb(0x42525b),
    .stopFill = rgb(0x686a6c),
    .stopBorder = rgb(0xa8a9aa),
    .automation = rgb(0xaf99cb),
    .automationEdge = rgb(0x796392),
    .textOnAutomation = rgb(0x140e1c),
    .backBright = rgb(0x3a3443),
    .backDark = rgb(0x2a2530),
    .backTint = rgb(0xaf99cb),
    .armed = rgb(0x7e2a28),
    .pattern = rgb(0x646668),
    .emptyPlace = rgb(0x101113),
    .behindKeys = rgb(0x0e1011),
    .whiteKey = rgb(0xf8f8f8),
    .blackKey = rgb(0x0e1011),
    .textOnBlackKey = rgb(0xcacbcc),
    .bottomKeyLight = rgb(0xe5e6e6),
    .rowKeyDark = rgb(0x141618),
    .rowKeyEdge = rgb(0x515355),
    .hotkey = rgb(0xf8f8f8),
    .notesAndInstruments = {.sections = {{{32.0, 0.07}, {46.0, 0.08}, {60.0, 0.085}, {75.0, 0.085}, {85.0, 0.05}}},
                            .hueOfFirstC = 200.0,
                            .hueOfLastB = 460.0,
                            .instrumentSaturation = {0.3, 0.15, 0.06}}};

// A light one for a bright room. Its notes are darker, so that their white names stay readable. MUTE is nearly black
// and SOLO dark amber: a bright yellow would be as light as the grey button around it.
const Skin daylight{
    .page = rgb(0xdfddd4),
    .panel = rgb(0xf3f1e9),
    .control = rgb(0xdcdad1),
    .outline = rgb(0x7b786f),
    .divider = rgb(0xc6c4ba),
    .text = rgb(0x1d1c17),
    .textQuiet = rgb(0x424039),
    .ribbitGreen = rgb(0x00599c),
    .ribbitRed = rgb(0xd81428),
    .textOnActive = rgb(0xffffff),
    .warning = rgb(0x60360c),
    .focus = rgb(0x181815),
    .muteOn = rgb(0x2b2a26),
    .textOnMute = rgb(0xffffff),
    .soloOn = rgb(0x795000),
    .textOnSolo = rgb(0xffffff),
    .mixerPink = rgb(0xe0266e),
    .mixerWhite = rgb(0x54524c),
    .mixerWord = rgb(0x1d1c17),
    .boxFill = rgb(0xa0bdd6),
    .stopFill = rgb(0x6c6b65),
    .stopBorder = rgb(0xa2a09b),
    .playhead = rgb(0x181815),
    .groupLine = rgb(0x54524c),
    .automation = rgb(0x5f37a7),
    .automationEdge = rgb(0x43237a),
    .textOnAutomation = rgb(0xffffff),
    .backBright = rgb(0xdbd3ec),
    .backDark = rgb(0xcdc2e3),
    .backTint = rgb(0x5f37a7),
    .armed = rgb(0xffb3ad),
    .pattern = rgb(0x6d6b63),
    .emptyPlace = rgb(0xc9c6be),
    .behindSongPicture = rgb(0xedebe4),
    .behindKeys = rgb(0x1a1c1e),
    .behindSmallKeys = rgb(0x1a1c1e),
    .heldDarkKey = rgb(0x6cb4f0),
    .textOnHeldDarkKey = rgb(0x0a0d12),
    .whiteKey = rgb(0xffffff),
    .blackKey = rgb(0x1a1c1e),
    .textOnWhiteKey = rgb(0x0a0d12),
    .textOnBlackKey = rgb(0xd5d5d0),
    .bottomKeyLight = rgb(0xeceae4),
    .rowKeyDark = rgb(0x2a2b2c),
    .rowKeyEdge = rgb(0x6a6b6a),
    .hotkey = rgb(0x1d1c17),
    .textOnHotkey = rgb(0xffffff),
    .notesAndInstruments = {.sections = {{{30.0, 0.185}, {42.0, 0.2}, {54.0, 0.19}, {65.0, 0.19}, {71.0, 0.19}}}}};
} // namespace

const std::vector<NamedSkin>& readyMadeSkins()
{
    static const std::vector<NamedSkin> skins{
        {"RibBit", {}}, {"Lavender", lavender}, {"Candy", candy}, {"Gunmetal", gunmetal}, {"Daylight", daylight}};
    return skins;
}

const NamedSkin* readyMadeSkin(const juce::String& name)
{
    const auto& skins = readyMadeSkins();
    const auto found = std::ranges::find(skins, name, &NamedSkin::name);
    return found != skins.end() ? &*found : nullptr;
}

NamedSkin chosenSkin(const juce::PropertySet& settings)
{
    const auto isMixed = isInstrumentInNotes(settings);
    if (const auto own = chosenOwnSkin(settings))
        return {own->skin.name, withInstrumentInNotes(skinOf(own->skin), isMixed)};
    const auto* found = readyMadeSkin(settings.getValue(nameSetting));
    const auto& [name, skin] = found != nullptr ? *found : readyMadeSkins().front();
    return {name, withInstrumentInNotes(skin, isMixed)};
}

// An older version of the app leaves the own skin there when somebody chooses another one, but it changes the name.
std::optional<OwnSkinWithFile> chosenOwnSkin(const juce::PropertySet& settings)
{
    const auto opened = skinFromText(settings.getValue(ownSkinSetting).toStdString());
    if (!opened || opened.value().skin.name != settings.getValue(nameSetting))
        return std::nullopt;
    OwnSkinWithFile own{.skin = opened.value().skin};
    const auto file = settings.getValue(fileSetting);
    const auto name = file.fromFirstOccurrenceOf(betweenContentAndName, false, false);
    const auto content =
        Checksum::fromText(file.upToFirstOccurrenceOf(betweenContentAndName, false, false).toStdString());
    if (content && name.isNotEmpty())
        own.file = FileOfSkin{name, *content};
    return own;
}

bool isInstrumentInNotes(const juce::PropertySet& settings)
{
    return settings.getBoolValue(instrumentInNotesSetting);
}

void setInstrumentInNotes(bool isOn, juce::PropertySet& settings, juce::Component& window)
{
    settings.setValue(instrumentInNotesSetting, isOn);
    changeSkin(chosenSkin(settings).skin, window);
}

Skin withInstrumentInNotes(Skin skin, bool isOn)
{
    skin.notesAndInstruments.instrumentInNotes = isOn ? shareOfInstrument : 0;
    return skin;
}

void choose(const NamedSkin& chosen, juce::PropertySet& settings, juce::Component& window)
{
    settings.setValue(nameSetting, chosen.name);
    settings.removeValue(ownSkinSetting);
    settings.removeValue(fileSetting);
    changeSkin(withInstrumentInNotes(chosen.skin, isInstrumentInNotes(settings)), window);
}

void choose(const OwnSkinWithFile& chosen, juce::PropertySet& settings, juce::Component& window)
{
    remember(chosen, settings);
    changeSkin(withInstrumentInNotes(skinOf(chosen.skin), isInstrumentInNotes(settings)), window);
}

void remember(const OwnSkinWithFile& chosen, juce::PropertySet& settings)
{
    settings.setValue(ownSkinSetting, toText(withoutSpaces(skinToText(chosen.skin))));
    settings.setValue(nameSetting, chosen.skin.name);
    if (chosen.file)
        settings.setValue(fileSetting,
                          toText(chosen.file->content.toText()) + betweenContentAndName + chosen.file->name);
    else
        settings.removeValue(fileSetting);
}

} // namespace iconsequence::look
