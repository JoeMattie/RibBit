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

// What the shelf knows about a rack that is not on it now.
struct RackOnShelf {
    int position = 0;    // How far it was slid.
    int lastTouched = 0; // Which of its effects somebody touched last. From 0 in this rack.
};

// It outlives the mixer, which is made anew each time that it opens.
struct SongOnShelf {
    Rack chosenRack = Rack::tracks;
    enum class View { grid, pedal, sendsOverGrid, sendsOverPedal };
    struct Display {
        Identity effect;
        size_t kind;
        View previous;
    };
    std::vector<Display> displays; // The last pedal is on top.
    View view = View::sendsOverGrid;
    std::map<Rack, RackOnShelf> racks;
    EffectIdentities effects; // Whose the next two are. They go along when an effect moves.
    std::array<std::optional<LastPreset>, allEffectPlaceCount> lastPresets{}; // See EffectPresets::inUse().
    std::array<int, allEffectPlaceCount> chosenBands{};                       // Of an EQ, from 0. The pedal shows it.
};
using ShelfPositions = std::map<Identity, SongOnShelf>;

// The places of one rack side by side. When they need more room than there is, they slide sideways: with the bar below
// them, with a drag beside the pedals, with the wheel, and with the swipe of a finger. The keyboard takes them along.
// The mouse carries a pedal away instead, see EffectDrag, and so does a finger that has held it for a moment.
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
    void show(const AllEffects&, ChangedBy);
    // Which effect is another one than on the shelf, also in a rack that nobody sees. Empty for several at once.
    std::optional<size_t> onlyChange(const AllEffects&) const;
    const AllEffects& effects() const { return shown; } // As the last call of show() or showRack() had them.

    // For another rack, and for another song with its own effects.
    void showRack(Rack, const AllEffects&, int position);
    Rack rack() const { return shownRack; }

    bool canSlide() const { return row.getWidth() > getWidth(); }
    bool isInView(const EffectCard& card) const // Or a part of it.
    {
        return isVisible() && card.isVisible() && getViewArea().intersects(card.getBounds());
    }
    bool isWhole(const EffectCard& card) const
    {
        return isVisible() && card.isVisible() && getViewArea().contains(card.getBounds());
    }
    juce::Image pictureOf(size_t place); // Of a whole pedal, also of one that is not in view or in another rack.
    std::optional<int> placeAt(juce::Point<int>) const; // As in PlaceOfEffect.h. Empty beside all that are in view.
    std::optional<int> pressedBesideControls(const juce::MouseEvent&) const; // The place, with an effect in it.
    std::function<bool(const juce::MouseEvent&)> isFinger = [](const auto& event) { return event.source.isTouch(); };
    int position() const { return getViewPositionX(); }
    void slideTo(int position); // Or as far as there is something. It can come before the shelf has a size.
    void glideTo(size_t place); // Takes a moment, so that the eye can follow. It ends with all of it in view.
    std::function<void()> onSlide = [] {};
    void takeFromHand(); // One that still drags the shelf has to press again.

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
    bool isInRack(size_t place) const { return rackOf(static_cast<int>(place)) == shownRack; }
    size_t firstPlace() const { return static_cast<size_t>(firstPlaceOf(shownRack)); }
    PlacesOnShelf placesNow() const;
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
    AllEffects shown{};
    Rack shownRack = Rack::tracks;
    PlacesOnShelf places; // Of this rack.
    std::optional<int> positionToCome; // Once the shelf has a size.
    int lastPosition = 0;
    struct Glide {
        int from, to;
        juce::uint32 began;
    } gliding{};
    juce::TimedCallback glideStep{[this] { glide(); }};
    std::optional<WheelTurn> turn;
    bool isFlickOver = false;              // What a trackpad still reports of it does not count.
    SafePointer<juce::Component> pressed;  // The last press was here, and it has taken the focus with it.
    SafePointer<juce::Component> followed; // It had the focus when the shelf looked last.

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EffectShelf)
};

} // namespace iconsequence::mixer
