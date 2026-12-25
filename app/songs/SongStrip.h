#pragma once

#include "Places.h"
#include "PositionBox.h"
#include "SongButton.h"
#include "../controls/PlaceGroup.h"

namespace iconsequence::songs {

struct StripState {
    struct Playing {
        int place = 0;
        float soFar = 0; // How much of the pattern has played, from 0 to 1

        friend bool operator==(const Playing&, const Playing&) = default;
    };

    std::vector<Column> order;
    std::optional<int> shownPlace;    // Whose pattern is on screen
    std::optional<Playing> playing;
    std::optional<PlaceRange> group;
    std::optional<PlaceRange> looped; // What Loop repeats

    friend bool operator==(const StripState& one, const StripState& other)
    {
        return one.order == other.order && areSamePlaces(one.order, other.order) && one.shownPlace == other.shownPlace &&
               one.playing == other.playing && one.group == other.group && one.looped == other.looped;
    }
};

// The row of boxes, one for each position of the song. It holds no rules: it shows a state, and says which box was
// tapped or dragged.
//
// Only the boxes in view exist, so a long song costs no more than a short one.
class SongStrip final : public juce::Component {
public:
    SongStrip();
    ~SongStrip() override;

    void show(const StripState&);

    // The order that the boxes stand for. Check it before you use the places below.
    const std::vector<Column>& order() const { return state.order; }

    std::function<void(int place)> onTap;
    std::function<void(int from, int to)> onMove;

    bool isInView(int place) const;
    juce::String tooltipFor(int place) const;

    // A mouse picks a box up at once. A finger holds it for a moment first, because a swipe scrolls.
    // Tests replace this, because they have no real fingers.
    std::function<bool(const juce::MouseEvent&)> isFinger = [](const auto& event) { return event.source.isTouch(); };

    void resized() override;

private:
    class Boxes;
    class Window;

    // A finger or the mouse button that is down on a box.
    struct Press {
        juce::MouseInputSource source;
        int from;
        int to;
        float grabbedAt; // Distance from the left edge of the box
        bool isLifted = false;
        bool hasMoved = false;
    };

    void press(const juce::MouseEvent&);
    void drag(const juce::MouseEvent&);
    void release(const juce::MouseEvent&);
    void letGo();
    bool isReadyToLift(const juce::MouseEvent&);
    void moveLiftedBox(const juce::MouseEvent&);

    void scrolled();
    void turnPage(int direction);
    void bringIntoView(int place, bool withWhatComesNext);
    void update();
    BoxFace faceAt(int place) const;
    int count() const { return static_cast<int>(state.order.size()); }

    StripState state;
    std::optional<Press> held;
    bool followsPlaying = true; // Until the person scrolls the playing position out of view
    bool scrollsByItself = false;

    std::unique_ptr<Boxes> boxes;
    std::unique_ptr<Window> window;
    SongButton back{Arrow::left, "Scroll back", "Shows earlier positions."};
    SongButton forward{Arrow::right, "Scroll forward", "Shows later positions."};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SongStrip)
};

} // namespace iconsequence::songs
