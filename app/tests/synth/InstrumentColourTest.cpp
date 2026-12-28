// The colour that somebody chose for an instrument. It belongs to the number, whatever sound that has.

#include "../ButtonLook.h"
#include "../OtherSkin.h"
#include "SynthRig.h"
#include "core/edit/TrackLockCommands.h"
#include "synth/SynthArea.h"

using namespace iconsequence;
using test::SynthRig;

namespace {
const juce::Colour bright{250, 240, 120}, dark{40, 20, 90};

// Where two buttons of the same size do not look the same.
std::vector<juce::Point<int>> pointsUnlike(juce::Button& one, juce::Button& other)
{
    const auto picture = test::pictureOf(one), otherPicture = test::pictureOf(other);
    REQUIRE(picture.getBounds() == otherPicture.getBounds());
    std::vector<juce::Point<int>> found;
    for (int y = 0; y < picture.getHeight(); ++y)
        for (int x = 0; x < picture.getWidth(); ++x)
            if (picture.getPixelAt(x, y) != otherPicture.getPixelAt(x, y))
                found.emplace_back(x, y);
    return found;
}

// The number stands in the strip under the grid and in the title of the synth page.
struct ColourRig : SynthRig {
    ColourRig()
    {
        openPage();
        strip.setSize(layout::areaBounds().synth.getWidth(), layout::areaBounds().synth.getHeight());
        settle();
    }

    void choose(std::optional<juce::Colour> colour)
    {
        instrument.setColour(colour);
        settle();
    }

    juce::Button& numberIn(juce::Component& place)
    {
        const auto name = "Instrument " + juce::String(instrument.number().value()) + ", " + instrument.shownName();
        return test::buttonNamed(place, name);
    }

    void checkNumbersAre(juce::Colour colour)
    {
        for (juce::Component* place : std::initializer_list<juce::Component*>{&strip, &page->titleRow()}) {
            auto& number = numberIn(*place);
            CHECK(test::pointsIn(number, colour) > number.getWidth() * number.getHeight() / 2);
            CHECK(test::pointsIn(number, look::textOn(colour)) > 0);
        }
    }

    void checkPencilIs(juce::Colour ink)
    {
        auto& number = numberIn(page->titleRow());
        const auto points = pointsUnlike(number, numberIn(strip));
        const auto picture = test::pictureOf(number);
        const auto corner = number.getLocalBounds().withTrimmedLeft(number.getWidth() / 2 + 4).withTrimmedTop(
            number.getHeight() / 2 + 4);
        CHECK(points.size() > 20);
        CHECK(std::ranges::all_of(points, [&](juce::Point<int> point) { return corner.contains(point); }));
        CHECK(std::ranges::count_if(points, [&](juce::Point<int> point) {
                  return picture.getPixelAt(point.x, point.y) == ink;
              }) > 5);
    }

    SynthArea strip{app};
};
} // namespace

TEST_CASE("the number shows the chosen colour, black on a bright one and white on a dark one")
{
    ColourRig rig;
    rig.checkNumbersAre(look::instrumentColour(1));
    REQUIRE(look::textOn(bright) != look::textOn(dark));
    for (const auto colour : {bright, dark}) {
        rig.choose(colour);
        rig.checkNumbersAre(colour);
    }
    rig.choose(std::nullopt);
    rig.checkNumbersAre(look::instrumentColour(1));
    CHECK(test::undoStepsIn(rig.app.editor) == 3);
}

TEST_CASE("only the Edit panel has a pencil on the number, in the colour of its digits")
{
    for (const auto& skin : {look::Skin{}, test::otherSkin()}) {
        const test::SkinForATest shown{skin};
        ColourRig rig;
        for (const auto colour : {bright, dark}) {
            CAPTURE(colour.toString());
            rig.choose(colour);
            rig.page->show(SynthPage::Shows::controls);
            rig.checkPencilIs(look::textOn(colour));
            rig.page->show(SynthPage::Shows::sounds);
            rig.checkPencilIs(look::textOn(colour));
        }
    }
}

TEST_CASE("the tooltip of the number begins with the right click")
{
    ColourRig rig;
    for (juce::Component* place : std::initializer_list<juce::Component*>{&rig.strip, &rig.page->titleRow()})
        CHECK(rig.numberIn(*place).getTooltip() ==
              "Instrument 1, Plain. Right-click to change the colour, tap to see all instruments.");
}

TEST_CASE("another sound leaves the colour of the number, and Copy gives the new number its default")
{
    ColourRig rig;
    rig.choose(bright);
    rig.instrument.load(test::smallPresets()[1].sound);
    rig.settle();
    CHECK(rig.sound().name == "Low");
    rig.checkNumbersAre(bright);

    test::press(rig.page->titleRow(), "Copy");
    rig.settle();
    REQUIRE(rig.instrument.number() == InstrumentNumber{2});
    CHECK(rig.sound().name == "Low");
    rig.checkNumbersAre(look::instrumentColour(2));
    rig.instrument.open(1);
    rig.settle();
    rig.checkNumbersAre(bright);
}

TEST_CASE("a sound that is saved from an instrument with a colour has none")
{
    ColourRig rig;
    rig.choose(bright);
    REQUIRE(rig.instrument.saveAs("Mine").ok());
    REQUIRE(rig.own.all().size() == 1);
    CHECK_FALSE(rig.own.all().front().sound.colour);
    CHECK(rig.instrument.chosenColour() == bright);
}

TEST_CASE("the empty slot has no colour to change")
{
    SynthRig rig;
    rig.instrument.open(2);
    REQUIRE(rig.instrument.isEmptySlot());
    const auto before = rig.app.editor.snapshot();
    rig.instrument.setColour(bright);
    CHECK(rig.app.editor.snapshot() == before);
    CHECK_FALSE(rig.instrument.chosenColour());
}

TEST_CASE("the number of the empty slot has no pencil, and its tooltip offers no right click")
{
    SynthRig rig;
    rig.openPage();
    rig.instrument.open(2);
    rig.settle();
    REQUIRE(rig.instrument.isEmptySlot());
    InstrumentPicker underTheGrid{rig.instrument, rig.app};
    underTheGrid.setSize(InstrumentPicker::width, look::size::touchTarget);
    auto& number = rig.inTitle("Instrument 2, new");
    CHECK(pointsUnlike(number, test::buttonNamed(underTheGrid, "Instrument 2, new")).empty());
    CHECK(number.getTooltip() == "Instrument 2, new. Tap to see all instruments.");
}

TEST_CASE("with Track Lock, the number shows the colour of the instrument of the track")
{
    ColourRig rig;
    REQUIRE(rig.app.workspace.change(switchTrackLockOn(makeNewSong().instruments.front())));
    rig.settle();
    rig.app.workspace.tapSlot({4, 0});
    rig.settle();
    REQUIRE(rig.instrument.number() == InstrumentNumber{5});
    rig.choose(bright);
    rig.checkNumbersAre(bright);
    rig.app.workspace.tapSlot({5, 0});
    rig.settle();
    rig.checkNumbersAre(look::instrumentColour(6));
}
