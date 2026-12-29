#pragma once

#include "../synth/NamesInList.h"
#include "EffectCard.h"
#include "PlaceOfEffect.h"

#include <map>
#include <optional>

namespace iconsequence::mixer {

// Where each place of the rack stands on the shelf, in units from its left end. A place without an effect has no width
// of its own. All of these share the room that is left, but none gets too narrow for its plus, or very wide.
using PlacesOnShelf = std::vector<juce::Range<int>>;
PlacesOnShelf placesOnShelf(const std::vector<std::optional<int>>& widths, int room);

// A preset that an effect had. Each kind of effect numbers its own ones, so an id alone could mean another one.
struct LastPreset {
    size_t kind; // As in Effect.
    SoundId id;
};

// How far the shelf was slid for each song, which of its effects somebody touched last, and which presets it had. It
// outlives the mixer, which is made anew each time that it opens.
struct PlaceOnShelf {
    int position = 0;
    int lastTouched = 0; // As in PlaceOfEffect.h.
    std::array<std::optional<LastPreset>, allEffectPlaceCount> lastPresets{}; // See EffectPresets::inUse().
};
using ShelfPositions = std::map<Identity, PlaceOnShelf>;

// The places of the rack side by side, and after them the effects of Master, behind a line with its name. The empty
// places of Master are in its strip, so nothing stands here for them. When all need more room than there is, they slide
// sideways: with the bar below them, with a drag beside the controls, and with the wheel. The keyboard takes them
// along.
//
// A press on a control is only for that control. Over a slider, the wheel changes its value up and down, and slides the
// shelf sideways. A flick goes on for a while, until a hand or anything else slides the shelf on purpose. A hand that
// still drags it then has to press again.
class EffectShelf final : public juce::Viewport, private juce::FocusChangeListener, private juce::KeyListener {
public:
    EffectShelf();
    ~EffectShelf() override;

    void add(EffectCard&); // For the next place of AllEffects. It has to outlive the shelf.

    // Gives every effect its width. A place where one has come or gone comes into view as a whole. What is left of it
    // stays, because empty places are as narrow as they get whenever the shelf slides.
    //
    // A setting that changed elsewhere, such as by Undo, comes into view as well. Below a hand, nothing slides away.
    enum class ChangedBy { hand, elsewhere };
    std::optional<size_t> show(const AllEffects&, ChangedBy); // Gives the place that changed, if it was only one.

    // For the large view of an effect, which takes the room of the others. The effect stands at the left end, and
    // nothing slides. When all come back, they stand where they were, with this one as a whole in view.
    void showOnly(size_t place, int width);
    void showAll();

    bool canSlide() const { return row.getWidth() > getWidth(); }
    bool isInView(const EffectCard& card) const // Or a part of it.
    {
        return isVisible() && card.isVisible() && getViewArea().intersects(card.getBounds());
    }
    int position() const { return only ? only->position : getViewPositionX(); }
    void slideTo(int position); // Or as far as there is something. It can come before the shelf has a size.
    void glideTo(size_t place); // Takes a moment, so that the eye can follow. It ends with all of it in view.
    std::function<void()> onSlide = [] {};

    // The keyboard has come to an effect or changes it, a control of it was pressed or turned, or something beside its
    // controls was clicked. A drag there is for the shelf and touches none.
    std::function<void(size_t place)> onTouch = [](size_t) {};

    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    // The arrow keys belong to what has the focus, and those that it does not use to the rest of the app.
    bool keyPressed(const juce::KeyPress&) override { return false; }

private:
    // The line between the rack and Master, with the name beside it, from the bottom up.
    class MasterSign final : public juce::Component {
    public:
        MasterSign();
        void paint(juce::Graphics&) override;
        static constexpr int width = 40;
    };

    bool isOnShelf(size_t place) const
    {
        return !isOnMaster(static_cast<int>(place)) || kindOf(shown[place]) != nullptr;
    }
    int placeAll();
    void visibleAreaChanged(const juce::Rectangle<int>&) override;
    void globalFocusChanged(juce::Component*) override;
    bool keyPressed(const juce::KeyPress&, juce::Component* control) override;
    void arrange();
    int positionToShow(size_t place) const;
    std::optional<size_t> placeWith(const juce::Component&) const;
    bool isForControl(const juce::Component& pressed) const;
    void touch(const juce::Component&);
    void slideToEffectWith(const juce::Component& control);
    void glide();
    void stopSliding();
    void stopFlickOfDrag();
    void takeFromHand();
    void letGoOfSliders();
    bool takeWheel(const juce::MouseEvent&, const juce::MouseWheelDetails&, bool isOverSlider);
    std::optional<bool> slidesWith(const juce::MouseEvent&, const juce::MouseWheelDetails&, bool isOverSlider);

    // Movements of the wheel without a pause between them.
    struct WheelTurn {
        std::optional<bool> slides; // Or it changes the slider below it. Nothing until that is clear.
        float sideways = 0, upAndDown = 0;
        juce::Time last;
        bool isInertial = false; // The last one was the rest of a flick.
    };

    juce::Component row;
    std::vector<EffectCard*> cards;
    MasterSign masterSign;
    AllEffects shown{};
    PlacesOnShelf places; // One of Master without an effect has no width.
    struct Only {
        size_t place;
        int width;
        int position; // Of the shelf, for when all come back.
    };
    std::optional<Only> only;
    std::optional<int> positionToCome; // Once the shelf has a size.
    int lastPosition = 0;
    struct Glide {
        int from, to;
        juce::uint32 began;
    } gliding{};
    juce::TimedCallback glideStep{[this] { glide(); }};
    std::optional<WheelTurn> turn;
    bool isFlickOver = false;              // What a trackpad still reports of it does not count.
    SafePointer<juce::Component> pressed;  // The last press was here, and it takes the focus with it.
    SafePointer<juce::Component> followed; // It had the focus when the shelf looked last.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EffectShelf)
};

} // namespace iconsequence::mixer
