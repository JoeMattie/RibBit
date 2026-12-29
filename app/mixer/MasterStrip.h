#pragma once

#include "EffectSettings.h"
#include "ListOfKinds.h"
#include "PlaceOfEffect.h"
#include "VolumeControl.h"

namespace iconsequence::mixer {

// The strip of Master: the places for its own effects, and under them its volume. The whole song goes through them,
// from the top one down. An empty place has a plus, which opens the list of effects. Any other says what stands there,
// and leads to its pedal on the shelf.
class MasterStrip final : public VolumeControl {
public:
    MasterStrip();

    void showEffects(const ChainPlaces&);
    // Not while a picture stands there. The name of the strip is right above the fader then.
    void showPlaces(bool);
    bool showsPlaces() const { return places.getFirst()->isVisible(); }
    void focusPlace(int place); // They count as in PlaceOfEffect.h, here and below.
    bool hasFocusAt(int place) const;
    void forgetInput(); // The list that a plus has opened as well.

    std::function<void(int place)> onShowEffect = [](int) {};
    std::function<void(int place, const Effect&)> onPutIn;
    std::function<void()> beforePutIn; // For a last call of showEffects().

    void resized() override;

private:
    class PlaceButton final : public juce::Button {
    public:
        explicit PlaceButton(int place);
        void show(const Effect&);
        bool isEmpty() const { return kind == nullptr; }
        void paintButton(juce::Graphics&, bool isHovered, bool isPressed) override;

    private:
        void describe();

        const EffectKind* kind = nullptr;
        bool isOn = false;
    };

    void press(PlaceButton&, int place);

    juce::OwnedArray<PlaceButton> places;
    ListOfKinds list;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MasterStrip)
};

} // namespace iconsequence::mixer
