#include "SongRig.h"

#include "core/edit/SongCommands.h"

using namespace iconsequence;
using test::SongRig;
using Span = songs::BoxFace::Span;

namespace {
std::vector<int> longSong(int positions)
{
    std::vector<int> numbers;
    for (int place = 0; place < positions; ++place)
        numbers.push_back(place % 100);
    return numbers;
}

int placeOf(const SongRig& rig, int number)
{
    const auto& order = rig.app.editor.song().order;
    return static_cast<int>(std::ranges::find(order, test::numbered(number), &SongPlace::pattern) - order.begin());
}

int boxesMade(juce::Component& parent)
{
    int count = 0;
    for (auto* child : parent.getChildren())
        count += (dynamic_cast<songs::PositionBox*>(child) ? 1 : 0) + boxesMade(*child);
    return count;
}
} // namespace

TEST_CASE("each position has a box with its pattern number")
{
    SongRig rig({0, 0, 1, 2, 1});
    CHECK(rig.boxesInView() == "00 00 01 02 01");
    CHECK(rig.boxInView(2)->getTitle() == "Position 3, pattern 01");
}

TEST_CASE("the strip marks the position on screen and the other places of its pattern")
{
    SongRig rig({0, 0, 1, 2, 1});
    rig.tap(2);
    CHECK(rig.boxInView(2)->face().isShown);
    CHECK_FALSE(rig.boxInView(2)->face().sharesShownPattern);
    CHECK(rig.boxInView(4)->face().sharesShownPattern);
    CHECK_FALSE(rig.boxInView(0)->face().sharesShownPattern);
    CHECK(rig.boxInView(4)->getDescription() == "same pattern as on screen");
}

TEST_CASE("the strip marks a selected group from its first to its last box")
{
    SongRig rig({0, 1, 2, 3, 4});
    rig.selectGroup(1, 3);
    const auto face = [&](int place) { return rig.boxInView(place)->face(); };
    CHECK(face(0).span == Span::none);
    CHECK((face(1).span == Span::group && face(1).spanStarts && !face(1).spanEnds));
    CHECK((face(2).span == Span::group && !face(2).spanStarts && !face(2).spanEnds));
    CHECK((face(3).span == Span::group && !face(3).spanStarts && face(3).spanEnds));
    CHECK(face(4).span == Span::none);
}

TEST_CASE("the strip marks what Loop repeats")
{
    SongRig rig({0, 1, 2});
    rig.tap(1);
    CHECK(rig.boxInView(1)->face().span == Span::none);
    rig.app.workspace.setLooping(true);
    const auto face = rig.boxInView(1)->face();
    CHECK((face.span == Span::loop && face.spanStarts && face.spanEnds));
    CHECK(rig.boxInView(0)->face().span == Span::none);
    rig.app.workspace.setLooping(false);
    CHECK(rig.boxInView(1)->face().span == Span::none);
}

TEST_CASE("the strip follows undo and redo of every kind of change")
{
    SongRig rig({0, 1, 2});
    const auto check = [&](const std::string& before, const std::string& after) {
        CHECK(rig.boxesInView() == after);
        rig.undo();
        CHECK(rig.boxesInView() == before);
        rig.redo();
        CHECK(rig.boxesInView() == after);
        CHECK(rig.boxesInView() == rig.order());
    };
    rig.press("New pattern");
    check("00 01 02", "00 03 01 02");
    rig.press("Higher pattern number");
    check("00 03 01 02", "00 04 01 02");
    rig.drag(1, 3);
    check("00 04 01 02", "00 01 02 04");
    rig.press("Delete");
    check("00 01 02 04", "00 01 02");
}

TEST_CASE("a dragged box shows where it will land, and lands there")
{
    SongRig rig({0, 1, 2, 3, 4});
    rig.mouse.press(rig.middleOf(1));
    rig.mouse.dragTo(rig.middleOf(3));
    CHECK(rig.boxesInView() == "00 02 03 __ 04");
    CHECK(rig.order() == "00 01 02 03 04"); // Nothing has changed yet.
    rig.mouse.dragTo(rig.middleOf(2));
    CHECK(rig.boxesInView() == "00 02 __ 03 04");
    rig.mouse.release();
    rig.deliverChanges();
    CHECK(rig.boxesInView() == "00 02 01 03 04");
    CHECK(rig.order() == "00 02 01 03 04");
    CHECK(rig.shown() == 0); // Dragging does not choose what is on screen.
    rig.undo();
    CHECK(rig.order() == "00 01 02 03 04");
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("a box can be dragged to both ends, and further out than the strip")
{
    SongRig rig({0, 1, 2, 3});
    rig.drag(2, 0);
    CHECK(rig.order() == "02 00 01 03");
    rig.drag(0, 3);
    CHECK(rig.order() == "00 01 03 02");

    rig.mouse.press(rig.middleOf(1));
    rig.mouse.dragTo({-500.0f, 300.0f});
    rig.mouse.release();
    CHECK(rig.order() == "01 00 03 02");
    rig.mouse.press(rig.middleOf(1));
    rig.mouse.dragTo({5000.0f, -100.0f});
    rig.mouse.release();
    CHECK(rig.order() == "01 03 02 00");
}

TEST_CASE("the position on screen stays on screen when a box is dragged")
{
    SongRig rig({0, 1, 2, 3});
    rig.tap(2);
    rig.drag(0, 3);
    CHECK(rig.shown() == 1);
    CHECK(rig.app.workspace.shownPatternId() == test::numbered(2));
    rig.drag(1, 0);
    CHECK(rig.shown() == 0);
}

TEST_CASE("letting go where the drag began changes nothing")
{
    SongRig rig({0, 1, 2});
    rig.mouse.press(rig.middleOf(1));
    rig.mouse.dragTo(rig.middleOf(2));
    rig.mouse.dragTo(rig.middleOf(1));
    rig.mouse.release();
    CHECK(rig.order() == "00 01 02");
    CHECK(rig.shown() == 0);
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("a click that slips a little is still a tap")
{
    SongRig rig({0, 1, 2});
    rig.mouse.press(rig.middleOf(1));
    rig.mouse.dragTo(rig.middleOf(1) + juce::Point{3.0f, 0.0f});
    rig.mouse.release();
    CHECK(rig.shown() == 1);
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("a box held at the edge scrolls the strip, to the last and to the first position")
{
    SongRig rig(longSong(100));
    const auto rightEdge = rig.middleOf(17) + juce::Point{30.0f, 0.0f};
    const auto leftEdge = rig.middleOf(0) - juce::Point{30.0f, 0.0f};

    rig.mouse.press(rig.middleOf(2));
    rig.mouse.dragTo(rightEdge);
    rig.mouse.hold(5000);
    CHECK(rig.boxInView(99)->face().isGap);
    rig.mouse.release();
    rig.deliverChanges();
    CHECK(placeOf(rig, 2) == 99);

    rig.mouse.press(rig.middleOf(99));
    rig.mouse.dragTo(leftEdge);
    rig.mouse.hold(5000);
    CHECK(rig.boxInView(0)->face().isGap);
    rig.mouse.release();
    rig.deliverChanges();
    CHECK(placeOf(rig, 2) == 0);
}

TEST_CASE("a drag ends when the order changes under it")
{
    SongRig rig({0, 1, 2, 3});
    rig.press("Repeat pattern");
    rig.mouse.press(rig.middleOf(4));
    rig.mouse.dragTo(rig.middleOf(1));
    rig.undo();
    CHECK(rig.boxesInView() == "00 01 02 03");
    rig.mouse.dragTo(rig.middleOf(2));
    rig.mouse.release();
    CHECK(rig.order() == "00 01 02 03");
}

TEST_CASE("a drag ends when undo swaps two equal patterns under it")
{
    for (const bool deliverBeforeRelease : {true, false}) {
        CAPTURE(deliverBeforeRelease);
        SongRig rig({0, 0, 1});
        rig.drag(0, 1);
        rig.selectGroup(1, 1);
        rig.mouse.press(rig.middleOf(1));
        rig.mouse.dragTo(rig.middleOf(2));
        rig.app.workspace.undo();
        if (deliverBeforeRelease)
            rig.deliverChanges();
        rig.mouse.release();
        rig.deliverChanges();
        CHECK(rig.order() == "00 00 01");
        CHECK(rig.boxesInView() == "00 00 01");
        CHECK(rig.app.editor.canRedo());
        CHECK(test::find(rig.area, "Group").getButtonText() == "GROUP 1 to 1");
    }
}

TEST_CASE("a drag does nothing when undo swapped two equal patterns and nothing on screen tells the strip")
{
    const auto identities = [](const SongRig& rig) {
        std::vector<Identity> places;
        for (const auto& place : rig.app.editor.song().order)
            places.push_back(place.identity);
        return places;
    };
    SongRig rig({0, 0, 1});
    const auto original = identities(rig);
    rig.drag(0, 1);
    const auto swapped = identities(rig);
    REQUIRE(swapped != original);
    rig.tap(2); // The page stays on this position, so only the check on release can stop the drag.
    rig.mouse.press(rig.middleOf(0));
    rig.mouse.dragTo(rig.middleOf(2));
    rig.app.workspace.undo();
    rig.mouse.release();
    rig.deliverChanges();
    CHECK(identities(rig) == original);
    rig.redo();
    CHECK(identities(rig) == swapped);
}

// The strip hears about a change a moment after it was made.
TEST_CASE("a gesture that ends on a song that has just changed does nothing")
{
    SongRig rig({0, 1, 2});
    rig.tap(2);
    rig.press("New pattern");
    REQUIRE(rig.order() == "00 01 02 03");

    SUBCASE("a tap")
    {
        rig.mouse.press(rig.middleOf(3));
        rig.app.workspace.undo();
        rig.mouse.release();
    }
    SUBCASE("a tap that also began too late")
    {
        const auto last = rig.middleOf(3);
        rig.app.workspace.undo();
        rig.mouse.press(last);
        rig.mouse.release();
    }
    SUBCASE("a drag")
    {
        const auto first = rig.middleOf(0);
        rig.mouse.press(rig.middleOf(1));
        rig.mouse.dragTo(first);
        rig.app.workspace.undo();
        rig.mouse.release();
    }
    SUBCASE("a press by a screen reader")
    {
        auto* last = rig.boxInView(3);
        rig.app.workspace.undo();
        last->onAccessiblePress(3);
    }
    rig.deliverChanges();
    CHECK(rig.order() == "00 01 02");
    CHECK(rig.boxesInView() == "00 01 02");
    CHECK(rig.shown() == 2);
}

TEST_CASE("a tap for a group that ends on a song that has just changed does not count")
{
    SongRig rig({0, 1, 2});
    auto& group = test::find(rig.area, "Group");
    rig.tap(2);
    rig.press("New pattern");
    rig.press("Group");

    SUBCASE("the first one")
    {
        rig.mouse.press(rig.middleOf(3));
        rig.app.workspace.undo();
        rig.mouse.release();
        rig.deliverChanges();
        CHECK(group.getButtonText().contains("first"));
    }
    SUBCASE("the last one")
    {
        rig.tap(1);
        rig.mouse.press(rig.middleOf(3));
        rig.app.workspace.undo();
        rig.mouse.release();
        rig.deliverChanges();
        CHECK(group.getButtonText().contains("last"));
        rig.tap(2);
        CHECK(group.getButtonText() == "GROUP 2 to 3");
    }
}

TEST_CASE("a finger holds a box for a moment to pick it up")
{
    SongRig rig({0, 1, 2, 3});
    rig.strip.isFinger = [](const juce::MouseEvent&) { return true; };

    SUBCASE("a swipe moves nothing and chooses nothing")
    {
        rig.mouse.press(rig.middleOf(1));
        rig.mouse.dragTo(rig.middleOf(3));
        rig.mouse.hold(1000);
        rig.mouse.release();
        CHECK(rig.order() == "00 01 02 03");
        CHECK(rig.shown() == 0);
    }
    SUBCASE("a box that was held can be dragged")
    {
        rig.mouse.press(rig.middleOf(1));
        rig.mouse.hold(320);
        CHECK(rig.boxesInView() == "00 __ 02 03");
        rig.mouse.dragTo(rig.middleOf(3));
        rig.mouse.release();
        CHECK(rig.order() == "00 02 03 01");
    }
    SUBCASE("a slow tap is still a tap")
    {
        rig.mouse.press(rig.middleOf(1));
        rig.mouse.hold(1000);
        rig.mouse.release();
        CHECK(rig.order() == "00 01 02 03");
        CHECK(rig.shown() == 1);
    }
}

TEST_CASE("a long song makes only the boxes that are in view")
{
    SongRig rig(longSong(mostOrderEntries));
    CHECK(boxesMade(rig.area) <= 22);
    CHECK(rig.boxInView(0) != nullptr);
    CHECK(rig.boxInView(100) == nullptr);
}

TEST_CASE("the arrows beside the strip scroll it, and are greyed out at the ends")
{
    SongRig rig(longSong(40));
    CHECK(rig.isGreyedOut("Scroll back"));
    rig.press("Scroll forward");
    CHECK_FALSE(rig.strip.isInView(0));
    CHECK(rig.strip.isInView(17)); // One box stays in view.
    CHECK_FALSE(rig.isGreyedOut("Scroll back"));
    rig.press("Scroll forward");
    CHECK(rig.strip.isInView(39));
    CHECK(rig.isGreyedOut("Scroll forward"));

    SongRig shortSong({0, 1});
    CHECK(shortSong.isGreyedOut("Scroll back"));
    CHECK(shortSong.isGreyedOut("Scroll forward"));
}

TEST_CASE("a new position past the visible part comes into view")
{
    SongRig rig(longSong(18));
    rig.tap(17);
    rig.press("Repeat pattern");
    CHECK(rig.shown() == 18);
    CHECK(rig.strip.isInView(18));
}

TEST_CASE("the tooltip of a box warns when an edit would change other positions too")
{
    SongRig rig({0, 1, 0});
    CHECK(rig.strip.tooltipFor(1) == "Position 2 plays pattern 01. Tap to show it. Drag to move it.");
    CHECK(rig.strip.tooltipFor(2).contains("plays at 2 positions. An edit changes them all."));
}
