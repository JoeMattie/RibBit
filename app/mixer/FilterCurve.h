#pragma once

#include "../controls/EscapeWhileHeld.h"
#include "../controls/RightClick.h"
#include "../controls/WheelNotches.h"
#include "PointInPlot.h"
#include "core/model/TrackFilter.h"

namespace iconsequence::mixer {

// How much louder or quieter a filter makes each tone. Behind it stands how loud each tone is at the moment.
//
// It has one point, on the curve at Cutoff. While the cutoff swings by itself, the curve goes along, and the point
// stays where a hand has put Cutoff. A drag to the side changes Cutoff, and one up or down Resonance. The right button
// and the wheel change only Resonance. The arrow keys go by the steps of both sliders. The point moves by as much as
// the hand does, but the first bit in each direction does not count. So a tap moves nothing, and a drag to the side
// leaves the height alone. A click with the right button is for a point that an automation note changes.
class FilterCurve final : public PictureWithPoints {
public:
    FilterCurve();

    void show(const TrackFilter&); // When the point that a hand holds has gone elsewhere, this ends the drag.
    void showInNote(bool);         // It gets the edge of what an automation note changes.
    void showTones(const HeardTones::Levels&); // Behind the curve.
    void showCutoff(std::optional<Cutoff>);    // Of the curve while it swings. Empty while it stands still.
    void forgetInput();

    std::function<void()> onGrab;
    std::function<void(const TrackFilter&)> onMove; // This is the filter with it.
    std::function<void()> onTakeBack;               // Escape. Both values should be as they were at onGrab.
    std::function<void()> onLetGo;                  // All since onGrab is one step to undo.
    std::function<void()> onRightClick;
    std::function<void()> beforeMove; // For a last call of show().

    juce::Point<float> placeOfPoint() const;

    void setSampleRate(double); // Of the sound device, because high tones sound a little different with each.

    void paint(juce::Graphics&) override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

    void mouseMove(const juce::MouseEvent&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    struct Held {
        int finger;
        bool isForResonance; // With the right button.
        TrackFilter before;
        bool isMoving = false;
    };

    TonePlot plot() const { return TonePlot{getLocalBounds()}; }
    bool isAtPoint(juce::Point<float>) const;
    bool isHeldBy(const juce::MouseEvent&) const;
    TrackFilter movedBy(juce::Point<float> distance) const;
    void stepBy(juce::Point<int> way) override;
    void change(const TrackFilter&);
    void takeBack();
    void nameIt();

    juce::Path curveIn(const TonePlot&) const;

    TrackFilter shown;
    std::optional<Cutoff> swinging;
    bool isInNote = false;
    double sampleRate = 48000;
    HeardTones::Levels tones = HeardTones{}.levels();

    std::optional<Held> held;
    EscapeWhileHeld escape{*this, [this] { takeBack(); }};
    WheelNotches notches;
    // Where the wheel began. It stays while the pointer stays near, because the wheel moves the point away.
    std::optional<juce::Point<float>> pointerOfWheel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(FilterCurve)
};

} // namespace iconsequence::mixer
