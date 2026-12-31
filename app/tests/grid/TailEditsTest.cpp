// The tails lie beside everything else in the grid. So this edits, drags and turns controls at random, and draws only
// what changed, as a window does. Afterwards every pixel has to be that of the same pattern drawn anew.

#include "Drawing.h"
#include "ExamplePatterns.h"
#include "TestGrid.h"

#include <doctest/doctest.h>

#include <string>

using namespace iconsequence;

namespace {
constexpr int turns = 25;
constexpr int looksForEachComparison = 5; // An old pixel stays, so it is found a little later as well.

class RandomEdits : public test::TestGrid {
public:
    RandomEdits(float drawnScale, juce::int64 seed) : scale(drawnScale), dice(seed)
    {
        openPattern(test::busyPattern(), test::songWithEverySound());
        shown = picture();
        image = test::drawGrid(shown, scale);
    }

    void doSomething()
    {
        switch (dice.nextInt(11)) {
        case 0:
        case 1: return putSomething();
        case 2:
        case 3: return turnControl();
        case 4: return drag(juce::ModifierKeys::leftButtonModifier, "moves");
        case 5: return drag(juce::ModifierKeys::rightButtonModifier, "erases or sets the pitch");
        case 9: return drag(juce::ModifierKeys::middleButtonModifier, "sets the stop");
        case 6: return copyOnThePointer();
        case 7: return select();
        case 8: return changeTempo();
        default: return undoOrRedo();
        }
    }

    void compare()
    {
        CAPTURE(looks);
        CAPTURE(done);
        CHECK(test::largestDifference(image, test::drawGrid(shown, scale)) <= 8); // Clipping can round a soft edge.
    }

private:
    int random(int first, int last) { return dice.nextInt({first, last + 1}); }
    SlotPosition anySlot() { return {random(0, trackCount - 1), random(0, stepCount - 1)}; }

    // The playhead and the silent tracks are drawn here without playing or pressing MUTE.
    grid::GridPicture picture()
    {
        auto now = grid.shownPicture();
        now.playheadStyle = PlayheadStyle::box;
        now.playheadStep = playhead;
        now.isSilent = silent;
        return now;
    }

    void look(const std::string& what)
    {
        settle();
        done = what;
        if (dice.nextInt(3) == 0)
            playhead = (playhead + 1) % stepCount;
        if (dice.nextInt(12) == 0) {
            auto& isSilent = silent[static_cast<size_t>(random(0, trackCount - 1))];
            isSilent = !isSilent;
        }
        const auto now = picture();
        test::redrawChanges(image, shown, now, scale);
        shown = now;
        if (++looks % looksForEachComparison == 0)
            compare();
    }

    void putSomething()
    {
        const auto position = anySlot();
        const auto kind = dice.nextInt(8);
        if (kind == 0)
            put(position, Empty{});
        else if (kind < 3)
            put(position, Stop{});
        else if (kind == 3 && position.step > stepCount / 2)
            put(position, PatternBreak{});
        else
            put(position, Note{.pitch = Pitch{random(Pitch::lowest, Pitch::highest)},
                               .instrument = InstrumentNumber{random(1, trackCount)},
                               .velocity = Velocity{random(Velocity::lowest, Velocity::highest)},
                               .glide = dice.nextInt(4) == 0});
        look("put something");
    }

    void turnControl()
    {
        const auto position = anySlot();
        const Slot slot = slots().at(position);
        const auto* note = std::get_if<Note>(&slot);
        const auto instrument = note != nullptr ? note->instrument : InstrumentNumber{random(1, trackCount)};
        struct Way {
            std::string control;
            int lowest, highest;
        };
        const std::vector<Way> ways{
            {"attack", 1, 2000}, {"decay", 20, 6000}, {"sustain", 0, 100}, {"release", 20, 4000}};
        const auto& way = ways[static_cast<size_t>(random(0, 3))];
        for (int movement = 0; movement < 3; ++movement) {
            const auto value = static_cast<double>(random(way.lowest, way.highest));
            REQUIRE(context.editor.apply(setInstrumentControl(instrument, way.control, value)).ok());
            look("turn " + way.control);
        }
    }

    void drag(int button, const char* what)
    {
        finger.held = button;
        const auto from = anySlot();
        finger.press(centreOf(from));
        look(std::string{"press "} + what);
        for (int movement = 0; movement < 3; ++movement) {
            finger.dragTo(centreOf(anySlot()));
            look(std::string{"drag "} + what);
        }
        if (dice.nextInt(3) == 0) {
            type(juce::KeyPress{juce::KeyPress::escapeKey});
            look("Escape");
        }
        finger.release();
        finger.held = juce::ModifierKeys::leftButtonModifier;
        look(std::string{"release "} + what);
    }

    void copyOnThePointer()
    {
        select();
        context.workspace.pressClone();
        for (int movement = 0; movement < 3; ++movement) {
            finger.moveWithNothingPressed(centreOf(anySlot()));
            look("carry a copy");
        }
        finger.leave();
        type(juce::KeyPress{juce::KeyPress::escapeKey});
        look("let the copy go");
    }

    void select()
    {
        const auto from = anySlot(), to = anySlot();
        context.workspace.select(dice.nextBool() ? SlotRect::single(from) : SlotRect::spanning(from, to));
        look("select");
    }

    void changeTempo()
    {
        REQUIRE(context.editor.apply(setTempo(Tempo{random(Tempo::lowest, Tempo::highest)})).ok());
        look("tempo");
        REQUIRE(context.editor.apply(setShuffle(Shuffle{random(Shuffle::lowest, Shuffle::highest)})).ok());
        look("shuffle");
    }

    void undoOrRedo()
    {
        for (int i = 0; i < 2; ++i) {
            context.workspace.undo();
            look("undo");
        }
        context.workspace.redo();
        look("redo");
    }

    float scale;
    juce::Random dice;
    grid::GridPicture shown;
    juce::Image image;
    std::array<bool, trackCount> silent{};
    int playhead = 0, looks = 0;
    std::string done;
};
} // namespace

TEST_CASE("after random edits, drags and turns of controls every pixel is that of the pattern drawn anew")
{
    juce::int64 seed = 1;
    // The smallest window, the usual one, two sizes that Windows offers, and a sharp screen.
    for (const auto scale : {0.75f, 1.0f, 1.25f, 1.5f, 2.0f}) {
        CAPTURE(scale);
        RandomEdits edits{scale, seed++};
        for (int turn = 0; turn < turns; ++turn)
            edits.doSomething();
        edits.compare();
    }
}
