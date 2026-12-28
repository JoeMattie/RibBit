// Something is dragged from one view into another beside it. How one view does both is in files/DragSongTest.cpp.

#include "../HiddenWindow.h"
#include "../TimeGoesBy.h"
#include "controls/DragOnto.h"

#include <doctest/doctest.h>

using namespace iconsequence;

namespace {
constexpr int entryHeight = 40;

struct Column : juce::Viewport {
    explicit Column(int entries)
    {
        all.setSize(100, entries * entryHeight);
        setViewedComponent(&all, false);
        setScrollBarsShown(false, false, true);
    }
    ~Column() override { setViewedComponent(nullptr); }

    int entryAt(juce::Point<int> inView) { return all.getLocalPoint(this, inView).y / entryHeight; }

    juce::Component all;
};

// Ten things at the left, and thirty places at the right. Five of each are in view. The first place takes nothing.
struct TwoColumns : juce::Component {
    TwoColumns()
    {
        setSize(220, 5 * entryHeight);
        addAndMakeVisible(things);
        addAndMakeVisible(places);
        things.setBounds(0, 0, 100, getHeight());
        places.setBounds(120, 0, 100, getHeight());
        drag.changed = [] {};
        drag.dropped = [this](int thing, int place) {
            drops.add(juce::String(thing) + " on " + juce::String(place));
        };
    }

    Column things{10}, places{30};
    juce::StringArray drops;
    DragOnto<int, int> drag{
        things,
        places,
        {.entryOn = [this](const juce::MouseEvent& press) -> std::optional<DragOnto<int, int>::Entry> {
             const auto thing = things.entryAt(press.getEventRelativeTo(&things).getPosition());
             return DragOnto<int, int>::Entry{thing, "Thing " + juce::String(thing)};
         },
         .targetAt = [this](juce::Point<int> place) -> std::optional<int> {
             const auto entry = places.entryAt(place);
             return entry > 0 ? std::optional{entry} : std::nullopt;
         }}};
};

struct DragRig {
    static juce::Point<float> thing(int number) { return {50.0f, static_cast<float>(number * entryHeight + 20)}; }
    static juce::Point<float> place(int number) { return thing(number).translated(120, 0); }

    void press(juce::Point<float> at) { window.pressAt(columns, at, time += 1000); }
    void moveTo(juce::Point<float> at) { window.dragTo(columns, at, time += 20); }
    void release(juce::Point<float> at) { window.releaseAt(columns, at, time += 20); }

    TwoColumns columns;
    test::HiddenWindow window{columns};
    juce::int64 time = 1000;

private:
    const juce::ScopedValueSetter<bool (*)()> notLost{MouseCarry::isMouseLost, +[] { return false; }};
};
} // namespace

TEST_CASE("something goes from one view onto a target in the other, and nowhere else")
{
    DragRig rig;
    rig.press(rig.thing(2));
    CHECK(rig.columns.drag.carried() == nullptr);
    rig.moveTo(rig.thing(3));
    REQUIRE(rig.columns.drag.carried() != nullptr);
    CHECK(*rig.columns.drag.carried() == 2);
    CHECK_FALSE(rig.columns.drag.target()); // Its own view has none.
    SUBCASE("a target")
    {
        rig.moveTo(rig.place(3));
        CHECK(rig.columns.drag.target() == 3);
        rig.release(rig.place(3));
        CHECK(rig.columns.drops == juce::StringArray{"2 on 3"});
    }
    SUBCASE("a place that takes nothing")
    {
        rig.moveTo(rig.place(0));
        rig.release(rig.place(0));
        CHECK(rig.columns.drops.isEmpty());
    }
    SUBCASE("back to its own view")
    {
        rig.moveTo(rig.place(3));
        rig.moveTo(rig.thing(4));
        rig.release(rig.thing(4));
        CHECK(rig.columns.drops.isEmpty());
    }
    CHECK(rig.columns.drag.carried() == nullptr);
    CHECK_FALSE(rig.columns.drag.target());
}

TEST_CASE("only the view with the targets scrolls, when the pointer is near its edge")
{
    DragRig rig;
    rig.press(rig.thing(1));
    rig.moveTo(rig.thing(4).translated(0, 15));
    test::letTimeGoBy(1000);
    CHECK(rig.columns.things.getViewPositionY() == 0);
    CHECK(rig.columns.places.getViewPositionY() == 0);
    rig.moveTo(rig.place(4).translated(0, 15));
    test::letTimeGoBy(1000);
    CHECK(rig.columns.things.getViewPositionY() == 0);
    const auto scrolled = rig.columns.places.getViewPositionY();
    CHECK(scrolled > 5 * entryHeight);

    rig.moveTo(rig.place(2));
    const auto target = rig.columns.drag.target();
    REQUIRE(target);
    CHECK(*target > 5);
    rig.release(rig.place(2));
    CHECK(rig.columns.drops == juce::StringArray{"1 on " + juce::String(*target)});
}

TEST_CASE("a finger that touches the list while the mouse carries something changes nothing")
{
    constexpr auto finger = juce::MouseInputSource::InputSourceType::touch;
    DragRig rig;
    rig.press(rig.thing(2));
    rig.moveTo(rig.place(3));
    rig.window.pressAt(rig.columns, rig.thing(4), rig.time += 20, finger);
    rig.window.dragTo(rig.columns, rig.place(1), rig.time += 20, finger);
    REQUIRE(rig.columns.drag.carried() != nullptr);
    CHECK(*rig.columns.drag.carried() == 2);
    CHECK(rig.columns.drag.target() == 3);
    rig.window.releaseAt(rig.columns, rig.place(1), rig.time += 20, finger);
    CHECK(rig.columns.drops.isEmpty());
    rig.release(rig.place(3));
    CHECK(rig.columns.drops == juce::StringArray{"2 on 3"});
}
