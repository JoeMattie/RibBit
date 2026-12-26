#pragma once

#include "../synth/HiddenWindow.h"
#include "KeyboardRig.h"

namespace iconsequence::test {

/// The keyboard with the switch on and a mouse. Its keys are found by their place alone: 25 wide ones from edge to
/// edge at the bottom, and a narrow one at the top of each line between them.
struct TwoRowRig : KeyboardRig {
    explicit TwoRowRig(std::unique_ptr<juce::PropertySet> settings = std::make_unique<juce::PropertySet>())
        : KeyboardRig(std::move(settings))
    {
        app.toggles.set(Toggle::twoRowKeyboard, true);
    }

    Piano& keys() { return find<Piano>(area, "Two rows of keys"); }

    float wideKey() { return static_cast<float>(keys().getWidth()) / 25.0f; }
    juce::Point<float> onBottomKey(int place)
    {
        return {(static_cast<float>(place) + 0.5f) * wideKey(), static_cast<float>(keys().getHeight()) - 5.0f};
    }
    juce::Point<float> onTopKey(int place) { return {static_cast<float>(place + 1) * wideKey(), 10.0f}; }

    void press(juce::Point<float> place) { window.press(keys(), time += 1000, fromMiddle(keys(), place)); }
    void release(juce::Point<float> place) { window.release(keys(), time += 100, fromMiddle(keys(), place)); }

    /// The note that a click at this place writes, or "none".
    juce::String clickWrites(juce::Point<float> place)
    {
        if (app.editor.canUndo())
            app.workspace.undo();
        deliverChanges();
        press(place);
        release(place);
        const Note* note = noteAt(0, 0);
        return note ? piano::nameOf(note->pitch) : juce::String("none");
    }
    juce::String bottomRow()
    {
        return row(25, [this](int place) { return onBottomKey(place); });
    }
    juce::String topRow(int count = 24)
    {
        return row(count, [this](int place) { return onTopKey(place); });
    }

    void clickUntilItStops(const juce::String& button)
    {
        int clicks = 0;
        while (find(area, button).isEnabled() && ++clicks < 20)
            click(area, button);
    }

    /// Shows the part of the range that a click there brings.
    juce::String clickOverview(juce::Point<float> place)
    {
        window.click(range(), time += 1000, fromMiddle(range(), place));
        return range().getDescription();
    }

    HiddenWindow window{area};
    juce::int64 time = 1000;

private:
    static juce::Point<int> fromMiddle(const juce::Component& target, juce::Point<float> place)
    {
        return place.roundToInt() - target.getLocalBounds().getCentre();
    }
    juce::String row(int count, const std::function<juce::Point<float>(int)>& placeOf)
    {
        juce::StringArray notes;
        for (int place = 0; place < count; ++place)
            notes.add(clickWrites(placeOf(place)));
        return notes.joinIntoString(" ");
    }
};

} // namespace iconsequence::test
