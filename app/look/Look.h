#pragma once

#include "Palette.h"
#include "Skin.h"

// Every shared colour, size and font. Areas use these and never invent their own.

namespace iconsequence::look {

namespace detail {
inline Skin current;
void use(const Skin&); // Only for changeSkin()
} // namespace detail

// The colours that the app has now, by their names. What each is for, and the rules for all of them, stand in Skin.h.
// They can change between two messages, so keep a ColourName and not a copy. Only the message thread may read
// them. For another thread there is Palette.h.
namespace colour {
inline const juce::Colour& page = detail::current.page;
inline const juce::Colour& panel = detail::current.panel;
inline const juce::Colour& control = detail::current.control;
inline const juce::Colour& outline = detail::current.outline;
inline const juce::Colour& divider = detail::current.divider;
inline const juce::Colour& text = detail::current.text;
inline const juce::Colour& textQuiet = detail::current.textQuiet;
inline const juce::Colour& ribbitGreen = detail::current.ribbitGreen;
inline const juce::Colour& ribbitRed = detail::current.ribbitRed;
inline const juce::Colour& active = detail::current.active;
inline const juce::Colour& textOnActive = detail::current.textOnActive;
inline const juce::Colour& warning = detail::current.warning;
inline const juce::Colour& focus = detail::current.focus;
inline const juce::Colour& textOnDark = detail::current.textOnDark;
inline const juce::Colour& textOnBright = detail::current.textOnBright;
inline const juce::Colour& muteOn = detail::current.muteOn;
inline const juce::Colour& textOnMute = detail::current.textOnMute;
inline const juce::Colour& soloOn = detail::current.soloOn;
inline const juce::Colour& textOnSolo = detail::current.textOnSolo;
inline const juce::Colour& groupOutline = detail::current.groupOutline;
inline const juce::Colour& muteOnGroup = detail::current.muteOnGroup;
inline const juce::Colour& textOnMuteOnGroup = detail::current.textOnMuteOnGroup;
inline const juce::Colour& mixerGreen = detail::current.mixerGreen;
inline const juce::Colour& mixerPink = detail::current.mixerPink;
inline const juce::Colour& mixerWhite = detail::current.mixerWhite;
inline const juce::Colour& mixerWord = detail::current.mixerWord;
inline const juce::Colour& boxFill = detail::current.boxFill;
inline const juce::Colour& slotBright = detail::current.slotBright;
inline const juce::Colour& slotDark = detail::current.slotDark;
inline const juce::Colour& textOnNote = detail::current.textOnNote;
inline const juce::Colour& stopFill = detail::current.stopFill;
inline const juce::Colour& stopBorder = detail::current.stopBorder;
inline const juce::Colour& playhead = detail::current.playhead;
inline const juce::Colour& groupLine = detail::current.groupLine;
inline const juce::Colour& automation = detail::current.automation;
inline const juce::Colour& automationEdge = detail::current.automationEdge;
inline const juce::Colour& textOnAutomation = detail::current.textOnAutomation;
inline const juce::Colour& backBright = detail::current.backBright;
inline const juce::Colour& backDark = detail::current.backDark;
inline const juce::Colour& armed = detail::current.armed;
inline const juce::Colour& pattern = detail::current.pattern;
inline const juce::Colour& emptyPlace = detail::current.emptyPlace;
inline const juce::Colour& behindSongPicture = detail::current.behindSongPicture;
inline const juce::Colour& behindKeys = detail::current.behindKeys;
inline const juce::Colour& behindSmallKeys = detail::current.behindSmallKeys;
inline const juce::Colour& heldDarkKey = detail::current.heldDarkKey;
inline const juce::Colour& textOnHeldDarkKey = detail::current.textOnHeldDarkKey;
inline const juce::Colour& whiteKey = detail::current.whiteKey;
inline const juce::Colour& blackKey = detail::current.blackKey;
inline const juce::Colour& textOnWhiteKey = detail::current.textOnWhiteKey;
inline const juce::Colour& textOnBlackKey = detail::current.textOnBlackKey;
inline const juce::Colour& topKeyLight = detail::current.topKeyLight;
inline const juce::Colour& bottomKeyLight = detail::current.bottomKeyLight;
inline const juce::Colour& rowKeyDark = detail::current.rowKeyDark;
inline const juce::Colour& rowKeyEdge = detail::current.rowKeyEdge;
inline const juce::Colour& goldOfC = detail::current.goldOfC;
inline const juce::Colour& goldOfCEdge = detail::current.goldOfCEdge;
inline const juce::Colour& hotkey = detail::current.hotkey;
inline const juce::Colour& textOnHotkey = detail::current.textOnHotkey;
} // namespace colour

// The colours of a level meter, of the line of its fader, and of the sound in a compressor. They are the same in every
// skin and not on the page for own skins, so the ground is dark in all of them.
namespace fixed {
inline const juce::Colour meterGround{0xff0c1016};
inline const juce::Colour meterMark{0xffe2e8f0};
inline const juce::Colour levelLow{0xff37c971};
inline const juce::Colour levelHigh{0xfff5d03d};
inline const juce::Colour levelFull{0xffef4444};
inline const juce::Colour faderLine{0xffffffff};
inline const juce::Colour soundLeft{0xff52637f}; // What the compressor leaves.
inline const juce::Colour squashed{0xffffa640};
} // namespace fixed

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

juce::Colour colourOf(ColourName);

// Instead of setColour() of the component, which would keep the colour of the old skin. The id is one of JUCE, such as
// juce::Label::textColourId.
void setColour(juce::Component&, int id, ColourName);

// Takes such a colour back. The component has that of the whole app again.
void removeColour(juce::Component&, int id);

// Gives the app another skin, as long as there is nothing to see yet.
void changeSkin(const Skin&);

// The same with the window on the screen. Everything in it gets the new colours and lookAndFeelChanged(), and is drawn
// again.
void changeSkin(const Skin&, juce::Component& window);

// What fills a note. It shows the pitch: low notes are dark and high ones light, in steps of two octaves, and
// neighbours have different hues. At first it is the same with every instrument. With `instrumentInNotes` in the
// skin, its hue lies a little nearer to that of the instrument.
juce::Colour noteFill(Pitch, juce::Colour ofInstrument);
juce::Colour noteFill(Pitch); // Without any instrument in it.

// The default colour of an instrument. Instruments count from 1, as on screen. Each has a colour of its own, but some
// are nearly alike, so always show the number as well.
juce::Colour instrumentColour(int instrumentNumber);

// The border of an instrument's notes, and the instrument's number in the synth strip: the colour that somebody chose
// for it in this song, or else the default.
juce::Colour instrumentColour(const Song&, InstrumentNumber);

// The same for every number, from the lowest up.
InstrumentColours instrumentColours(const Song&);

// What the arpeggiator of each instrument runs through, from the lowest number up: the 0 of the note itself and then its
// pitches in semitones, in their order and without those that are off. Nothing when Arp is off.
using InstrumentArps = std::array<std::vector<int>, InstrumentNumber::highest>;
InstrumentArps instrumentArps(const Song&);

// For the number on an instrument's colour: near black on a bright one, white on any other. Not for notes.
juce::Colour textOn(juce::Colour background);

// The button without its words, in this part of it. The ring around the focused control takes the place of the edge.
void drawButtonBody(juce::Graphics&, const juce::Button&, juce::Rectangle<int> bounds, juce::Colour fill,
                    juce::Colour edge, bool isHovered, bool isPressed);

// Marks a control that the armed automation note changes: an edge in its colour, and a filled corner for eyes that cannot
// tell that colour from others.
void drawInNote(juce::Graphics&, juce::Rectangle<int> bounds, float corner = size::corner, float thickness = 2);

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

void putLabelAbove(juce::ToggleButton&);

// Keeps the words of a button out of its right end, where a sign stands. A text that is too long ends with dots.
void setFreeAtRight(juce::TextButton&, int width);

// Draws a button less high than what a finger can hit.
void setMarginsAboveAndBelow(juce::TextButton&, int margin);
void setMargins(juce::TextButton&, juce::BorderSize<int>);

// The part of a button inside these margins, in its own coordinates.
juce::Rectangle<int> drawnPart(const juce::Button&);

// Marks an area nobody has built yet.
void drawPlaceholder(juce::Graphics&, juce::Rectangle<int> bounds, const juce::String& title,
                     const juce::String& whatGoesHere);

// What stands before a bracket at the end is strong, such as the name in "Shark Bite (Compressor)". Without a bracket, all
// of it is. In one line.
juce::AttributedString strongBeforeBracket(const juce::String&, const juce::Font&, juce::Colour);
int widthOf(const juce::AttributedString&);

// For a tooltip that begins with a small header. It is drawn as strongBeforeBracket() has it, and larger than the rest.
juce::String withHeader(const juce::String& header, const juce::String& text);

// Makes standard JUCE buttons, menus and sliders match the rest of the app.
class AppLookAndFeel final : public juce::LookAndFeel_V4 {
public:
    AppLookAndFeel();

#if defined(__EMSCRIPTEN__)
    // The browser paints and routes input through a single canvas, including submenus.
    juce::Component* getParentComponentForMenuOptions(const juce::PopupMenu::Options& options) override
    {
        if (auto* target = options.getTopLevelTargetComponent())
            return target->getTopLevelComponent();
        return options.getParentComponent();
    }
#endif

    // Again after a change of the skin.
    void takeColours();

    juce::Font getTextButtonFont(juce::TextButton&, int buttonHeight) override;
    juce::Font getComboBoxFont(juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
    juce::Font getLabelFont(juce::Label&) override;

    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool isHovered,
                              bool isPressed) override;
    void drawButtonText(juce::Graphics&, juce::TextButton&, bool isHovered, bool isPressed) override;
    void drawToggleButton(juce::Graphics&, juce::ToggleButton&, bool isHovered, bool isPressed) override;

    juce::Rectangle<int> getTooltipBounds(const juce::String&, juce::Point<int> pointer,
                                          juce::Rectangle<int> room) override;
    void drawTooltip(juce::Graphics&, const juce::String&, int width, int height) override;
};

} // namespace iconsequence::look
