#pragma once

#include "../EqPoints.h"
#include "BoardEq.h"

namespace iconsequence::mixer {

// The points of the bands on the small screen of the EQ, for the mouse. They consist of its dots, and lie over the line
// and the sound that the pedal draws there. The sliders beside the screen do the same for a finger, the keyboard and a
// screen reader, so none of these needs the points. A press beside them does nothing.
class PointsOnBoard final : public PointsOfEffect {
public:
    PointsOnBoard();

    EqPoints& picture() override { return points; }
    void showWhatIsInNote() override { points.showInNote(bandsInNote(*this)); }
    void forgetInput() override { points.forgetInput(); }

    void show(const Effect&); // Whatever stands in the place. A drag ends when that is no EQ, or one that is off.
    void chooseBand(int band) { points.choose(band); }

private:
    class Points final : public EqPoints {
    public:
        Points();
        void paint(juce::Graphics&) override;

    private:
        TonePlot plot() const override { return TonePlot::withoutNumbers(dots.area()); }
        juce::Point<float> visiblePointOf(int band) const override;
        float reach() const override { return 10; } // The screen is only 50 high.
        juce::String hintBesidePoints() const override;

        juce::Point<int> dotOf(int band) const; // The one in the middle of its point.
        void paintPoint(juce::Graphics&, int band) const;

        DotsOnBoard dots{1.0f}; // As they were drawn last.
    };
    Points points;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PointsOnBoard)
};

} // namespace iconsequence::mixer
