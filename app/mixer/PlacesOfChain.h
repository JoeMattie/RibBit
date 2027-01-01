#pragma once

#include "../controls/MousePress.h"
#include "EffectDrag.h"
#include "EffectSettings.h"
#include "GlassSign.h"
#include "ListOfKinds.h"
#include "PlaceOfEffect.h"

namespace iconsequence::mixer {

// The places for effects of one rack, at the top of its column in the mixer. An empty place has a plus, which opens the
// list of effects. Any other is a sign that says what stands there, lit while the effect is on. Both lead to the place
// on the shelf. FX 1 to 8 also have their number, because the sends beside them belong to it.
class PlacesOfChain final : public juce::Component {
public:
    explicit PlacesOfChain(Rack);

    void show(std::span<const Effect>);
    bool hasFocusAt(int place) const; // They count as in PlaceOfEffect.h, here and below.
    void closeList();                 // That a plus has opened.
    // Without a place, all of them. The only one stands in the lowest row, and one of another rack hides them all.
    void showOnly(std::optional<int> place);
    std::optional<int> placeAt(juce::Point<int>) const; // Empty beside them, and for all while they are hidden.
    void showDrag(const DraggedEffect*);                // Null when it is over.
    // What the lit signs throw on all around them, also beside the rack. So this is for what holds the rack.
    void paintLight(juce::Graphics&);
    std::function<void()> onNewLight = [] {};
    // The clock for how long a sign stays lit. Tests replace it, as ReachOfDrag::millisecondsNow.
    static inline double (*millisecondsNow)() = juce::Time::getMillisecondCounterHiRes;

    std::function<void(int place)> onShowEffect = [](int) {};
    std::function<void(int place)> onTogglePower = [](int) {};
    std::function<void(int place, const Effect&)> onPutIn;
    std::function<void()> beforePutIn; // For a last call of show().

    void resized() override;

private:
    class PlaceButton final : public juce::Button, private juce::Timer {
    public:
        PlaceButton(int placeToShow, GlassSign&);
        bool show(const Effect&); // Whether it looks different now, here and below.
        bool showDrag(const DraggedEffect*);
        bool isEmpty() const { return kind == nullptr; }
        bool isLit() const { return isSign() && lit; }
        void paintButton(juce::Graphics&, bool isHovered, bool isPressed) override;
        std::function<void()> lightChanged = [] {};
        std::function<void()> togglePower;

        const int place;

    private:
        void mouseUp(const juce::MouseEvent&) override;
        std::optional<PressTime> firstClick;
        void describe(const Effect&);
        void timerCallback() override;
        // Not while it says what a drag would put here.
        bool isSign() const { return !isEmpty() && role != DraggedEffect::Role::below; }
        void paintSign(juce::Graphics&, bool isHovered, bool isPressed);

        GlassSign& glass;
        const EffectKind* kind = nullptr;
        bool isOn = false; // What the effect is, for the title and the tooltip.
        bool lit = false;  // What the glass shows, held lit for a moment after it goes dark.
        double lastLitAt = 0;
        static constexpr double litForMilliseconds = 334;
        DraggedEffect::Role role = DraggedEffect::Role::none;
        juce::String nameOfDragged;
    };

    void press(PlaceButton&, int place);

    GlassSign glass; // All places of a rack have one size.
    juce::OwnedArray<PlaceButton> buttons;
    std::optional<int> onlyPlace;
    ListOfKinds list;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PlacesOfChain)
};

} // namespace iconsequence::mixer
