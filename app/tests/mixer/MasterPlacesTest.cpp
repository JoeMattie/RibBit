// The eight places for effects of Master: in its strip on the mixer, and on the shelf, where a button chooses between
// them and FX 1 to 8.

#include "EqRig.h"
#include "FaderMouse.h"
#include "RackRig.h"
#include "SentViewRig.h"
#include "mixer/EchoPicture.h"
#include "mixer/FilterCurve.h"
#include "mixer/WavePicture.h"
#include "mixer/pedals/ConsoleFuzz.h"
#include "mixer/pedals/GrandTouringAmp.h"
#include "mixer/pedals/HotRodDrive.h"

using namespace iconsequence;
using test::FaderMouse;

namespace {
// All places count from 1, as on screen. Those of Master are empty at first, unlike in a new song.
struct MasterRig : test::RackRig {
    MasterRig()
    {
        Song song = songWithFourPatterns();
        song.masterEffects = {};
        openSong(song);
    }

    void put(int place, const Effect& effect) { change(setMasterEffect(place - 1, effect)); }
    void choose(const juce::String& kind, int place) { chooseAbove("Master " + juce::String(place), kind); }
    const Effect& effect(int place) const { return song().masterEffects[static_cast<size_t>(place - 1)]; }
    mixer::SliderBox& setting(int place, const juce::String& name)
    {
        return test::find<mixer::SliderBox>(*panel, "Master " + juce::String(place) + " " + name);
    }
};

const juce::StringArray ofTracks{"FX 1", "FX 2", "FX 3", "FX 4", "FX 5", "FX 6", "FX 7", "FX 8"};
const juce::StringArray ofMaster{"Master 1", "Master 2", "Master 3", "Master 4",
                                 "Master 5", "Master 6", "Master 7", "Master 8"};

juce::Component& placeInStrip(MasterRig& rig, const juce::String& title)
{
    return test::find<juce::Button>(rig.board(), title);
}
} // namespace

TEST_CASE("in a new song, the EQ of Master shows the tones of the whole song, and it can go like any other effect")
{
    MasterRig rig;
    rig.openSong(songWithFourPatterns());
    const Song before = rig.song();
    CHECK(rig.namesOnShelf() == ofTracks);
    rig.press("Show Master 1 Voodoo FX 3000 (EQ)");
    test::letTimeGoBy(1000);
    CHECK(rig.namesOnShelf() == ofMaster);
    CHECK(rig.isWhole("Master 1"));
    rig.press("Edit Master 1");
    CHECK(rig.app.engine.watchedSound().place() == effectPlaceCount);
    CHECK(rig.song() == before);
    CHECK_FALSE(rig.app.editor.canUndo());

    rig.press("Back to all effects");
    rig.press("Remove Master 1");
    CHECK(rig.effect(1) == Effect{NoEffect{}});
    rig.app.workspace.undo();
    CHECK(rig.song() == before);
}

TEST_CASE("an effect chosen above Master is an effect of the song, and Undo takes it out again")
{
    MasterRig rig;
    const Song before = rig.song();
    rig.choose("EQ", 1);
    CHECK(rig.effect(1) == Effect{Eq{}});
    Song expected = before;
    expected.masterEffects[0] = Eq{};
    CHECK(rig.song() == expected);
    CHECK(rig.card("Master 1").isVisible());
    CHECK(placeInStrip(rig, "Show Master 1 Voodoo FX 3000 (EQ)").isVisible());

    rig.app.workspace.undo();
    rig.settle();
    CHECK(rig.song() == before);
    CHECK(test::find(rig.card("Master 1"), "Add an effect to Master 1").isVisible());
    CHECK(placeInStrip(rig, "Add an effect to Master 1").isVisible());
}

TEST_CASE("the list of effects does not take the place of what Undo has brought back in the meantime")
{
    MasterRig rig;
    test::ListsInside lists{rig.content};
    test::find(rig.board(), "Add an effect to Master 3").onClick();
    REQUIRE(rig.app.workspace.change(setMasterEffect(2, Reverb{}))); // The mixer has not heard of it yet.
    lists.choose("Delay");
    rig.settle();
    CHECK(rig.effect(3) == Effect{Reverb{}});
}

TEST_CASE("a list of effects that was open when another song came puts nothing into that song")
{
    MasterRig rig;
    const Song untouched = songWithFourPatterns();
    test::ListsInside lists{rig.content};
    for (const bool isOfMaster : {true, false}) {
        CAPTURE(isOfMaster);
        const auto& plus = isOfMaster ? test::find(rig.board(), "Add an effect to Master 3")
                                      : test::find(*rig.panel, "Add an effect to FX 2");
        const auto openList = [&] {
            plus.onClick();
            REQUIRE(lists.has("Delay"));
            REQUIRE(rig.app.workspace.openSong(songWithFourPatterns()).ok());
        };
        openList(); // The mixer hears of the other song only when an effect is chosen.
        lists.choose("Delay");
        rig.settle();
        test::letTimeGoBy(300);
        CHECK(rig.song() == untouched);

        openList();
        rig.settle(); // Without a wait, or JUCE closes the list by itself, because the tests run in the background.
        rig.settle();
        CHECK_FALSE(lists.has("Delay"));
        CHECK(rig.song() == untouched);

        plus.onClick(); // The next one works as ever.
        lists.choose("Delay");
        rig.settle();
        CHECK(rig.song() != untouched);
    }
}

TEST_CASE("the keyboard goes to the first control of an effect that it has put on Master")
{
    MasterRig rig;
    struct Choice {
        juce::String kind, firstControl;
    };
    int number = 0;
    for (const auto& [kind, firstControl] :
         {Choice{"Reverb", "Length"}, {"Compressor", "Threshold"}, {"EQ", "Band"}, {"Tube drive", "Drive"}}) {
        CAPTURE(kind);
        const juce::String place = "Master " + juce::String(++number);
        auto& plus = placeInStrip(rig, "Add an effect to " + place);
        plus.grabKeyboardFocus();
        REQUIRE(plus.hasKeyboardFocus(false));
        rig.choose(kind, number);
        test::letTimeGoBy(1000);
        const auto* focused = juce::Component::getCurrentlyFocusedComponent();
        REQUIRE(focused != nullptr);
        CHECK(focused->getTitle() == place + " " + kind + " " + firstControl);
        CHECK(rig.isWhole(place));
    }
}

TEST_CASE("the keyboard stays where it is after a choice for Master with the mouse, or one that is refused")
{
    MasterRig rig;
    auto& plus = placeInStrip(rig, "Add an effect to Master 1");
    plus.grabKeyboardFocus();
    rig.choose("Delay", 2); // A press with the mouse does not bring the keyboard to a place of Master.
    CHECK(rig.effect(2) == Effect{Delay{}});
    CHECK(plus.hasKeyboardFocus(false));

    rig.putArmedNote();
    plus.grabKeyboardFocus();
    rig.choose("Delay", 1);
    CHECK(rig.effect(1) == Effect{NoEffect{}});
    CHECK(plus.hasKeyboardFocus(false));
}

TEST_CASE("the name of each place and the effect name when it fits stand clear of the controls")
{
    MasterRig rig;
    const auto check = [&](const mixer::EffectKind& kind, const juce::String& place, const juce::String& onPedal) {
        CAPTURE(place);
        auto& card = rig.card(place);
        const auto title = card.titleNow();
        if (title.place.isEmpty()) // Dolphins do not say where they swim.
            return;
        const auto widthOf = juce::GlyphArrangement::getStringWidthInt;
        CHECK(widthOf(look::font::heading(), onPedal) <= title.place.getWidth());
        const int width = widthOf(look::font::label(), title.nameOfKind);
        CHECK(width <= title.kind.getWidth());
        const auto words = title.place.getUnion(title.kind.withWidth(width));
        CHECK(card.getLocalBounds().contains(words));
        const auto letters = words.reduced(0, 2); // They do not fill the height of their line.
        const auto& remove = test::find(card, "Remove " + place);
        CHECK_FALSE(card.getLocalArea(&remove, remove.getLocalBounds()).intersects(letters));
        const auto pedal = mixer::pedalOf(kind);
        if (pedal != nullptr && pedal->hatch)
            CHECK_FALSE(pedal->hatch->face.intersects(letters));
        if (pedal != nullptr && pedal->compare)
            CHECK_FALSE(pedal->compare->field.intersects(letters));
        if (pedal != nullptr && !pedal->readout.isEmpty())
            CHECK_FALSE(pedal->readout.intersects(letters));
        const juce::String effectName{kind.name};
        if (effectName == "Tube drive") {
            const bool fits = widthOf(look::font::label(), "Drive") <= title.kind.getWidth();
            CHECK(title.nameOfKind == (fits ? "Drive" : ""));
            if (onPedal == "FX 4")
                CHECK(fits);
        } else if (effectName != "EQ" || onPedal != "13-16 FX 4") {
            CHECK(title.nameOfKind.isNotEmpty());
        }
        for (const auto& each : card.rackButtons())
            if (each.button.isShowing())
                CHECK_FALSE(card.getLocalArea(&each.button, each.button.getLocalBounds()).intersects(letters));
        for (const auto& each : card.boxes())
            if (each.box.isShowing())
                CHECK_FALSE(card.getLocalArea(&each.box, each.box.getLocalBounds()).intersects(letters));
    };
    for (const auto& kind : mixer::effectKinds()) {
        const juce::String name{kind.name};
        CAPTURE(name);
        rig.put(4, kind.usual); // It has the widest number.
        check(kind, "Master 4", "Master 4");
        rig.change(setEffectAt(firstPlaceOf(Rack::group4) + 3, kind.usual)); // And the longest name of all.
        check(kind, "Tracks 13-16 FX 4", "13-16 FX 4");
        if (!canStandIn(kind.usual, Rack::tracks))
            continue;
        rig.change(setEffect(3, kind.usual));
        check(kind, "FX 4", "FX 4");
    }
}

TEST_CASE("the mixer opens with FX 1 to 8, and a button shows all places of Master instead, the empty ones with a plus")
{
    MasterRig rig;
    for (const int place : {8, 6, 4})
        rig.put(place, Reverb{});
    rig.put(2, Compressor{});
    rig.showRack("FX 1-8");
    rig.closeAndOpenMixer();
    CHECK(rig.namesOnShelf() == ofTracks);
    CHECK(rig.isChosen("FX 1-8"));
    CHECK_FALSE(rig.isChosen("Master"));

    const Song before = rig.song();
    rig.showRack("Master");
    CHECK(rig.namesOnShelf() == ofMaster);
    CHECK(rig.isChosen("Master"));
    CHECK_FALSE(rig.isChosen("FX 1-8"));
    for (int place = 1; place <= masterPlaceCount; ++place) {
        CAPTURE(place);
        const auto name = "Master " + juce::String(place);
        const auto& plus = test::find(rig.card(name), "Add an effect to " + name);
        CHECK(plus.isVisible() == (place % 2 == 1));
        if (place > 1)
            CHECK(rig.onShelf("Master " + juce::String(place - 1)).getEnd() < rig.onShelf(name).getStart());
    }
    rig.showRack("FX 1-8");
    CHECK(rig.namesOnShelf() == ofTracks);

    // The choice is no change of the song, so Undo takes back what came before it.
    CHECK(rig.song() == before);
    rig.app.workspace.undo();
    CHECK(rig.effect(2) == Effect{NoEffect{}});
}

TEST_CASE("a place above Master and a name beside the sends bring their rack and show the effect")
{
    MasterRig rig;
    rig.fillRack();
    for (const int place : {1, 2, 3})
        rig.put(place, Compressor{});
    rig.showRack("FX 1-8");
    const Song before = rig.song();

    rig.press("Show Master 3 Shark Bite (Compressor)");
    test::letTimeGoBy(1000);
    CHECK(rig.namesOnShelf() == ofMaster);
    CHECK(rig.isWhole("Master 3"));

    rig.press("Show FX 8 Hot Toad (Filter)");
    test::letTimeGoBy(1000);
    CHECK(rig.namesOnShelf() == ofTracks);
    CHECK(rig.isWhole("FX 8"));

    { // Without a choice from the list, nothing is new but the rack.
        test::ListsInside lists{rig.content};
        test::find(rig.board(), "Add an effect to Master 4").onClick();
        rig.settle();
        CHECK(lists.has("Delay"));
        CHECK(rig.namesOnShelf() == ofMaster);
    }
    CHECK(rig.song() == before);
}

TEST_CASE("the keyboard goes from a place to the pedal whose large view hides the places")
{
    for (const auto* place : {"FX 2", "Tracks 1-4 FX 2", "Master 2"}) {
        CAPTURE(place);
        MasterRig rig;
        rig.put(1, TrackFilter{});
        auto& button = rig.inColumn(place);
        button.grabKeyboardFocus();
        REQUIRE(button.hasKeyboardFocus(false));
        rig.showRack("Master");
        CHECK(button.hasKeyboardFocus(false));
        rig.press("Edit Master 1");
        CHECK(rig.card("Master 1").hasKeyboardFocus(true));
        CHECK_FALSE(button.isShowing());
    }
}

TEST_CASE("Undo of an effect in the other rack brings that rack, and the keyboard is not left on what has gone")
{
    MasterRig rig;
    rig.put(1, TrackFilter{});
    FaderMouse{rig.setting(1, "Filter Cutoff")}.dragBy({-40, 0});
    rig.settle();
    REQUIRE(rig.effect(1) != Effect{TrackFilter{}});
    rig.showRack("FX 1-8");
    auto& on = test::find(*rig.panel, "FX 1 on"); // Of the delay in a new song.
    on.grabKeyboardFocus();
    REQUIRE(on.hasKeyboardFocus(false));
    rig.app.workspace.undo();
    rig.settle();
    CHECK(rig.effect(1) == Effect{TrackFilter{}});
    CHECK(rig.namesOnShelf() == ofMaster);
    CHECK(test::find(*rig.panel, "Master rack").hasKeyboardFocus(false));
}

TEST_CASE("the button of a rack keeps the keyboard")
{
    MasterRig rig;
    auto& button = test::find(*rig.panel, "Master rack");
    button.grabKeyboardFocus();
    REQUIRE(button.hasKeyboardFocus(false));
    rig.showRack("Master");
    CHECK(button.hasKeyboardFocus(false));
}

TEST_CASE("each of two songs keeps its own rack while the mixer is open, and another one begins with FX 1 to 8")
{
    MasterRig rig;
    const Song a = rig.song();
    Song b = a, c = a;
    b.identity = Identity{};
    c.identity = Identity{};
    rig.showRack("Master");
    rig.openSong(b);
    CHECK(rig.namesOnShelf() == ofTracks);
    CHECK(rig.isChosen("FX 1-8"));
    rig.openSong(a);
    CHECK(rig.namesOnShelf() == ofMaster);
    CHECK(rig.isChosen("Master"));
    rig.openSong(c);
    CHECK(rig.namesOnShelf() == ofTracks);
}

TEST_CASE("each rack of each song comes back where it was slid to, also when the mixer opens again")
{
    MasterRig rig;
    rig.fillRack();
    for (const int place : {1, 2, 3, 4})
        rig.put(place, Compressor{});
    const Song first = rig.song();
    Song second = first;
    second.identity = Identity{};
    const auto slideBoth = [&](int ofFirstRack, int ofSecondRack) {
        rig.showRack("FX 1-8");
        rig.shelf().slideTo(ofFirstRack);
        rig.showRack("Master");
        rig.shelf().slideTo(ofSecondRack);
    };
    const auto check = [&](int inFirstRack, int inSecondRack) {
        rig.showRack("FX 1-8");
        CHECK(rig.shelf().position() == inFirstRack);
        rig.showRack("Master");
        CHECK(rig.shelf().position() == inSecondRack);
    };
    slideBoth(900, 300);
    rig.openSong(second);
    check(0, 0);
    slideBoth(200, 700);
    rig.openSong(first);
    check(900, 300);
    rig.closeAndOpenMixer();
    CHECK(rig.namesOnShelf() == ofMaster);
    check(900, 300);
    rig.openSong(second);
    check(200, 700);
}

TEST_CASE("the buttons of the racks stay as long as the shelf does, also with a large view")
{
    MasterRig rig;
    rig.put(1, TrackFilter{});
    rig.put(2, Eq{});
    auto& master = test::find(*rig.panel, "Master rack");
    const auto placeOfButton = [&] { return rig.content.getLocalArea(&master, master.getLocalBounds()); };
    const auto isViewOpen = [&] { return test::find(rig.board(), "Back to all effects").isVisible(); };
    const auto before = placeOfButton();
    for (const auto* opens : {"Edit Master 1", "Edit Master 2"})
        for (const auto* rack : {"Master", "FX 1-8"}) {
            CAPTURE(opens);
            CAPTURE(rack);
            rig.showRack("Master");
            rig.press(opens);
            REQUIRE(isViewOpen());
            CHECK(master.isShowing());
            CHECK(placeOfButton() == before);
            CHECK(rig.namesOnShelf() == ofMaster);
            rig.showRack(rack);
            CHECK(isViewOpen());
            CHECK(placeOfButton() == before);
            CHECK(rig.namesOnShelf() == (juce::String{rack} == "Master" ? ofMaster : ofTracks));
            rig.press("Back to all effects");
            CHECK_FALSE(isViewOpen());
        }
}

TEST_CASE("Undo in the other rack brings that rack, and does not take a large view away")
{
    MasterRig rig;
    rig.put(1, Delay{});
    rig.change(setEffect(0, TrackFilter{}));
    rig.press("Edit FX 1");
    REQUIRE(test::find(rig.board(), "Back to all effects").isVisible());
    rig.put(1, NoEffect{}); // Like Undo, this comes from outside of the mixer.
    CHECK(test::find(rig.board(), "Back to all effects").isVisible());
    CHECK(rig.namesOnShelf() == ofMaster);
}

TEST_CASE("a finger can hit each button of the racks, and the shelf begins beside them")
{
    MasterRig rig;
    const auto shelf = rig.shelf().getBounds();
    CHECK(rig.panel->getLocalBounds().contains(shelf));
    std::vector<juce::Rectangle<int>> buttons;
    for (const auto rack : allRacks) {
        const auto name = mixer::nameOf(rack);
        CAPTURE(name);
        auto& button = rig.buttonOf(rowOfGroup(rack) ? "Tracks " + name : name);
        const auto label = rack == Rack::tracks ? "SENDS" : name;
        CHECK(button.getButtonText() == label);
        const auto area = rig.panel->getLocalArea(&button, button.getLocalBounds());
        CHECK(area.getWidth() >= look::size::touchTarget);
        CHECK(area.getHeight() >= look::size::touchTarget);
        CHECK(rig.panel->getLocalBounds().contains(area));
        CHECK(area.getRight() < shelf.getX());
        for (const auto& other : buttons)
            CHECK_FALSE(area.intersects(other));
        buttons.push_back(area);
        constexpr int besideWord = 3;
        CHECK(juce::GlyphArrangement::getStringWidthInt(look::font::label(), label) <= area.getWidth() - 2 * besideWord);
    }
}

TEST_CASE("the column of Master has a frame while its effects are on the shelf, also below a large view")
{
    MasterRig rig;
    rig.put(1, TrackFilter{});
    const auto strip = rig.fader("Master").getParentComponent()->getBounds();
    const auto isGreenAt = [&](int y) { // At both sides of the strip.
        const auto picture = rig.board().createComponentSnapshot(rig.board().getLocalBounds());
        const auto isGreen = [&](int x) { return test::isNear(picture.getPixelAt(x, y), look::colour::active); };
        const bool isAtLeft = isGreen(strip.getX() + 1);
        CHECK(isGreen(strip.getRight() - 1) == isAtLeft);
        return isAtLeft;
    };
    const int nearTop = 60, nearBottom = 300;
    CHECK(isGreenAt(nearTop));
    CHECK(isGreenAt(nearBottom));
    rig.press("Edit Master 1");
    CHECK_FALSE(isGreenAt(nearTop)); // The picture is there.
    CHECK(isGreenAt(nearBottom));
    rig.showRack("FX 1-8");
    CHECK_FALSE(isGreenAt(nearTop));
    CHECK_FALSE(isGreenAt(nearBottom));
}

TEST_CASE("a place of Master says what stands there, and whether that is off")
{
    MasterRig rig;
    rig.put(1, TrackFilter{});
    CHECK(placeInStrip(rig, "Show Master 1 Hot Toad (Filter)").isVisible());
    rig.change(switchMasterEffect(0, false));
    auto& place = dynamic_cast<juce::Button&>(placeInStrip(rig, "Show Master 1 Hot Toad (Filter), off"));
    rig.put(1, Pumper{});
    CHECK(place.getTitle() == "Show Master 1 Dolphin Jumper (Pumper)");
    CHECK(rig.card("Master 1").getTooltip() ==
          look::withHeader("MASTER 1 - Dolphin Jumper (Pumper)", "The whole song goes through this effect"));
    rig.put(1, NoEffect{});
    CHECK(place.getTitle() == "Add an effect to Master 1");
}

TEST_CASE("the name of each kind of effect has room in each place")
{
    MasterRig rig;
    const auto font = look::font::label().boldened();
    for (const auto* place : {"Master 8", "FX 8", "Tracks 1-4 FX 4"}) {
        CAPTURE(place);
        auto room = placeInStrip(rig, juce::String{"Add an effect to "} + place).getLocalBounds().reduced(3);
        if (juce::String{place} == "FX 8")
            room.removeFromLeft(13); // For the number.
        for (const auto& kind : mixer::effectKinds()) {
            const juce::String name = kind.shortName != nullptr ? kind.shortName : kind.name;
            CAPTURE(name);
            CHECK(juce::GlyphArrangement::getStringWidth(font, name) <= static_cast<float>(room.getWidth()));
        }
        CHECK(font.getHeight() <= static_cast<float>(room.getHeight()));
    }
}

TEST_CASE("each place of FX 1 to 8 and of Master is as high as the sends to the FX with its number, and beside them")
{
    MasterRig rig;
    const auto rowOf = [&](const juce::Component& box) {
        return rig.board().getLocalArea(&box, box.getLocalBounds()).getVerticalRange();
    };
    for (int place = 1; place <= masterPlaceCount; ++place) {
        CAPTURE(place);
        const juce::String number{place};
        for (const auto* rack : {"FX ", "Master "})
            CHECK(rowOf(rig.inColumn(rack + number)) == rowOf(rig.send(1, place)));
    }
}

TEST_CASE("all eight places of Master can be filled from the strip, and the last effect works like the first")
{
    MasterRig rig;
    const juce::StringArray kinds{"EQ",      "Compressor", "Filter", "Tube drive",
                                  "Tremolo", "Reverb",     "Delay",  "Maximizer"};
    for (int place = 1; place <= masterPlaceCount; ++place)
        rig.choose(kinds[place - 1], place);
    test::letTimeGoBy(1000);
    CHECK(rig.isWhole("Master 8"));
    rig.setting(8, "Maximizer Loudness").setValue(19, juce::sendNotificationSync);
    rig.settle();
    CHECK(rig.effect(8) == Effect{Maximizer{.loudness = MaximizerLoudness{19}}});
    CHECK(rig.effect(7) == Effect{Delay{}});

    const Song before = rig.song();
    test::find(*rig.panel, "Remove Master 8").onClick();
    rig.settle();
    CHECK(rig.effect(8) == Effect{NoEffect{}});
    CHECK(placeInStrip(rig, "Add an effect to Master 8").isVisible());
    rig.app.workspace.undo();
    rig.settle();
    CHECK(rig.song() == before);
}

TEST_CASE("a Maximizer is in the list of Master, and not in that of FX 1 to 8, where it would come too late")
{
    MasterRig rig;
    {
        test::ListsInside lists{rig.content};
        test::find(rig.content, "Add an effect to FX 5").onClick();
        CHECK(lists.has("Compressor"));
        CHECK_FALSE(lists.has("Maximizer"));
        lists.choose("Pumper");
        rig.settle();
        CHECK(rig.song().effects[4] == Effect{Pumper{}});
    }
    rig.choose("Maximizer", 2);
    CHECK(rig.effect(2) == Effect{Maximizer{}});
    CHECK(placeInStrip(rig, "Show Master 2 Chick (Maximizer)").isVisible());

    const auto text = [&](const juce::String& name) {
        auto& box = rig.setting(2, "Maximizer " + name);
        CHECK((box.isVisible() && box.getParentComponent()->isVisible()));
        return box.getTextFromValue(box.getValue());
    };
    const auto minus = juce::String::charToString(0x2212);
    CHECK(text("Loudness") == "+6.0 dB");
    CHECK(text("Ceiling") == minus + "1.0 dB");
    CHECK(text("Release") == "150 ms");
    rig.setting(2, "Maximizer Loudness").setValue(19, juce::sendNotificationSync);
    rig.setting(2, "Maximizer Ceiling").setValue(-6, juce::sendNotificationSync);
    rig.setting(2, "Maximizer Release").setValue(0, juce::sendNotificationSync);
    rig.settle();
    CHECK(rig.effect(2) == Effect{Maximizer{MaximizerLoudness{19}, MaximizerCeiling{-6}, MaximizerRelease{10}}});
    CHECK(text("Loudness") == "+9.5 dB");
    CHECK(text("Release") == "10 ms");
}

TEST_CASE("a Tube drive can stand on Master, with its place on the pedal and both names on the strip")
{
    MasterRig rig;
    rig.choose("Tube drive", 4);
    rig.setting(4, "Tube drive Drive").setValue(75, juce::sendNotificationSync);
    rig.settle();
    CHECK(rig.effect(4) == Effect{TubeDrive{.drive = TubeDriveAmount{75}}});
    CHECK(placeInStrip(rig, "Show Master 4 Hot Rod (Tube drive)").isVisible());

    const auto title = rig.card("Master 4").titleNow();
    CHECK(juce::GlyphArrangement::getStringWidthInt(look::font::heading(), "Master 4") <= title.place.getWidth());
    CHECK(title.place.getRight() <= title.kind.getX());
    CHECK(title.kind.getRight() == mixer::hotRodDrive()->kind.getRight());
}

TEST_CASE("an Amp can stand on Master, and the strip says so, because its pedal shows no place")
{
    MasterRig rig;
    rig.choose("Amp", 4);
    rig.setting(4, "Amp Gain").setValue(75, juce::sendNotificationSync);
    rig.settle();
    CHECK(rig.effect(4) == Effect{Amp{.gain = AmpGain{75}}});
    CHECK(placeInStrip(rig, "Show Master 4 Grand Touring (Amp)").isVisible());
    CHECK(mixer::grandTouringAmp()->place.isEmpty());
    CHECK(rig.card("Master 4").getTooltip() ==
          look::withHeader("MASTER 4 - Grand Touring (Amp)", "The whole song goes through this effect"));
}

TEST_CASE("a Fuzz can stand on Master, and Master 4 Fuzz has room on its pedal")
{
    MasterRig rig;
    rig.choose("Fuzz", 4);
    rig.setting(4, "Fuzz Fuzz").setValue(75, juce::sendNotificationSync);
    rig.setting(4, "Fuzz Octave").setValue(60, juce::sendNotificationSync);
    rig.setting(4, "Fuzz Starve").setValue(45, juce::sendNotificationSync);
    rig.settle();
    CHECK(rig.effect(4) ==
          Effect{Fuzz{.fuzz = FuzzAmount{75}, .octave = FuzzOctave{60}, .starve = FuzzStarve{45}}});
    CHECK(placeInStrip(rig, "Show Master 4 16-Bit Master (Fuzz)").isVisible());
    for (const char* name : {"Octave", "Starve"})
        CHECK(rig.setting(4, juce::String{"Fuzz "} + name).getTooltip().isNotEmpty());

    const auto design = mixer::consoleFuzz();
    const auto widthOf = juce::GlyphArrangement::getStringWidth;
    const auto name = widthOf(look::font::heading(), "Master 4"), kind = widthOf(look::font::label(), "Fuzz");
    constexpr float between = 6;
    CHECK(name + between + kind <= static_cast<float>(design->place.getWidth() + design->kind.getWidth()));
}

TEST_CASE("a Gate can stand on Master, and no text of it speaks only of a track")
{
    MasterRig rig;
    rig.choose("Gate", 3);
    rig.setting(3, "Gate Threshold").setValue(-30, juce::sendNotificationSync);
    rig.settle();
    CHECK(rig.effect(3) == Effect{Gate{.threshold = GateThreshold{-30}}});
    CHECK(placeInStrip(rig, "Show Master 3 The Black (Gate)").isVisible());
    for (const char* name : {"Threshold", "Attack", "Hold", "Release", "Range"}) { // Sidechain names a track.
        const auto tip = rig.setting(3, juce::String{"Gate "} + name).getTooltip();
        CAPTURE(tip);
        CHECK(tip.isNotEmpty());
        for (const auto& sentence : juce::StringArray::fromTokens(tip, ".", ""))
            if (sentence.contains("track") && !sentence.contains("If you turn a track down"))
                CHECK(sentence.contains("a track or the song"));
    }
}

TEST_CASE("the doors of a gate of Master open with the song, and not those of one that no track goes through")
{
    MasterRig rig;
    rig.change(setEffect(7, Gate{.threshold = GateThreshold{-60}}));
    rig.put(1, Gate{.threshold = GateThreshold{-60}});
    for (int step = 0; step < stepCount; ++step)
        rig.change(setSlot(0, {2, step}, Note{}));
    rig.press("Show Master 1 The Black (Gate)");
    test::letTimeGoBy(1000);
    CHECK_FALSE(rig.hasOpenDoors("Master 1"));
    rig.app.engine.play({0, 0});
    rig.hearAWhile();
    CHECK(rig.hasOpenDoors("Master 1"));

    rig.press("Show FX 8 The Black (Gate)");
    test::letTimeGoBy(1000);
    rig.hearAWhile();
    CHECK_FALSE(rig.hasOpenDoors("FX 8"));
}

TEST_CASE("the settings, On and Remove of a pedal of Master change that place and nothing else")
{
    MasterRig rig;
    rig.change(setEffect(1, Delay{}));
    rig.put(1, Delay{});
    rig.put(2, Delay{});
    Song expected = rig.song();

    rig.setting(2, "Delay Repeats").setValue(70, juce::sendNotificationSync);
    rig.settle();
    expected.masterEffects[1] = Delay{.repeats = Repeats{70}};
    CHECK(rig.song() == expected);

    rig.press("Master 2 on");
    expected.masterEffects[1] = Delay{.repeats = Repeats{70}, .isOn = false};
    CHECK(rig.song() == expected);

    rig.press("Remove Master 2");
    expected.masterEffects[1] = NoEffect{};
    CHECK(rig.song() == expected);
}

TEST_CASE("one drag of a setting of Master is one step to undo")
{
    MasterRig rig;
    rig.put(1, TrackFilter{});
    const Song before = rig.song();
    FaderMouse{rig.setting(1, "Filter Cutoff")}.dragBy({-40, 0});
    rig.settle();
    REQUIRE(rig.song() != before);
    rig.app.workspace.undo();
    CHECK(rig.song() == before);
}

TEST_CASE("the pedals of Master do not speak of what tracks send there")
{
    MasterRig rig;
    rig.put(1, TrackFilter{});
    rig.change(setEffect(0, TrackFilter{}));
    CHECK(rig.card("FX 1").getTooltip() == "Tracks go through this effect");
    CHECK(rig.card("Master 1").getTooltip() == "The whole song goes through this effect");
    CHECK_FALSE(test::find(*rig.panel, "Remove Master 1").getTooltip().contains("track"));
    CHECK_FALSE(test::find(*rig.panel, "Master 1 on").getTooltip().contains("track"));
}

TEST_CASE("after Remove, the keyboard is at the plus in the same place, and the shelf stays where it was")
{
    MasterRig rig;
    for (const int place : {1, 2, 3})
        rig.put(place, Compressor{});
    rig.press("Show Master 3 Shark Bite (Compressor)");
    test::letTimeGoBy(1000);
    auto& remove = test::find(*rig.panel, "Remove Master 2");
    remove.grabKeyboardFocus();
    rig.settle();
    REQUIRE(remove.hasKeyboardFocus(false));
    remove.onClick();
    rig.settle();
    test::letTimeGoBy(1000);
    CHECK(test::find(rig.card("Master 2"), "Add an effect to Master 2").hasKeyboardFocus(false));
    CHECK(rig.namesOnShelf() == ofMaster);
    CHECK(rig.isWhole("Master 2"));
}

TEST_CASE("the settings and On of a pedal of Master go into an armed note, and nowhere else")
{
    MasterRig rig;
    rig.change(setEffect(0, Delay{}));
    rig.put(1, Delay{});
    rig.putArmedNote();
    const Song before = rig.song();
    auto& repeats = rig.setting(1, "Delay Repeats");
    const double shown = repeats.getValue();
    repeats.setValue(shown + 9, juce::sendNotificationSync);
    rig.settle();
    CHECK(rig.changes() == ControlChanges{{"master.effect.1.delay.repeats", shown + 9}});
    CHECK(repeats.getValue() == shown + 9);
    CHECK(repeats.isInNote());
    CHECK_FALSE(test::find<mixer::SliderBox>(*rig.panel, "FX 1 Delay Repeats").isInNote());

    rig.press("Master 1 on");
    CHECK(rig.changes().at("master.effect.1.delay.on") == ControlValue{std::string{"off"}});
    CHECK(rig.changes().size() == 2);
    CHECK(rig.song().masterEffects == before.masterEffects);
    CHECK(rig.song().effects == before.effects);
    rig.app.workspace.undo();
    rig.app.workspace.undo();
    rig.settle();
    CHECK(rig.song() == before);
    CHECK(repeats.getValue() == shown);
}

TEST_CASE("after Remove below a large view, the keyboard is at the plus in the same place")
{
    MasterRig rig;
    rig.put(1, Compressor{});
    rig.put(2, TrackFilter{});
    rig.press("Edit Master 1");
    for (const int place : {2, 1}) { // The second one takes the large view away.
        CAPTURE(place);
        auto& remove = test::find(*rig.panel, "Remove Master " + juce::String(place));
        remove.grabKeyboardFocus();
        rig.settle();
        REQUIRE(remove.hasKeyboardFocus(false));
        remove.onClick();
        rig.settle();
        test::letTimeGoBy(1000);
        CHECK(rig.effect(place) == Effect{NoEffect{}});
        const auto name = "Master " + juce::String(place);
        CHECK(test::find(rig.card(name), "Add an effect to " + name).hasKeyboardFocus(false));
        CHECK(rig.isWhole(name));
    }
}

TEST_CASE("an armed note cannot take out an effect of Master or put another there, and RibBit says why")
{
    MasterRig rig;
    rig.put(1, Delay{});
    rig.putArmedNote();
    const Song before = rig.song();
    test::Ear ear{rig.app.workspace};
    const auto checkRefusal = [&](const char* what, const std::function<void()>& change) {
        CAPTURE(what);
        ear.message.clear();
        change();
        rig.settle();
        CHECK(ear.message.contains("Armed"));
        CHECK(rig.song() == before);
    };
    checkRefusal("Remove", [&] { rig.press("Remove Master 1"); });
    checkRefusal("another effect", [&] { rig.choose("Reverb", 2); });
}

TEST_CASE("a band of the EQ of Master goes into an armed note under the name of its own EQ")
{
    MasterRig rig;
    rig.change(setEffect(0, Eq{}));
    rig.put(1, Eq{});
    rig.putArmedNote();
    const Song before = rig.song();
    FaderMouse{rig.setting(1, "EQ Band")}.turnWheel(1);
    FaderMouse{rig.setting(1, "EQ Band 2 Gain")}.turnWheel(2);
    rig.settle();
    CHECK(rig.changes() == ControlChanges{{"master.effect.1.eq.band.2.gain", 1.0}});
    CHECK(rig.song().masterEffects == before.masterEffects);
    CHECK(rig.song().effects == before.effects);
}

TEST_CASE("while the song plays, a pedal of Master moves with the notes that change it, and the song stays as it is")
{
    MasterRig rig;
    rig.change(setEffect(0, Delay{}));
    rig.put(1, Delay{});
    const auto shown = [&](const juce::String& name) {
        rig.settle();
        return test::find<mixer::SliderBox>(*rig.panel, name).getValue();
    };
    const double inSong = shown("Master 1 Delay Repeats");
    rig.change(setAutomationNote(rig.app.workspace.shownPlace(), {0, 2},
                                 {.changes = {{"master.effect.1.delay.repeats", inSong + 20}}}));
    const Song before = rig.song();
    rig.app.workspace.togglePlay();
    rig.run(test::Rig::framesPerStep);
    CHECK(shown("Master 1 Delay Repeats") == inSong);
    rig.run(2 * test::Rig::framesPerStep);
    CHECK(shown("Master 1 Delay Repeats") == inSong + 20);
    CHECK(shown("FX 1 Delay Repeats") == inSong);
    CHECK(rig.song() == before);
}

TEST_CASE("the large view of an effect of Master has no sends, and hides the places until all come back")
{
    MasterRig rig;
    rig.put(1, Eq{});
    rig.put(2, Compressor{});
    const auto countCurves = [&] {
        const auto& all = rig.board().getChildren();
        return std::ranges::count_if(all, [](auto* child) { return dynamic_cast<mixer::EqCurve*>(child) != nullptr; });
    };
    auto& secondPlace = placeInStrip(rig, "Show Master 2 Shark Bite (Compressor)");
    const auto isASendShown = [&] {
        for (int track = 1; track <= trackCount; ++track)
            for (int place = 1; place <= effectPlaceCount; ++place)
                if (rig.send(track, place).isVisible())
                    return true;
        return false;
    };
    struct View
    {
        const char* edit; // It also closes the view.
        int curves;
    };
    constexpr View ofEq{"Edit Master 1", 1}, ofCompressor{"Edit Master 2", 0};
    for (const auto& view : {ofEq, ofCompressor}) {
        CAPTURE(view.edit);
        REQUIRE(isASendShown());
        rig.press(view.edit);
        CHECK(countCurves() == view.curves);
        CHECK_FALSE(isASendShown());
        CHECK_FALSE(secondPlace.isShowing());
        rig.press(view.edit);
        CHECK(countCurves() == 0);
        CHECK(isASendShown());
        CHECK(secondPlace.isShowing());
    }
}

TEST_CASE("a band of the EQ of Master changes only that one, and not the EQ in the rack")
{
    MasterRig rig;
    rig.change(setEffect(0, Eq{}));
    rig.put(1, Eq{});
    FaderMouse{rig.setting(1, "EQ Band")}.turnWheel(1);
    CHECK(rig.MixerRig::setting(1, "Band", "EQ").amount() == 1); // Each has a band of its own.
    Song expected = rig.song();
    auto& gain = rig.setting(1, "EQ Band 2 Gain");
    gain.setValue(gain.getValue() + 10, juce::sendNotificationSync);
    rig.settle();
    CHECK(rig.song() != expected);
    expected.masterEffects = rig.song().masterEffects;
    CHECK(rig.song() == expected);
}

TEST_CASE("the point of the filter of Master changes it and not the one in the rack, also in an armed note")
{
    MasterRig rig;
    rig.change(setEffect(0, TrackFilter{}));
    rig.put(1, TrackFilter{});
    rig.press("Edit Master 1");
    CHECK(rig.app.engine.watchedSound().place() == effectPlaceCount); // Its sound stands behind the curve.
    mixer::FilterCurve* curve = nullptr;
    for (auto* child : rig.board().getChildren())
        if (auto* found = dynamic_cast<mixer::FilterCurve*>(child))
            curve = found;
    REQUIRE(curve != nullptr);
    const auto drag = [&] {
        test::Hand hand{*curve};
        hand.press(curve->placeOfPoint());
        hand.moveBy(60.0f, -30.0f);
        hand.release();
        rig.settle();
    };
    Song expected = rig.song();
    drag();
    const auto changed = std::get<TrackFilter>(rig.effect(1));
    CHECK(changed.cutoff > TrackFilter{}.cutoff);
    CHECK(changed.resonance > TrackFilter{}.resonance);
    expected.masterEffects = rig.song().masterEffects;
    CHECK(rig.song() == expected);

    rig.putArmedNote();
    const Song before = rig.song();
    drag();
    CHECK(rig.changes().size() == 2);
    CHECK(rig.changes().contains("master.effect.1.filter.cutoff"));
    CHECK(rig.changes().contains("master.effect.1.filter.resonance"));
    CHECK(rig.song().masterEffects == before.masterEffects);
    CHECK(rig.song().effects == before.effects);
}

TEST_CASE_TEMPLATE("a point in the large view of a delay or a reverb of Master changes it and not the one in the rack",
                   Picture, mixer::EchoPicture, mixer::WavePicture)
{
    using Kind = typename Picture::Kind;
    MasterRig rig;
    rig.change(setEffect(0, Kind{}));
    rig.put(1, Kind{});
    rig.press("Edit Master 1");
    auto& picture = test::pictureIn<Picture>(rig);
    const auto drag = [&](float x, float y) {
        constexpr auto point = typename Picture::Point{}; // The first one, for the time and for Volume.
        test::Hand hand{picture};
        hand.press(picture.placeOf(point));
        hand.moveBy(x, y);
        hand.release();
        rig.settle();
    };
    Song expected = rig.song();
    drag(90.0f, -30.0f);
    CHECK(std::get<Kind>(rig.effect(1)).volume > Kind{}.volume);
    expected.masterEffects = rig.song().masterEffects;
    CHECK(rig.song() == expected);

    rig.putArmedNote();
    const Song before = rig.song();
    drag(-60.0f, 40.0f); // Back, because one of them can stand at its highest.
    const auto isOfMaster = [](const auto& change) { return change.first.starts_with("master.effect.1."); };
    CHECK(rig.changes().size() == 2);
    CHECK(std::ranges::all_of(rig.changes(), isOfMaster));
    CHECK(rig.song().masterEffects == before.masterEffects);
    CHECK(rig.song().effects == before.effects);
}

TEST_CASE_TEMPLATE("the whole song runs through the large view of a delay or a reverb of Master, but not of the rack",
                   Picture, mixer::EchoPicture, mixer::WavePicture)
{
    MasterRig rig;
    rig.change(setEffect(0, typename Picture::Kind{})); // No track sends anything there.
    rig.put(1, typename Picture::Kind{});
    for (int step = 0; step < stepCount; ++step)
        rig.change(setSlot(0, {2, step}, Note{}));
    for (const bool isOnMaster : {false, true}) {
        CAPTURE(isOnMaster);
        const auto* name = isOnMaster ? "Edit Master 1" : "Edit FX 1";
        rig.press(name);
        auto& picture = test::pictureIn<Picture>(rig);
        const auto quiet = test::drawn(picture);
        rig.app.engine.play({0, 0});
        bool hasMoved = false;
        for (int tries = 0; tries < 40 && !hasMoved; ++tries) {
            rig.record(2400);
            test::letTimeGoBy(50);
            hasMoved = !test::isSameIn(quiet.getBounds(), test::drawn(picture), quiet);
        }
        CHECK(hasMoved == isOnMaster);
        rig.app.engine.stop();
        rig.press(name); // Back to all effects.
    }
}

TEST_CASE("Undo closes the large view of an effect of Master that it takes out")
{
    MasterRig rig;
    rig.put(1, Eq{});
    rig.press("Edit Master 1");
    const auto& wayBack = test::find(rig.board(), "Back to all effects");
    REQUIRE(wayBack.isVisible());
    rig.app.workspace.undo();
    rig.settle();
    CHECK_FALSE(wayBack.isVisible());
    CHECK(rig.effect(1) == Effect{NoEffect{}});
    CHECK(rig.namesOnShelf() == ofMaster);
    CHECK(placeInStrip(rig, "Add an effect to Master 1").isVisible());
}

TEST_CASE("the pedals of a compressor and a reverb of Master show what the song does to them")
{
    MasterRig rig;
    rig.put(1, Compressor{.threshold = CompressorThreshold{-36}});
    rig.put(2, Reverb{});
    for (int step = 0; step < stepCount; ++step)
        rig.change(setSlot(0, {2, step}, Note{}));
    rig.press("Show Master 2 Deep Ocean (Reverb)");
    test::letTimeGoBy(1000);
    const auto pictureOf = [&](const juce::String& name) {
        auto& card = rig.card(name);
        return card.createComponentSnapshot(card.getLocalBounds());
    };
    for (const auto* name : {"Master 1", "Master 2"}) {
        CAPTURE(name);
        const auto quiet = pictureOf(name);
        rig.app.engine.play({0, 0});
        bool hasMoved = false;
        for (int tries = 0; tries < 100 && !hasMoved; ++tries) {
            rig.record(480);
            test::letTimeGoBy(50);
            hasMoved = !test::isSameIn(quiet.getBounds(), pictureOf(name), quiet);
        }
        CHECK(hasMoved);
    }
}
