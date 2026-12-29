#pragma once

#include "../controls/EscapeWhileHeld.h"
#include "../controls/RightClick.h"
#include "../controls/WheelNotches.h"
#include "PointInPlot.h"
#include "core/model/Eq.h"

namespace iconsequence::mixer {

// How much louder or quieter an EQ makes each tone. The low ones are at the left. Each band has a point with its
// number, and the chosen one shows what it does alone. Behind them stands how loud each tone is at the moment.
//
// A point can be dragged for Frequency and Gain. A pass has no gain, so its Q changes instead. The right button and the
// wheel change the Q of every band. A point moves by as much as the hand does, but the first bit in each direction does
// not count. So a tap moves nothing, and a drag to the side leaves the height alone. The arrow keys move the chosen one
// by the steps of its sliders. A click with the right button is for a point whose band an automation note changes.
class EqCurve final : public PictureWithPoints {
public:
    using Bands = std::array<bool, Eq::bandCount>;

    EqCurve();

    void show(const Eq&); // When the band of the point that a hand holds has become another one, this ends the drag.
    void showInNote(const Bands&);             // These points get the edge of what an automation note changes.
    void showTones(const HeardTones::Levels&); // Behind the curve.
    void choose(int band);
    void forgetInput();

    std::function<void(int band)> onTouch; // A hand took hold of the point of this band, or turned the wheel over it.
    std::function<void(int band)> onGrab;
    std::function<void(int band, const Eq&)> onMove; // This is the EQ with it.
    std::function<void()> onTakeBack;                // Escape. The band should be as it was at onGrab.
    std::function<void()> onLetGo;                   // All since onGrab is one step to undo.
    std::function<void(int band)> onRightClick;
    std::function<void()> beforeMove; // For a last call of show().

    // Where a tone that gets louder by so much lies in the picture.
    juce::Point<float> placeOf(double hertz, double decibels) const { return plot().placeOf(hertz, decibels); }

    void setSampleRate(double); // Of the sound device, because very high bands sound a little different with each.

    void paint(juce::Graphics&) override;
    void resized() override { workOut(); }
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

    void mouseMove(const juce::MouseEvent&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    using Gains = std::array<float, Eq::bandCount>; // In decibels, of each band.

    struct Held {
        int band;
        int finger;
        bool isForWidth;
        EqBand before;
        bool isMoving = false;
    };

    TonePlot plot() const { return TonePlot{getLocalBounds()}; }
    juce::Point<float> pointOf(int band) const;
    juce::Point<float> visiblePointOf(int band) const;
    void workOut();

    bool isHeldBy(const juce::MouseEvent&) const;
    std::optional<int> bandAt(juce::Point<float>) const;
    EqBand movedBy(EqBand, juce::Point<float> distance) const;
    void stepBy(juce::Point<int> way) override;
    void changeByStep(int band, const EqBand&);
    void change(int band, const EqBand&);
    void takeBack();

    void paintCurves(juce::Graphics&) const;
    void paintPoint(juce::Graphics&, int band) const;

    Eq shown;
    Bands inNote{};
    int chosen = 0;
    double sampleRate = 48000;
    std::vector<Gains> columns; // From the left to the right end of the plot.
    HeardTones::Levels tones = HeardTones{}.levels();

    std::optional<Held> held;
    EscapeWhileHeld escape{*this, [this] { takeBack(); }};
    WheelNotches notches;
    struct UnderWheel {
        int band;
        juce::Point<float> pointer;
    };
    // It stays while the pointer stays near, because the wheel moves the point of a pass away.
    std::optional<UnderWheel> underWheel;
    std::optional<int> lastStepped; // By the wheel or a key. Each point is a step to undo of its own.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EqCurve)
};

// The number of a band in a circle, the same on the curve and on the settings of the band.
void drawBandNumber(juce::Graphics&, int band, juce::Point<float> middle, bool isChosen);

} // namespace iconsequence::mixer
