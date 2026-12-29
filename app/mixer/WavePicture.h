#pragma once

#include "PointPicture.h"
#include "WavePlot.h"

namespace iconsequence::mixer {

enum class WavePoint { begin, end };

// A reverb as water, and the sound that runs into it. First the sound goes through the Gap, as a grey shape. Where the
// reverb begins, it turns into waves that roll on and get flatter. Each wave is one sound of the song, and stands where
// one hears it now. Low tones are deep water, and high tones are foam, which ends first.
//
// It has two points. One stands where the reverb begins, and as tall as Volume. The other one stands where it ends.
class WavePicture final : public PointPicture<Reverb, WavePoint, WavePoint::begin, WavePoint::end> {
public:
    static constexpr auto unitOfHistory = SentHistory::Unit::second;

    explicit WavePicture(const SentHistory&); // It has to outlive the picture.

    void followSound(bool hasMoved, double secondsOfStep); // For each picture, when the history is up to date.

    juce::Point<float> placeOf(Point) const override;
    LargeView::Settings settingsOf(Point) const override;

    void paint(juce::Graphics&) override;

private:
    WavePlot plot() const { return WavePlot{getLocalBounds()}; }
    float secondsOfGap(const Reverb&) const;

    juce::String describe() const override;
    Hint hintOf(Point) const override;
    Reverb movedBy(Point, const Reverb& before, juce::Point<float> distance) const override;
    Reverb turnedBy(Point, int notches) const override;
    Reverb steppedBy(Point, juce::Point<int> way) const override;
    Reverb usual() const override;
    Reverb withPointOf(Point, Reverb, const Reverb& other) const override;

    void paintSound(juce::Graphics&, const WavePlot&);
    void paintStill(juce::Graphics&, const WavePlot&);
    void paintWords(juce::Graphics&, const WavePlot&);
    point::WordsBeside wordsOf(const WavePlot&, bool saysVolume) const;

    const SentHistory& history;
    double secondsOfStep = 0.125;
    float calm = 1; // While no sound comes, the water is brighter. It goes from 0 to 1 bit by bit.

    // The water without waves, as an image, because it seldom changes.
    struct Still {
        struct Source {
            Reverb reverb;
            float gap = 0, calm = 0;
            juce::Rectangle<float> area;
            float scale = 0;

            bool operator==(const Source&) const = default;
        };
        Source source;
        juce::Image image;
    };
    Still still;

    struct Words {
        struct Source {
            Reverb reverb;
            float gap = 0;
            bool saysVolume = false;
            juce::Rectangle<int> bounds;

            bool operator==(const Source&) const = default;
        };
        Source source;
        point::WordsBeside words{{}};
    };
    Words kept;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(WavePicture)
};

} // namespace iconsequence::mixer
