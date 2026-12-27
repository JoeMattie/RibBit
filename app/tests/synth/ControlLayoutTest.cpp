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
    const auto places = placesIn(synthpage::layOut(controls, page));
    CHECK(places.size() == controls.size());
    for (size_t index = 0; index < places.size(); ++index) {
        const auto& place = places[index];
        CAPTURE(place.control->id);
        CHECK(page.contains(place.bounds));
        const auto rows =
            place.control->choicesInView
                ? (static_cast<int>(place.control->choices.size()) + place.choicesInRow - 1) / place.choicesInRow
                : 1;
        CHECK(place.bounds.getHeight() / rows >= look::size::touchTarget - 4); // Less the gap between them.
        CHECK(place.bounds.getWidth() / place.choicesInRow >= look::size::touchTarget);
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
    REQUIRE(blocks.size() == 4);
    CHECK(blocks[0].heading == "Tone");
    CHECK(blocks[1].heading == "Chord"); // Under the tones, although it comes last in the table.
    CHECK(blocks[1].headingBounds.getX() == blocks[0].headingBounds.getX());
    CHECK(blocks[1].headingBounds.getY() > blocks[0].headingBounds.getY());
    CHECK(blocks[2].heading == "Sound");
    CHECK(blocks[3].heading == "Movement");
    CHECK(blocks[2].places.size() == 3);
}

TEST_CASE("nothing to show needs no room")
{
    CHECK(synthpage::layOut({}, page).empty());
}
