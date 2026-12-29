#pragma once

#include "EchoPlot.h"
#include "PointPicture.h"

namespace iconsequence::mixer {

enum class EchoPoint { left, right, repeatsOfLeft, repeatsOfRight };

// The echoes of a delay on a line of steps, and the sound that runs towards them. An echo lights up while one hears it.
//
// It has four points. The first echo of a side stands at its time, and as tall as Volume, which both sides have in
// common. The second one is as tall as Repeats leaves it.
//
// With Ping-pong, the first echo on the right comes after the one on the left and is quieter, so its point changes only
// Right. A second echo that comes after all steps of the picture has no point.
class EchoPicture final : public PointPicture<Delay, EchoPoint, EchoPoint::left, EchoPoint::right,
                                              EchoPoint::repeatsOfLeft, EchoPoint::repeatsOfRight> {
public:
    static constexpr auto unitOfHistory = SentHistory::Unit::step;

    explicit EchoPicture(const SentHistory&); // It has to outlive the picture.

    void followSound(bool hasMoved, double secondsOfStep); // For each picture, when the history is up to date.
    // Before that: the share that Duck takes away at this moment, from 0 to 1.
    void showHeldBack(float share, LiveEngine::Clock::time_point now);

    juce::Point<float> placeOf(Point) const override;
    LargeView::Settings settingsOf(Point) const override;
    bool isThere(Point) const override;

    void paint(juce::Graphics&) override;

private:
    EchoPlot plot() const { return EchoPlot{getLocalBounds()}; }
    bool changesVolume(Point) const;

    juce::String describe() const override;
    Hint hintOf(Point) const override;
    Delay movedBy(Point, const Delay& before, juce::Point<float> distance) const override;
    Delay turnedBy(Point, int notches) const override;
    Delay steppedBy(Point, juce::Point<int> way) const override;
    Delay withPointOf(Point, Delay, const Delay& other) const override;

    // What is the same in many pictures. To work it out for each one would cost far more than all the rest.
    struct Kept {
        struct Source {
            Delay delay;
            bool saysVolume = false;
            juce::Rectangle<int> bounds;
            float scale = 0; // Pixels of the screen for each one of the page.

            bool operator==(const Source&) const = default;
        };
        struct Echo {
            bool isLeft;
            float after; // In steps.
            juce::Rectangle<float> bar;
            juce::Colour colour;
            juce::Image inFullLight; // With what shines around it.
        };

        Source source;
        std::vector<Echo> echoes;
        std::vector<point::WordsBeside> words;
    };
    void keepUp(const EchoPlot&, float scale);
    std::vector<Kept::Echo> echoesOf(const EchoPlot&, bool isLeft, float scale) const;
    point::WordsBeside wordsOf(const EchoPlot&, bool isLeft, bool saysVolume) const;
    void paintEcho(juce::Graphics&, const Kept::Echo&) const;
    float lightNow(const Kept::Echo&) const;

    struct Look {
        LiveEngine::Clock::time_point at;
        float heldBack;
    };

    const SentHistory& history;
    std::deque<Look> looks{Look{{}, 0}}; // As long as something of them can still be seen. The newest first.
    double secondsOfStep = 0.125;
    Kept kept;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EchoPicture)
};

// The colours of the tube on the pedal. High cut takes high tones away from each echo once more, so each is a little
// darker than the one before it: from bright yellow to a dull brown. The first echo has the number 1.
juce::Colour colourOfEcho(int number, HighCut);

} // namespace iconsequence::mixer
