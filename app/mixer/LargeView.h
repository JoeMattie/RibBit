#pragma once

#include "SliderBox.h"
#include "core/model/Effects.h"

namespace iconsequence::mixer {

// The large view of one kind of effect: a picture in the place of the sends, and its settings where the boxes of all
// effects stand. MixerPanel is the frame around it, with the way back. A view never goes away, because a hand may still
// hold something in it.
class LargeView {
public:
    virtual ~LargeView() = default;

    virtual juce::Component& picture() = 0;
    virtual juce::Component& settings() = 0;
    virtual std::vector<SliderBox*> boxes() const = 0;
    virtual juce::String hint() const = 0; // What a hand can do in the picture.

    virtual void open(int place) = 0; // Of the rack. The same view serves all places with its kind, one at a time.
    virtual void close() = 0;
    virtual void show(const Effect&) = 0; // Always of the kind that the view belongs to.
    virtual void forgetInput() = 0;       // Forgets a drag. For another song, or when the view closes.
    virtual void moveWithSound() = 0;     // Called for each picture while it is open.

    // Something was moved, or a button pressed, and this is the effect with it.
    std::function<void(juce::Component&, const Effect&)> onChange;
    std::function<void(const Effect&)> onPress;

    std::function<void()> onGrab, onLetGo; // Of something in the picture. All between them is one step to undo.
    std::function<void()> beforePress;     // For a last call of show().
};

} // namespace iconsequence::mixer
