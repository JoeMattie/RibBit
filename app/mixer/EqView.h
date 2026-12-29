#pragma once

#include "EqCurve.h"
#include "LargeView.h"
#include "TonesOnScreen.h"

namespace iconsequence::mixer {

// The large view of an EQ: the curve with a point for each band, and what is heard through it.
class EqView final : public LargeView {
public:
    explicit EqView(AppContext&);

    juce::Component& picture() override { return curve; }
    void showWhatIsInNote() override;

    void open(int place) override;
    void close() override;
    void show(const Effect&) override;
    void forgetInput() override;
    void moveWithSound() override;
    void showEqReaction(const EqBandReactions& reactions) override { curve.showReaction(reactions); }
    void chooseBand(int band) override { curve.choose(band); }

private:
    TonesOnScreen tones;
    EqCurve curve;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EqView)
};

} // namespace iconsequence::mixer
