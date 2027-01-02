// A large view stays open while a person uses other effects, also those of another rack. That way one can watch the
// sound in one effect and turn another.

#include "FaderMouse.h"
#include "RackRig.h"
#include "tests/support/Songs.h"

using namespace iconsequence;
using test::FaderMouse;

namespace {
constexpr int ofTracks = 3, besideIt = 4; // FX 4 and FX 5.
constexpr int ofMaster = firstPlaceOf(Rack::master) + 1, ofFourTracks = firstPlaceOf(Rack::group2);

// The large view of FX 4 is open. Beside it stands a compressor, with another one on Master and a filter at 5-8.
struct ViewRig : test::RackRig {
    explicit ViewRig(const Effect& inView = Compressor{})
    {
        change(setEffect(ofTracks, inView));
        change(setEffect(besideIt, Compressor{}));
        change(setEffectAt(ofMaster, Compressor{}));
        change(setEffectAt(ofFourTracks, TrackFilter{}));
        showRack("FX 1-8");
        press("Edit FX 4");
        REQUIRE(placesInView() == std::vector{ofTracks});
    }

    // Those whose sound a large view asks the engine for.
    std::vector<int> placesInView()
    {
        std::vector<int> places;
        for (const auto& place : {app.engine.watchedCompressor().place(), app.engine.watchedSound().place(),
                                  app.engine.watchedSends().place()})
            if (place)
                places.push_back(*place);
        CHECK(wayBack().isShowing() == !places.empty());
        return places;
    }
    juce::Button& wayBack() { return test::find(board(), "Back to all effects"); }
    // Such as "4 Comp" and "Master 2", under the view, without the frame that comes and goes around it.
    juce::Image nameInView()
    {
        constexpr int top = mixer::TrackStrip::aboveOnlySend + mixer::TrackStrip::aboveSends;
        constexpr int besideFrame = 3, width = 64;
        return board().createComponentSnapshot({besideFrame, top, width, mixer::TrackStrip::sendStep - 3});
    }
};

bool isSame(const juce::Image& one, const juce::Image& other)
{
    for (int y = 0; y < one.getHeight(); ++y)
        for (int x = 0; x < one.getWidth(); ++x)
            if (one.getPixelAt(x, y) != other.getPixelAt(x, y))
                return false;
    return one.getBounds() == other.getBounds();
}

const std::vector<int> none;
} // namespace

TEST_CASE("a large view stays while a hand turns another effect of any rack and switches it off")
{
    for (const Effect& inView :
         {Effect{Eq{}}, Effect{Compressor{}}, Effect{TrackFilter{}}, Effect{Delay{}}, Effect{Reverb{}}}) {
        CAPTURE(mixer::kindOf(inView)->name);
        ViewRig rig{inView};
        const auto name = rig.nameInView();
        for (const auto& [rack, place, setting] : {std::tuple{"FX 1-8", besideIt, "Compressor Threshold"},
                                                   {"Master", ofMaster, "Compressor Threshold"},
                                                   {"Tracks 5-8", ofFourTracks, "Filter Resonance"}}) {
            CAPTURE(rack);
            rig.showRack(rack);
            const auto other = mixer::nameOfPlace(place);
            auto& slider = test::find<mixer::SliderBox>(*rig.panel, other + " " + setting);
            REQUIRE(slider.isShowing());
            const Effect before = effectAt(rig.song(), place);
            FaderMouse{slider}.turnWheel(-1);
            rig.settle();
            CHECK(effectAt(rig.song(), place) != before);
            CHECK(rig.placesInView() == std::vector{ofTracks});
            rig.press(other + " on");
            CHECK_FALSE(isSwitchedOn(effectAt(rig.song(), place)));
            CHECK(rig.placesInView() == std::vector{ofTracks});
            CHECK(isSame(rig.nameInView(), name));
        }
    }
}

TEST_CASE("a large view stays while other effects come and go and the shelf is slid")
{
    ViewRig rig;
    rig.showRack("Master");
    {
        test::ListsInside lists{rig.content};
        test::find(rig.card("Master 3"), "Add an effect to Master 3").onClick();
        lists.choose("Filter");
        rig.settle();
    }
    CHECK(rig.song().masterEffects[2] == mixer::kindOf(TrackFilter{})->usual);
    CHECK(rig.placesInView() == std::vector{ofTracks});
    rig.press("Remove Master 2");
    CHECK(rig.song().masterEffects[1] == Effect{NoEffect{}});
    CHECK(rig.placesInView() == std::vector{ofTracks});

    rig.showRack("FX 1-8");
    const int before = rig.shelf().getViewPositionX();
    rig.shelf().slideTo(before + 100);
    rig.settle();
    CHECK(rig.shelf().getViewPositionX() != before);
    CHECK(rig.placesInView() == std::vector{ofTracks});
}

TEST_CASE("a large view stays while presets are chosen for an effect of another rack")
{
    ViewRig rig;
    const auto name = rig.nameInView();
    rig.showRack("Master");
    const auto pressInRow = [&rig](const juce::String& button) {
        test::find(rig.panel->rowOverControls(), button).onClick();
        rig.settle();
    };
    pressInRow("Effect: Master 2 Shark Bite (Compressor)");
    for (const juce::String arrow : {"Next preset", "Next preset", "Previous preset"}) {
        CAPTURE(arrow);
        const Effect before = effectAt(rig.song(), ofMaster);
        pressInRow(arrow);
        CHECK(effectAt(rig.song(), ofMaster) != before);
        CHECK(rig.placesInView() == std::vector{ofTracks});
        CHECK(isSame(rig.nameInView(), name));
    }
    CHECK(effectAt(rig.song(), ofTracks) == Effect{Compressor{}});
}

TEST_CASE("a large view of any rack stays with each of the six buttons, and that changes nothing in the song")
{
    ViewRig rig;
    const Song before = rig.song();
    for (const int place : {ofTracks, ofMaster, ofFourTracks}) {
        const auto name = mixer::nameOfPlace(place);
        CAPTURE(name);
        if (place != ofTracks)
            rig.press("Edit " + name);
        REQUIRE(rig.placesInView() == std::vector{place});
        for (const auto rack : allRacks) {
            const auto button = (rowOfGroup(rack) ? "Tracks " : "") + mixer::nameOf(rack);
            CAPTURE(button);
            rig.showRack(button);
            CHECK(rig.isChosen(button));
            CHECK(rig.namesOnShelf()[0] == mixer::nameOfPlace(firstPlaceOf(rack)));
            CHECK(rig.placesInView() == std::vector{place});
        }
    }
    CHECK(rig.song() == before);
}

TEST_CASE("Edit or the screen of an effect in another rack changes to its large view at once")
{
    ViewRig rig{Delay{}};
    for (const auto& [rack, press, place] : {std::tuple{"Master", "Glass of Master 2", ofMaster},
                                             {"Tracks 5-8", "Edit Tracks 5-8 FX 1", ofFourTracks},
                                             {"FX 1-8", "Edit FX 5", besideIt},
                                             {"FX 1-8", "Edit FX 4", ofTracks}}) {
        CAPTURE(press);
        const auto before = rig.placesInView();
        const auto name = rig.nameInView();
        rig.showRack(rack);
        CHECK(rig.placesInView() == before);
        CHECK(isSame(rig.nameInView(), name));
        rig.press(press);
        CHECK(rig.placesInView() == std::vector{place});
        CHECK_FALSE(isSame(rig.nameInView(), name));
    }
}

TEST_CASE("the same screen or Edit closes a large view, also after another rack was on the shelf")
{
    ViewRig rig;
    for (const char* way : {"Edit FX 4", "Glass of FX 4"}) {
        CAPTURE(way);
        rig.showRack("Master");
        rig.showRack("FX 1-8");
        rig.press(way);
        CHECK(rig.placesInView() == none);
        CHECK(rig.send(1, 1).isShowing());
        rig.press(way);
        CHECK(rig.placesInView() == std::vector{ofTracks});
    }
}

TEST_CASE("All FX and Escape close a large view beside another rack, and the keyboard goes to the button of that rack")
{
    ViewRig rig;
    rig.showRack("Master");
    REQUIRE(rig.placesInView() == std::vector{ofTracks});
    rig.wayBack().grabKeyboardFocus();
    REQUIRE(rig.wayBack().hasKeyboardFocus(false));
    SUBCASE("All FX")
    {
        rig.wayBack().onClick();
    }
    SUBCASE("Escape")
    {
        CHECK(rig.panel->goBack());
        CHECK_FALSE(rig.panel->goBack()); // The next one closes the mixer.
    }
    rig.settle();
    CHECK(rig.placesInView() == none);
    CHECK(rig.isChosen("Master"));
    CHECK(rig.buttonOf("Master").hasKeyboardFocus(false));
}

TEST_CASE("a large view closes when its effect goes or another song opens, even after a change of rack")
{
    ViewRig rig;
    rig.showRack("Master");
    REQUIRE(rig.placesInView() == std::vector{ofTracks});
    SUBCASE("Remove")
    {
        rig.showRack("FX 1-8");
        rig.press("Remove FX 4");
    }
    SUBCASE("its effect goes while the shelf shows others")
    {
        rig.change(setEffect(ofTracks, NoEffect{}));
    }
    SUBCASE("another song")
    {
        Song other = songWithFourPatterns();
        other.effects[ofTracks] = Compressor{};
        rig.openSong(other);
    }
    CHECK(rig.placesInView() == none);
}

TEST_CASE("the mixer reopens with the same large view and the other rack on the shelf")
{
    ViewRig rig;
    rig.showRack("Master");
    rig.closeAndOpenMixer();
    CHECK(rig.isChosen("Master"));
    CHECK(rig.placesInView() == std::vector{ofTracks});
}

TEST_CASE("Undo of what the large view shows leaves the other rack on the shelf")
{
    ViewRig rig;
    rig.change(setEffect(ofTracks, Compressor{.threshold = CompressorThreshold{-20}}));
    rig.showRack("Master");
    rig.app.workspace.undo();
    rig.settle();
    CHECK(effectAt(rig.song(), ofTracks) == Effect{Compressor{}});
    CHECK(rig.isChosen("Master"));
    CHECK(rig.placesInView() == std::vector{ofTracks});
}

TEST_CASE("Mixer promotes the EQ analyzer once and returns through Shark Bite to sends")
{
    ViewRig rig{Eq{}};
    const Song before = rig.song();
    rig.press("Glass of FX 5");
    REQUIRE(rig.placesInView() == std::vector{besideIt});
    rig.press("Edit FX 4");
    REQUIRE(rig.placesInView() == std::vector{ofTracks});
    rig.closeAndOpenMixer();
    rig.press("Edit FX 4");
    CHECK(rig.placesInView() == std::vector{besideIt});
    rig.press("Glass of FX 5");
    CHECK(rig.placesInView() == none);
    CHECK(rig.send(1, 1).isShowing());
    CHECK(rig.song() == before);
}

TEST_CASE("RACK leaves the earlier pedal closed after another rack and pedal")
{
    ViewRig rig{Eq{}};
    rig.showRack("Master");
    const Song before = rig.song();
    const auto fader = rig.fader("Track 1").getBounds();
    const auto track = rig.app.workspace.cursor().track;
    rig.panel->toggleRack();
    CHECK(rig.placesInView() == none);
    CHECK(rig.isChosen("Master"));
    rig.closeAndOpenMixer();
    CHECK(rig.send(1, 1).isShowing());
    rig.press("Edit Master 2");
    CHECK(rig.placesInView() == std::vector{ofMaster});
    rig.press("Edit Master 2");
    CHECK(rig.placesInView() == none);
    rig.panel->toggleRack();
    CHECK(rig.placesInView() == none);
    CHECK(rig.isChosen("Master"));
    CHECK(rig.fader("Track 1").getBounds() == fader);
    CHECK(rig.app.workspace.cursor().track == track);
    CHECK(rig.song() == before);
}

TEST_CASE("removing a pedal opened over sends returns to sends")
{
    ViewRig rig{Eq{}};
    rig.wayBack().onClick();
    rig.settle();
    REQUIRE(rig.send(1, 1).isShowing());
    rig.press("Edit FX 5");
    REQUIRE(rig.placesInView() == std::vector{besideIt});
    rig.press("Remove FX 5");
    CHECK(rig.placesInView() == none);
    CHECK(rig.send(1, 1).isShowing());
}

TEST_CASE("the FX SENDS heading and gray area show all sends and their rack")
{
    ViewRig rig;
    rig.showRack("Master");
    constexpr int y = mixer::TrackStrip::aboveOnlySend + 10;
    SUBCASE("heading") { rig.window->clickAt(rig.board(), {35.0f, static_cast<float>(y)}, 1000); }
    SUBCASE("gray area") { rig.window->clickAt(rig.board(), {35.0f, 320.0f}, 1000); }
    rig.settle();
    CHECK(rig.isChosen("FX 1-8"));
    CHECK(rig.send(1, 1).isShowing());
    CHECK(rig.placesInView() == none);
}
