#pragma once

#include "../controls/EscapeWhileHeld.h"
#include "../controls/WheelNotches.h"
#include "PointInPlot.h"
#include "PointsOfEffect.h"
#include "core/model/Eq.h"

namespace iconsequence::mixer {

// A picture of an EQ with a point for each band, and all that a hand does with them. How it looks is up to the large
// view and to the small screen of the pedal.
//
// A point can be dragged for Frequency and Gain. A pass has no gain, so its Q changes instead. The right button and the
// wheel change the Q of every band. A point moves by as much as the hand does, but the first bit in each direction does
// not count. So a tap moves nothing, and a drag to the side leaves the height alone. The arrow keys move the chosen one
// by the steps of its sliders. A click with the right button is for a point whose band an automation note changes.
class EqPoints : public PictureWithPoints {
public:
    using Bands = std::array<bool, Eq::bandCount>;

    void show(const Eq&); // When the band of the point that a hand holds has become another one, this ends the drag.
    void showInNote(const Bands&); // These points get the edge of what an automation note changes.
    void choose(int band);
    void forgetInput();

    std::function<void(int band)> onTouch; // A hand took hold of the point of this band, or turned the wheel over it.
    std::function<void(int band)> onGrab;
    std::function<void(int band, const Eq&)> onMove; // This is the EQ with it.
    std::function<void()> onTakeBack;                // Escape. The band should be as it was at onGrab.
    std::function<void()> onLetGo;                   // All since onGrab is one step to undo.
    std::function<void(int band)> onRightClick;
    std::function<void()> beforeMove; // For a last call of show().

    // Where the wheel can also slide what the picture stands on: whether nothing is left to do for the point below it.
    std::function<bool(const juce::MouseEvent&, const juce::MouseWheelDetails&)> isWheelTaken =
        [](const auto&, const auto&) { return false; };

    void mouseMove(const juce::MouseEvent&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

protected:
    static juce::String titleOf(int band); // Such as "Band 1", for the first one.

    const Eq& eq() const { return shown; }
    int chosenBand() const { return chosen; }
    bool isInNote(int band) const { return inNote[static_cast<size_t>(band)]; }
    bool isOff(int band) const { return shown.bands[static_cast<size_t>(band)].type == EqBand::Type::off; }
    juce::Point<float> pointOf(int band) const; // It can lie outside.

private:
    struct Held {
        int band;
        int finger;
        bool isForWidth;
        EqBand before;
        bool isMoving = false;
    };

    virtual TonePlot plot() const = 0;
    virtual juce::Point<float> visiblePointOf(int band) const = 0; // Where a hand can take it.
    virtual float reach() const = 0;                               // Around that.
    virtual juce::String hintBesidePoints() const { return {}; }
    virtual void settingsHaveChanged() { repaint(); } // Or which of them are in the note.

    bool isHeldBy(const juce::MouseEvent&) const;
    std::optional<int> bandAt(juce::Point<float>) const;
    void forgetWheelAwayFrom(juce::Point<float> pointer);
    EqBand movedBy(EqBand, juce::Point<float> distance) const;
    void stepBy(juce::Point<int> way) override;
    void changeByStep(int band, const EqBand&);
    void change(int band, const EqBand&);
    void takeBack();

    Eq shown;
    Bands inNote{};
    int chosen = 0;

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
};

// Tells the mixer what a hand does with these points.
void connect(EqPoints&, PointsOfEffect&);

// The bands of which the note changes anything.
EqPoints::Bands bandsInNote(const PointsOfEffect&);

} // namespace iconsequence::mixer
