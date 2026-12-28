#pragma once

#include "EqBands.h"
#include "EqCurve.h"
#include "LargeView.h"

namespace iconsequence::mixer {

// The large view of an EQ: the curve, and the settings of its five bands.
class EqView final : public LargeView, private juce::ChangeListener {
public:
    explicit EqView(AppContext&);
    ~EqView() override;

    juce::Component& picture() override { return curve; }
    juce::Component& settings() override { return bands; }
    std::vector<SliderBox*> boxes() const override { return bands.boxes(); }

    void open(int) override {} // Everything that it shows comes with the EQ itself.
    void close() override { forgetInput(); }
    void show(const Effect&) override;
    void forgetInput() override;
    juce::String hint() const override;

private:
    void choose(int band);
    void changeListenerCallback(juce::ChangeBroadcaster*) override { useSampleRate(); }
    void useSampleRate();

    SoundOutput& sound;
    EqCurve curve;
    EqBands bands;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EqView)
};

} // namespace iconsequence::mixer
