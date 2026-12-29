// Effects are dragged from their places above the faders, from their names beside the sends and from the shelf to any
// other of these. Presses, movements and keys go the whole way through JUCE.

#include "../TimeGoesBy.h"
#include "PresetPage.h"
#include "controls/DragOnto.h"
#include "core/edit/MoveEffect.h"
#include "mixer/MixerBoard.h"
#include "mixer/ReachOfDrag.h"

using namespace iconsequence;

namespace {
constexpr int onFourTracks = firstPlaceOf(Rack::group4), onEight = firstPlaceOf(Rack::group2);
constexpr int onMaster = firstPlaceOf(Rack::master);

// A Delay stands in FX 1, a Filter in FX 2 and FX 3, an EQ in FX 4 and a Pumper in FX 5. FX 6 to 8 are empty.
struct DragPage : test::PresetPage {
    const juce::ScopedValueSetter<bool (*)()> notLost{MouseCarry::isMouseLost, +[] { return false; }};
    mixer::MixerBoard& board = *all<mixer::MixerBoard>().front();

    DragPage() { shelf().slideTo(0); } // So that FX 1 and FX 2 are in view.
    const Song& now() const { return app.editor.song(); }
    juce::Component& around() { return pageAround(board); } // What the picture of a dragged effect hangs in.

    juce::Rectangle<int> areaOf(int place)
    {
        const juce::Component* found = nullptr;
        for (const auto* button : all<juce::Button>())
            if (board.isParentOf(button) && button->getName() == mixer::nameOfPlace(place))
                found = button;
        REQUIRE(found != nullptr);
        return board.getLocalArea(found, found->getLocalBounds());
    }
    void moveTo(const juce::Component& part, juce::Point<int> point)
    {
        window.dragTo(part, point.toFloat(), time += 20);
        settle();
    }
    void moveTo(juce::Point<int> point) { moveTo(board, point); }
    void moveTo(int place) { moveTo(areaOf(place).getCentre()); }
    void pickUp(int place)
    {
        const auto from = areaOf(place).getCentre();
        window.pressAt(board, from.toFloat(), time += 1000);
        settle();
        moveTo(from.translated(6, 14));
    }
    void release(juce::Point<int> point)
    {
        window.releaseAt(board, point.toFloat(), time += 20);
        settle();
    }
    // On the shelf, where pedals and boxes have no control.
    mixer::EffectCard& cardAt(int place) { return test::find<mixer::EffectCard>(page, mixer::nameOfPlace(place)); }
    void pickUpFromShelf(int place)
    {
        window.pressAt(cardAt(place), test::besideControls, time += 1000);
        settle();
        moveTo(cardAt(place), test::besideControls.toInt().translated(6, 14));
        REQUIRE(cardAt(place).getAlpha() < 0.5f); // It is on its way.
    }
    void moveOntoShelf(int place)
    {
        const auto inView = shelf().getLocalArea(&cardAt(place), cardAt(place).getLocalBounds())
                                .getIntersection(shelf().getLocalBounds());
        REQUIRE_FALSE(inView.isEmpty());
        lastPoint = inView.getCentre();
        moveTo(shelf(), lastPoint);
    }
    void releaseOnShelf()
    {
        window.releaseAt(shelf(), lastPoint.toFloat(), time += 20);
        settle();
    }
    juce::Component& buttonOf(const juce::String& rack) { return test::find(page, rack + " rack"); }
    void holdOver(const juce::String& rack)
    {
        moveTo(buttonOf(rack), buttonOf(rack).getLocalBounds().getCentre());
        test::letTimeGoBy(600);
        settle();
    }
    juce::Point<int> lastPoint;

    void drag(int from, int to)
    {
        pickUp(from);
        moveTo(to);
        release(areaOf(to).getCentre());
    }
    juce::Image look(int place) { return board.createComponentSnapshot(areaOf(place)); }
    juce::Point<int> besideAllPlaces() { return {board.getWidth() / 2, board.getHeight() - 20}; }
};

// How long the hand rests over a button or at an edge. It goes on only when a test says so, as PressClock does.
class HandClock {
public:
    static void rest(int milliseconds)
    {
        now += milliseconds;
        test::letTimeGoBy(40); // For the timer to look at this clock.
    }

private:
    static inline double now = 0;
    const juce::ScopedValueSetter<double (*)()> replaced{mixer::ReachOfDrag::millisecondsNow, +[] { return now; }};
};

bool isSame(const juce::Image& one, const juce::Image& other)
{
    for (int y = 0; y < one.getHeight(); ++y)
        for (int x = 0; x < one.getWidth(); ++x)
            if (one.getPixelAt(x, y) != other.getPixelAt(x, y))
                return false;
    return one.getBounds() == other.getBounds();
}
} // namespace

TEST_CASE("an effect is dragged from any place in the mixer to any other, and one Undo brings it back")
{
    DragPage rig;
    rig.putAt(onFourTracks + 1, Reverb{.length = ReverbLength{4000}});
    rig.putAt(onMaster + 1, Maximizer{});
    REQUIRE(rig.workspace.change(setSend(6, 1, Volume{40})));
    rig.settle();
    for (const auto& [from, to] : {std::pair{1, 6}, {1, 4}, {1, onMaster + 2}, {1, onEight}, {onFourTracks + 1, 7},
                                   {onFourTracks + 1, onEight + 3}, {onFourTracks + 1, onMaster + 1},
                                   {onMaster + 1, onFourTracks}, {onFourTracks + 1, 0}}) {
        CAPTURE(from);
        CAPTURE(to);
        const Song before = rig.now();
        Song expected = before;
        REQUIRE(moveEffect(from, to).change(expected).ok());
        rig.drag(from, to);
        CHECK(rig.now() == expected);
        rig.undo();
        CHECK(rig.now() == before);
    }
}

TEST_CASE("while an effect is dragged, a small picture of it hangs at the pointer and each place says what it can take")
{
    DragPage rig;
    rig.putAt(onMaster + 1, Maximizer{});
    const std::vector<int> all{1, 5, onMaster + 1, onMaster + 2, onFourTracks, onEight + 3};
    std::map<int, juce::Image> usual, inDrag;
    const auto lookAtAll = [&](std::map<int, juce::Image>& looks) {
        for (const int place : all)
            looks[place] = rig.look(place);
    };
    lookAtAll(usual);
    const int partsOfPage = rig.around().getNumChildComponents();

    const auto isAsUsual = [&](int place) { return isSame(usual.at(place), inDrag.at(place)); };
    SUBCASE("an EQ in FX 4 can go everywhere, but not change places with a Maximizer")
    {
        rig.pickUp(3);
        lookAtAll(inDrag);
        for (const int place : all)
            CHECK(isAsUsual(place) == (place == onMaster + 1));
    }
    SUBCASE("a Maximizer can go everywhere but to FX 1 to 8")
    {
        rig.pickUp(onMaster + 1);
        lookAtAll(inDrag);
        for (const int place : all)
            CHECK(isAsUsual(place) == (rackOf(place) == Rack::tracks));
    }
    REQUIRE(rig.around().getNumChildComponents() == partsOfPage + 1);
    const auto* picture = rig.around().getChildComponent(partsOfPage);
    CHECK(picture->getHeight() * 2 == rig.card(1).getHeight());
    rig.moveTo(rig.besideAllPlaces()); // The places of Master are low, so the pointer is on the next one by now.
    const auto canTake = rig.look(onMaster + 2);
    rig.moveTo(onMaster + 2);
    CHECK_FALSE(isSame(rig.look(onMaster + 2), canTake)); // It says what comes there.
    CHECK(rig.around().getLocalBounds().contains(picture->getBounds())); // Although Master is far to the right.
    const auto pointer = rig.around().getLocalPoint(&rig.board, rig.areaOf(onMaster + 2).getCentre());
    CHECK_FALSE(picture->getBounds().contains(pointer));

    rig.moveTo(rig.besideAllPlaces());
    CHECK(isSame(rig.look(onMaster + 2), canTake));
    rig.release(rig.besideAllPlaces());
    CHECK(rig.around().getNumChildComponents() == partsOfPage);
    lookAtAll(inDrag);
    for (const int place : all)
        CHECK(isAsUsual(place));
}

TEST_CASE("nothing happens after Escape, beside all places and on its own place, and a click still opens the rack")
{
    DragPage rig;
    rig.putAt(onMaster + 1, Delay{});
    rig.press("FX 1-8 rack");
    const Song before = rig.now();
    SUBCASE("after Escape")
    {
        rig.pickUp(onMaster + 1);
        rig.moveTo(onEight);
        rig.type(juce::KeyPress::escapeKey);
        rig.moveTo(onEight + 1);
        rig.release(rig.areaOf(onEight + 1).getCentre());
        CHECK(rig.isPanelOpen());
    }
    SUBCASE("after Escape, back on its own place")
    {
        rig.pickUp(onMaster + 1);
        rig.type(juce::KeyPress::escapeKey);
        rig.release(rig.areaOf(onMaster + 1).getCentre());
    }
    SUBCASE("beside all places")
    {
        rig.pickUp(onMaster + 1);
        rig.moveTo(rig.besideAllPlaces());
        rig.release(rig.besideAllPlaces());
    }
    SUBCASE("on its own place")
    {
        rig.pickUp(onMaster + 1);
        rig.moveTo(onEight);
        rig.moveTo(onMaster + 1);
        rig.release(rig.areaOf(onMaster + 1).getCentre());
    }
    SUBCASE("from an empty place")
    {
        rig.pickUp(onEight);
        rig.moveTo(onMaster + 1);
        rig.release(rig.areaOf(onMaster + 1).getCentre());
    }
    CHECK(rig.now() == before);
    CHECK(rig.shelf().rack() == Rack::tracks);
    rig.window.clickAt(rig.board, rig.areaOf(onMaster + 1).getCentre().toFloat(), rig.time += 1000);
    rig.settle();
    CHECK(rig.shelf().rack() == Rack::master);
    CHECK(rig.now() == before);
}

TEST_CASE("a Maximizer that is dropped on FX 1 to 8 stays where it is, and a message says why")
{
    DragPage rig;
    rig.putAt(onMaster + 1, Maximizer{});
    const Song before = rig.now();
    test::Ear ear{rig.workspace};
    for (const auto& [from, to] : {std::pair{onMaster + 1, 5}, {onMaster + 1, 0}, {0, onMaster + 1}}) {
        ear.message.clear();
        rig.drag(from, to);
        CHECK(rig.now() == before);
        CHECK(ear.message == "A Maximizer cannot stand in FX 1 to FX 8.");
    }
}

TEST_CASE("the name of its preset and the keyboard go along with an effect, and Undo brings them back")
{
    DragPage rig;
    SUBCASE("one that somebody chose") { rig.press(test::arrowOn); }
    SUBCASE("one that nobody chose, because the effect came with it") {}
    rig.moveSlider("FX 5 Pumper Shape");
    const auto name = rig.preset();
    REQUIRE(name.endsWith("(changed)"));
    rig.drag(4, 6);
    CHECK(rig.shown() == "FX 7 Pumper");
    CHECK(rig.preset() == name);
    CHECK(rig.isWhole(7));
    CHECK(rig.card(7).hasKeyboardFocus(true));
    rig.undo();
    CHECK(rig.card(5).hasKeyboardFocus(true));
    CHECK(rig.shown() == "FX 5 Pumper");
    CHECK(rig.preset() == name);
}

TEST_CASE("the name of its preset is there again when a move is undone while the mixer is closed")
{
    DragPage rig;
    rig.moveSlider("FX 5 Pumper Shape");
    const auto name = rig.preset();
    REQUIRE(name.endsWith("(changed)"));
    rig.drag(4, 0);
    REQUIRE(rig.shown() == "FX 1 Pumper");
    rig.openOrCloseMixer();
    rig.undo();
    rig.openOrCloseMixer();
    REQUIRE(rig.shown() == "FX 1 Delay");
    for (int presses = 0; presses < 4; ++presses)
        rig.press(test::next);
    REQUIRE(rig.shown() == "FX 5 Pumper");
    CHECK(rig.preset() == name);
}

TEST_CASE("the band on the pedal of an EQ and its large view go along when the EQ moves, also by Undo")
{
    DragPage rig;
    rig.slider("FX 4 EQ Band").setValue(3, juce::sendNotificationSync);
    rig.shelf().slideTo(rig.card(4).getX());
    rig.press("Edit FX 4");
    const auto placeInView = [&rig] { return rig.app.engine.watchedSound().place(); };
    REQUIRE(placeInView() == 3);
    REQUIRE(rig.workspace.change(moveEffect(3, 6)));
    rig.settle();
    CHECK(rig.isLargeViewOpen());
    CHECK(placeInView() == 6);
    CHECK(rig.slider("FX 7 EQ Band").getValue() == 3);
    rig.undo();
    CHECK(rig.isLargeViewOpen());
    CHECK(placeInView() == 3);
    CHECK(rig.slider("FX 4 EQ Band").getValue() == 3);
}

TEST_CASE("another song that comes into view ends the drag, and the release changes nothing there")
{
    DragPage rig;
    rig.pickUp(1);
    rig.moveTo(onEight);
    Song other = rig.now();
    other.identity = Identity();
    REQUIRE(rig.workspace.openSong(other).ok());
    rig.settle();
    const Song before = rig.now();
    rig.moveTo(onEight + 1);
    rig.release(rig.areaOf(onEight + 1).getCentre());
    CHECK(rig.now() == before);
}

TEST_CASE("a pedal is dragged from the shelf to any other place, and any effect onto the shelf")
{
    DragPage rig;
    const Song before = rig.now();
    const auto isMoved = [&](int from, int to) {
        Song expected = before;
        REQUIRE(moveEffect(from, to).change(expected).ok());
        return rig.now() == expected;
    };
    REQUIRE(rig.shelf().position() == 0);
    SUBCASE("onto the pedal beside it")
    {
        rig.pickUpFromShelf(1);
        rig.moveOntoShelf(0);
        rig.releaseOnShelf();
        CHECK(isMoved(1, 0));
    }
    SUBCASE("to a place above a fader")
    {
        rig.pickUpFromShelf(1);
        rig.moveTo(onEight);
        rig.release(rig.areaOf(onEight).getCentre());
        CHECK(isMoved(1, onEight));
    }
    SUBCASE("from a name beside the sends onto a pedal")
    {
        rig.pickUp(4);
        rig.moveOntoShelf(0);
        rig.releaseOnShelf();
        CHECK(isMoved(4, 0));
    }
    SUBCASE("onto an empty place of another rack")
    {
        rig.pickUpFromShelf(1);
        rig.holdOver("Tracks 5-8");
        REQUIRE(rig.shelf().rack() == Rack::group2);
        rig.moveOntoShelf(onEight + 2);
        rig.releaseOnShelf();
        CHECK(isMoved(1, onEight + 2));
        CHECK(rig.shelf().rack() == Rack::group2);
    }
    rig.undo();
    CHECK(rig.now() == before);
}

TEST_CASE("a rack comes into view when an effect is held over its button for half a second")
{
    DragPage rig;
    const HandClock hand;
    rig.pickUpFromShelf(1);
    auto& button = rig.buttonOf("Master");
    rig.moveTo(button, button.getLocalBounds().getCentre());
    hand.rest(499);
    CHECK(rig.shelf().rack() == Rack::tracks);
    SUBCASE("held on")
    {
        hand.rest(1);
        CHECK(rig.shelf().rack() == Rack::master);
    }
    SUBCASE("on the way to somewhere else")
    {
        rig.moveTo(rig.besideAllPlaces());
        hand.rest(600);
        CHECK(rig.shelf().rack() == Rack::tracks);
    }
    SUBCASE("after Escape")
    {
        rig.type(juce::KeyPress::escapeKey);
        hand.rest(600);
        CHECK(rig.shelf().rack() == Rack::tracks);
    }
}

TEST_CASE("with a large view over the places, an effect reaches another rack by its button")
{
    DragPage rig;
    rig.shelf().slideTo(rig.card(4).getX());
    rig.press("Edit FX 4");
    REQUIRE(rig.isLargeViewOpen());
    rig.press("FX 1-8 rack");
    rig.shelf().slideTo(0);
    const Song before = rig.now();
    rig.pickUpFromShelf(1);
    rig.holdOver("Master");
    rig.moveOntoShelf(onMaster + 1);
    rig.releaseOnShelf();
    Song expected = before;
    REQUIRE(moveEffect(1, onMaster + 1).change(expected).ok());
    CHECK(rig.now() == expected);
    CHECK(rig.isLargeViewOpen());
}

TEST_CASE("the shelf slides on while an effect is held at its left or right edge")
{
    DragPage rig;
    const HandClock hand;
    auto& shelf = rig.shelf();
    REQUIRE(shelf.canSlide());
    const Song before = rig.now();
    rig.pickUpFromShelf(1);
    const int height = shelf.getHeight() / 2;
    rig.moveTo(shelf, {shelf.getWidth() - 5, height});
    hand.rest(249);
    CHECK(shelf.position() == 0);
    hand.rest(1);
    test::letTimeGoBy(4000);
    const int end = shelf.position();
    CHECK(end + shelf.getWidth() == rig.cardAt(7).getRight());
    rig.moveTo(shelf, {5, height});
    hand.rest(300);
    CHECK(shelf.position() < end);
    rig.moveTo(shelf, {shelf.getWidth() - 5, height});
    hand.rest(300);
    test::letTimeGoBy(4000);
    REQUIRE(shelf.position() == end);
    rig.window.releaseAt(shelf, juce::Point{shelf.getWidth() - 5, height}.toFloat(), rig.time += 20);
    rig.settle();
    Song expected = before;
    REQUIRE(moveEffect(1, 7).change(expected).ok());
    CHECK(rig.now() == expected);
}

TEST_CASE("a finger slides the shelf, and carries a pedal that it has held for a moment")
{
    DragPage rig;
    rig.shelf().isFinger = [](const auto&) { return true; };
    const Song before = rig.now();
    const int partsOfPage = rig.around().getNumChildComponents();
    auto& card = rig.cardAt(1);
    const auto start = rig.shelf().getLocalPoint(&card, test::besideControls);
    rig.window.pressAt(rig.shelf(), start, rig.time += 1000);
    SUBCASE("a swipe")
    {
        for (const float way : {20.0f, 60.0f, 100.0f})
            rig.window.dragTo(rig.shelf(), start.translated(-way, 0), rig.time += 20);
        test::letTimeGoBy(400);
        CHECK(rig.shelf().position() > 50);
        CHECK(rig.around().getNumChildComponents() == partsOfPage);
        rig.window.releaseAt(rig.shelf(), start.translated(-100.0f, 0), rig.time += 20);
        rig.settle();
        CHECK(rig.now() == before);
    }
    SUBCASE("a pedal that it holds")
    {
        test::letTimeGoBy(400);
        CHECK(rig.around().getNumChildComponents() == partsOfPage + 1); // The picture of the pedal.
        rig.moveOntoShelf(0);
        CHECK(rig.shelf().position() == 0);
        rig.releaseOnShelf();
        Song expected = before;
        REQUIRE(moveEffect(1, 0).change(expected).ok());
        CHECK(rig.now() == expected);
    }
    SUBCASE("a short touch")
    {
        rig.window.releaseAt(rig.shelf(), start, rig.time += 100);
        rig.settle();
        test::letTimeGoBy(400);
        CHECK(rig.around().getNumChildComponents() == partsOfPage);
        CHECK(rig.now() == before);
        CHECK(rig.shown() == "FX 2 Filter");
    }
}

TEST_CASE("on the shelf, the old place is dim, and each other one says whether the effect can come there")
{
    DragPage rig;
    rig.putAt(onMaster, Maximizer{});
    rig.press("FX 1-8 rack");
    rig.shelf().slideTo(0);
    const auto look = [&rig](int place) {
        auto& card = rig.cardAt(place);
        juce::Image image{juce::Image::ARGB, card.getWidth(), card.getHeight(), true, juce::SoftwareImageType{}};
        {
            juce::Graphics g{image};
            card.paintEntireComponent(g, false);
        }
        return image;
    };
    const auto pedal = look(0), empty = look(6);
    SUBCASE("a Filter")
    {
        rig.pickUpFromShelf(1);
        const auto canTake = look(0);
        CHECK_FALSE(isSame(canTake, pedal));
        CHECK_FALSE(isSame(look(6), empty));
        rig.moveOntoShelf(0);
        CHECK_FALSE(isSame(look(0), canTake)); // It says what comes there.
    }
    SUBCASE("a Maximizer")
    {
        rig.press("Master rack");
        rig.pickUpFromShelf(onMaster);
        CHECK(isSame(look(0), pedal));
        CHECK(isSame(look(6), empty));
    }
    rig.type(juce::KeyPress::escapeKey);
    CHECK(rig.cardAt(1).getAlpha() == 1.0f);
    CHECK(isSame(look(0), pedal));
    CHECK(isSame(look(6), empty));
}

TEST_CASE("the green place on the shelf has both names of the effect, as far as there is room for them")
{
    const mixer::DraggedEffect delay{.name = "Delay", .bothNames = "Lily Echo (Delay)"};
    CHECK(delay.namesInRoom(600) == "Lily Echo (Delay)");
    CHECK(delay.namesInRoom(120) == "Lily Echo\n(Delay)");
    CHECK(delay.namesInRoom(40) == "Delay");
    const mixer::DraggedEffect withoutPedal{.name = "Fuzz", .bothNames = "Fuzz"};
    CHECK(withoutPedal.namesInRoom(120) == "Fuzz");
}
