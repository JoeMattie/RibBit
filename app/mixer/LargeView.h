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

    virtual void open(int place) = 0; // Of the rack. The same view serves all places with its kind, one at a time.
    virtual void close() = 0;
    virtual void show(const Effect&) = 0; // Always of the kind that the view belongs to.
    virtual void forgetInput() = 0;       // Forgets a drag. For another song, or when the view closes.

    std::function<void(juce::Component&, const Effect&)>
        onChange;                               // This part was moved, and here is the effect with it.
    std::function<void(const Effect&)> onPress; // The same for a button.
    std::function<void()> beforePress;          // For a last call of show().
};

} // namespace iconsequence::mixer
