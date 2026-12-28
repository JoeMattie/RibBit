#pragma once

#include "EqBands.h"
#include "EqCurve.h"
#include "EqSpectrum.h"
#include "LargeView.h"

namespace iconsequence::mixer {

// The large view of an EQ: the curve, what is heard through it, and the settings of its five bands.
class EqView final : public LargeView, private juce::ChangeListener {
public:
    explicit EqView(AppContext&);
    ~EqView() override;

    juce::Component& picture() override { return curve; }
    juce::Component* settings() override { return &bands; }
    std::vector<SliderBox*> boxes() const override { return bands.boxes(); }

    void open(int place) override;
    void close() override;
    bool changesWholeEffect() const override { return true; }
    void show(const Effect&) override;
    void forgetInput() override;
    void moveWithSound() override;
    juce::String hint() const override;

private:
    void choose(int band);
    void changeListenerCallback(juce::ChangeBroadcaster*) override;
    void useSampleRate();
    void clearSpectrum();

    AppContext& context;
    double sampleRate = 48000; // Until there is a sound device.
    EqSpectrum spectrum;
    EqCurve curve;
    EqBands bands;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EqView)
};

} // namespace iconsequence::mixer
