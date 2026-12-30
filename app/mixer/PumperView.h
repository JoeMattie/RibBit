#pragma once

#include "LargeView.h"
#include "PumperPicture.h"

namespace iconsequence::mixer {

// The large view of a Dolphin Jumper (Pumper): shapes an own ducking curve with up to 8 points.
class PumperView final : public LargeView {
public:
    explicit PumperView(AppContext&);

    juce::Component& picture() override { return sound; }

    void open(int place) override;
    void close() override;
    void show(const Effect&) override;
    void forgetInput() override;
    void moveWithSound() override {}
    void showRound(const HeardRound::Picture&) override;

private:
    void editCurve(std::optional<PumperCurve>, bool isDrag);

    AppContext& context;
    int openPlace = -1;
    PumperPicture sound;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PumperView)
};

} // namespace iconsequence::mixer
