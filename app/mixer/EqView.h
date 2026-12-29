#pragma once

#include "EqBands.h"
#include "EqCurve.h"
#include "LargeView.h"
#include "TonesOnScreen.h"

namespace iconsequence::mixer {

// The large view of an EQ: the curve, what is heard through it, and the settings of its five bands.
class EqView final : public LargeView {
public:
    explicit EqView(AppContext&);

    juce::Component& picture() override { return curve; }
    juce::Component* settings() override { return &bands; }
    std::vector<BoxOfSetting> boxes() override { return bands.boxes(); }
    std::vector<ButtonOfSetting> buttons() override { return bands.buttons(); }
    void showWhatIsInNote() override;

    void open(int place) override;
    void close() override;
    void show(const Effect&) override;
    void forgetInput() override;
    void moveWithSound() override;
    juce::String hint() const override;

private:
    void choose(int band);

    TonesOnScreen tones;
    EqCurve curve;
    EqBands bands;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EqView)
};

} // namespace iconsequence::mixer
