#pragma once

#include "RightClick.h"

namespace iconsequence {

/// A button that switches something, such as MUTE. It knows whether a click still means what it meant at the press:
/// playback that starts or stops in between can put the song in the place of an automation note, or the note in the
/// place of the song.
///
/// `Place` says what a click would change, and from which state.
template <typename Base, typename Place>
class MeantSwitch : public WithRightClick<Base> {
public:
    using WithRightClick<Base>::WithRightClick;

    std::function<Place()> placeNow;

    /// Ask this in the click. A key and a screen reader have no press before it, so theirs is always meant.
    bool isStillMeant() const { return !pressedOn || *pressedOn == placeNow(); }

    void mouseDown(const juce::MouseEvent& event) override
    {
        pressedOn = placeNow();
        WithRightClick<Base>::mouseDown(event);
    }
    void mouseUp(const juce::MouseEvent& event) override
    {
        WithRightClick<Base>::mouseUp(event); // This makes the click.
        pressedOn.reset();
    }

private:
    std::optional<Place> pressedOn;
};

} // namespace iconsequence
