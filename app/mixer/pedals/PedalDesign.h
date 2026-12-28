#pragma once

#include "PedalPicture.h"
#include "core/model/Effects.h"

namespace iconsequence::mixer {

// How one kind of effect looks as a pedal. All places are in page units from the top left corner of its picture.
struct PedalDesign {
    struct Slider {
        juce::Rectangle<int> field;         // All of it counts for a hand.
        juce::Point<float> lowest, highest; // Where the cap stands. One lies above the other, or beside it.
        juce::Rectangle<int> name, value;
    };

    PedalPicture body, cap, switchUp, switchPressed, lampOn, lampOff;

    juce::Rectangle<int> title;  // FX 1 Delay
    juce::Rectangle<int> remove; // The cross.
    juce::Rectangle<int> onField, onWord;
    juce::Point<float> footSwitch, lamp;
    std::vector<Slider> sliders = {}; // One for each row of settings in effectKinds().

    // What shows the settings, such as a small screen. It draws only in here.
    juce::Rectangle<int> screen = {};
    std::function<void(juce::Graphics&, const Effect&)> paintScreen = {};

    std::function<void(juce::Graphics&)> paintName = {};
};

// A line as an area, for a name. macOS draws a line a little differently when only a part of it is drawn again, and an
// area always in the same way.
juce::Path outlineOf(const juce::Path& line, const juce::PathStrokeType&);

// Letters stand right on the material of a pedal. A soft shadow helps where it is light and dark in turn.
void drawOnPedal(juce::Graphics&, const juce::String&, juce::Rectangle<int> area, juce::Justification);

// The light on a field under the pointer, and a stronger one while it is held.
void drawTouched(juce::Graphics&, juce::Rectangle<int> field, bool isHeld);

// The ring for the keyboard. A dark line beside it shows it on a pedal of any colour.
void drawFocusOnPedal(juce::Graphics&, juce::Rectangle<int> field);

// The same for the mark of an automation note.
void drawInNoteOnPedal(juce::Graphics&, juce::Rectangle<int> field);

} // namespace iconsequence::mixer
