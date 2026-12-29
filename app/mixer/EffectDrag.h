#pragma once

#include "../controls/EscapeWhileHeld.h"
#include "PlaceOfEffect.h"

#include <array>
#include <optional>

namespace iconsequence::mixer {

inline constexpr float alphaOfOldPlace = 0.35f; // While its effect is on the way.

// An effect on its way to another place, and what each place shows meanwhile.
struct DraggedEffect {
    int from = 0;
    juce::String name;                             // As short as beside the sends.
    std::array<bool, allEffectPlaceCount> takes{}; // Never the place that it comes from.
    std::optional<int> below;                      // The place at the pointer, also one that does not take it.

    enum class Role { none, old, canTake, below };
    Role roleOf(int place) const;
};

// Carries an effect from its place to another one, with the mouse or a finger. A small picture of it hangs at the
// pointer. Escape ends it, and so does a release beside all places. A press that does not move stays a click.
class EffectDrag final : private juce::MouseListener {
public:
    struct Places {
        std::function<std::optional<int>(juce::Point<int>)> placeAt; // In the part that has them.
        std::function<std::optional<DraggedEffect>(int from)> pickUp; // Nothing from an empty place.
        std::function<juce::Image(int from)> pictureOf;               // Twice as large as it hangs there.
    };
    EffectDrag(juce::Component& partWithPlaces, Places);
    ~EffectDrag() override;

    std::function<void(const DraggedEffect*)> onMove; // Null when it is over.
    std::function<void(int from, int to)> onDrop;     // On any place but its own.

    const std::optional<DraggedEffect>& dragged() const { return effect; }
    void stop(); // What the hand still does after this counts for nothing.

private:
    class Picture;

    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void begin(int place);
    void follow(const juce::MouseEvent&);
    void endPress();

    juce::Component& part;
    const Places places;
    EscapeWhileHeld escape;
    std::optional<juce::MouseInputSource> holder; // The mouse or the finger that is down.
    std::optional<int> pressed;
    std::optional<DraggedEffect> effect;
    std::unique_ptr<Picture> picture;
    bool hasDragged = false; // Up to the release, also after Escape.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EffectDrag)
};

} // namespace iconsequence::mixer
