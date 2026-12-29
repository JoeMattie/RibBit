#pragma once

#include "EffectSettings.h"
#include "ListOfKinds.h"
#include "PlaceOfEffect.h"

namespace iconsequence::mixer {

// The places for effects at the top of a strip: of four tracks together, or of Master. All that the strip stands for
// goes through them, from the top one down. An empty place has a plus, which opens the list of effects. Any other says
// what stands there. Both lead to the place on the shelf.
class PlacesOfChain final : public juce::Component {
public:
    explicit PlacesOfChain(Rack);

    void show(std::span<const Effect>);
    bool hasFocusAt(int place) const; // They count as in PlaceOfEffect.h, here and below.
    void closeList();                 // That a plus has opened.

    std::function<void(int place)> onShowEffect = [](int) {};
    std::function<void(int place, const Effect&)> onPutIn;
    std::function<void()> beforePutIn; // For a last call of show().

    void resized() override;

private:
    class PlaceButton final : public juce::Button {
    public:
        explicit PlaceButton(int placeToShow);
        void show(const Effect&);
        bool isEmpty() const { return kind == nullptr; }
        void paintButton(juce::Graphics&, bool isHovered, bool isPressed) override;

    private:
        void describe(const Effect&);

        const int place;
        const EffectKind* kind = nullptr;
        bool isOn = false;
    };

    void press(PlaceButton&, int place);

    juce::OwnedArray<PlaceButton> buttons;
    ListOfKinds list;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PlacesOfChain)
};

} // namespace iconsequence::mixer
