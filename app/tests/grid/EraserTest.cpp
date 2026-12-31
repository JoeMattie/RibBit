#include "../HiddenWindow.h"
#include "SongGrid.h"

#include <doctest/doctest.h>

#include <functional>
#include <string>
#include <vector>

using namespace iconsequence;
using juce::KeyPress;
using Mods = juce::ModifierKeys;

namespace {
constexpr SlotPosition from{5, 10};
const Slot note{Note{.pitch = Pitch{60}}};

// A row of notes on each of three tracks, from step 8 to the last one.
struct GridWithRows : test::TestGrid {
    GridWithRows()
    {
        SlotGrid slots;
        for (int track = from.track - 1; track <= from.track + 1; ++track)
            for (int step = 8; step < stepCount; ++step)
                slots.at({track, step}) = note;
        openPattern(slots);
        context.workspace.select(SlotRect::single({1, 1}));
    }
    // Counted in slots from the middle of the one where it begins.
    juce::Point<float> pointAt(float slotsToTheRight, float tracksDown = 0) const
    {
        const auto way = centreOf({from.track + 1, from.step + 1}) - centreOf(from);
        return centreOf(from) + juce::Point{way.x * slotsToTheRight, way.y * tracksDown};
    }
    bool isUntouched(const std::shared_ptr<const Song>& song) const
    {
        return context.editor.snapshot() == song && grid.shownPicture().slots == slots();
    }
};

} // namespace

TEST_CASE("a right drag from an empty step clears only the last step and Escape cancels it")
{
    for (const bool cancel : {false, true}) {
        GridWithRows t;
        t.put(from, Empty{});
        const auto before = t.slots();
        t.pressRight(from);
        t.finger.dragTo(t.pointAt(7));
        t.finger.dragTo(t.pointAt(4));
        auto expected = before;
        expected.at({from.track, from.step + 4}) = Empty{};
        CHECK(t.grid.shownPicture().slots == expected);
        CHECK(t.slots() == before);
        if (cancel)
            t.type(KeyPress{KeyPress::escapeKey});
        t.finger.release();
        CHECK(t.slots() == (cancel ? before : expected));
    }
}

TEST_CASE("a finger or a pen that counts as the right button never erases by dragging")
{
    using Source = juce::MouseInputSource::InputSourceType;
    std::vector sources{Source::pen};
#if !JUCE_MAC
    sources.push_back(Source::touch); // A Mac has no touch mouse source.
#endif
    for (const auto source : sources) {
        CAPTURE(static_cast<int>(source));
        GridWithRows t;
        const auto song = t.context.editor.snapshot();
        test::HiddenWindow window{t.grid};
        window.button = Mods{Mods::rightButtonModifier};
        window.releaseAt(t.grid, t.pointAt(0), 4000, source); // JUCE drops the first event of a pen.
        window.pressAt(t.grid, t.pointAt(0), 5000, source);
        REQUIRE(t.context.workspace.isDragging());
        window.dragTo(t.grid, t.pointAt(0.3f), 5020, source);
        window.dragTo(t.grid, t.pointAt(3), 5040, source);
        window.releaseAt(t.grid, t.pointAt(3), 5060, source);
        CHECK(t.isUntouched(song));
    }
}
