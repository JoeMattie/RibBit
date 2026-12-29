#pragma once

#include "app.h"

namespace iconsequence::test {

inline constexpr std::array everyColour{&look::Skin::page,
                                        &look::Skin::panel,
                                        &look::Skin::control,
                                        &look::Skin::outline,
                                        &look::Skin::divider,
                                        &look::Skin::text,
                                        &look::Skin::textQuiet,
                                        &look::Skin::ribbitGreen,
                                        &look::Skin::ribbitRed,
                                        &look::Skin::active,
                                        &look::Skin::textOnActive,
                                        &look::Skin::warning,
                                        &look::Skin::focus,
                                        &look::Skin::textOnDark,
                                        &look::Skin::textOnBright,
                                        &look::Skin::muteOn,
                                        &look::Skin::textOnMute,
                                        &look::Skin::soloOn,
                                        &look::Skin::textOnSolo,
                                        &look::Skin::groupOutline,
                                        &look::Skin::muteOnGroup,
                                        &look::Skin::textOnMuteOnGroup,
                                        &look::Skin::mixerGreen,
                                        &look::Skin::mixerPink,
                                        &look::Skin::mixerWhite,
                                        &look::Skin::mixerWord,
                                        &look::Skin::boxFill,
                                        &look::Skin::slotBright,
                                        &look::Skin::slotDark,
                                        &look::Skin::textOnNote,
                                        &look::Skin::stopFill,
                                        &look::Skin::stopBorder,
                                        &look::Skin::playhead,
                                        &look::Skin::groupLine,
                                        &look::Skin::automation,
                                        &look::Skin::automationEdge,
                                        &look::Skin::textOnAutomation,
                                        &look::Skin::backBright,
                                        &look::Skin::backDark,
                                        &look::Skin::backTint,
                                        &look::Skin::armed,
                                        &look::Skin::pattern,
                                        &look::Skin::emptyPlace,
                                        &look::Skin::behindSongPicture,
                                        &look::Skin::behindKeys,
                                        &look::Skin::behindSmallKeys,
                                        &look::Skin::heldDarkKey,
                                        &look::Skin::textOnHeldDarkKey,
                                        &look::Skin::whiteKey,
                                        &look::Skin::blackKey,
                                        &look::Skin::textOnWhiteKey,
                                        &look::Skin::textOnBlackKey,
                                        &look::Skin::topKeyLight,
                                        &look::Skin::bottomKeyLight,
                                        &look::Skin::rowKeyDark,
                                        &look::Skin::rowKeyEdge,
                                        &look::Skin::goldOfC,
                                        &look::Skin::goldOfCEdge,
                                        &look::Skin::hotkey,
                                        &look::Skin::textOnHotkey};
// A new colour has to come into the list too. The room for them ends at a multiple of 8 bytes.
static_assert((everyColour.size() * sizeof(juce::Colour) + 7) / 8 * 8 + sizeof(look::ColourRule) == sizeof(look::Skin));

// Unlike the one of the app in every colour, and also in those of the notes and the instruments.
inline look::Skin otherSkin()
{
    look::Skin skin;
    for (const auto colour : everyColour)
        skin.*colour = juce::Colour{(skin.*colour).getARGB() ^ 0x00ffffffu};
    for (auto& section : skin.notesAndInstruments.sections)
        section.brightness = 100 - section.brightness;
    std::ranges::reverse(skin.notesAndInstruments.instrumentBrightness);
    return skin;
}

// The app has this skin until the end of the test.
struct SkinForATest {
    explicit SkinForATest(const look::Skin& skin) { look::changeSkin(skin); }
    ~SkinForATest() { look::changeSkin({}); }
    SkinForATest(const SkinForATest&) = delete;
    SkinForATest& operator=(const SkinForATest&) = delete;
};

} // namespace iconsequence::test
