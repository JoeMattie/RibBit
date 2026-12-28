#pragma once

// Every shared colour, size and font. Areas use these and never invent their own.
//
// Two rules keep the app readable for everyone:
//  1. Text on any surface in `colour` has a contrast of at least 7:1, and on a lit MUTE at least 4.5:1 (tested).
//     Notes and instrument colours have rules of their own: `textOnNote` and `textOn`.
//  2. Colour never carries meaning alone. Pair it with a label, shape or fill.

namespace iconsequence::look {

namespace colour {
inline const juce::Colour page{0xff0c1016};    // Behind everything
inline const juce::Colour panel{0xff181f29};   // An area's background
inline const juce::Colour control{0xff2b3543}; // A button or field at rest
inline const juce::Colour outline{0xff7a8798}; // Edges of controls
inline const juce::Colour divider{0xff36414f}; // Quiet lines between things
inline const juce::Colour text{0xfff6f8fb};
inline const juce::Colour pattern{0xff5a6778};     // In the arranger, a pattern without notes
inline const juce::Colour textQuiet{0xffc3ccd8};   // Labels and units
inline const juce::Colour ribbitGreen{0xff37c971}; // The green of the frog
inline const juce::Colour ribbitRed{0xffff4b4b};   // The X and edge of Clear, Record, an unfinished box, a clone
inline const juce::Colour groupLine{0xff000000};   // Only for the lines after tracks 4, 8 and 12 in the grid
inline const juce::Colour mixerPink{0xffff4b7d};   // These two only for the faders on the Mixer button
inline const juce::Colour mixerWhite{0xffe8edf2};
// The back of a pattern, where its automation notes are. Nothing on the front has these.
inline const juce::Colour automation{0xffa78bfa};
inline const juce::Colour automationEdge{0xff7256d6}; // Below the face of an automation note
inline const juce::Colour textOnAutomation{0xff14092e};
inline const juce::Colour backBright{0xff3b3152}, backDark{0xff2a233c}; // Its empty slots
inline const juce::Colour armed{0xff8a1f26}; // Behind words, while an automation note takes what somebody moves
inline const juce::Colour active = ribbitGreen; // On, chosen or filled
inline const juce::Colour textOnActive{0xff06150f};
inline const juce::Colour muteOn = outline;
inline const juce::Colour soloOn{0xffffe83b}; // Only for SOLO
inline const juce::Colour textOnMuteAndSolo{0xff0a0303};
// The keyboard with two rows. Its light keys have two shades, so that the narrow row stands out from the wide one.
inline const juce::Colour topKeyLight{0xffffffff};
inline const juce::Colour bottomKeyLight{0xffe3e6ea};
inline const juce::Colour rowKeyDark{0xff12161d};
inline const juce::Colour rowKeyEdge{0xff4a5361};
inline const juce::Colour goldOfC{0xffffd91a}; // Only for the circle on every C, which never moves
inline const juce::Colour goldOfCEdge{0xff5a4a00};
inline const juce::Colour warning{0xffffc069}; // Always with words beside it
inline const juce::Colour focus{0xffffffff};   // Ring around the focused control
inline const juce::Colour textOnDark{0xffffffff};
inline const juce::Colour textOnBright{0xff0a0d12};
// The name and every sign on a note.
inline const juce::Colour textOnNote{0xffffffff};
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

// What the arpeggiator of each instrument runs through, from the lowest number up: its pitches in semitones, in their
// order and without those that are off. Nothing when Arp is off. With all five off, only the 0 of the note itself.
using InstrumentArps = std::array<std::vector<int>, InstrumentNumber::highest>;
InstrumentArps instrumentArps(const Song&);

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
