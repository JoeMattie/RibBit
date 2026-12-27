// Ctrl, and Option on a Mac, switch a drag of notes between Move and Clone until it is let go. The box at the target
// says which: white for Move, red for Clone.

#include "Drawing.h"
#include "../HiddenWindow.h"
#include "TestGrid.h"

#include <doctest/doctest.h>

#include <optional>
#include <string>
#include <vector>

using namespace iconsequence;
using juce::KeyPress;
using Mods = juce::ModifierKeys;

namespace {
constexpr int left = Mods::leftButtonModifier, middle = Mods::middleButtonModifier, right = Mods::rightButtonModifier;
constexpr int ctrl = Mods::ctrlModifier, noKey = Mods::noModifiers;
#if JUCE_MAC
const std::vector keysThatClone{ctrl, static_cast<int>(Mods::altModifier)};
#else
const std::vector keysThatClone{ctrl};
#endif

const Note note{.pitch = Pitch{60}}, other{.pitch = Pitch{72}};
constexpr SlotPosition source{2, 6}, onTheWay{4, 11}, target{8, 17};
constexpr SlotDistance way{.tracks = target.track - source.track, .steps = target.step - source.step};
constexpr SlotRect block{.track = 2, .step = 6, .tracks = 3, .steps = 4};

SlotRect moved(SlotRect rect, SlotDistance distance)
{
    rect.track += distance.tracks;
    rect.step += distance.steps;
    return rect;
}

SlotGrid afterDrop(const SlotGrid& before, const SlotRect& grabbed, bool clones)
{
    auto after = before;
    const auto forEachFilled = [&](auto change) {
        for (int track = grabbed.track; track < grabbed.track + grabbed.tracks; ++track)
            for (int step = grabbed.step; step < grabbed.step + grabbed.steps; ++step)
                if (const auto& slot = before.at({track, step}); !std::holds_alternative<Empty>(slot))
                    change(SlotPosition{track, step}, slot);
    };
    if (!clones)
        forEachFilled([&](SlotPosition from, const Slot&) { after.at(from) = Empty{}; });
    forEachFilled([&](SlotPosition from, const Slot& slot) {
        after.at({from.track + way.tracks, from.step + way.steps}) = slot;
    });
    return after;
}

// Three tracks with two notes and a stop. Either all of it is selected, or a slot somewhere else.
struct DraggedGrid : test::TestGrid {
    explicit DraggedGrid(bool isBlockSelected = false, const Slot& atSource = note)
        : grabbed(isBlockSelected ? block : SlotRect::single(source))
    {
        put(source, atSource);
        put({3, 7}, Stop{});
        put({4, 9}, other);
        context.workspace.select(isBlockSelected ? block : SlotRect::single({12, 2}));
    }

    std::shared_ptr<const Song> song() const { return context.editor.snapshot(); }
    juce::Image image() const { return test::drawGrid(grid.shownPicture()); }

    // The colour of the line around these slots, when it goes all the way round without a gap.
    std::string boxAround(const SlotRect& slots) const { return boxAround(slots, image()); }
    std::string boxAround(const SlotRect& slots, const juce::Image& drawn) const
    {
        const auto edge = grid.slotPlaces().slots(slots);
        const auto isAcross = [&](juce::Point<float> point, juce::Point<float> outwards, juce::Colour colour) {
            for (float reach = -grid::outlineReach; reach <= grid::outlineReach; ++reach)
                if (const auto pixel = (point + outwards * reach).toInt(); drawn.getPixelAt(pixel.x, pixel.y) == colour)
                    return true;
            return false;
        };
        const auto goesRound = [&](juce::Colour colour) {
            constexpr float corner = 8.0f;
            for (auto x = edge.getX() + corner; x < edge.getRight() - corner; ++x)
                if (!isAcross({x, edge.getY()}, {0, -1}, colour) || !isAcross({x, edge.getBottom()}, {0, 1}, colour))
                    return false;
            for (auto y = edge.getY() + corner; y < edge.getBottom() - corner; ++y)
                if (!isAcross({edge.getX(), y}, {-1, 0}, colour) || !isAcross({edge.getRight(), y}, {1, 0}, colour))
                    return false;
            return true;
        };
        for (const auto& [name, colour] :
             {std::pair{"white", juce::Colours::white}, std::pair{"red", look::colour::ribbitRed},
              std::pair{"green", look::colour::ribbitGreen}})
            if (goesRound(colour))
                return name;
        return "none";
    }

    // Among the slots, because the number of the cursor's track beside them is always green.
    bool showsGreen(const juce::Image& drawn) const
    {
        const auto slots = grid.slotPlaces().allSlots().toNearestInt();
        const juce::Image::BitmapData pixels{drawn, juce::Image::BitmapData::readOnly};
        for (int y = slots.getY(); y < slots.getBottom(); ++y)
            for (int x = slots.getX(); x < slots.getRight(); ++x)
                if (pixels.getPixelColour(x, y) == look::colour::ribbitGreen)
                    return true;
        return false;
    }

    // What the grid promises now, before the release: the box, the pointer and the slots.
    void checkShows(const SlotRect& landing, bool clones)
    {
        const auto drawn = image();
        CHECK(boxAround(landing, drawn) == (clones ? "red" : "white"));
        CHECK_FALSE(showsGreen(drawn)); // No cursor, no plus and no selection beside the box.
        CHECK(grid.shownPicture().selection == landing);
        CHECK((grid.shownPicture().slots.at(source) == slots().at(source)) == clones);
        CHECK(grid.getMouseCursor() ==
              (clones ? juce::MouseCursor::CopyingCursor : juce::MouseCursor::DraggingHandCursor));
    }

    SlotRect grabbed;
};

// What is held from one moment of a drag to the next. The pointer goes to the place, or stays where it is without one.
struct Moment {
    bool isKeyHeld;
    std::optional<SlotPosition> pointerGoesTo;
};

struct Drag {
    std::string name;
    bool isKeyHeldAtPress;
    std::vector<Moment> moments; // The last one is the drop, at the target.
};

const std::vector drags{
    Drag{"no key", false, {{false, onTheWay}, {false, target}}},
    Drag{"held from the press to the drop", true, {{true, onTheWay}, {true, target}}},
    Drag{"held at the press, and up before the drop", true, {{true, onTheWay}, {false, std::nullopt}, {false, target}}},
    Drag{"pressed on the way", false, {{false, onTheWay}, {true, std::nullopt}, {true, target}}},
    Drag{"pressed at the target, with the pointer still", false, {{false, target}, {true, std::nullopt}}},
    Drag{"let go of at the target, with the pointer still", true, {{true, target}, {false, std::nullopt}}},
    Drag{"pressed and let go of, with the pointer still",
         false,
         {{false, target}, {true, std::nullopt}, {false, std::nullopt}}},
    Drag{"let go of and pressed again, with the pointer still",
         true,
         {{true, target}, {false, std::nullopt}, {true, std::nullopt}}}};
} // namespace

TEST_CASE("Ctrl switches a drag between Move and Clone at any time, the box says which, and the drop does it")
{
    for (const auto key : keysThatClone)
        for (const auto& drag : drags)
            for (const auto button : {DragAction::move, DragAction::copy})
                for (const bool isBlock : {false, true})
                    for (const bool isPlaying : {false, true}) {
                        CAPTURE(key);
                        CAPTURE(drag.name);
                        CAPTURE(isBlock);
                        CAPTURE(isPlaying);
                        CAPTURE((button == DragAction::copy));
                        DraggedGrid t{isBlock};
                        t.context.workspace.setDragAction(button);
                        if (isPlaying)
                            t.context.workspace.togglePlay();
                        const auto before = t.song();
                        const auto slotsBefore = t.slots();

                        bool clones = false;
                        t.finger.held = Mods{left | (drag.isKeyHeldAtPress ? key : noKey)};
                        t.finger.press(t.centreOf(source));
                        auto pointer = source;
                        for (const auto& [isKeyHeld, pointerGoesTo] : drag.moments) {
                            t.finger.changeKeys(isKeyHeld ? key : noKey);
                            if (pointerGoesTo)
                                t.finger.dragTo(t.centreOf(pointer = *pointerGoesTo));
                            t.hear(1000);
                            clones = isKeyHeld || button == DragAction::copy;
                            t.checkShows(moved(t.grabbed, {.tracks = pointer.track - source.track,
                                                           .steps = pointer.step - source.step}),
                                         clones);
                            CHECK(t.song() == before); // Nothing changes before the drop.
                        }

                        const auto shown = t.grid.shownPicture().slots;
                        t.finger.release();
                        CHECK(t.slots() == afterDrop(slotsBefore, t.grabbed, clones));
                        CHECK(t.slots() == shown);
                        CHECK(t.context.workspace.selection() == moved(t.grabbed, way));
                        CHECK(t.boxAround(moved(t.grabbed, way)) == "green");
                        CHECK(t.context.workspace.dragAction() == button);

                        t.context.workspace.undo();
                        CHECK(*t.song() == *before);
                    }
}

TEST_CASE("a key that changes together with the release counts")
{
    for (const bool isHeldAtDrop : {false, true}) {
        DraggedGrid t;
        t.finger.held = Mods{left | (isHeldAtDrop ? noKey : ctrl)};
        t.finger.press(t.centreOf(source));
        t.finger.dragTo(t.centreOf(target));
        t.finger.held = Mods{left | (isHeldAtDrop ? ctrl : noKey)};
        t.finger.release();
        CHECK((t.slots().at(source) == Slot{note}) == isHeldAtDrop);
        CHECK(t.slots().at(target) == Slot{note});
    }
}

TEST_CASE("a real window tells the grid about a key while the pointer stands still, also beside the grid")
{
    DraggedGrid t;
    juce::Component page, beside;
    page.setSize(t.grid.getWidth(), t.grid.getHeight() + 100);
    page.addAndMakeVisible(t.grid);
    page.addAndMakeVisible(beside);
    beside.setBounds(0, t.grid.getHeight(), t.grid.getWidth(), 100);
    {
        test::HiddenWindow window{page};
        window.pressAt(t.grid, t.centreOf(source), 5000);
        window.dragTo(t.grid, t.centreOf(target), 5100);
        t.checkShows(SlotRect::single(target), false);
        window.changeKeys(ctrl);
        t.checkShows(SlotRect::single(target), true);
        window.changeKeys(noKey);
        t.checkShows(SlotRect::single(target), false);

        const auto below = t.centreOf(target).withY(static_cast<float>(t.grid.getHeight() + 50));
        window.dragTo(t.grid, below, 5200);
        CHECK_FALSE(t.grid.shownPicture().landsAsCopy);
        window.changeKeys(ctrl);
        CHECK(t.grid.shownPicture().landsAsCopy);
        CHECK(t.grid.getMouseCursor() == juce::MouseCursor::CopyingCursor);
        window.releaseAt(t.grid, below, 5300);
        CHECK(t.slots().at(source) == Slot{note});
        CHECK(t.slots().at({trackCount - 1, target.step}) == Slot{note});
    }
    page.removeAllChildren();
}

TEST_CASE("Escape ends a drag in either mode and brings everything back, and keys do nothing until the next press")
{
    for (const bool isBlock : {false, true})
        for (const bool clones : {false, true}) {
            CAPTURE(isBlock);
            CAPTURE(clones);
            DraggedGrid t{isBlock};
            const auto song = t.song();
            const auto selection = t.context.workspace.selection();
            const auto image = t.image();
            const auto checkIsAsBefore = [&] {
                CHECK(t.song() == song);
                CHECK(t.context.workspace.selection() == selection);
                CHECK(test::largestDifference(t.image(), image) == 0);
            };
            t.finger.press(t.centreOf(source));
            t.finger.dragTo(t.centreOf(target));
            if (clones)
                t.finger.changeKeys(ctrl);
            t.checkShows(moved(t.grabbed, way), clones);
            t.type(KeyPress{KeyPress::escapeKey, Mods{clones ? ctrl : noKey}, 0});
            checkIsAsBefore();
            t.finger.changeKeys(clones ? noKey : ctrl);
            checkIsAsBefore();
            t.finger.release();
            checkIsAsBefore();
        }
}

TEST_CASE("the pointer changes at once with a key and with Escape, while the mouse stands still")
{
    // JUCE asks here each time it puts a pointer on the screen.
    struct PointerOnScreen final : juce::LookAndFeel_V4 {
        juce::MouseCursor getMouseCursorFor(juce::Component& component) override
        {
            return shown = juce::LookAndFeel_V4::getMouseCursorFor(component);
        }
        juce::MouseCursor shown;
    };
    for (const bool clones : {false, true}) {
        CAPTURE(clones);
        DraggedGrid t;
        PointerOnScreen pointer;
        t.grid.setLookAndFeel(&pointer);
        {
            test::HiddenWindow window{t.grid};
            window.pressAt(t.grid, t.centreOf(source), 5000);
            window.dragTo(t.grid, t.centreOf(target), 5100);
            window.changeKeys(ctrl);
            CHECK(pointer.shown == juce::MouseCursor::CopyingCursor);
            window.changeKeys(noKey);
            CHECK(pointer.shown == juce::MouseCursor::DraggingHandCursor);
            if (clones)
                window.changeKeys(ctrl);
            window.getPeer()->handleKeyPress(KeyPress{KeyPress::escapeKey});
            CHECK(pointer.shown == juce::MouseCursor::NormalCursor);
            window.releaseAt(t.grid, t.centreOf(target), 5200);
        }
        t.grid.setLookAndFeel(nullptr);
    }
}

TEST_CASE("a drag that always clones is red whatever keys are held or let go of")
{
    struct Case {
        std::string name;
        int button;
        Slot dragged;
        bool isSecondPress;
    };
    for (const auto& [name, button, dragged, isSecondPress] :
         {Case{"END with the middle button", middle, PatternBreak{}, false},
          Case{"right after a click", left, note, true},
          Case{"END with the right button", right, PatternBreak{}, false}}) {
        CAPTURE(name);
        DraggedGrid t{false, dragged};
        if (isSecondPress)
            t.pressTwice(source);
        t.finger.held = Mods{button};
        if (!isSecondPress)
            t.finger.press(t.centreOf(source));
        const auto before = t.song();
        t.finger.dragTo(t.centreOf({source.track - 1, source.step})); // To the right, the right button would erase.
        t.finger.dragTo(t.centreOf(target));
        for (const auto keys : {noKey, ctrl, noKey, static_cast<int>(Mods::shiftModifier), noKey}) {
            t.finger.changeKeys(keys);
            t.checkShows(SlotRect::single(target), true);
        }
        t.finger.release();
        CHECK(t.slots().at(source) == dragged);
        CHECK(t.slots().at(target) == dragged);
        t.context.workspace.undo();
        CHECK(*t.song() == *before);
    }
}

TEST_CASE("Shift decides only at the start whether it is a selection box, and Ctrl makes no difference to one")
{
    DraggedGrid t;
    const auto before = t.song();
    const auto box = SlotRect::spanning(source, target);
    t.finger.held = Mods{left | Mods::shiftModifier};
    t.finger.press(t.centreOf(source));
    t.finger.dragTo(t.centreOf(target));
    for (const auto keys : {noKey, ctrl, noKey}) {
        t.finger.changeKeys(keys);
        CHECK(t.grid.shownPicture().isBoxBeingDrawn);
        CHECK(t.boxAround(box) == "red");
        CHECK(t.grid.getMouseCursor() == juce::MouseCursor::NormalCursor);
    }
    t.finger.release();
    CHECK(t.context.workspace.selection() == box);
    CHECK(t.song() == before);

    t.context.workspace.select(SlotRect::single({12, 2}));
    t.finger.press(t.centreOf(source));
    t.finger.dragTo(t.centreOf(target));
    t.finger.changeKeys(Mods::shiftModifier); // Too late for a box.
    t.checkShows(SlotRect::single(target), false);
    t.finger.release();
    CHECK(t.slots().at(source) == Slot{Empty{}});
    CHECK(t.slots().at(target) == Slot{note});
}

TEST_CASE("a key that changes shows nothing while there is nothing to drop")
{
    DraggedGrid t;
    const auto song = t.song();
    const auto selection = t.context.workspace.selection();
    const auto image = t.image();
    const auto checkKeysShowNothing = [&] {
        for (const auto keys : {ctrl, noKey}) {
            t.finger.changeKeys(keys);
            CHECK(test::largestDifference(t.image(), image) == 0);
        }
    };
    checkKeysShowNothing(); // Nothing is pressed.
    t.finger.press(t.centreOf(source));
    checkKeysShowNothing(); // It may still be a tap.
    t.finger.dragTo(t.centreOf(target));
    t.finger.dragTo(t.centreOf(source));
    checkKeysShowNothing(); // The drag has come back.
    t.finger.release();
    CHECK(t.song() == song);
    CHECK(t.context.workspace.selection() == selection);
}

#if JUCE_MAC
TEST_CASE("Cmd does not clone")
{
    DraggedGrid t;
    t.finger.press(t.centreOf(source));
    t.finger.dragTo(t.centreOf(target));
    t.finger.changeKeys(Mods::commandModifier);
    t.checkShows(SlotRect::single(target), false);
    t.finger.release();
    CHECK(t.slots().at(source) == Slot{Empty{}});
}
#endif

TEST_CASE("empty slots in a dragged block light up in the colour of its box")
{
    DraggedGrid t{true};
    const auto colourOfGap = [&] {
        const auto slot = t.grid.slotPlaces().slot({target.track, target.step + 1});
        const auto gap = slot.getRelativePoint(0.5f, 0.25f).toInt(); // Above the tail of the note before it.
        return t.image().getPixelAt(gap.x, gap.y);
    };
    const auto before = colourOfGap();
    t.finger.press(t.centreOf(source));
    t.finger.dragTo(t.centreOf(target));
    const auto moving = colourOfGap();
    CHECK(moving.getBrightness() > before.getBrightness() + 0.1f);
    CHECK(moving.getSaturation() < before.getSaturation());
    t.finger.changeKeys(ctrl);
    CHECK(colourOfGap().getRed() > before.getRed() + 25);
    CHECK(colourOfGap().getGreen() < moving.getGreen());
}
