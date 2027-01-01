// The row above the effects: which of them somebody touched last, and the ways to the others.

#include "EffectBarPage.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {
constexpr int bothFilters = 450; // How far the shelf is slid when the left parts of FX 2 and FX 3 are in view.
} // namespace

TEST_CASE("the row names the effect that somebody touched last")
{
    BarPage rig;
    REQUIRE(rig.shown() == "FX 1 Delay");

    SUBCASE("a press on a slider")
    {
        auto& cutoff = rig.slider("FX 2 Filter Cutoff");
        rig.clickAt(cutoff, cutoff.getLocalBounds().toFloat().getCentre());
        CHECK(rig.shown() == "FX 2 Filter");
    }
    SUBCASE("a press on a button")
    {
        rig.shelf().slideTo(bothFilters);
        rig.clickButton("FX 2 on");
        rig.settle();
        CHECK(rig.shown() == "FX 2 Filter");
    }
    SUBCASE("a click beside its controls")
    {
        rig.clickAt(rig.card(2), besideControls);
        CHECK(rig.shown() == "FX 2 Filter");
    }
    SUBCASE("a slow click beside its controls")
    {
        rig.window.pressAt(rig.card(2), besideControls, rig.time += 1000);
        rig.window.releaseAt(rig.card(2), besideControls, rig.time += 600);
        rig.settle();
        CHECK(rig.shown() == "FX 2 Filter");
    }
    SUBCASE("the wheel over a slider")
    {
        auto& cutoff = rig.slider("FX 2 Filter Cutoff");
        rig.turnWheelOver(cutoff);
        CHECK(rig.shown() == "FX 2 Filter");

        // At its end, too, where nothing changes any more.
        const auto turnsIt = [&] {
            const auto before = rig.workspace.songOnControls().effects;
            rig.turnWheelOver(cutoff);
            return rig.workspace.songOnControls().effects != before;
        };
        int turns = 0;
        while (turnsIt())
            REQUIRE(++turns < 1000);
        rig.shelf().slideTo(bothFilters);
        rig.clickAt(rig.card(3), besideControls);
        REQUIRE(rig.shown() == "FX 3 Filter");
        CHECK_FALSE(turnsIt());
        CHECK(rig.shown() == "FX 2 Filter");
    }
    SUBCASE("the keyboard")
    {
        rig.slider("FX 3 Filter Cutoff").grabKeyboardFocus();
        rig.settle();
        CHECK(rig.shown() == "FX 3 Filter");
        rig.shelf().slideTo(bothFilters);
        rig.clickAt(rig.card(2), besideControls); // The keyboard stays where it is.
        REQUIRE(rig.shown() == "FX 2 Filter");
        REQUIRE(rig.slider("FX 3 Filter Cutoff").hasKeyboardFocus(true));
        rig.type(juce::KeyPress::upKey);
        CHECK(rig.shown() == "FX 3 Filter");
    }
    SUBCASE("a change that comes from somewhere else, and its Undo")
    {
        rig.putEffect(3, TrackFilter{.isOn = false});
        CHECK(rig.shown() == "FX 3 Filter");
        rig.clickButton("FX 1 on");
        rig.settle();
        REQUIRE(rig.shown() == "FX 1 Delay");
        for (int step = 0; step < 2; ++step) {
            rig.workspace.undo();
            rig.settle();
        }
        CHECK(rig.shown() == "FX 3 Filter");
    }
}

TEST_CASE("what is no touch of an effect leaves the row as it is")
{
    BarPage rig;
    rig.clickAt(rig.card(2), besideControls);
    REQUIRE(rig.shown() == "FX 2 Filter");
    rig.shelf().slideTo(bothFilters);

    SUBCASE("a swipe that slides the shelf")
    {
        rig.shelf().isFinger = [](const auto&) { return true; };
        rig.dragToTheLeft(rig.card(3), besideControls);
        CHECK(rig.shelf().position() > bothFilters);
    }
    SUBCASE("the wheel beside the sliders")
    {
        rig.window.turnWheelAt(rig.card(3), besideControls, {0, -FaderMouse::oneNotch, false, false, false},
                               rig.time += 1000);
        rig.settle();
        CHECK(rig.shelf().position() > bothFilters);
    }
    SUBCASE("how much a track sends")
    {
        auto& send = rig.slider("Track 3 send to FX 1");
        rig.clickAt(send, send.getLocalBounds().toFloat().getCentre());
        rig.turnWheelOver(send);
        CHECK(rig.workspace.songOnControls().tracks[2].sends[0].value() > 0);
    }
    CHECK(rig.shown() == "FX 2 Filter");
}

TEST_CASE("the row has both names of each effect, and says when a place is empty")
{
    BarPage rig;
    for (const auto& kind : mixer::effectKinds()) {
        if (!canStandIn(kind.usual, Rack::tracks)) {
            rig.putOnMaster(1, kind.usual);
            CHECK(rig.inRowAfter(beforeName) == "Master 1 " + mixer::bothNamesOf(kind));
            continue;
        }
        rig.putEffect(8, kind.usual);
        CHECK(rig.inRowAfter(beforeName) == "FX 8 " + mixer::bothNamesOf(kind));
    }
    rig.putEffect(8, Compressor{});
    CHECK(rig.inRowAfter(beforeName) == "FX 8 Shark Bite (Compressor)");
    CHECK(rig.nameButton().getTooltip().startsWith("FX 8 - Shark Bite (Compressor)"));
    rig.putEffect(8, NoEffect{});
    CHECK(rig.shown() == "FX 8 empty");
}

TEST_CASE("the arrows go to each place in turn, also an empty one, and the shelf slides along")
{
    BarPage rig;
    const juce::StringArray places{"FX 1 Delay", "FX 2 Filter", "FX 3 Filter", "FX 4 EQ",
                                   "FX 5 empty", "FX 6 empty",  "FX 7 empty",  "FX 8 empty"};
    const auto checkPlace = [&](int place) {
        CAPTURE(place);
        CHECK(rig.shown() == places[place - 1]);
        letTimeGoBy(300);
        CHECK(rig.isWhole(place));
        CHECK(find(rig.page, previous).isEnabled() == (place > 1));
        CHECK(find(rig.page, next).isEnabled() == (place < 8));
    };
    const auto before = rig.app.editor.song();
    checkPlace(1);
    REQUIRE_FALSE(rig.isWhole(8));
    for (int place = 2; place <= 8; ++place) {
        rig.clickButton(next);
        checkPlace(place);
    }
    for (int place = 7; place >= 1; --place) {
        rig.clickButton(previous);
        checkPlace(place);
    }
    CHECK(rig.app.editor.song() == before);
}

TEST_CASE("the row belongs to the rack on the shelf, which keeps the effect that was touched last in it")
{
    BarPage rig;
    rig.putOnMaster(7, Reverb{});
    REQUIRE(rig.shown() == "Master 7 Reverb");
    rig.clickButton("FX 1-8 rack");
    CHECK(rig.shown() == "FX 1 Delay");
    rig.clickButton(next);
    REQUIRE(rig.shown() == "FX 2 Filter");

    rig.clickButton("Master rack");
    CHECK(rig.shown() == "Master 7 Reverb");
    rig.clickButton(next);
    CHECK(rig.shown() == "Master 8 empty");
    CHECK_FALSE(find(rig.page, next).isEnabled());
    for (const auto* place : {"Master 7 Reverb", "Master 6 empty", "Master 5 empty", "Master 4 empty",
             "Master 3 empty", "Master 2 empty", "Master 1 EQ"}) {
        rig.clickButton(previous);
        CHECK(rig.shown() == place);
    }
    CHECK_FALSE(find(rig.page, previous).isEnabled());

    rig.clickButton("FX 1-8 rack");
    CHECK(rig.shown() == "FX 2 Filter");
    rig.clickButton("Master rack");
    CHECK(rig.shown() == "Master 1 EQ");
}

TEST_CASE("the arrows stay within the eight places of four tracks, and each four tracks keep their own")
{
    BarPage rig;
    rig.putAt(firstPlaceOf(Rack::group2) + 1, TrackFilter{});
    CHECK(rig.shown() == "Tracks 5-8 FX 2 Filter");
    for (int number = 3; number <= 8; ++number) {
        rig.clickButton(next);
        CHECK(rig.shown() == "Tracks 5-8 FX " + juce::String(number) + " empty");
    }
    CHECK_FALSE(find(rig.page, next).isEnabled());

    rig.clickButton("Tracks 9-12 rack");
    CHECK(rig.shown() == "Tracks 9-12 FX 1 empty");
    CHECK_FALSE(find(rig.page, previous).isEnabled());
    rig.clickButton(next);
    CHECK(rig.shown() == "Tracks 9-12 FX 2 empty");

    rig.clickButton("Tracks 5-8 rack");
    CHECK(rig.shown() == "Tracks 5-8 FX 8 empty");
    for (int number = 7; number >= 4; --number) {
        rig.clickButton(previous);
        CHECK(rig.shown() == "Tracks 5-8 FX " + juce::String(number) + " empty");
    }
    for (const auto* place : {"Tracks 5-8 FX 3 empty", "Tracks 5-8 FX 2 Filter", "Tracks 5-8 FX 1 empty"}) {
        rig.clickButton(previous);
        CHECK(rig.shown() == place);
    }
    CHECK_FALSE(find(rig.page, previous).isEnabled());
}

TEST_CASE("both names of each effect have room below the longest name of a place, which the tooltip has in full")
{
    BarPage rig;
    const int place = firstPlaceOf(Rack::group4) + 3;
    for (const auto& kind : mixer::effectKinds()) {
        CAPTURE(kind.name);
        rig.putAt(place, kind.usual);
        CHECK(rig.shown() == "Tracks 13-16 FX 4 " + juce::String(kind.name));
        CHECK(rig.nameButton().getTooltip().contains("Tracks 13-16 FX 4"));
        const auto columns = rig.drawn();
        CHECK(columns.getLength() > rig.nameButton().getWidth() / 5); // How wide the letters are is up to the font.
        CHECK(columns.getStart() >= 4);
        CHECK(columns.getEnd() <= rig.nameButton().getWidth() - 4);
    }
}

TEST_CASE("the row goes along when a name or Undo brings the other rack")
{
    BarPage rig;
    rig.putOnMaster(2, TrackFilter{});
    CHECK(rig.shown() == "Master 2 Filter");
    rig.clickButton("Show FX 4 Voodoo FX 3000 (EQ)");
    rig.settle();
    CHECK(rig.shown() == "FX 4 EQ");
    rig.clickButton("Show Master 2 Hot Toad (Filter)");
    rig.settle();
    CHECK(rig.shown() == "Master 2 Filter");

    rig.clickButton("FX 1-8 rack");
    REQUIRE(rig.shown() == "FX 4 EQ");
    rig.workspace.undo(); // Takes the Filter out of Master.
    rig.settle();
    CHECK(rig.shown() == "Master 2 empty");
}

TEST_CASE("the name leads back to an effect that has slid out of view, and a name beside the sends to another one")
{
    BarPage rig;
    rig.shelf().slideTo(10'000);
    REQUIRE_FALSE(rig.isWhole(1));
    rig.clickButton("Effect: FX 1 Lily Echo (Delay)");
    letTimeGoBy(300);
    CHECK(rig.isWhole(1));
    rig.clickButton("Show FX 4 Voodoo FX 3000 (EQ)");
    letTimeGoBy(300);
    CHECK(rig.shown() == "FX 4 EQ");
    CHECK(rig.isWhole(4));
}

TEST_CASE("a large view stays open while the arrows and the name go to other effects")
{
    BarPage rig;
    rig.clickButton("Edit FX 2");
    rig.settle();
    REQUIRE(rig.isLargeViewOpen());
    CHECK(rig.shown() == "FX 2 Filter");
    for (const auto* place : {"FX 3 Filter", "FX 4 EQ", "FX 5 empty"}) {
        rig.clickButton(next);
        CHECK(rig.shown() == place);
        CHECK(rig.isLargeViewOpen());
    }
    rig.shelf().slideTo(0);
    REQUIRE_FALSE(rig.isWhole(5));
    rig.clickButton("Effect: FX 5 empty");
    letTimeGoBy(300);
    CHECK(rig.isWhole(5));
    CHECK(rig.isLargeViewOpen());
}

TEST_CASE("the large view of an EQ stays open as well, and the row names the effect that the arrows choose")
{
    BarPage rig;
    find(rig.page, "Edit FX 4").onClick();
    rig.settle();
    REQUIRE(rig.isLargeViewOpen());
    CHECK(rig.shown() == "FX 4 EQ");
    rig.clickButton(previous);
    CHECK(rig.shown() == "FX 3 Filter");
    CHECK(rig.isLargeViewOpen());
    letTimeGoBy(300);
    CHECK(rig.isWhole(3));
}

TEST_CASE("each song keeps the effect that was touched last, also when the mixer opens again")
{
    BarPage rig;
    rig.clickButton(next);
    rig.clickButton(next);
    REQUIRE(rig.shown() == "FX 3 Filter");
    rig.openOrCloseMixer();
    rig.openOrCloseMixer();
    CHECK(rig.shown() == "FX 3 Filter");

    const auto first = rig.app.editor.song();
    auto other = first;
    other.identity = Identity{};
    other.effects[2] = Delay{}; // As if only this had changed.
    REQUIRE(rig.workspace.openSong(other).ok());
    rig.settle();
    CHECK(rig.shown() == "FX 1 Delay");
    REQUIRE(rig.workspace.openSong(first).ok());
    rig.settle();
    CHECK(rig.shown() == "FX 3 Filter");
}

TEST_CASE("the keyboard touches no effect of a song that comes into view, wherever it goes then")
{
    BarPage rig;
    const auto first = rig.app.editor.song();
    auto other = first;
    other.identity = Identity{};
    const auto openSong = [&rig](const Song& song) {
        REQUIRE(rig.workspace.openSong(song).ok());
        rig.settle();
    };
    SUBCASE("from a slider whose effect is another one there")
    {
        other.effects[2] = Eq{};
        openSong(other);
        rig.clickAt(rig.card(2), besideControls);
        REQUIRE(rig.shown() == "FX 2 Filter");
        openSong(first);
        rig.shelf().slideTo(bothFilters);
        auto& cutoff = rig.slider("FX 3 Filter Cutoff");
        rig.clickAt(cutoff, cutoff.getLocalBounds().toFloat().getCentre());
        REQUIRE(cutoff.hasKeyboardFocus(true));
    }
    SUBCASE("from the settings of a large view")
    {
        openSong(other);
        rig.clickAt(rig.card(2), besideControls);
        REQUIRE(rig.shown() == "FX 2 Filter");
        openSong(first);
        rig.pressWithReturn("Edit FX 4");
        rig.settle();
        REQUIRE(rig.shown() == "FX 4 EQ");
    }
    openSong(other);
    CHECK(rig.shown() == "FX 2 Filter");
    rig.type(juce::KeyPress::tabKey); // From here on, it counts again.
    rig.settle();
    CHECK(rig.shown() != "FX 2 Filter");
}

TEST_CASE("the keyboard goes to the name when the arrow that has it turns gray")
{
    BarPage rig;
    rig.clickButton(next);
    REQUIRE(rig.shown() == "FX 2 Filter");
    rig.pressWithReturn(previous);
    CHECK(rig.shown() == "FX 1 Delay");
    CHECK(find(rig.page, "Effect: FX 1 Lily Echo (Delay)").hasKeyboardFocus(false));
}
