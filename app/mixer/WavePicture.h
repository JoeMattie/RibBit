#pragma once

#include "PointPicture.h"
#include "WavePlot.h"

namespace iconsequence::mixer {

enum class WavePoint { begin, end };

// A reverb as water, and the sound that runs into it. First the sound goes through the Gap, as a grey shape. Where the
// reverb begins, it turns into waves that roll on and get flatter. Each wave is one sound of the song, and stands where
// one hears it now. Low tones are deep water, and high tones are foam, which ends first.
//
// While the reverb holds its sound with Freeze, its waves roll on as tall as they were in that moment, again and again,
// and no new sound becomes one. After that, they get flatter together.
//
// It has two points. One stands where the reverb begins, and as tall as Volume. The other one stands where it ends.
class WavePicture final : public PointPicture<Reverb, WavePoint, WavePoint::begin, WavePoint::end> {
public:
    static constexpr auto unitOfHistory = SentHistory::Unit::second;

    explicit WavePicture(const SentHistory&); // It has to outlive the picture.

    void clearWaves()
    {
        held.reset();
        calm = 1;
    }
    void followSound(bool hasMoved, double secondsOfStep); // For each picture, when the history is up to date.
    std::function<SentHistory::Clock::time_point()> clock = [] { return SentHistory::Clock::now(); };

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

    void followFreeze();
    void paintSound(juce::Graphics&, const WavePlot&);
    void paintWaves(juce::Graphics&, const WavePlot&) const;
    void paintHeldWaves(juce::Graphics&, const WavePlot&) const;
    void paintStill(juce::Graphics&, const WavePlot&);
    void paintWords(juce::Graphics&, const WavePlot&);
    point::WordsBeside wordsOf(const WavePlot&, bool saysVolume) const;

    const SentHistory& history;
    double secondsOfStep = 0.125;
    float calm = 1; // While no sound comes, the water is brighter. It goes from 0 to 1 bit by bit.

    // The sound that Freeze holds, or that rings out after it.
    struct Held {
        SentHistory history; // As it was when Freeze began.
        Reverb reverb;       // The same.
        SentHistory::Clock::time_point began;
        std::optional<SentHistory::Clock::time_point> letGo = {};
        float rolled = 0, ringing = 0; // For so many seconds, since each of the two.
    };
    std::optional<Held> held;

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
