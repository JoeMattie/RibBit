#pragma once

#include "HeardControls.h"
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
    /// For a switch that automation moves while the song plays. It stays as it was at the press until after the click.
    std::function<HeardControls::Token()> keepStill = [] { return nullptr; };

    /// Ask this in the click. A key and a screen reader have no press before it, so theirs is always meant.
    bool isStillMeant() const { return !pressedOn || *pressedOn == placeNow(); }

    /// Around a press and its click, also when a hand makes both on something else that switches the same.
    void beginPress()
    {
        hand = keepStill();
        pressedOn = placeNow();
    }
    void endPress()
    {
        pressedOn.reset();
        hand.reset();
    }

    void mouseDown(const juce::MouseEvent& event) override
    {
        beginPress();
        WithRightClick<Base>::mouseDown(event);
    }
    void mouseUp(const juce::MouseEvent& event) override
    {
        WithRightClick<Base>::mouseUp(event); // This makes the click.
        endPress();
    }

private:
    std::optional<Place> pressedOn;
    HeardControls::Token hand;
};

} // namespace iconsequence
