#pragma once

#include "../controls/EscapeWhileHeld.h"
#include "../controls/RightClick.h"
#include "../controls/WheelNotches.h"
#include "EchoPlot.h"
#include "LargeView.h"
#include "PointInPlot.h"

namespace iconsequence::mixer {

// The echoes of a delay on a line of steps, and the sound that runs towards them. An echo lights up while one hears it.
//
// It has four points. The first echo of a side stands at its time, and as tall as Volume, which both sides have in
// common. The second one is as tall as Repeats leaves it. A point moves by as much as the hand does, but the first bit
// in each direction does not count. So a tap moves nothing, and a drag to the side leaves Volume alone. The arrow keys
// move the one that was pressed last by one step or 1%. A click with the right button is for a point that an automation
// note changes.
class EchoPicture final : public PictureWithPoints {
public:
    enum class Point { left, right, repeatsOfLeft, repeatsOfRight };
    static constexpr std::array allPoints{Point::left, Point::right, Point::repeatsOfLeft, Point::repeatsOfRight};
    static const LargeView::Settings& settingsOf(Point);

    explicit EchoPicture(const SentHistory&); // It has to outlive the picture.

    void show(const Delay&); // When the point that a hand holds has gone elsewhere, this ends the drag.
    void showInNote(const std::function<bool(Point)>&); // These get the edge of what an automation note changes.
    void soundMoved();                                  // The history has something new.
    void forgetInput();

    std::function<void(Point)> onGrab;
    std::function<void(Point, const Delay&)> onMove; // This is the delay with it.
    std::function<void()> onTakeBack;                // Escape. All should be as it was at onGrab.
    std::function<void()> onLetGo;                   // All since onGrab is one step to undo.
    std::function<void(Point)> onRightClick;
    std::function<void()> beforeMove; // For a last call of show().

    juce::Point<float> placeOf(Point) const;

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
        bool isRightButton;
        Point point;
        Delay before;
        bool isMoving = false;
    };
    // Where the wheel began. It stays while the pointer stays near, because the wheel moves the point away.
    struct Turned {
        juce::Point<float> pointer;
        Point point;
    };

    EchoPlot plot() const { return EchoPlot{getLocalBounds()}; }
    std::optional<Point> pointAt(juce::Point<float>) const;
    std::optional<Point> pointToMove(juce::Point<float>); // After a last look at whether the delay is still there.
    bool isHeldBy(const juce::MouseEvent&) const;
    bool isInNote(Point point) const { return inNote[static_cast<size_t>(point)]; }
    Delay movedBy(juce::Point<float> distance) const;
    void stepBy(juce::Point<int> way) override;
    void change(Point, const Delay&);
    void takeBack();
    void nameIt();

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
        struct Word {
            juce::String text;
            juce::Rectangle<float> area;
            bool isBold;
        };

        Source source;
        std::vector<Echo> echoes;
        std::vector<Word> words;
    };
    void keepUp(const EchoPlot&, float scale);
    std::vector<Kept::Echo> echoesOf(const EchoPlot&, bool isLeft, float scale) const;
    std::vector<Kept::Word> wordsOf(const EchoPlot&, bool isLeft) const;
    void paintEcho(juce::Graphics&, const Kept::Echo&) const;
    void paintPoint(juce::Graphics&, Point) const;

    const SentHistory& history;
    Delay shown;
    Kept kept;
    std::array<bool, allPoints.size()> inNote{};

    Point chosen = Point::left; // For the arrow keys.
    std::optional<Held> held;
    EscapeWhileHeld escape{*this, [this] { takeBack(); }};
    WheelNotches notches;
    std::optional<Turned> turned;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EchoPicture)
};

// The colours of the tube on the pedal. High cut takes high tones away from each echo once more, so each is a little
// darker than the one before it: from bright yellow to a dull brown. The first echo has the number 1.
juce::Colour colourOfEcho(int number, HighCut);

} // namespace iconsequence::mixer
