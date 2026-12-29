// Effects are dragged with the mouse from their places above the faders, and from their names beside the sends, to any
// other of these. Presses, movements and keys go the whole way through JUCE.

#include "PresetPage.h"
#include "controls/DragOnto.h"
#include "core/edit/MoveEffect.h"
#include "mixer/MixerBoard.h"

using namespace iconsequence;

namespace {
constexpr int onFourTracks = firstPlaceOf(Rack::group4), onEight = firstPlaceOf(Rack::group2);
constexpr int onMaster = firstPlaceOf(Rack::master);

// A Delay stands in FX 1, a Filter in FX 2 and FX 3, an EQ in FX 4 and a Pumper in FX 5. FX 6 to 8 are empty.
struct DragPage : test::PresetPage {
    const juce::ScopedValueSetter<bool (*)()> notLost{MouseCarry::isMouseLost, +[] { return false; }};
    mixer::MixerBoard& board = *all<mixer::MixerBoard>().front();

    const Song& now() const { return app.editor.song(); }

    juce::Rectangle<int> areaOf(int place)
    {
        const juce::Component* found = nullptr;
        for (const auto* button : all<juce::Button>())
            if (board.isParentOf(button) && button->getName() == mixer::nameOfPlace(place))
                found = button;
        REQUIRE(found != nullptr);
        return board.getLocalArea(found, found->getLocalBounds());
    }
    void moveTo(juce::Point<int> point)
    {
        window.dragTo(board, point.toFloat(), time += 20);
        settle();
    }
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
    void drag(int from, int to)
    {
        pickUp(from);
        moveTo(to);
        release(areaOf(to).getCentre());
    }
    juce::Image look(int place) { return board.createComponentSnapshot(areaOf(place)); }
    juce::Point<int> besideAllPlaces() { return {board.getWidth() / 2, board.getHeight() - 20}; }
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
    const int partsOfWindow = rig.window.getNumChildComponents();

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
    REQUIRE(rig.window.getNumChildComponents() == partsOfWindow + 1);
    const auto* picture = rig.window.getChildComponent(partsOfWindow);
    CHECK(picture->getHeight() * 2 == rig.card(1).getHeight());
    const auto canTake = rig.look(onMaster + 2);
    rig.moveTo(onMaster + 2);
    CHECK_FALSE(isSame(rig.look(onMaster + 2), canTake)); // It says what comes there.
    CHECK(rig.window.getLocalBounds().contains(picture->getBounds())); // Although Master is far to the right.
    const auto pointer = rig.window.getLocalPoint(&rig.board, rig.areaOf(onMaster + 2).getCentre());
    CHECK_FALSE(picture->getBounds().contains(pointer));

    rig.moveTo(rig.besideAllPlaces());
    CHECK(isSame(rig.look(onMaster + 2), canTake));
    rig.release(rig.besideAllPlaces());
    CHECK(rig.window.getNumChildComponents() == partsOfWindow);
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

TEST_CASE("the band on the pedal of an EQ and its large view go along when the EQ moves, also by Undo")
{
    DragPage rig;
    rig.slider("FX 4 EQ Band").setValue(3, juce::sendNotificationSync);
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
