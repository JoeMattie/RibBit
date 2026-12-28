#include "SynthRig.h"
#include "synth/ControlLayout.h"

using namespace iconsequence;

namespace {
const juce::Rectangle<int> page{0, 0, 1248, 169};

std::vector<const ControlInfo*> pointersTo(std::span<const ControlInfo> table)
{
    std::vector<const ControlInfo*> controls;
    for (const auto& info : table)
        if (!info.hidden)
            controls.push_back(&info);
    return controls;
}

std::vector<synthpage::ControlPlace> placesIn(const std::vector<synthpage::ControlBlock>& blocks)
{
    std::vector<synthpage::ControlPlace> places;
    for (const auto& block : blocks)
        places.insert(places.end(), block.places.begin(), block.places.end());
    return places;
}

void checkEverythingFits(const std::vector<const ControlInfo*>& controls)
{
    const auto blocks = synthpage::layOut(controls, page);
    const auto places = placesIn(blocks);
    CHECK(places.size() == controls.size());
    const auto oscillators = std::ranges::find(blocks, synthpage::oscillatorHeading, &synthpage::ControlBlock::heading);
    REQUIRE(oscillators != blocks.end());
    CHECK(page.contains(oscillators->bounds));
    CHECK(oscillators->bounds.getWidth() >= 2 * look::size::touchTarget);
    for (size_t index = 0; index < places.size(); ++index) {
        const auto& place = places[index];
        CAPTURE(place.control->id);
        CHECK(page.contains(place.bounds));
        const auto isList = place.control->control == Control::waveform; // It scrolls, beside the display.
        const auto rows =
            place.control->choicesInView && !isList
                ? (static_cast<int>(place.control->choices.size()) + place.choicesInRow - 1) / place.choicesInRow
                : 1;
        CHECK(place.bounds.getHeight() / rows >= look::size::touchTarget - 4); // Less the gap between them.
        CHECK(place.bounds.getWidth() / place.choicesInRow >= look::size::touchTarget);
        CHECK_FALSE(place.bounds.intersects(oscillators->bounds));
        for (size_t other = 0; other < index; ++other)
            CHECK_FALSE(place.bounds.intersects(places[other].bounds));
    }
}
} // namespace

TEST_CASE("every control has a place of its own that a finger can hit")
{
    SUBCASE("in the real table, even when controls that replace each other are all shown")
    {
        checkEverythingFits(pointersTo(controlTable()));
    }
    SUBCASE("in a small table")
    {
        checkEverythingFits(pointersTo(test::smallTable()));
    }
}

TEST_CASE("controls stand under the heading of their group, in the order of the table")
{
    const auto blocks = synthpage::layOut(pointersTo(test::smallTable()), page);
    REQUIRE(blocks.size() == 5);
    CHECK(blocks[0].heading == "Oscillator");
    CHECK(blocks[1].heading == "Tone");
    CHECK(blocks[2].heading == "Chord"); // Under the tones, although it comes last in the table.
    CHECK(blocks[2].headingBounds.getX() == blocks[1].headingBounds.getX());
    CHECK(blocks[2].headingBounds.getY() > blocks[1].headingBounds.getY());
    CHECK(blocks[3].heading == "Sound");
    CHECK(blocks[4].heading == "Movement");
    CHECK(blocks[3].places.size() == 3);
}

TEST_CASE("what the whole sound has once stands at the far left, before the choice of the oscillator and its loudness")
{
    const auto blocks = synthpage::layOut(pointersTo(controlTable()), page);
    REQUIRE(blocks.size() > 3);
    CHECK(blocks[0].heading == "All four");
    REQUIRE(blocks[0].places.size() == 2);
    CHECK(blocks[0].places[0].control == &controlInfo(Control::soundVolume));
    CHECK(blocks[0].places[1].control == &controlInfo(Control::glideTime));
    CHECK(blocks[0].bounds.getX() == page.getX());
    CHECK(blocks[1].heading == "Arpeggiator");
    CHECK(blocks[2].heading == "Oscillator");
    CHECK(blocks[3].heading == "Output");
    for (size_t block = 1; block < 4; ++block)
        CHECK(blocks[block].bounds.getX() > blocks[block - 1].bounds.getRight());
}

TEST_CASE("the four pitches of the arpeggiator are boxes of one size, two by two, and its speed is below them")
{
    const auto blocks = synthpage::layOut(pointersTo(controlTable()), page);
    const auto& places = blocks.at(1).places;
    REQUIRE(places.size() == 5);
    CHECK(places[0].control == &controlInfo(Control::arpeggio2));
    CHECK(places[3].control == &controlInfo(Control::arpeggio5));
    CHECK(places[4].control == &controlInfo(Control::arpeggioSpeed));
    CHECK(places[1].bounds.getX() > places[0].bounds.getRight());
    CHECK(places[2].bounds.getY() > places[0].bounds.getBottom());
    CHECK(places[4].bounds.getY() > places[2].bounds.getBottom());
    CHECK(places[4].bounds.getX() == places[0].bounds.getX());
    CHECK(places[4].bounds.getRight() == places[1].bounds.getRight());
    for (size_t place = 0; place < 4; ++place) {
        CAPTURE(place);
        CHECK(places[place].bounds.getX() == places[place % 2].bounds.getX());
        CHECK(places[place].bounds.getY() == places[place / 2 * 2].bounds.getY());
        CHECK(places[place].bounds.getWidth() == places[0].bounds.getWidth());
        CHECK(places[place].bounds.getHeight() == places[0].bounds.getHeight());
    }
}

TEST_CASE("nothing to show needs no room")
{
    CHECK(synthpage::layOut({}, page).empty());
}
