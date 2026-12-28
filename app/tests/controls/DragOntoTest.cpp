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
    juce::Rectangle<int> areaOf(int entry)
    {
        return getLocalArea(&all, juce::Rectangle<int>{0, entry * entryHeight, all.getWidth(), entryHeight});
    }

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
         },
         .areaAt = [this](juce::Point<int> place) { return std::optional{places.areaOf(places.entryAt(place))}; }}};
};

struct DragRig {
    static juce::Point<float> thing(int number) { return {50.0f, static_cast<float>(number * entryHeight + 20)}; }
    static juce::Point<float> place(int number) { return thing(number).translated(120, 0); }

    using Source = juce::MouseInputSource::InputSourceType;
    void press(juce::Point<float> at, Source by = Source::mouse) { window.pressAt(columns, at, time += 1000, by); }
    void moveTo(juce::Point<float> at, Source by = Source::mouse) { window.dragTo(columns, at, time += 20, by); }
    void release(juce::Point<float> at, Source by = Source::mouse) { window.releaseAt(columns, at, time += 20, by); }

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

TEST_CASE(
    "a pen that comes down during a drag neither ends it nor drops anything, and it can drag when the mouse is up")
{
    constexpr auto pen = DragRig::Source::pen;
    DragRig rig;
    rig.release(rig.thing(4), pen); // JUCE drops the first event of a pen.
    rig.press(rig.thing(2));
    SUBCASE("before the first movement") {}
    SUBCASE("on the way")
    {
        rig.moveTo(rig.place(3));
    }
    rig.press(rig.thing(4), pen);
    rig.moveTo(rig.place(1), pen);
    rig.release(rig.place(1), pen);
    CHECK(rig.columns.drops.isEmpty());
    rig.moveTo(rig.place(3));
    REQUIRE(rig.columns.drag.carried() != nullptr);
    CHECK(*rig.columns.drag.carried() == 2);
    rig.release(rig.place(3));
    CHECK(rig.columns.drops == juce::StringArray{"2 on 3"});

    rig.press(rig.thing(4), pen);
    rig.moveTo(rig.place(1), pen);
    rig.release(rig.place(1), pen);
    CHECK(rig.columns.drops == juce::StringArray{"2 on 3", "4 on 1"});
}

TEST_CASE("only the view with the targets scrolls, when the pointer is beyond its edge")
{
    DragRig rig;
    rig.press(rig.thing(1));
    rig.moveTo(rig.thing(4).translated(0, 25));
    test::letTimeGoBy(1000);
    CHECK(rig.columns.things.getViewPositionY() == 0);
    CHECK(rig.columns.places.getViewPositionY() == 0);
    rig.moveTo(rig.place(4).translated(0, 25));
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

TEST_CASE("a target near the edge does not scroll away under the pointer, and one that is cut off comes in whole")
{
    DragRig rig;
    auto& view = rig.columns.places;
    constexpr int tenth = 10 * entryHeight;
    int scrolled = tenth;
    int target = 0;
    auto place = rig.place(0);
    SUBCASE("in view at the lower edge")
    {
        target = 14;
        place = rig.place(4);
    }
    SUBCASE("in view at the upper edge")
    {
        target = 10;
    }
    SUBCASE("cut off at the lower edge")
    {
        scrolled = tenth + 15;
        target = 15;
        place = rig.place(4).translated(0, 15);
    }
    SUBCASE("cut off at the upper edge")
    {
        scrolled = tenth + 15;
        target = 10;
        place = rig.place(0).translated(0, -15);
    }
    view.setViewPosition(0, scrolled);
    rig.press(rig.thing(1));
    rig.moveTo(place);
    CHECK(rig.columns.drag.target() == target);
    test::letTimeGoBy(1000);
    CHECK(rig.columns.drag.target() == target);
    CHECK(view.getLocalBounds().contains(view.areaOf(target)));
    CHECK(std::abs(view.getViewPositionY() - scrolled) < entryHeight);
    rig.release(place);
    CHECK(rig.columns.drops == juce::StringArray{"1 on " + juce::String(target)});
}

TEST_CASE("a low view scrolls so slowly that somebody can stop at a target")
{
    DragRig rig;
    auto& view = rig.columns.places;
    view.setSize(view.getWidth(), 3 * entryHeight);
    rig.press(rig.thing(1));
    rig.moveTo(rig.place(3));
    test::letTimeGoBy(1000);
    CHECK(view.getViewPositionY() > view.getHeight());
    CHECK(view.getViewPositionY() < 2 * view.getHeight());
}
