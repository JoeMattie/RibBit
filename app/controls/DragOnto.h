#pragma once

#include "EscapeWhileHeld.h"

namespace iconsequence {

// For what hangs on the pointer. Everything in there has the same scale as the part.
juce::Component& pageAround(juce::Component& part);

// The part of DragOnto that knows only the mouse.
class MouseCarry : private juce::MouseListener, private juce::Timer {
public:
    std::function<void()> changed; // Another target is under the pointer, or the press has ended.

    // From the first move to the release, also after Escape. The release does nothing else then.
    bool takesRelease() const { return hasCarried; }
    void stop();
    bool alsoDropOnSource = false; // targetAt still receives points relative to the target view.

    // JUCE sends a release, too, when Windows takes the mouse away. Tests have no real mouse to ask.
    static bool (*isMouseLost)();

protected:
    MouseCarry(juce::Viewport& from, juce::Viewport& onto);
    ~MouseCarry() override;

    bool isCarrying() const { return title != nullptr; }

private:
    class Title;

    virtual std::optional<juce::String> take(const juce::MouseEvent& press) = 0; // Its title, if it can be carried.
    virtual void forget() = 0;
    // A place in the view with the targets, or none. Says whether that is another target than before.
    virtual bool pointAt(std::optional<juce::Point<int>>) = 0;
    virtual std::optional<juce::Rectangle<int>> areaAt(juce::Point<int>) const = 0; // As in Entries.
    // What the release does, or nothing when it does nothing. It is called when all else is over.
    virtual std::function<void()> whatToDrop() = 0;

    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void timerCallback() override;

    void begin();
    void follow();
    bool isInView() const;
    int mostToScroll(const juce::Viewport&, juce::Point<int>, int edge) const;
    void endPress();

    juce::Viewport& source;
    juce::Viewport& targets;
    EscapeWhileHeld escape;
    std::optional<juce::String> words;            // Of what is pressed. It is carried as soon as there is a title.
    std::optional<juce::MouseInputSource> holder; // The mouse or the pen that is down on the view.
    juce::Component::SafePointer<juce::Component> pressed;
    juce::Point<int> pointer; // In the view with the targets.
    juce::Point<int> scrolledTo;
    std::unique_ptr<Title> title;
    bool hasCarried = false;
    int stepsNearEdge = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MouseCarry)
};

// Carries an entry onto a target with the mouse, in the same view or from one to another. Its title hangs on the
// pointer, and near the upper or lower edge the view with the targets scrolls. Escape ends it. How the entries are
// drawn is not known here, so a list and icons can both use it.
//
// What somebody aims at does not scroll away under the pointer. When it is cut off, the view scrolls until all of it is
// there. Beyond the edge it scrolls on.
//
// A finger scrolls the view, so it never carries anything. While one pointer holds an entry, no other one changes that.
template <typename What, typename Where>
class DragOnto final : public MouseCarry {
public:
    struct Entry {
        What what;
        juce::String title;
    };
    struct Entries {
        std::function<std::optional<Entry>(const juce::MouseEvent& press)> entryOn;
        std::function<std::optional<Where>(juce::Point<int> placeInView)> targetAt;
        // The area in the view of the target there, or of one like it that takes nothing now.
        std::function<std::optional<juce::Rectangle<int>>(juce::Point<int> placeInView)> areaAt;
    };

    DragOnto(juce::Viewport& from, juce::Viewport& onto, Entries what)
        : MouseCarry(from, onto), entries(std::move(what))
    {
    }

    std::function<void(const What&, const Where&)> dropped;

    const What* carried() const { return isCarrying() ? &entry->what : nullptr; }
    const std::optional<Where>& target() const { return under; }

private:
    std::optional<juce::String> take(const juce::MouseEvent& press) override
    {
        entry = entries.entryOn(press);
        return entry ? std::optional{entry->title} : std::nullopt;
    }
    void forget() override { entry.reset(); }
    bool pointAt(std::optional<juce::Point<int>> place) override
    {
        auto now = place ? entries.targetAt(*place) : std::nullopt;
        return std::exchange(under, now) != now;
    }
    std::optional<juce::Rectangle<int>> areaAt(juce::Point<int> place) const override { return entries.areaAt(place); }
    std::function<void()> whatToDrop() override
    {
        if (!entry || !under)
            return {};
        return [this, what = entry->what, where = *under] { dropped(what, where); };
    }

    const Entries entries;
    std::optional<Entry> entry;
    std::optional<Where> under;
};

} // namespace iconsequence
