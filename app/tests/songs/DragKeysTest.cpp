// Ctrl and Shift during a drag of a pattern in the song: they decide until it is dropped.

#include "SongRig.h"

#include "core/edit/SongCommands.h"

#include <set>

using namespace iconsequence;
using test::ColumnNumbers;
using test::SongRig;
using Columns = std::vector<ColumnNumbers>;
using Mods = juce::ModifierKeys;
using Copies = std::optional<CopyOfPattern>;

namespace {
constexpr int left = Mods::leftButtonModifier, middle = Mods::middleButtonModifier;
constexpr int none = 0, ctrl = Mods::ctrlModifier, shift = Mods::shiftModifier, both = ctrl | shift;
[[maybe_unused]] constexpr int option = Mods::altModifier; // Clones only on a Mac.
constexpr auto moves = std::nullopt;
constexpr auto clones = CopyOfPattern::withNewNumber, repeats = CopyOfPattern::withSameNumber;
constexpr OrderSlot from{1, 1}, to{2, 3};

struct KeysRig : SongRig {
    KeysRig() : SongRig({{0, 1}, {4, 5}, {8}}) {}

    void press(int keys, int button = left)
    {
        now = button;
        mouse.held = Mods{keys | button};
        mouse.press(middleOf(from));
    }
    void dragTo(juce::Point<float> point) { mouse.dragTo(point); }
    // The pointer rests, so no movement tells of the keys.
    void hold(int keys)
    {
        mouse.held = Mods{keys | now};
        strip.getComponentAt(middleOf(from))->modifierKeysChanged(mouse.held);
    }
    void letGo()
    {
        mouse.release();
        mouse.held = Mods{left};
        deliverChanges();
    }

    template <typename Kind>
    Kind* onTop()
    {
        for (auto* child : strip.getChildren())
            for (auto* columns : child->getChildren())
                for (auto* holder : columns->getChildren())
                    for (auto* box : holder->getChildren())
                        if (auto* found = dynamic_cast<Kind*>(box); found && found->isAlwaysOnTop())
                            return found->isVisible() ? found : nullptr;
        return nullptr;
    }
    // Everything on screen agrees on what the drop would do in this slot.
    void checkShows(Copies wanted)
    {
        const auto* mark = onTop<songs::DropMark>();
        REQUIRE(mark);
        CHECK(mark->target() == songs::DropTarget{to});
        CHECK(mark->copies() == wanted);
        const auto& lifted = onTop<songs::SlotBox>()->face();
        CHECK(lifted.copies == wanted);
        CHECK(lifted.number == 5);
        CHECK(lifted.sign == (wanted ? songs::DropSign::copy : songs::DropSign::none));
        CHECK(slotInView(to).copies == wanted);
        CHECK(slotInView(from).number.has_value() == wanted.has_value()); // What moves has left its slot.
        CHECK(strip.getComponentAt(middleOf(from))->getMouseCursor() ==
              (wanted ? juce::MouseCursor::CopyingCursor : juce::MouseCursor::DraggingHandCursor));
    }

    int now = left;
};

std::string dropped(Copies copies)
{
    if (!copies)
        return "00/01 04 08/--/--/05";
    return *copies == clones ? "00/01 04/05 08/--/--/02" : "00/01 04/05 08/--/--/05";
}
} // namespace

TEST_CASE("after lift Ctrl clones and Shift repeats, and the last key counts")
{
    struct Way {
        const char* name;
        std::vector<int> keys; // Before the press, and then one after the other while the pointer rests
        Copies expected;
    };
    for (const auto& way : std::initializer_list<Way>{
             {"no key", {none}, moves},
             {"Ctrl from the start", {ctrl}, clones},
#if JUCE_MAC
             {"both from the start", {both}, clones},
             {"both, and Ctrl let go", {both, shift}, repeats},
#endif
             {"Ctrl later", {none, ctrl}, clones},
             {"Shift later", {none, shift}, repeats},
             {"Ctrl let go", {ctrl, none}, moves},
             {"Shift let go", {none, shift, none}, moves},
             {"Shift after Ctrl", {ctrl, both}, repeats},
             {"Ctrl after Shift", {none, shift, both}, clones},
             {"Shift after Ctrl, and Shift let go", {ctrl, both, ctrl}, clones},
             {"Shift after Ctrl, and Ctrl let go", {ctrl, both, shift}, repeats},
             {"one after the other", {none, ctrl, none, shift, none}, moves},
#if JUCE_MAC
             {"Option after Ctrl and Shift", {ctrl, both, both | option}, clones},
             {"Ctrl after Option and Shift", {option, option | shift, both | option}, clones},
             {"Shift after Ctrl and Option", {ctrl, ctrl | option, both | option}, repeats},
             {"Shift after both, and one of them let go", {ctrl | option, both | option, both}, repeats},
#endif
         })
        for (const bool rests : {true, false}) {
            CAPTURE(way.name);
            CAPTURE(rests);
            KeysRig rig;
            rig.press(way.keys.front());
            rig.dragTo(rig.middleOf(from).translated(6, 0));
            if (rests)
                rig.dragTo(rig.middleOf(to));
            for (std::size_t i = 1; i < way.keys.size(); ++i) {
                if (rests)
                    rig.hold(way.keys[i]);
                rig.mouse.held = Mods{way.keys[i] | left};
                if (!rests) // A movement tells of them.
                    rig.dragTo(rig.middleOf(to).translated(static_cast<float>(i), 0));
            }
            if (!rests)
                rig.dragTo(rig.middleOf(to));
            rig.checkShows(way.expected);
            const auto before = rig.order();
            rig.letGo();
            CHECK(rig.order() == dropped(way.expected));
            CHECK(rig.selected() == "3:4");
            rig.undo();
            CHECK(rig.order() == before);
            CHECK_FALSE(rig.app.editor.canUndo());
        }
}

TEST_CASE("the keys that are held when the button is let go decide, also when nothing has told of them before")
{
    for (const auto& [keys, expected] : {std::pair{ctrl, Copies{clones}}, {shift, Copies{repeats}}, {none, Copies{}}}) {
        CAPTURE(keys);
        KeysRig rig;
        rig.press(keys == none ? ctrl : none);
        rig.dragTo(rig.middleOf(to));
        rig.mouse.held = Mods{keys | left};
        rig.letGo();
        CHECK(rig.order() == dropped(expected));
    }
}

TEST_CASE("when the Move/Copy button says Copy, a drag clones, and with Shift it still repeats")
{
    KeysRig rig;
    rig.app.workspace.setDragAction(DragAction::copy);
    rig.press(none);
    rig.dragTo(rig.middleOf(to));
    rig.checkShows(clones);
    rig.hold(shift);
    rig.checkShows(repeats);
    rig.hold(none);
    rig.checkShows(clones);
    rig.hold(shift);
    rig.letGo();
    CHECK(rig.order() == dropped(repeats));
}

TEST_CASE("the middle button, and a drag right after a click on the pattern, clone with any key")
{
    for (const bool isMiddle : {true, false})
        for (const int keys : {none, ctrl, shift}) {
            CAPTURE(isMiddle);
            CAPTURE(keys);
            KeysRig rig;
            if (isMiddle) {
                rig.press(none, middle);
            } else {
                rig.tap(from);
                rig.mouse.press(rig.middleOf(from), 200);
            }
            rig.dragTo(rig.middleOf(to));
            rig.hold(keys);
            rig.checkShows(clones);
            rig.letGo();
            CHECK(rig.order() == dropped(clones));
        }
}

TEST_CASE("between two columns, the line has the colour of what the key does")
{
    KeysRig rig;
    rig.press(none);
    const auto border = rig.middleOf(OrderSlot{2, 2}).translated(-0.5f * songs::SlotBox::width, 0);
    rig.dragTo(border);
    const auto shows = [&] {
        const auto* mark = rig.onTop<songs::DropMark>();
        REQUIRE(mark);
        return std::pair{mark->target(), mark->copies()};
    };
    const songs::DropTarget line{{2, 2}, true};
    CHECK(shows() == std::pair{line, Copies{}});
    rig.hold(ctrl);
    CHECK(shows() == std::pair{line, Copies{clones}});
    rig.hold(both);
    CHECK(shows() == std::pair{line, Copies{repeats}});
    rig.hold(none);
    CHECK(shows() == std::pair{line, Copies{}});
    rig.hold(shift);
    rig.letGo();
    CHECK(rig.order() == "00/01 04/05 --/--/05 08");
    CHECK(rig.selected() == "3:3");
}

TEST_CASE("the box around the place, and the one around what hangs on the pointer, are white for moves and red for either copy")
{
    const auto edgeOf = [](juce::Component& box) {
        const auto picture = box.createComponentSnapshot(box.getLocalBounds(), true, 1.0f);
        std::set<juce::uint32> colours;
        for (int x = 0; x < 6; ++x) // Not as far as the number.
            colours.insert(picture.getPixelAt(x, picture.getHeight() / 2).getARGB());
        return colours;
    };
    KeysRig rig;
    rig.press(none);
    rig.dragTo(rig.middleOf(to));
    for (const auto& [keys, wanted] : {std::pair{none, look::colour::focus}, {ctrl, look::colour::ribbitRed},
                                       {shift, look::colour::ribbitRed}, {none, look::colour::focus}}) {
        CAPTURE(keys);
        rig.hold(keys);
        for (auto* box : std::initializer_list<juce::Component*>{rig.onTop<songs::DropMark>(),
                                                                 rig.onTop<songs::SlotBox>()})
            for (const auto colour : {look::colour::focus, look::colour::ribbitRed, look::colour::active})
                CHECK(edgeOf(*box).contains(colour.getARGB()) == (colour == wanted));
    }
}

TEST_CASE("a pattern that is repeated replaces what is there and changes together with the first one")
{
    KeysRig rig;
    rig.press(none);
    rig.dragTo(rig.middleOf(from).translated(6, 0));
    rig.hold(shift);
    rig.dragTo(rig.middleOf(OrderSlot{0, 0}));
    CHECK(rig.onTop<songs::SlotBox>()->face().sign == songs::DropSign::copy);
    rig.letGo();
    REQUIRE(rig.order() == "05/01 04/05 08");
    CHECK(rig.selected() == "1:1");
    const auto patternIn = [&](OrderSlot slot) {
        const Song& song = rig.app.editor.song();
        return *song.findPattern(*song.order.at(static_cast<std::size_t>(slot.place)).at(slot.row));
    };
    const auto before = patternIn(from);
    rig.put(0, 7, test::noteWith(70));
    CHECK(patternIn(from) != before);
    CHECK(patternIn(from) == patternIn({0, 0}));
}

TEST_CASE("without a free number, a clone has no place, and with Shift a repeat has one at once")
{
    Columns columns;
    for (int number = 0; number < mostPatterns; number += 4)
        columns.push_back({number, number + 1, number + 2, number + 3});
    SongRig full(columns);
    auto& strip = full.strip;
    full.mouse.held = Mods{ctrl | left};
    full.mouse.press(full.middleOf(from));
    full.mouse.dragTo(full.middleOf(to));
    auto& pointedAt = *strip.getComponentAt(full.middleOf(from));
    const auto showsPlace = [&] { return full.slotInView(to).isGap; };
    CHECK_FALSE(showsPlace());
    pointedAt.modifierKeysChanged(Mods{shift | left});
    CHECK(showsPlace());
    pointedAt.modifierKeysChanged(Mods{ctrl | left});
    CHECK_FALSE(showsPlace());
    full.mouse.held = Mods{shift | left};
    full.mouse.release();
    full.deliverChanges();
    CHECK(full.app.editor.song().order[2].at(3) == full.app.editor.song().order[1].at(1));
}

TEST_CASE("Escape ends a drag with any key, and a key without a drag does nothing")
{
    KeysRig rig;
    const auto before = rig.order();
    rig.hold(shift);
    for (const int keys : {none, ctrl, shift}) {
        CAPTURE(keys);
        rig.press(none);
        rig.hold(keys); // Before it is a drag
        rig.dragTo(rig.middleOf(to));
        rig.type(juce::KeyPress{juce::KeyPress::escapeKey, Mods{keys}, 0});
        CHECK_FALSE(rig.onTop<songs::DropMark>());
        rig.hold(ctrl);
        CHECK_FALSE(rig.onTop<songs::DropMark>());
        rig.letGo();
        CHECK(rig.order() == before);
        CHECK_FALSE(rig.app.editor.canUndo());
    }
}
