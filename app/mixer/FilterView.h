#pragma once

#include "FilterCurve.h"
#include "LargeView.h"
#include "TonesOnScreen.h"

namespace iconsequence::mixer {

// The large view of a filter: the curve with its point, and what is heard through it. The rack stays below it, with the
// types and the sliders.
class FilterView final : public LargeView {
public:
    explicit FilterView(AppContext&);

    juce::Component& picture() override { return curve; }
    void showWhatIsInNote() override;

    void open(int place) override;
    void close() override;
    void show(const Effect&) override;
    void forgetInput() override;
    void moveWithSound() override;
    void showCutoff(std::optional<Cutoff> cutoff) override { curve.showCutoff(cutoff); }

private:
    TonesOnScreen tones;
    FilterCurve curve;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(FilterView)
};

} // namespace iconsequence::mixer
