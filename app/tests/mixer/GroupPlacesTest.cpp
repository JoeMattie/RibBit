// The four places for effects of each four tracks: in their strip on the mixer, and on the shelf.

#include "FaderMouse.h"
#include "RackRig.h"
#include "SentViewRig.h"
#include "mixer/EchoPicture.h"
#include "mixer/WavePicture.h"

using namespace iconsequence;
using test::RackRig;

namespace {
const juce::StringArray groupNames{"Tracks 1-4", "Tracks 5-8", "Tracks 9-12", "Tracks 13-16"};

juce::StringArray placesOf(const juce::String& tracks)
{
    juce::StringArray names;
    for (int number = 1; number <= chainPlaceCount; ++number)
        names.add(tracks + " FX " + juce::String(number));
    return names;
}

const Effect& effectOf(const RackRig& rig, int row, int number)
{
    return rig.group(row).effects[static_cast<size_t>(number - 1)];
}

juce::StringArray namesOfStrips()
{
    auto names = groupNames;
    names.add("Master");
    return names;
}

mixer::VolumeControl& stripOf(RackRig& rig, const juce::String& name)
{
    return *rig.fader(name).findParentComponentOfClass<mixer::VolumeControl>();
}

// Those with a frame, which should be one at most.
juce::StringArray stripsWithFrame(RackRig& rig)
{
    constexpr int aboveCorner = 60;
    const auto picture = rig.board().createComponentSnapshot(rig.board().getLocalBounds());
    juce::StringArray found;
    for (const auto& name : namesOfStrips())
        if (test::isNear(picture.getPixelAt(stripOf(rig, name).getX() + 1, picture.getHeight() - aboveCorner),
                         look::colour::active))
            found.add(name);
    return found;
}
} // namespace

TEST_CASE("each four tracks have a button that shows their own four places, and no other rack changes with them")
{
    RackRig rig;
    const Song before = rig.song();
    auto racks = groupNames;
    racks.add("Master");
    racks.add("FX 1-8");
    for (const auto& name : racks) {
        CAPTURE(name);
        rig.showRack(name);
        for (const auto& other : racks)
            CHECK(rig.isChosen(other) == (other == name));
        if (groupNames.contains(name))
            CHECK(rig.namesOnShelf() == placesOf(name));
    }
    CHECK(rig.song() == before);
}

TEST_CASE("an effect chosen above the fader of four tracks is theirs alone, stands on the shelf, and Undo takes it out")
{
    RackRig rig;
    for (int row = 0; row < rowCount; ++row) {
        const auto place = groupNames[row] + " FX 2";
        CAPTURE(place);
        const Song before = rig.song();
        rig.chooseAbove(place, "Delay");
        Song expected = before;
        expected.trackGroups[static_cast<size_t>(row)].effects[1] = Delay{};
        CHECK(rig.song() == expected);
        CHECK(rig.namesOnShelf() == placesOf(groupNames[row]));
        CHECK(rig.isWhole(place));
        const auto& above = test::find(rig.board(), "Show " + place + " Delay");
        CHECK(above.isShowing());

        rig.app.workspace.undo();
        rig.settle();
        CHECK(rig.song() == before);
        CHECK(above.getTitle() == "Add an effect to " + place);
    }
}

TEST_CASE("the keyboard goes from the plus above a fader to the new effect of the four tracks")
{
    RackRig rig;
    auto& plus = test::find(rig.board(), "Add an effect to Tracks 9-12 FX 3");
    plus.grabKeyboardFocus();
    REQUIRE(plus.hasKeyboardFocus(false));
    rig.chooseAbove("Tracks 9-12 FX 3", "Reverb");
    test::letTimeGoBy(1000);
    const auto* focused = juce::Component::getCurrentlyFocusedComponent();
    REQUIRE(focused != nullptr);
    CHECK(focused->getTitle() == "Tracks 9-12 FX 3 Reverb Length");
}

TEST_CASE("a Maximizer can stand in the places of four tracks")
{
    RackRig rig;
    rig.chooseAbove("Tracks 1-4 FX 1", "Maximizer");
    CHECK(effectOf(rig, 0, 1) == Effect{Maximizer{}});
}

TEST_CASE("the places of four tracks say what goes through them, and never speak of what tracks send there")
{
    RackRig rig;
    const auto tooltipIn = [](juce::Component& part, const juce::String& title) {
        return test::find<juce::Button>(part, title).getTooltip();
    };
    const juce::String plus = "Add an effect to Tracks 5-8 FX 1";
    CHECK(tooltipIn(*rig.panel, plus) == "Adds an effect to Tracks 5-8 FX 1. Tracks 5-8 go through it together.");
    CHECK(tooltipIn(rig.board(), plus) == tooltipIn(*rig.panel, plus));
    rig.change(setEffectAt(firstPlaceOf(Rack::group2), TrackFilter{}));
    CHECK(rig.card("Tracks 5-8 FX 1").getTooltip() == "Tracks 5-8 go through this effect together");
    CHECK_FALSE(tooltipIn(*rig.panel, "Remove Tracks 5-8 FX 1").contains("send"));
    CHECK_FALSE(tooltipIn(*rig.panel, "Tracks 5-8 FX 1 on").contains("send"));
}

TEST_CASE("a control of an effect of four tracks changes that one alone, or an armed note under its own name")
{
    RackRig rig;
    for (const int place : {0, firstPlaceOf(Rack::master), firstPlaceOf(Rack::group1), firstPlaceOf(Rack::group2)})
        rig.change(setEffectAt(place, Delay{}));
    auto& repeats = test::find<mixer::SliderBox>(*rig.panel, "Tracks 5-8 FX 1 Delay Repeats");
    Song expected = rig.song();
    repeats.setValue(70, juce::sendNotificationSync);
    rig.settle();
    expected.trackGroups[1].effects[0] = Delay{.repeats = Repeats{70}};
    CHECK(rig.song() == expected);

    rig.putArmedNote();
    const Song before = rig.song();
    repeats.setValue(80, juce::sendNotificationSync);
    rig.settle();
    rig.press("Tracks 5-8 FX 1 on");
    CHECK(rig.changes() ==
          ControlChanges{{"group.2.effect.1.delay.repeats", 80.0}, {"group.2.effect.1.delay.on", std::string{"off"}}});
    CHECK(repeats.isInNote());
    CHECK(rig.song().trackGroups == before.trackGroups);
}

TEST_CASE("the large view of an EQ of four tracks changes its bands, hides all places, and each button closes it")
{
    RackRig rig;
    rig.change(setEffectAt(firstPlaceOf(Rack::group4) + 3, Eq{}));
    const auto& above = test::find(rig.board(), "Show Tracks 13-16 FX 4 EQ");
    const auto& ofMaster = test::find(rig.board(), "Add an effect to Master 2");
    REQUIRE(above.isShowing());
    rig.showRack("Tracks 13-16");
    rig.press("Edit Tracks 13-16 FX 4");
    CHECK_FALSE(above.isShowing());
    CHECK_FALSE(ofMaster.isShowing());
    CHECK(rig.namesOnShelf() == placesOf("Tracks 13-16"));
    test::FaderMouse{test::find<mixer::SliderBox>(*rig.panel, "Tracks 13-16 FX 4 EQ Band 1 Gain")}.turnWheel(2);
    rig.settle();
    CHECK(effectOf(rig, 3, 4) != Effect{Eq{}});
    rig.press("Back to all effects");
    CHECK(above.isShowing());
    CHECK(ofMaster.isShowing());
    CHECK(rig.namesOnShelf() == placesOf("Tracks 13-16"));
}

TEST_CASE("the glass of a filter of four tracks opens its curve, with the sound that goes into it behind it")
{
    RackRig rig;
    const int place = firstPlaceOf(Rack::group2) + 1;
    rig.change(setEffectAt(place, TrackFilter{}));
    rig.press("Edit Tracks 5-8 FX 2");
    CHECK(rig.app.engine.watchedSound().place() == place);
    CHECK_FALSE(rig.send(1, 1).isVisible());
    CHECK(rig.namesOnShelf() == placesOf("Tracks 5-8"));
    rig.press("Back to all effects");
    CHECK_FALSE(rig.app.engine.watchedSound().place().has_value());
    CHECK(rig.send(1, 1).isVisible());
}

TEST_CASE("the large view of a compressor watches the right one in every place of four tracks")
{
    RackRig rig;
    for (const auto rack : {Rack::group1, Rack::group4}) {
        const int place = firstPlaceOf(rack) + chainPlaceCount - 1;
        const auto edit = "Edit " + mixer::nameOfPlace(place);
        CAPTURE(edit);
        rig.change(setEffectAt(place, Compressor{}));
        rig.press(edit);
        CHECK(rig.app.engine.watchedCompressor().place() == place);
        rig.press(edit);
        CHECK_FALSE(rig.app.engine.watchedCompressor().place().has_value());
    }
}

TEST_CASE("the doors of a gate of four tracks open with these tracks, and not with others")
{
    const Effect gate = Gate{.threshold = GateThreshold{-60}};
    const auto isOpenWhile = [&](const juce::String& name, int columnThatPlays) {
        RackRig rig;
        rig.change(setEffectAt(firstPlaceOf(Rack::group1), gate));
        rig.change(setEffectAt(firstPlaceOf(Rack::group4) + 3, gate));
        rig.change(addColumn(1));
        for (int step = 0; step < stepCount; ++step) {
            rig.change(setSlot(0, {2, step}, Note{}));
            rig.change(setSlot(1, {14, step}, Note{}));
        }
        rig.press("Show " + name + " Gate");
        test::letTimeGoBy(1000); // The shelf may have to slide.
        CHECK_FALSE(rig.hasOpenDoors(name));
        rig.app.engine.play({columnThatPlays, 0});
        rig.hearAWhile();
        return rig.hasOpenDoors(name);
    };
    CHECK(isOpenWhile("Tracks 1-4 FX 1", 0));
    CHECK_FALSE(isOpenWhile("Tracks 1-4 FX 1", 1));
    CHECK_FALSE(isOpenWhile("Tracks 13-16 FX 4", 0));
    CHECK(isOpenWhile("Tracks 13-16 FX 4", 1));
}

TEST_CASE_TEMPLATE("the large view of a delay or a reverb of four tracks moves with their sound and changes it alone",
                   Picture, mixer::EchoPicture, mixer::WavePicture)
{
    using Kind = typename Picture::Kind;
    RackRig rig;
    for (const auto rack : {Rack::tracks, Rack::master, Rack::group2})
        rig.change(setEffectAt(firstPlaceOf(rack), Kind{}));
    rig.change(addColumn(1));
    for (int step = 0; step < stepCount; ++step) {
        rig.change(setSlot(0, {2, step}, Note{}));
        rig.change(setSlot(1, {6, step}, Note{}));
    }
    rig.press("Edit Tracks 5-8 FX 1");
    auto& picture = test::pictureIn<Picture>(rig);
    const auto quiet = test::drawn(picture);
    const auto movesWith = [&](int columnThatPlays) {
        rig.app.engine.play({columnThatPlays, 0});
        rig.hearAWhile();
        rig.app.engine.stop();
        return !test::isSameIn(quiet.getBounds(), test::drawn(picture), quiet);
    };
    CHECK_FALSE(movesWith(0)); // Only track 3 plays.
    CHECK(movesWith(1));

    Song expected = rig.song();
    test::Hand hand{picture};
    hand.press(picture.placeOf(typename Picture::Point{})); // The first one, for the time and for Volume.
    hand.moveBy(90.0f, -30.0f);
    hand.release();
    rig.settle();
    CHECK(std::get<Kind>(effectOf(rig, 1, 1)).volume > Kind{}.volume);
    expected.trackGroups[1].effects[0] = effectOf(rig, 1, 1);
    CHECK(rig.song() == expected);
}

TEST_CASE("only the strip whose effects are on the shelf has a frame")
{
    RackRig rig;
    CHECK(stripsWithFrame(rig).isEmpty());
    for (const auto& shown : namesOfStrips()) {
        CAPTURE(shown);
        rig.showRack(shown);
        CHECK(stripsWithFrame(rig) == juce::StringArray{shown});
    }
}

TEST_CASE("a click on the name of a strip shows its rack as the button does, also while a large view is open")
{
    RackRig rig;
    rig.change(setEffect(0, Compressor{}));
    juce::int64 when = 1000;
    for (const bool isViewOpen : {false, true}) {
        CAPTURE(isViewOpen);
        rig.showRack("FX 1-8");
        if (isViewOpen)
            rig.press("Edit FX 1");
        const Song before = rig.song();
        for (const auto& name : namesOfStrips()) {
            CAPTURE(name);
            auto& strip = stripOf(rig, name);
            const auto row = strip.labelRow().toFloat();
            // All of the width counts. The second click changes nothing.
            for (const float x : {row.getX() + 1, row.getRight() - 1}) {
                rig.window->clickAt(strip, {x, row.getCentreY()}, when += 1000);
                rig.settle();
                CHECK(rig.isChosen(name));
                CHECK(stripsWithFrame(rig) == juce::StringArray{name});
                CHECK(rig.namesOnShelf()[0].startsWith(name));
                CHECK(rig.app.engine.watchedCompressor().place().has_value() == isViewOpen);
            }
            CHECK(test::find<juce::Button>(rig.board(), "Show " + name + " rack").getTooltip() ==
                  rig.buttonOf(name).getTooltip());
        }
        CHECK(rig.song() == before);
    }
}

TEST_CASE("Undo and Redo of an effect that has come, gone or become another one bring its rack")
{
    RackRig rig;
    for (const auto rack : {Rack::tracks, Rack::group2, Rack::master}) {
        const int place = firstPlaceOf(rack) + 2;
        const auto name = mixer::nameOfPlace(place);
        CAPTURE(name);
        const auto isSeenAs = [&](const Effect& effect) {
            return mixer::effectIn(rig.song(), place) == effect && rig.namesOnShelf().contains(name) &&
                   rig.shelf().isInView(rig.card(name));
        };
        Effect before = NoEffect{};
        for (const Effect& after : {Effect{TrackFilter{}}, Effect{Eq{}}, Effect{NoEffect{}}}) {
            rig.change(setEffectAt(place, after));
            const juce::String other = rack == Rack::master ? "FX 1-8" : "Master";
            rig.showRack(other);
            rig.app.workspace.undo();
            rig.settle();
            CHECK(isSeenAs(before));
            rig.showRack(other);
            REQUIRE_FALSE(rig.namesOnShelf().contains(name));
            rig.app.workspace.redo();
            rig.settle();
            CHECK(isSeenAs(after));
            before = after;
        }
    }
}

TEST_CASE("Undo of a change in the effects of four tracks brings their rack")
{
    RackRig rig;
    const int place = firstPlaceOf(Rack::group3) + 1;
    rig.change(setEffectAt(place, Compressor{}));
    rig.change(setEffectAt(place, Compressor{.threshold = CompressorThreshold{-30}}));
    rig.showRack("FX 1-8");
    rig.app.workspace.undo();
    rig.settle();
    CHECK(rig.namesOnShelf() == placesOf("Tracks 9-12"));
}
