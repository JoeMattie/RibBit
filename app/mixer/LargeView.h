#pragma once

#include "EffectControls.h"

namespace iconsequence::mixer {

// On the button that closes a view, as on the page of a skin.
inline juce::String wordsOfWayBack()
{
    return juce::String::charToString(0x2039) + "  All FX";
}

// The large view of one kind of effect: a picture in the place of the sends to all others. MixerPanel is the frame
// around it. It opens and closes the view, and shows the way back. A view never goes away, because a hand may still
// hold something in it.
//
// Most have only the picture. The rack stays below it, and the button on the glass of the pedal closes the view, as the
// one above Master does. For an effect that has no pedal, the view can bring settings of its own instead. They take the
// place of the rack.
class LargeView {
public:
    virtual ~LargeView() = default;

    virtual juce::Component& picture() = 0;
    // What a hand can move in the picture and automation notes can hold. The frame connects it like a slider of the
    // rack.
    virtual std::vector<BoxOfSetting> settingsInPicture() { return {}; }

    // Settings of its own, or null when the rack stays.
    virtual juce::Component* settings() { return nullptr; }
    virtual std::vector<SliderBox*> boxes() const { return {}; } // Of the settings. Each one tells of itself.
    virtual juce::String hint() const { return {}; }             // What a hand can do in the picture, for beside them.

    virtual void open(int place) = 0; // Of the rack. Each place has a view of its own, and only one is open at a time.
    virtual void close() = 0;
    // Whether it calls onChange or onPress. Then show() gets the effect without what automation has made of it.
    virtual bool changesWholeEffect() const { return false; }
    virtual void show(const Effect&) = 0; // Always of the kind that the view belongs to.
    virtual void forgetInput() = 0;       // Forgets a drag. For another song, or when the view closes.
    virtual void moveWithSound() = 0;     // Called for each picture while it is open.

    // Something was moved, or a button pressed, and this is the effect with it. Not for settingsInPicture().
    std::function<void(juce::Component&, const Effect&)> onChange;
    std::function<void(const Effect&)> onPress;

    std::function<void()> onGrab, onLetGo; // Of something in the picture. All between them is one step to undo.
    std::function<void()> beforePress;     // For a last call of show().
};

} // namespace iconsequence::mixer
