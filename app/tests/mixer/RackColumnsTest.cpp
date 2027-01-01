// The columns of the six racks in the mixer all work in one way, whichever of them is open.

#include "RackRig.h"
#include "mixer/RackChoice.h"

using namespace iconsequence;

namespace {
struct ColumnRig : test::RackRig {
    // The one on the shelf, or another one.
    void beginWith(Rack rack, bool isOpen)
    {
        const auto shown = isOpen ? rack : rack == Rack::master ? Rack::tracks : Rack::master;
        press(mixer::RackChoice::titleOf(shown));
        REQUIRE(shelf().rack() == shown);
    }
    juce::Rectangle<int> areaOf(const juce::Component& part)
    {
        return board().getLocalArea(&part, part.getLocalBounds());
    }
    juce::Rectangle<int> areaOf(int place) { return areaOf(inColumn(mixer::nameOfPlace(place))); }
    void click(juce::Point<int> onBoard)
    {
        window->clickAt(board(), onBoard.toFloat(), time += 1000);
        settle();
    }

    juce::int64 time = 1000;
};

constexpr std::array openOrNot{true, false};
} // namespace

TEST_CASE("a click on an empty place opens its rack and the list of effects, in each rack, also while that is open")
{
    ColumnRig rig;
    for (const auto rack : allRacks)
        for (const bool isOpen : openOrNot) {
            const int place = firstPlaceOf(rack) + placesIn(rack) - 1;
            const auto name = mixer::nameOfPlace(place);
            CAPTURE(name);
            CAPTURE(isOpen);
            rig.beginWith(rack, isOpen);
            Song expected = rig.song();
            test::ListsInside lists{rig.content};
            const auto& button = rig.inColumn(name);
            REQUIRE(button.isShowing());
            // Not with the pointer: JUCE closes a list at its next event while the tests run in the background.
            button.onClick();
            CHECK(rig.shelf().rack() == rack);
            lists.choose("Reverb");
            rig.settle();
            REQUIRE(setEffectAt(place, Reverb{}).change(expected).ok());
            CHECK(rig.song() == expected);
            CHECK(rig.isWhole(name));
            rig.app.workspace.undo();
            rig.settle();
        }
}

TEST_CASE("a click on a place with an effect opens its rack, and the shelf goes to its pedal, in each rack")
{
    ColumnRig rig;
    for (int place = 0; place < allEffectPlaceCount; ++place)
        rig.change(setEffectAt(place, TrackFilter{}));
    const Song before = rig.song();
    for (const auto rack : allRacks)
        for (const bool isOpen : openOrNot) {
            const auto name = mixer::nameOfPlace(firstPlaceOf(rack) + placesIn(rack) - 1);
            CAPTURE(name);
            CAPTURE(isOpen);
            rig.beginWith(rack, true);
            rig.shelf().slideTo(0);
            REQUIRE_FALSE(rig.isWhole(name));
            rig.beginWith(rack, isOpen);
            test::ListsInside lists{rig.content};
            rig.window->click(rig.inColumn(name), rig.time += 1000);
            CHECK_FALSE(lists.has("Reverb"));
            test::letTimeGoBy(1000);
            CHECK(rig.shelf().rack() == rack);
            CHECK(rig.isWhole(name));
        }
    CHECK(rig.song() == before);
}

TEST_CASE("a double-click switches just the chosen effect once, in every rack")
{
    ColumnRig rig;
    for (const auto rack : allRacks) {
        const int first = firstPlaceOf(rack);
        const int place = first + placesIn(rack) - 1;
        const auto name = mixer::nameOfPlace(place);
        CAPTURE(name);
        rig.change(setEffectAt(first, Reverb{}));
        rig.change(setEffectAt(place, TrackFilter{.cutoff = Cutoff{2345}}));
        auto& button = rig.inColumn(name);
        for (const bool selected : {false, true}) {
            CAPTURE(selected);
            for (const bool wasOn : {true, false}) {
                CAPTURE(wasOn);
                rig.window->click(selected ? button : rig.inColumn(mixer::nameOfPlace(first)), rig.time += 1000);
                rig.settle();
                Song expected = rig.song();
                auto& filter = std::get<TrackFilter>(effectAt(expected, place));
                REQUIRE(filter.isOn == wasOn);
                rig.window->click(button, rig.time += 1000);
                rig.settle();
                CHECK(rig.song() == expected);
                rig.window->click(button, rig.time += 100);
                rig.settle();
                filter.isOn = !wasOn;
                CHECK(rig.song() == expected);
                rig.window->click(button, rig.time += 100);
                rig.settle();
                CHECK(rig.song() == expected);
            }
        }
    }
}

TEST_CASE("the edge of a pedal lights up for a moment when a click leads to it and it is in view already, in each rack")
{
    ColumnRig rig;
    const auto isLit = [&rig](const juce::String& name) {
        auto& card = rig.card(name);
        const auto picture = card.createComponentSnapshot(card.getLocalBounds());
        return test::isNear(picture.getPixelAt(picture.getWidth() / 2, 1), look::colour::active);
    };
    for (const auto rack : allRacks) {
        const auto first = mixer::nameOfPlace(firstPlaceOf(rack)), empty = mixer::nameOfPlace(firstPlaceOf(rack) + 1);
        CAPTURE(first);
        rig.change(setEffectAt(firstPlaceOf(rack), TrackFilter{}));
        const auto click = [&](const juce::String& name) {
            rig.window->click(rig.inColumn(name), rig.time += 1000);
            rig.settle();
        };
        rig.beginWith(rack, false);
        click(first);
        CHECK_FALSE(isLit(first)); // The rack that has come says enough.
        click(first);
        CHECK(isLit(first));
        test::letTimeGoBy(1500);
        CHECK_FALSE(isLit(first));
        test::ListsInside lists{rig.content};
        click(empty);
        CHECK_FALSE(isLit(empty)); // And so does the list.
    }
}

TEST_CASE("a click on the free area of a column opens its rack, in each rack, and never a list")
{
    ColumnRig rig;
    const Song before = rig.song();
    for (const auto rack : allRacks) {
        const auto first = rig.areaOf(firstPlaceOf(rack)), last = rig.areaOf(firstPlaceOf(rack) + placesIn(rack) - 1);
        std::vector<juce::Point<int>> free{{first.getCentreX(), first.getBottom() + 1},
                                           {last.getCentreX(), last.getBottom() + 6}};
        if (!rowOfGroup(rack)) // It has no MUTE and SOLO on the left flank.
            free.emplace_back(last.getX() + 10, rig.board().getHeight() - 30);
        for (const auto& point : free)
            for (const bool isOpen : openOrNot) {
                CAPTURE(mixer::RackChoice::titleOf(rack));
                CAPTURE(point.y);
                CAPTURE(isOpen);
                rig.beginWith(rack, isOpen);
                test::ListsInside lists{rig.content};
                rig.click(point);
                CHECK(rig.shelf().rack() == rack);
                CHECK_FALSE(lists.has("Reverb"));
            }
    }
    CHECK(rig.song() == before);
}

TEST_CASE("the free area of a column takes no press from a fader with its meter, a number, MUTE, SOLO or a send")
{
    ColumnRig rig;
    std::vector<juce::Component*> controls;
    for (const auto* strip : {"Track 1", "Tracks 1-4", "Tracks 13-16", "Master"}) {
        controls.push_back(&rig.fader(strip));
        controls.push_back(&rig.number(strip));
    }
    for (const auto* strip : {"Track 1", "Tracks 1-4", "Tracks 13-16"})
        for (const auto* button : {"mute", "solo"})
            controls.push_back(&rig.button(strip, button));
    controls.push_back(&rig.send(1, 1));
    for (auto* control : controls) {
        CAPTURE(control->getTitle());
        const auto area = rig.areaOf(*control);
        rig.beginWith(Rack::group2, true);
        for (const auto& point : {area.getTopLeft(), area.getCentre(), area.getBottomRight() - juce::Point{1, 1}}) {
            rig.click(point);
            CHECK(rig.shelf().rack() == Rack::group2);
        }
    }
}

TEST_CASE("a press on the free area that ends in another column opens nothing")
{
    ColumnRig rig;
    rig.beginWith(Rack::group2, true);
    const auto below = [&](Rack rack) {
        return juce::Point{rig.areaOf(firstPlaceOf(rack)).getRight() - 10, rig.board().getHeight() - 30}.toFloat();
    };
    rig.window->pressAt(rig.board(), below(Rack::tracks), rig.time += 1000);
    rig.window->dragTo(rig.board(), below(Rack::master), rig.time += 100);
    rig.window->releaseAt(rig.board(), below(Rack::master), rig.time += 100);
    rig.settle();
    CHECK(rig.shelf().rack() == Rack::group2);
}

TEST_CASE("beside a large view, only the place of its effect is left in the column, next to its sends")
{
    ColumnRig rig;
    rig.change(setEffect(2, Compressor{}));
    const auto rowOf = [&](const juce::Component& part) { return rig.areaOf(part).getVerticalRange(); };
    rig.press("Edit FX 3");
    for (int number = 1; number <= effectPlaceCount; ++number) {
        CAPTURE(number);
        CHECK(rig.inColumn("FX " + juce::String(number)).isShowing() == (number == 3));
    }
    CHECK(rowOf(rig.inColumn("FX 3")) == rowOf(rig.send(1, 3)));
    rig.showRack("Master");
    rig.window->click(rig.inColumn("FX 3"), rig.time += 1000);
    rig.settle();
    CHECK(rig.shelf().rack() == Rack::tracks);
    rig.press("Back to all effects");
    CHECK(rig.inColumn("FX 8").isShowing());
    CHECK(rowOf(rig.inColumn("FX 3")) == rowOf(rig.send(1, 3)));
}

TEST_CASE("a click on the name beside the large view of an effect of another rack leads to its pedal")
{
    ColumnRig rig;
    const juce::Point onName{35, mixer::TrackStrip::aboveOnlySend + mixer::TrackStrip::aboveSends + 12};
    for (const auto rack : allRacks)
        for (const bool isOpen : openOrNot) {
            if (rack == Rack::tracks)
                continue;
            const int place = firstPlaceOf(rack) + placesIn(rack) - 1;
            const auto name = mixer::nameOfPlace(place);
            CAPTURE(name);
            CAPTURE(isOpen);
            rig.change(setEffectAt(place, Compressor{}));
            rig.beginWith(rack, true);
            rig.press("Edit " + name);
            rig.beginWith(rack, isOpen);
            rig.click(onName);
            test::letTimeGoBy(300);
            CHECK(rig.shelf().rack() == rack);
            CHECK(rig.isWhole(name));
            CHECK(rig.app.engine.watchedCompressor().place() == place);
            rig.click(onName.translated(0, 100)); // The rest of the column belongs to FX 1 to 8.
            CHECK(rig.shelf().rack() == Rack::tracks);
            rig.press("Back to all effects");
        }
}
