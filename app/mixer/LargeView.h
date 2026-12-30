#pragma once

#include "EffectControls.h"
#include "HeardRound.h"
#include "PointsOfEffect.h"

#include <functional>

namespace iconsequence::mixer {

// The large view of one kind of effect: a picture in the place of the sends to all others. MixerPanel is the frame
// around it. It opens and closes the view, and shows the way back. A view never goes away, because a hand may still
// hold something in it.
//
// The rack stays below the picture with all settings. The glass of the pedal closes the view, as the button above
// Master does.
class LargeView : public PointsOfEffect {
public:
    // Every slider in it. The frame connects each like one of the rack, so automation notes can hold it too.
    virtual std::vector<BoxOfSetting> boxes() { return {}; }
    // Every button in it, connected in the same way.
    virtual std::vector<ButtonOfSetting> buttons() { return {}; }

    // Each place of the rack and of Master has a view of its own, and only one is open at a time.
    virtual void open(int place) = 0;
    virtual void close() = 0;             // A drag ends as well.
    virtual void show(const Effect&) = 0; // Always of the kind that the view belongs to.
    virtual void moveWithSound() = 0;     // Called for each picture while it is open.
    // Before that: the share that Duck takes away from a delay at this moment.
    virtual void showHeldBack(float, LiveEngine::Clock::time_point) {}
    // And how far each band of an EQ is reacting to its Threshold.
    virtual void showEqReaction(const EqBandReactions&) {}

    // For a filter: where its cutoff is while it swings, as on its pedal. Empty while it stands still.
    virtual void showCutoff(std::optional<Cutoff>) {}

    // For a tremolo in Steps mode: the active step (0..15) while playing, or empty at rest.
    virtual void showTremoloStep(std::optional<int>) {}

    // For a pumper: one round of incoming sound and where the playhead stands (empty with less movement or stopped).
    virtual void showRound(const HeardRound::Picture&) {}

    // For an effect with several bands. The pedal and the picture always show the same one.
    virtual void chooseBand(int) {}

    // Optional close button inside a large view.
    std::function<void()> onClose = [] {};
};

} // namespace iconsequence::mixer
