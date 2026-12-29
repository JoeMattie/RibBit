#pragma once

#include <array>

namespace iconsequence::look {

// How the colours of the notes follow from the pitch, and those of the instruments from their numbers. Hues are degrees
// in OKLCH, saturation is its chroma, and brightness is CIE L*, from 0 for black to 100 for white.
struct ColourRule {
    struct Section {
        double brightness;
        double mostSaturation; // Or as much as the screen can show, when that is less.
    };

    // The notes come in sections of two octaves, from the lowest up. Each goes from green on its first C through blue,
    // purple and red to yellow on its last B. The first section has only its upper octave, and the last only C-7.
    std::array<Section, 5> sections{{{35.0, 0.185}, {51.0, 0.215}, {67.0, 0.19}, {83.0, 0.19}, {90.0, 0.19}}};
    double hueOfFirstC = 134.0, hueOfLastB = 464.0; // 104 + 360.

    // The instruments come in rows of 11: a light, a mid and a dark one, and then the same with less saturation. Each
    // row goes from green through blue, purple and red to yellow.
    double lowestInstrumentHue = 147.0, highestInstrumentHue = 458.0; // 98 + 360.
    std::array<double, 3> instrumentBrightness{74.0, 51.5, 29.0};
    std::array<double, 3> instrumentSaturation{1.0, 0.5, 0.2}; // Shares of the full one.
    double fullSaturation = 0.235;                             // The same as for a section.

    // How far the hue of a note lies on the way to that of its instrument, from 0 to 1.
    double instrumentInNotes = 0.0;
};

// The colours of the app in one value. Without a change it is the look of RibBit. Everything that draws takes them by
// their names in `look::colour`. Two are not here: those of the logo, which never change, and the dark end of the
// gradient on a pattern, which is worked out from the colour of its notes.
//
// Two rules keep the app readable for everyone:
//  1. Text on any surface has a contrast of at least 7:1, on `automation` 6.9:1, and on a lit MUTE and `groupOutline`
//     4.5:1 (tested).
//     Notes and instrument colours have rules of their own: `textOnNote` and `textOn`.
//  2. Colour never carries meaning alone. Pair it with a label, shape or fill.
struct Skin {
    juce::Colour page{0xff0c1016};    // Behind everything
    juce::Colour panel{0xff181f29};   // An area's background
    juce::Colour control{0xff2b3543}; // A button or field at rest
    juce::Colour outline{0xff7a8798}; // Edges of controls
    juce::Colour divider{0xff36414f}; // Quiet lines between things
    juce::Colour text{0xfff6f8fb};
    juce::Colour textQuiet{0xffc3ccd8};   // Labels and units
    juce::Colour ribbitGreen{0xff37c971}; // The green of the frog
    juce::Colour ribbitRed{0xffff4b4b};   // The X and edge of Clear, Record, an unfinished box, a clone
    juce::Colour active = ribbitGreen;    // On, chosen or filled
    juce::Colour textOnActive{0xff06150f};
    juce::Colour warning{0xffffc069}; // Always with words beside it
    juce::Colour focus{0xffffffff};   // Ring around the focused control
    juce::Colour textOnDark{0xffffffff};
    juce::Colour textOnBright{0xff0a0d12};

    // The mixer, and its button.
    juce::Colour muteOn = outline;
    juce::Colour textOnMute{0xff0a0303};
    juce::Colour soloOn{0xffffe83b}; // Only for SOLO
    juce::Colour textOnSolo{0xff0a0303};
    // The outline around each four tracks, which is also the ground of their strip together. A lit MUTE on it is nearer
    // to the words, because `muteOn` would hardly stand out there.
    juce::Colour groupOutline = panel.interpolatedWith(outline, 0.73f);
    juce::Colour muteOnGroup = muteOn.interpolatedWith(text, 0.33f);
    juce::Colour textOnMuteOnGroup = textOnMute;
    juce::Colour mixerGreen = ribbitGreen; // The edge of the button, and two of its faders
    juce::Colour mixerPink{0xffff4b7d};    // These two only for the other faders
    juce::Colour mixerWhite{0xffe8edf2};
    juce::Colour mixerWord{0xffffffff};
    juce::Colour boxFill{0xff1e5e3c}; // The filled part of a box, behind its words

    // The empty slots of the Note Grid and of the Pattern Grid, in turn for each beat and for every four columns. In an
    // own skin they follow the panels and the buttons, and never the words.
    juce::Colour slotBright = divider;
    juce::Colour slotDark = control.interpolatedWith(panel, 0.4f);

    // The grid. The name and every sign on a note have the same colour.
    juce::Colour textOnNote{0xffffffff};
    juce::Colour stopFill{0xff626a76};
    juce::Colour stopBorder{0xffa2aab6};
    juce::Colour playhead{0xffffffff};
    juce::Colour groupLine{0xff000000}; // Only for the lines after tracks 4, 8 and 12

    // The back of a pattern, where its automation notes are. Nothing on the front has these.
    juce::Colour automation{0xffa78bfa};
    juce::Colour automationEdge{0xff7256d6}; // Below the face of an automation note
    juce::Colour textOnAutomation{0xff14092e};
    juce::Colour backBright{0xff3b3152}; // These two for its empty slots
    juce::Colour backDark{0xff2a233c};
    juce::Colour backTint{0xffa78bfa}; // Never drawn. An own skin with other panels mixes the two from them and this
    juce::Colour armed{0xff8a1f26}; // Behind words, while an automation note takes what somebody moves

    // Songs.
    juce::Colour pattern{0xff5a6778};           // In the arranger, a pattern without notes
    juce::Colour emptyPlace{0xff101114};        // In the picture of a song, where no pattern is
    juce::Colour behindSongPicture{0xff000000}; // Between and around its patterns, and until there is one

    juce::Colour behindKeys{0xff0c1016};  // On both keyboards, also the lines between the keys
    juce::Colour behindSmallKeys = panel; // The same for the overview of all keys

    // A key that somebody holds has `active`. One that is dark at rest has these, so that it stands out in a light
    // skin.
    juce::Colour heldDarkKey = active;
    juce::Colour textOnHeldDarkKey = textOnActive;

    // The piano.
    juce::Colour whiteKey{0xfff6f8fb};
    juce::Colour blackKey{0xff0c1016};
    juce::Colour textOnWhiteKey{0xff06150f};
    juce::Colour textOnBlackKey{0xffc3ccd8};

    // The keyboard with two rows. Its light keys have two shades, so that the narrow row stands out from the wide one.
    juce::Colour topKeyLight{0xffffffff};
    juce::Colour bottomKeyLight{0xffe3e6ea};
    juce::Colour rowKeyDark{0xff12161d};
    juce::Colour rowKeyEdge{0xff4a5361};
    juce::Colour goldOfC{0xffffd91a}; // Only for the circle on every C, which never moves
    juce::Colour goldOfCEdge{0xff5a4a00};

    // A key of the computer in the guide to the hotkeys.
    juce::Colour hotkey{0xfff6f8fb};
    juce::Colour textOnHotkey{0xff0a0d12};

    ColourRule notesAndInstruments;
};

// The name of a colour, such as &Skin::text, for whatever has to keep one. The colour itself can change.
using ColourName = juce::Colour Skin::*;

} // namespace iconsequence::look
