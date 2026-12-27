// The colour that somebody chose for an instrument. It belongs to the number, whatever sound that has.

#include "../ButtonLook.h"
#include "SynthRig.h"
#include "core/edit/TrackLockCommands.h"
#include "synth/SynthArea.h"

using namespace iconsequence;
using test::SynthRig;

namespace {
const juce::Colour bright{250, 240, 120}, dark{40, 20, 90};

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

    void checkNumbersAre(juce::Colour colour)
    {
        const auto name = "Instrument " + juce::String(instrument.number().value()) + ", " + instrument.shownName();
        for (juce::Component* place : std::initializer_list<juce::Component*>{&strip, &page->titleRow()}) {
            auto& number = test::buttonNamed(*place, name);
            CHECK(test::pointsIn(number, colour) > number.getWidth() * number.getHeight() / 2);
            CHECK(test::pointsIn(number, look::textOn(colour)) > 0);
        }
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
