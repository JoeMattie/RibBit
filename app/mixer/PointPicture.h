#pragma once

#include "../controls/EscapeWhileHeld.h"
#include "../controls/RightClick.h"
#include "../controls/WheelNotches.h"
#include "LargeView.h"
#include "PointInPlot.h"

namespace iconsequence::mixer {

inline juce::String percentText(int amount)
{
    return juce::String(amount) + "%";
}

// A picture of an effect with points that a hand can move. A point moves by as much as the hand does, but the first bit
// in each direction does not count. So a tap moves nothing, and a drag to the side leaves the height alone. The arrow
// keys move the point that was pressed last. A click with the right button is for one that an automation note changes.
//
// `KindOfEffect` is one such as Delay, and `points` are all that the picture has.
template <typename KindOfEffect, typename NameOfPoint, NameOfPoint... points>
class PointPicture : public PictureWithPoints {
public:
    using Kind = KindOfEffect;
    using Point = NameOfPoint;
    static constexpr std::array allPoints{points...};

    std::function<void(Point)> onGrab;
    std::function<void(Point, const Kind&)> onMove; // This is the effect with it.
    std::function<void()> onTakeBack;               // Escape. All should be as it was at onGrab.
    std::function<void()> onLetGo;                  // All since onGrab is one step to undo.
    std::function<void(Point)> onRightClick;
    std::function<void()> beforeMove; // For a last call of show().

    virtual juce::Point<float> placeOf(Point) const = 0;
    virtual LargeView::Settings settingsOf(Point) const = 0; // What it stands for.
    virtual bool isThere(Point) const { return true; }       // Or else nobody sees it, and no hand can take it.

    // When the point that a hand holds has gone elsewhere, this ends the drag.
    void show(const Kind& now)
    {
        const auto before = std::exchange(shown, now);
        if (before == now)
            return;
        const auto hasMoved = [&](Point point) { return withPointOf(point, before, now) != before; };
        if (held && hasMoved(held->point))
            forgetInput(); // Or the hand would write over what came from elsewhere.
        if (turned && hasMoved(turned->point))
            turned.reset();
        nameIt();
        repaint();
    }

    // Points for which this is true get the edge of what an automation note changes.
    void showInNote(const std::function<bool(Point)>& isIt)
    {
        std::array<bool, allPoints.size()> now{};
        std::ranges::transform(allPoints, now.begin(), isIt);
        if (std::exchange(inNote, now) == now)
            return;
        setTooltip({}); // The next movement over a point gives it again.
        nameIt();
        repaint();
    }

    void forgetInput()
    {
        if (!std::exchange(held, std::nullopt))
            return;
        escape.released();
        repaint();
        onLetGo();
    }

    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
    {
        return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::image);
    }

    void mouseMove(const juce::MouseEvent& event) override
    {
        if (turned && turned->pointer.getDistanceFrom(event.position) >= point::slip)
            turned.reset(); // A turn of the wheel alone moves a mouse by a pixel or so.
        const auto there = pointAt(event.position);
        if (!there) {
            setMouseCursor(juce::MouseCursor::NormalCursor);
            return setTooltip({});
        }
        const auto hint = hintOf(*there);
        setMouseCursor(hint.cursor);
        setTooltip(hint.words + (isInNote(*there) ? howToTakeOutOfNote : ""));
    }

    void mouseDown(const juce::MouseEvent& event) override
    {
        if (held)
            return; // By another finger.
        const auto there = pointToMove(event.position);
        if (!there)
            return;
        // On a Mac, a click with Ctrl counts as one with the right button.
        held.emplace(Held{event.source.getIndex(), event.mods.isPopupMenu(), *there, shown});
        chosen = *there;
        turned.reset();
        escape.pressed();
        onGrab(*there);
        repaint(); // The words say more now.
    }

    void mouseDrag(const juce::MouseEvent& event) override
    {
        if (isHeldBy(event))
            beforeMove();
        if (!isHeldBy(event)) // Also after beforeMove().
            return;
        const auto moved = event.position - event.mouseDownPosition;
        held->isMoving = held->isMoving || moved.getDistanceFromOrigin() >= point::slip;
        const juce::Point counts{point::withoutSlip(moved.x), point::withoutSlip(moved.y)};
        if (!held->isRightButton)
            change(held->point, movedBy(held->point, held->before, counts)); // From where it began, so nothing adds up.
    }

    // The last movement can arrive with the release alone.
    void mouseUp(const juce::MouseEvent& event) override
    {
        mouseDrag(event);
        if (!isHeldBy(event))
            return;
        const auto released = *held;
        forgetInput();
        if (released.isRightButton && !released.isMoving)
            onRightClick(released.point);
    }

    // JUCE calls this after the second release.
    void mouseDoubleClick(const juce::MouseEvent& event) override
    {
        if (held || event.mods.isPopupMenu())
            return;
        const auto there = pointToMove(event.position);
        if (!there)
            return;
        onGrab(*there); // The wheel after this is another step to undo.
        change(*there, withPointOf(*there, shown, usual()));
        onLetGo();
    }

    void mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel) override
    {
        if (held || event.mods.isAnyMouseButtonDown() || wheel.isInertial)
            return;
        const auto there = pointToMove(event.position);
        if (getParentComponent() == nullptr) // The effect is gone.
            return;
        if (!turned && there)
            turned = Turned{event.position, *there};
        if (!turned)
            return Component::mouseWheelMove(event, wheel);
        const int count = notches.add(movementOverValue(wheel, event.mods), wheel.isSmooth);
        if (count == 0)
            return;
        const auto point = turned->point;
        changeByStep(point, turnedBy(point, count));
    }

protected:
    struct Hint {
        juce::MouseCursor::StandardCursorType cursor;
        juce::String words;
    };

    PointPicture() { setOpaque(true); }

    virtual juce::String describe() const = 0; // For people who do not see it.
    virtual Hint hintOf(Point) const = 0;
    virtual Kind movedBy(Point, const Kind& before, juce::Point<float> distance) const = 0;
    virtual Kind turnedBy(Point, int notches) const = 0;
    virtual Kind steppedBy(Point, juce::Point<int> way) const = 0; // By the arrow keys. One to the right or up is 1.
    virtual Kind usual() const { return {}; } // What a double-click brings back.
    // The first of the two effects, only that what the point stands for is as in the other.
    virtual Kind withPointOf(Point, Kind, const Kind& other) const = 0;

    const Kind& effect() const { return shown; }
    std::optional<Point> pointInHand() const { return held ? std::optional{held->point} : std::nullopt; }

    void nameIt()
    {
        const bool isAnyInNote = std::ranges::find(inNote, true) != inNote.end();
        setDescription(describe() + (isAnyInNote ? ", changed by the note" : ""));
    }

    void paintPoint(juce::Graphics& g, Point point, float radius, const juce::String& letter = {}) const
    {
        if (!isThere(point))
            return;
        point::drawEmpty(g, placeOf(point), radius, letter);
        if (point == chosenNow() && hasKeyboardFocus(false))
            point::drawRing(g, placeOf(point), true);
        if (isInNote(point))
            point::drawInNote(g, placeOf(point));
    }

private:
    struct Held {
        int finger;
        bool isRightButton;
        Point point;
        Kind before;
        bool isMoving = false;
    };
    // Where the wheel began. It stays while the pointer stays near, because the wheel moves the point away.
    struct Turned {
        juce::Point<float> pointer;
        Point point;
    };

    bool isHeldBy(const juce::MouseEvent& event) const { return held && held->finger == event.source.getIndex(); }
    bool isInNote(Point point) const { return inNote[static_cast<size_t>(point)]; }
    Point chosenNow() const { return isThere(chosen) ? chosen : allPoints.front(); }

    std::optional<Point> pointAt(juce::Point<float> place) const
    {
        std::optional<Point> nearest;
        float least = point::reach;
        for (const auto each : allPoints)
            if (const auto distance = place.getDistanceFrom(placeOf(each)); isThere(each) && distance < least) {
                nearest = each;
                least = distance;
            }
        return nearest;
    }

    // After a last look at whether the effect is still there.
    std::optional<Point> pointToMove(juce::Point<float> place)
    {
        beforeMove();
        return getParentComponent() == nullptr ? std::nullopt : pointAt(place);
    }

    void stepBy(juce::Point<int> way) final
    {
        if (held)
            return; // By a hand, which goes on from where it began.
        beforeMove();
        if (getParentComponent() == nullptr) // The effect is gone.
            return;
        changeByStep(chosenNow(), steppedBy(chosenNow(), way));
    }

    void changeByStep(Point point, const Kind& now)
    {
        if (std::exchange(lastStepped, point) != point) {
            onGrab(point); // Held for no time at all, it ends the step to undo before this one.
            onLetGo();
        }
        change(point, now);
    }

    void change(Point point, const Kind& now)
    {
        if (std::exchange(shown, now) == now)
            return;
        nameIt();
        repaint();
        onMove(point, now);
    }

    void takeBack()
    {
        if (held)
            beforeMove();
        if (!held) // Also after beforeMove().
            return;
        onTakeBack();
        forgetInput();
    }

    Kind shown;
    std::array<bool, allPoints.size()> inNote{};

    Point chosen = allPoints.front(); // For the arrow keys.
    std::optional<Held> held;
    EscapeWhileHeld escape{*this, [this] { takeBack(); }};
    WheelNotches notches;
    std::optional<Turned> turned;
    std::optional<Point> lastStepped; // By the wheel or a key. Each point is a step to undo of its own.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PointPicture)
};

} // namespace iconsequence::mixer
