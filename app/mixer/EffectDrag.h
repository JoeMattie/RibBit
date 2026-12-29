#pragma once

#include "../controls/EscapeWhileHeld.h"
#include "PlaceOfEffect.h"

#include <array>
#include <optional>
#include <vector>

namespace iconsequence::mixer {

inline constexpr float alphaOfOldPlace = 0.35f; // While its effect is on the way.

// An effect on its way to another place, and what each place shows meanwhile.
struct DraggedEffect {
    int from = 0;
    juce::String name;                             // As short as beside the sends.
    juce::String bothNames;                        // As bothNamesOf() has them.
    std::array<bool, allEffectPlaceCount> takes{}; // Never the place that it comes from.
    std::optional<int> below;                      // The place at the pointer, also one that does not take it.

    enum class Role { none, old, canTake, below };
    Role roleOf(int place) const;
    // For the shelf: both names, on two lines where one is too narrow, or only the short one in a narrow empty place.
    juce::String namesInRoom(int width) const;
};

// Carries an effect from its place to another one, with the mouse or a finger. A small picture of it hangs at the
// pointer. Escape ends it, and so does a release beside all places. A press that does not move stays a click.
class EffectDrag final : private juce::MouseListener {
public:
    struct Grip {
        int place = 0;
        bool needsHold = false; // For a moment, where a swipe slides what is below the finger.
    };
    struct Places {
        std::function<std::optional<Grip>(const juce::MouseEvent& press)> gripOf; // Nothing beside all places.
        std::function<std::optional<int>(juce::Point<float> onScreen)> placeAt;
        std::function<std::optional<DraggedEffect>(int from)> pickUp; // Nothing from an empty place.
        std::function<juce::Image(int from)> pictureOf;               // Twice as large as it hangs there.
    };
    EffectDrag(std::vector<juce::Component*> partsWithPlaces, Places);
    ~EffectDrag() override;

    std::function<void(const DraggedEffect*)> onMove;           // Null when it is over.
    std::function<void(juce::Point<float> onScreen)> onPointer; // After onMove, for each movement of the hand.
    std::function<void(int from, int to)> onDrop;               // On any place but its own.

    const std::optional<DraggedEffect>& dragged() const { return effect; }
    void stop();            // What the hand still does after this counts for nothing.
    void placesHaveMoved(); // Below a hand that rests.

private:
    class Picture;

    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void begin();
    void letGoOfGrip();
    void follow(const juce::MouseEvent&);
    void endPress();

    const std::vector<juce::Component*> parts;
    const Places places;
    EscapeWhileHeld escape;
    std::optional<juce::MouseInputSource> holder; // The mouse or the finger that is down.
    juce::Component::SafePointer<juce::Component> pageOfPress;
    juce::Point<float> hand; // On the screen.
    std::optional<Grip> pressed;
    juce::TimedCallback hold{[this] { begin(); }};
    std::optional<DraggedEffect> effect;
    std::unique_ptr<Picture> picture;
    bool hasDragged = false; // Up to the release, also after Escape.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EffectDrag)
};

} // namespace iconsequence::mixer
