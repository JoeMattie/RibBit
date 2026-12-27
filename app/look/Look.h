#pragma once

#include "Skin.h"

// Every shared colour, size and font. Areas use these and never invent their own.

namespace iconsequence::look {

// The colours that the app has now.
inline const Skin skin{};

// The colours of the skin by their names. What each is for, and the rules for all of them, stand in Skin.h.
namespace colour {
inline const juce::Colour& page = skin.page;
inline const juce::Colour& panel = skin.panel;
inline const juce::Colour& control = skin.control;
inline const juce::Colour& outline = skin.outline;
inline const juce::Colour& divider = skin.divider;
inline const juce::Colour& text = skin.text;
inline const juce::Colour& textQuiet = skin.textQuiet;
inline const juce::Colour& ribbitGreen = skin.ribbitGreen;
inline const juce::Colour& ribbitRed = skin.ribbitRed;
inline const juce::Colour& active = skin.active;
inline const juce::Colour& textOnActive = skin.textOnActive;
inline const juce::Colour& warning = skin.warning;
inline const juce::Colour& focus = skin.focus;
inline const juce::Colour& textOnDark = skin.textOnDark;
inline const juce::Colour& textOnBright = skin.textOnBright;
inline const juce::Colour& muteOn = skin.muteOn;
inline const juce::Colour& textOnMute = skin.textOnMute;
inline const juce::Colour& soloOn = skin.soloOn;
inline const juce::Colour& textOnSolo = skin.textOnSolo;
inline const juce::Colour& mixerGreen = skin.mixerGreen;
inline const juce::Colour& mixerPink = skin.mixerPink;
inline const juce::Colour& mixerWhite = skin.mixerWhite;
inline const juce::Colour& mixerWord = skin.mixerWord;
inline const juce::Colour& textOnNote = skin.textOnNote;
inline const juce::Colour& stopFill = skin.stopFill;
inline const juce::Colour& stopBorder = skin.stopBorder;
inline const juce::Colour& playhead = skin.playhead;
inline const juce::Colour& groupLine = skin.groupLine;
inline const juce::Colour& automation = skin.automation;
inline const juce::Colour& automationEdge = skin.automationEdge;
inline const juce::Colour& textOnAutomation = skin.textOnAutomation;
inline const juce::Colour& backBright = skin.backBright;
inline const juce::Colour& backDark = skin.backDark;
inline const juce::Colour& armed = skin.armed;
inline const juce::Colour& pattern = skin.pattern;
inline const juce::Colour& emptyPlace = skin.emptyPlace;
inline const juce::Colour& behindSongPicture = skin.behindSongPicture;
inline const juce::Colour& behindKeys = skin.behindKeys;
inline const juce::Colour& whiteKey = skin.whiteKey;
inline const juce::Colour& blackKey = skin.blackKey;
inline const juce::Colour& textOnWhiteKey = skin.textOnWhiteKey;
inline const juce::Colour& textOnBlackKey = skin.textOnBlackKey;
inline const juce::Colour& topKeyLight = skin.topKeyLight;
inline const juce::Colour& bottomKeyLight = skin.bottomKeyLight;
inline const juce::Colour& rowKeyDark = skin.rowKeyDark;
inline const juce::Colour& rowKeyEdge = skin.rowKeyEdge;
inline const juce::Colour& goldOfC = skin.goldOfC;
inline const juce::Colour& goldOfCEdge = skin.goldOfCEdge;
inline const juce::Colour& hotkey = skin.hotkey;
inline const juce::Colour& textOnHotkey = skin.textOnHotkey;
} // namespace colour

// Sizes are in page units. The page is always 1280 x 800 units and is scaled
// to fit the window, so a size here never changes from one screen to another.
namespace size {
inline constexpr int gap = 8;
inline constexpr int touchTarget = 44; // Smallest height and width for anything tapped
inline constexpr int warningSign = 16; // On a button, a gap before its words
// One step of a track in the grid, and one pattern in the song. Both are equally large, and easy to grab.
inline constexpr int slotWidth = 39;
inline constexpr int slotHeight = 23;
inline constexpr float corner = 6.0f;
inline constexpr float outline = 1.5f;
inline constexpr float focusRing = 2.5f;
} // namespace size

namespace font {
juce::Font tiny();       // Only where a label does not fit, such as beside the rows of the arranger
juce::Font label();      // Small labels and units
juce::Font body();       // Buttons and most text
juce::Font heading();    // Area titles
juce::Font readout();    // Numbers that must be read quickly. Digits do not jump about.
juce::Font fixedWidth(); // Licence texts, whose columns only line up when all letters are equally wide.
} // namespace font

// What fills a note. It shows only the pitch, so it is the same with every instrument. Low notes are dark and high ones
// light, in steps of two octaves, and neighbours have different hues.
juce::Colour noteFill(Pitch);

// The default colour of an instrument. Instruments count from 1, as on screen. Each has a colour of its own, but some
// are nearly alike, so always show the number as well.
juce::Colour instrumentColour(int instrumentNumber);

// The border of an instrument's notes, and the instrument's number in the synth strip: the colour that somebody chose
// for it in this song, or else the default.
juce::Colour instrumentColour(const Song&, InstrumentNumber);

// The same for every number, from the lowest up.
using InstrumentColours = std::array<juce::Colour, InstrumentNumber::highest>;
InstrumentColours instrumentColours(const Song&);

// For the number on an instrument's colour: near black on a bright one, white on any other. Not for notes.
juce::Colour textOn(juce::Colour background);

// The button without its words, in this part of it. The ring around the focused control takes the place of the edge.
void drawButtonBody(juce::Graphics&, const juce::Button&, juce::Rectangle<int> bounds, juce::Colour fill,
                    juce::Colour edge, bool isHovered, bool isPressed);

// Marks a control that the armed automation note changes: an edge in its colour, and a filled corner for eyes that cannot
// tell that colour from others.
void drawInNote(juce::Graphics&, juce::Rectangle<int> bounds);

// Rounded background that every area starts with.
void drawPanel(juce::Graphics&, juce::Rectangle<int> bounds);

// A triangle with an exclamation mark cut out of it. Always with words beside it.
void drawWarningSign(juce::Graphics&, juce::Rectangle<float> area);

// A loudspeaker with a cross beside it, for a track that MUTE or SOLO silences. As large as fits in the middle of
// the area, and always a little wider than high. Needs about 8 x 7 pixels to be readable.
void drawSilentSign(juce::Graphics&, juce::Rectangle<float> area, juce::Colour);

// For a button that throws somebody's work away, such as Replace. It gets a warning sign before its words, and its
// words and its edge get the warning colour. So nobody takes it for the safe one beside it, also without seeing
// colours.
void setWarning(juce::Button&, bool isOn);
bool hasWarning(const juce::Button&);

// For a button too narrow for words of the usual size.
void setSmallWords(juce::TextButton&, bool areSmall = true);

// Draws a button less high than what a finger can hit.
void setMarginsAboveAndBelow(juce::TextButton&, int margin);

// Marks an area nobody has built yet.
void drawPlaceholder(juce::Graphics&, juce::Rectangle<int> bounds, const juce::String& title,
                     const juce::String& whatGoesHere);

// Makes standard JUCE buttons, menus and sliders match the rest of the app.
class AppLookAndFeel final : public juce::LookAndFeel_V4 {
public:
    AppLookAndFeel();

    juce::Font getTextButtonFont(juce::TextButton&, int buttonHeight) override;
    juce::Font getComboBoxFont(juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
    juce::Font getLabelFont(juce::Label&) override;

    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool isHovered,
                              bool isPressed) override;
    void drawButtonText(juce::Graphics&, juce::TextButton&, bool isHovered, bool isPressed) override;
    void drawToggleButton(juce::Graphics&, juce::ToggleButton&, bool isHovered, bool isPressed) override;
};

} // namespace iconsequence::look
