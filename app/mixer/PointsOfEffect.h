#pragma once

#include "core/model/Effects.h"

#include <functional>
#include <string_view>
#include <vector>

namespace iconsequence::mixer {

// A picture of an effect with points that a hand can move: a large view, or the small screen of a pedal. A point has no
// slider of its own and sets several things at once. MixerPanel brings what the hand does into the song or into an
// automation note.
class PointsOfEffect {
public:
    virtual ~PointsOfEffect() = default;

    virtual juce::Component& picture() = 0; // It has no parent while its effect is not there.
    virtual void showWhatIsInNote() {}      // isInNote() may have other answers now.
    virtual void forgetInput() = 0;         // Forgets a drag.

    std::function<void(int band)> onChooseBand;     // A hand has taken the point of this one.
    std::function<bool(std::string_view)> isInNote; // Whether that note changes what has this EffectSetting::id.
    std::function<void()> beforePress;              // For a last call of show().

    // They are called as in EffectSetting::id. Automation leaves them alone while a hand holds the point.
    using Settings = std::vector<std::string_view>;
    std::function<void(const Settings&)> onGrab;
    std::function<void(const Settings&, const Effect&)> onMove; // Of what is in this effect, only what is new counts.
    std::function<void()> onTakeBack;                           // Escape. All is as it was at onGrab again.
    std::function<void()> onLetGo;                              // All since onGrab is one step to undo.
    std::function<void(const Settings&)> onTakeOutOfNote;       // A right click.
};

} // namespace iconsequence::mixer
