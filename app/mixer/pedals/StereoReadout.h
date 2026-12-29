#pragma once

#include "app.h"

namespace iconsequence::mixer {

class StereoKey;
struct StereoArt;

// A value that always stands at the right of the screen, under a small picture of points. While it is off, both are
// dim. A press on it is one on its key.
class StereoReadout final : public juce::Component, public juce::TooltipClient {
public:
    enum class Picture { drum, curve };
    StereoReadout(Picture, const StereoArt&);

    void belongTo(StereoKey& itsKey) { key = &itsKey; }
    void show(bool isEffectOn); // Whatever its key shows now.
    void flash(float strength); // The drum, from 0 to 1. A part of its light stays between two hits.
    const juce::String& text() const { return shown.text; }

    void paint(juce::Graphics&) override;
    bool hitTest(int x, int y) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    juce::String getTooltip() override;

private:
    struct Shown {
        juce::String text;
        bool isSet = false, isLit = false; // Its setting, and the screen.

        friend bool operator==(const Shown&, const Shown&) = default;
    };

    void paintPicture(juce::Graphics&) const;
    float light() const;

    const Picture picture;
    const StereoArt& art;
    StereoKey* key = nullptr;
    Shown shown;
    float strengthOfFlash = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(StereoReadout)
};

} // namespace iconsequence::mixer
