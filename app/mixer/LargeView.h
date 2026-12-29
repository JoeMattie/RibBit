#pragma once

#include "EffectControls.h"

namespace iconsequence::mixer {

// The large view of one kind of effect: a picture in the place of the sends to all others. MixerPanel is the frame
// around it. It opens and closes the view, and shows the way back. A view never goes away, because a hand may still
// hold something in it.
//
// The rack stays below the picture with all settings. The glass of the pedal closes the view, as the button above
// Master does.
class LargeView {
public:
    virtual ~LargeView() = default;

    virtual juce::Component& picture() = 0;

    // Every slider in it. The frame connects each like one of the rack, so automation notes can hold it too.
    virtual std::vector<BoxOfSetting> boxes() { return {}; }
    virtual void showWhatIsInNote() {} // They know by now which of them the note on the controls changes.

    // Each place of the rack and of Master has a view of its own, and only one is open at a time.
    virtual void open(int place) = 0;
    virtual void close() = 0;
    virtual void show(const Effect&) = 0; // Always of the kind that the view belongs to.
    virtual void forgetInput() = 0;       // Forgets a drag. For another song, or when the view closes.
    virtual void moveWithSound() = 0;     // Called for each picture while it is open.

    // For an effect with several bands. The pedal and the picture always show the same one.
    virtual void chooseBand(int) {}
    std::function<void(int band)> onChooseBand; // A hand has taken the point of this one.

    std::function<bool(std::string_view)> isInNote; // Whether that note changes what has this EffectSetting::id.
    std::function<void()> beforePress;              // For a last call of show().

    // For a point in the picture, which has no slider of its own and sets several things at once. They are called as in
    // EffectSetting::id. Automation leaves them alone while a hand holds the point.
    using Settings = std::vector<std::string_view>;
    std::function<void(const Settings&)> onGrab;
    std::function<void(const Settings&, const Effect&)> onMove; // Of what is in this effect, only what is new counts.
    std::function<void()> onTakeBack;                           // Escape. All is as it was at onGrab again.
    std::function<void()> onLetGo;                              // All since onGrab is one step to undo.
    std::function<void(const Settings&)> onTakeOutOfNote;       // A right click.
};

} // namespace iconsequence::mixer
