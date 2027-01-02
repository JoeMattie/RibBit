// Where the keyboard is while something lies over the page.

#include "QuickPage.h"
#include "controls/ControlsArea.h"
#include "controls/LeftShelf.h"
#include "shell/Drawer.h"

using namespace iconsequence;
using test::partOf;

namespace {
const juce::KeyPress tab{juce::KeyPress::tabKey}, tabBack{juce::KeyPress::tabKey, juce::ModifierKeys::shiftModifier, 0},
    returnKey{juce::KeyPress::returnKey}, escape{juce::KeyPress::escapeKey}, rightKey{juce::KeyPress::rightKey},
    deleteKey{juce::KeyPress::deleteKey};

struct FocusPage : test::QuickPage {
    static juce::Component* focused() { return juce::Component::getCurrentlyFocusedComponent(); }
    LargePanel* panel() { return partOf<LargePanel>(page); }
    bool isInPanel() { return panel() != nullptr && panel()->hasKeyboardFocus(true); }

    // With the keyboard, from the button that has it then.
    void open(const juce::String& name)
    {
        const auto isInDrawer = name == "Settings" || name == "About";
        opener = isInDrawer ? &test::find<juce::Button>(page, "Options") : &button(name);
        opener->grabKeyboardFocus();
        type(returnKey);
        if (isInDrawer)
            click(placeOf(button(name)));
        REQUIRE(panel() != nullptr);
    }
    void clickInGrid(int track, int step)
    {
        auto& grid = *partOf<GridArea>(page);
        const auto slot = grid.slotPlaces().slot({track, step}).getCentre();
        click(page.getLocalPoint(&grid, slot).toInt());
    }

    // Leaves the keyboard where it is until the panel takes it.
    void openByScreenReader(const juce::String& name)
    {
        if (name == "Settings" || name == "About")
            openOptions();
        button(name).onClick();
        settle();
        REQUIRE(isInPanel());
    }
    void openOptions()
    {
        click(placeOf(test::find<juce::Button>(page, "Options"))); // Which does not take the keyboard.
        REQUIRE(partOf<Drawer>(page) != nullptr);
    }

    // A number, such as a volume in the mixer, opens a field for typing when Tab comes to it.
    static bool isTypingNumber()
    {
        return focused() != nullptr && dynamic_cast<juce::Label*>(focused()->getParentComponent()) != nullptr;
    }
    void tabToNumber()
    {
        if (!panel())
            test::click(page, "Tempo");
        for (int press = 0; press < 70 && !isTypingNumber(); ++press)
            type(tab);
        REQUIRE(isTypingNumber());
    }

    void checkThatTabGoesOnFromGrid()
    {
        auto* grid = partOf<GridArea>(page);
        CHECK(focused() == grid);
        type(tab);
        CHECK(focused() != nullptr);
        CHECK(focused() != grid);
    }

    void checkThatTabStartsAtGrid()
    {
        REQUIRE(afterGrid() != nullptr);
        REQUIRE(afterGrid() != focused());
        type(tab);
        CHECK(focused() == afterGrid());
    }

    juce::Button* opener = nullptr;
};

const auto windows = {"Song", "Mixer", "Edit", "Settings", "About"};
const auto keyboardChoices = {std::pair{"Root, C", true}, {"Scale or chord, Major", true}, {"Scale only", false}};
} // namespace

TEST_CASE("Tab goes round inside a window or a panel, and never to the page behind")
{
    for (const auto* name : windows)
        for (const auto& key : {tab, tabBack}) {
            CAPTURE(std::string{name});
            CAPTURE(key.getTextDescription());
            FocusPage rig;
            rig.open(name);
            CHECK(rig.isInPanel());
            const auto inside = juce::KeyboardFocusTraverser{}.getAllComponents(rig.panel());
            REQUIRE_FALSE(inside.empty());
            const auto roundAndMore = inside.size() + 10;
            std::set<juce::Component*> reached;
            bool wasAlwaysOnOneOfThem = true;
            for (std::size_t press = 0; press < roundAndMore; ++press) {
                rig.type(key);
                auto* now = rig.isTypingNumber() ? rig.focused()->getParentComponent() : rig.focused();
                wasAlwaysOnOneOfThem = wasAlwaysOnOneOfThem && std::ranges::find(inside, now) != inside.end();
                reached.insert(now);
            }
            CHECK(wasAlwaysOnOneOfThem);
            CHECK(reached.size() == inside.size());
        }
}

TEST_CASE("Return after Tab in a window presses nothing behind it")
{
    for (const int presses : {8, 15}) {
        CAPTURE(presses);
        FocusPage rig;
        rig.put(0, 0, Note{Pitch{60}, InstrumentNumber{1}, Velocity{100}});
        REQUIRE(rig.app.workspace.cursor() == SlotPosition{});
        rig.open("Song");
        for (int press = 0; press < presses; ++press)
            rig.type(tab);
        rig.type(returnKey);
        CHECK(std::holds_alternative<Note>(rig.app.workspace.shownSlot({0, 0})));
    }
}

TEST_CASE("beside a panel the grid keeps its keys, and Tab goes into the panel")
{
    for (const auto* name : {"Edit", "Settings", "About"}) { // The mixer covers the grid.
        CAPTURE(std::string{name});
        FocusPage rig;
        rig.put(2, 5, Note{Pitch{60}, InstrumentNumber{1}, Velocity{100}});
        rig.open(name);
        rig.clickInGrid(2, 4);
        REQUIRE(partOf<GridArea>(rig.page)->hasKeyboardFocus(true));
        rig.type(rightKey);
        CHECK(rig.app.workspace.cursor() == SlotPosition{2, 5});
        rig.type(deleteKey);
        CHECK(rig.app.workspace.shownSlot({2, 5}) == Slot{});
        CHECK(rig.panel() != nullptr);
        rig.type(tab);
        CHECK(rig.isInPanel());
    }
}

TEST_CASE("Escape closes a panel from the grid too, and also when nothing has the keyboard")
{
    for (const auto* name : windows)
        for (const bool isInGrid : {true, false}) {
            if (isInGrid && (juce::String(name) == "Song" || juce::String(name) == "Mixer"))
                continue; // They lie over the grid.
            CAPTURE(std::string{name});
            CAPTURE(isInGrid);
            FocusPage rig;
            rig.open(name);
            if (isInGrid)
                rig.clickInGrid(2, 4);
            else
                juce::Component::unfocusAllComponents();
            rig.type(escape);
            CHECK(rig.panel() == nullptr);
            CHECK(partOf<GridArea>(rig.page)->hasKeyboardFocus(true) == isInGrid);
        }
}

TEST_CASE("when a window or a panel closes, the keyboard goes back to where it was")
{
    for (const auto* name : windows)
        for (const int presses : {0, 2}) {
            CAPTURE(std::string{name});
            CAPTURE(presses);
            FocusPage rig;
            rig.open(name);
            for (int press = 0; press < presses; ++press)
                rig.type(tab);
            if (rig.isTypingNumber()) {
                rig.type(escape); // Ends only the typing.
                CHECK(rig.isInPanel());
            }
            rig.type(escape);
            REQUIRE(rig.panel() == nullptr);
            CHECK(rig.focused() == rig.opener);
        }
}

TEST_CASE("after a question, the keyboard goes back to where it was")
{
    FocusPage rig;
    rig.edit();
    const auto askAndCancel = [&rig] {
        rig.desk.newSong();
        rig.settle();
        REQUIRE(partOf<QuestionBox>(rig.page) != nullptr);
        REQUIRE(partOf<QuestionBox>(rig.page)->hasKeyboardFocus(true));
        rig.type(escape);
        REQUIRE(partOf<QuestionBox>(rig.page) == nullptr);
    };
    SUBCASE("on the grid, where Return does nothing")
    {
        auto* grid = partOf<GridArea>(rig.page);
        grid->grabKeyboardFocus();
        askAndCancel();
        CHECK(rig.focused() == grid);
        rig.type(returnKey);
        CHECK(rig.panel() == nullptr);
        rig.checkThatTabGoesOnFromGrid();
    }
    SUBCASE("on a button")
    {
        auto& loop = rig.button("Loop");
        loop.grabKeyboardFocus();
        askAndCancel();
        CHECK(rig.focused() == &loop);
    }
    SUBCASE("in a window")
    {
        rig.open("Song");
        rig.type(tab);
        auto* const before = rig.focused();
        REQUIRE(rig.isInPanel());
        askAndCancel();
        CHECK(rig.focused() == before);
        CHECK(rig.isInPanel());
    }
    SUBCASE("on the grid beside a panel")
    {
        rig.open("Edit");
        rig.clickInGrid(2, 4);
        askAndCancel();
        CHECK(rig.focused() == partOf<GridArea>(rig.page));
        CHECK(rig.panel() != nullptr);
    }
    SUBCASE("nowhere")
    {
        juce::Component::unfocusAllComponents();
        askAndCancel();
        CHECK(rig.focused() == nullptr);
        rig.checkThatTabStartsAtGrid();
    }
    SUBCASE("in the field of a number, which has closed")
    {
        rig.button("Undo").grabKeyboardFocus();
        rig.tabToNumber();
        askAndCancel();
        REQUIRE_FALSE(rig.isTypingNumber());
        rig.checkThatTabGoesOnFromGrid();
    }
}

TEST_CASE("after several questions in a row, the keyboard goes back to where it was before the first")
{
    FocusPage rig;
    auto& loop = rig.button("Loop");
    loop.grabKeyboardFocus();
    for (const auto* song : {"Bus", "Tram"})
        rig.desk.ask(questions::saveChanges(song), {});
    rig.settle();
    rig.type(escape);
    REQUIRE(rig.asked().contains("Tram"));
    CHECK(partOf<QuestionBox>(rig.page)->hasKeyboardFocus(true));
    rig.type(escape);
    CHECK(rig.focused() == &loop);
}

TEST_CASE("after a message about the song that was opened, the keyboard is where it was before the SONG window")
{
    FocusPage rig;
    ReadReport report;
    report.newer = true;
    rig.addSong("Old", report);
    auto& loop = rig.button("Loop");
    loop.grabKeyboardFocus();
    rig.openByScreenReader("Song");
    rig.desk.open(rig.song("Old"));
    rig.settle();
    REQUIRE(rig.panel() == nullptr);
    REQUIRE(partOf<QuestionBox>(rig.page) != nullptr);
    rig.type(escape);
    CHECK(rig.focused() == &loop);
}

TEST_CASE("Return that is still held after an answer does not press the button that has the keyboard again")
{
    FocusPage rig;
    rig.edit();
    rig.open("Song");
    rig.button("New").grabKeyboardFocus();
    rig.type(returnKey);
    REQUIRE(rig.asked().isNotEmpty());
    test::PageRig::button(*partOf<QuestionBox>(rig.page), "Cancel").grabKeyboardFocus();
    rig.wait(1100); // Or the next Return would count as a second press of the first one.
    for (int times = 0; times < 3; ++times) {
        rig.window.getPeer()->handleKeyPress(returnKey);
        rig.settle();
    }
    CHECK(rig.asked().isEmpty());
    rig.window.getPeer()->handleKeyUpOrDown(false);
    rig.wait(1100);
    rig.type(returnKey);
    CHECK(rig.asked().isNotEmpty());
}

TEST_CASE("a quick second Return or a space after an answer does nothing, and a later one works as usual")
{
    const juce::KeyPress space{juce::KeyPress::spaceKey, {}, ' '};
    for (const auto& second : {returnKey, space})
        for (const bool isHeld : {false, true}) {
            CAPTURE(second.getTextDescription());
            CAPTURE(isHeld);
            FocusPage rig;
            auto& workspace = rig.app.workspace;
            auto& loop = rig.button("Loop");
            loop.grabKeyboardFocus();
            rig.desk.ask(questions::saveChanges("Bus"), {});
            rig.settle();
            test::PageRig::button(*partOf<QuestionBox>(rig.page), "Cancel").grabKeyboardFocus();
            rig.wait(1100); // By then, the page has heard where the keyboard is.
            rig.type(returnKey);
            REQUIRE(partOf<QuestionBox>(rig.page) == nullptr);
            REQUIRE(rig.focused() == &loop);

            rig.window.getPeer()->handleKeyPress(second);
            rig.settle();
            if (isHeld) {
                rig.wait(1100);
                rig.window.getPeer()->handleKeyPress(second);
                rig.settle();
            }
            CHECK_FALSE(workspace.isLooping());
            CHECK_FALSE(workspace.isPlaying());
            rig.window.getPeer()->handleKeyUpOrDown(false);

            rig.wait(1100);
            rig.type(second);
            CHECK(workspace.isLooping() == (second == returnKey));
            CHECK(workspace.isPlaying() == (second == space));
        }
}

TEST_CASE("Delete and Backspace after a click on a line in About leave the selected note in the grid alone")
{
    for (const auto& key : {deleteKey, juce::KeyPress{juce::KeyPress::backspaceKey}}) {
        CAPTURE(key.getTextDescription());
        FocusPage rig;
        const Slot note{Note{Pitch{60}, InstrumentNumber{1}, Velocity{100}}};
        rig.put(2, 4, note);
        rig.put(2, 5, note);
        rig.clickInGrid(2, 5);
        rig.open("About");
        const auto& lines = *partOf<juce::ListBox>(*rig.panel());
        rig.click(rig.placeOf(lines));
        REQUIRE(lines.hasKeyboardFocus(true));
        rig.type(key);
        CHECK(rig.app.workspace.shownSlot({2, 4}) == note);
        CHECK(rig.app.workspace.shownSlot({2, 5}) == note);
        CHECK(rig.isInPanel());
    }
}

TEST_CASE("Escape closes the Song window from its text fields too, and what was typed stays")
{
    FocusPage rig;
    rig.open("Song");
    test::find<juce::TextEditor>(*rig.panel(), "Title").grabKeyboardFocus();
    REQUIRE(dynamic_cast<juce::TextEditor*>(rig.focused()) != nullptr);
    rig.type(juce::String{"Dawn"});
    rig.type(returnKey); // Does nothing here.
    REQUIRE(rig.panel() != nullptr);
    rig.type(escape);
    CHECK(rig.panel() == nullptr);
    CHECK(rig.focused() == rig.opener);
    CHECK(rig.app.editor.song().name.ends_with("Dawn"));
}

TEST_CASE("the keyboard goes back to where it was before the first of two panels")
{
    FocusPage rig;
    rig.open("Edit");
    rig.button("Mixer").onClick(); // Without taking the keyboard, as from a screen reader.
    rig.settle();
    REQUIRE(rig.panel()->getTitle() == "Synth");
    CHECK(rig.isInPanel());
    rig.type(escape);
    REQUIRE(rig.panel()->getTitle() == "Mixer");
    rig.type(escape);
    CHECK(rig.focused() == rig.opener);
}

TEST_CASE("when nothing had the keyboard before a window, nothing has it afterwards")
{
    FocusPage rig;
    juce::Component::unfocusAllComponents();
    rig.button("Song").onClick();
    rig.settle();
    REQUIRE(rig.isInPanel());
    rig.type(escape);
    REQUIRE(rig.panel() == nullptr);
    CHECK(rig.focused() == nullptr);
    rig.checkThatTabStartsAtGrid();
}

TEST_CASE("after Options switches Keytar to Piano, focus returns to the shared choice or the grid")
{
    for (const auto& [name, onPiano] : keyboardChoices)
        for (const bool isByMouse : {false, true}) {
            CAPTURE(std::string{name});
            CAPTURE(isByMouse);
            FocusPage rig;
            rig.app.toggles.set(Toggle::twoRowKeyboard, true);
            rig.put(0, 1, Note{Pitch{60}, InstrumentNumber{1}, Velocity{100}});
            auto& choice = test::find<juce::Button>(rig.page, name);
            choice.grabKeyboardFocus();
            REQUIRE(rig.focused() == &choice);
            rig.click(rig.placeOf(test::find<juce::Button>(rig.page, "Options"))); // Which does not take the keyboard.
            REQUIRE(partOf<Drawer>(rig.page) != nullptr);

            auto& keytar = rig.button("Keytar");
            if (isByMouse) {
                rig.click(rig.placeOf(keytar));
                rig.clickInGrid(5, 8); // Only closes the drawer.
            } else {
                keytar.grabKeyboardFocus();
                rig.type(returnKey);
                rig.type(escape);
            }
            REQUIRE(partOf<Drawer>(rig.page) == nullptr);
            REQUIRE_FALSE(rig.app.toggles.isOn(Toggle::twoRowKeyboard));
            REQUIRE(choice.isShowing() == onPiano);
            if (onPiano) {
                CHECK(rig.focused() == &choice);
                continue;
            }
            CHECK(rig.focused() == partOf<GridArea>(rig.page));

            REQUIRE(rig.app.workspace.cursor() == SlotPosition{});
            rig.type(rightKey);
            CHECK(rig.app.workspace.cursor() == SlotPosition{0, 1});
            rig.type(deleteKey);
            CHECK(rig.app.workspace.shownSlot({0, 1}) == Slot{});
            rig.type(returnKey);
            CHECK(rig.panel() == nullptr);
            auto* before = rig.focused();
            rig.type(tab);
            CHECK(rig.focused() != before);
        }
}

TEST_CASE("after switching Keytar to Piano under a panel, focus follows the restored keyboard")
{
    for (const auto& [name, onPiano] : keyboardChoices)
        for (const auto& [panel, dismiss] :
             {std::pair{"Mixer", "Mixer"}, {"Edit", "Piano"}, {"Settings", "Close"}, {"About", "Close"}})
            for (const bool isByMouse : {false, true}) {
                CAPTURE(std::string{name});
                CAPTURE(std::string{panel});
                CAPTURE(isByMouse);
                FocusPage rig;
                rig.app.toggles.set(Toggle::twoRowKeyboard, true);
                auto& choice = test::find<juce::Button>(rig.page, name);
                choice.grabKeyboardFocus();
                REQUIRE(rig.focused() == &choice);
                rig.openByScreenReader(panel);
                rig.app.toggles.set(Toggle::twoRowKeyboard, false); // The panel covers Options.
                rig.settle();
                CHECK(rig.isInPanel());
                if (isByMouse)
                    rig.click(rig.placeOf(rig.button(dismiss)));
                else
                    rig.type(escape);
                REQUIRE(rig.panel() == nullptr);
                const bool visible = onPiano || juce::String(panel) == "Edit";
                REQUIRE(choice.isShowing() == visible);
                if (visible)
                    CHECK(rig.focused() == &choice);
                else
                    rig.checkThatTabGoesOnFromGrid();
            }
}

TEST_CASE("when the button that had the keyboard is off by the time a panel closes, the grid gets it")
{
    FocusPage rig;
    rig.put(0, 1, Note{Pitch{60}, InstrumentNumber{1}, Velocity{100}});
    auto& undo = rig.button("Undo");
    undo.grabKeyboardFocus();
    REQUIRE(rig.focused() == &undo);
    rig.openByScreenReader("Mixer");
    rig.app.workspace.undo();
    rig.settle();
    REQUIRE_FALSE(undo.isEnabled());
    rig.type(escape);
    REQUIRE(rig.panel() == nullptr);
    rig.checkThatTabGoesOnFromGrid();
}

TEST_CASE("when the field in which a number was typed has closed under a panel or Options, the grid gets the keyboard")
{
    for (const auto* name : {"Mixer", "Edit", "Song", "Options"}) {
        CAPTURE(std::string{name});
        FocusPage rig;
        rig.button("Undo").grabKeyboardFocus();
        rig.tabToNumber();
        rig.button(name).onClick(); // As from a screen reader. A click beside the field would close it first.
        rig.settle();
        REQUIRE_FALSE(rig.isTypingNumber());
        rig.type(escape);
        REQUIRE(rig.panel() == nullptr);
        REQUIRE(partOf<Drawer>(rig.page) == nullptr);
        rig.checkThatTabGoesOnFromGrid();
    }
}

TEST_CASE("when what had the keyboard in a panel is gone by the time Options closes, the panel gets it")
{
    FocusPage rig;
    rig.open("Mixer");
    rig.tabToNumber();
    test::find<juce::Button>(rig.page, "Options").onClick();
    rig.settle();
    REQUIRE(partOf<Drawer>(rig.page) != nullptr);
    rig.type(escape);
    REQUIRE(partOf<Drawer>(rig.page) == nullptr);
    CHECK(rig.isInPanel());
    rig.type(escape);
    REQUIRE(rig.panel() == nullptr);
    CHECK(rig.focused() == rig.opener);
}

TEST_CASE("when nothing had the keyboard before Options, nothing has it afterwards")
{
    FocusPage rig;
    juce::Component::unfocusAllComponents();
    rig.openOptions();
    rig.type(escape);
    REQUIRE(partOf<Drawer>(rig.page) == nullptr);
    CHECK(rig.focused() == nullptr);
    rig.checkThatTabStartsAtGrid();
}

TEST_CASE("right after the start, Tab goes on from the grid, also once something has opened and closed")
{
    for (const auto* name : {"", "Song", "Mixer", "Edit", "Settings", "About", "Options"}) {
        CAPTURE(std::string{name});
        FocusPage rig;
        rig.window.grabKeyboardFocus(); // As the real one does when it comes up.
        rig.settle();
        REQUIRE(rig.focused() == &rig.window);
        if (juce::String{name} == "Options")
            rig.openOptions();
        else if (juce::String{name}.isNotEmpty())
            rig.openByScreenReader(name);
        if (juce::String{name}.isNotEmpty())
            rig.type(escape);
        REQUIRE(rig.panel() == nullptr);
        REQUIRE(partOf<Drawer>(rig.page) == nullptr);
        rig.checkThatTabStartsAtGrid();
    }
}

TEST_CASE("Shift+Tab goes back from the grid when nothing has the keyboard")
{
    FocusPage rig;
    rig.window.grabKeyboardFocus();
    rig.settle();
    rig.type(tabBack);
    CHECK(rig.focused() == juce::KeyboardFocusTraverser{}.getPreviousComponent(partOf<GridArea>(rig.page)));
}

TEST_CASE("Tab and a screen reader go through the bank, persistent controls and shared edits")
{
    FocusPage rig;
    for (const int step : {0, 1})
        rig.put(0, step, Note{Pitch{60}, InstrumentNumber{1}, Velocity{100}});
    rig.app.workspace.undo();
    rig.app.workspace.select(SlotRect::spanning({0, 0}, {0, 3}));
    rig.app.workspace.copy(); // Now none of the buttons is grey.
    rig.settle();

    rig.button("Song").grabKeyboardFocus();
    rig.type(tab);
    auto& options = test::find(rig.page, "Options");
    CHECK(rig.focused() == &options);
    CHECK(options.isAccessible());

    const juce::StringArray transport{"Group", "Play", "Loop", "Follow", "Write notes", "Step up", "Step back",
                                      "Step forward", "Step down", "Playback Volume", "Undo", "Redo"};
    auto& header = test::find<juce::Component>(rig.page, "Transport");
    juce::StringArray inHeader;
    for (const auto* part : header.createFocusTraverser()->getAllComponents(&header))
        if (part->isAccessible() && part->getTitle().isNotEmpty())
            inHeader.add(part->getTitle());
    CHECK(inHeader == transport);

    const juce::StringArray shelf{"Transpose down a semitone", "Transpose up a semitone", "Stop note", "Set Notes",
                                  "Transpose down 3 semitones", "Transpose up 3 semitones", "Pattern break", "Pads",
                                  "Transpose down 5 semitones", "Transpose up 5 semitones", "Auto Step", "Computer keys",
                                  "Transpose down an octave", "Transpose up an octave", "Metronome", "Keytar"};
    juce::StringArray order{"Switch grid focus", "Back to start", "Delete notes", "Edit"};
    SUBCASE("Edit off") { order.addArray({"Clone notes", "Clone notes to the right"}); }
    SUBCASE("Edit on")
    {
        test::find(rig.page, "Edit").grabKeyboardFocus();
        rig.type(returnKey);
        order.addArray({"Cut", "Copy", "Paste", "Wrap"});
    }
    order.addArray({"Select all", "Select between two slots", "Rotate", "Dragging moves notes and patterns",
                    "Glide", "Velocity", "Offset", "Tempo", "Shuffle %", "Half speed", "Reverse",
                    "Automation", "RACK", "Mixer", "Grid", "Piano", "Instrument Edit", "FX Shelf"});
    order.addArray(shelf);
    rig.button("Redo").grabKeyboardFocus();
    for (const auto& next : order) {
        CAPTURE(next);
        rig.type(tab);
        REQUIRE(rig.focused() != nullptr);
        CHECK_FALSE(rig.isTypingNumber());
        CHECK(rig.focused()->getTitle() == next);
    }

    juce::StringArray heard;
    auto* editBar = &test::find<juce::Component>(rig.page, "Edit target");
    const auto handler = editBar->createAccessibilityHandler();
    REQUIRE(handler != nullptr);
    CHECK(handler->getTitle() == "Edit target");
    CHECK(handler->getDescription() == "Notes");
    const auto hearRow = [&heard](juce::Component* area) {
        for (const auto* part : area->createFocusTraverser()->getAllComponents(area))
            if (part->isAccessible() && part->getTitle().isNotEmpty())
                heard.add(part->getTitle());
    };
    hearRow(test::find(rig.page, "Switch grid focus").getParentComponent());
    hearRow(partOf<ControlsArea>(rig.page));
    hearRow(test::find(rig.page, "Mixer").getParentComponent());
    auto* grid = partOf<GridArea>(rig.page);
    REQUIRE(grid->isAccessible());
    heard.add(grid->getTitle());
    hearRow(test::find(rig.page, "Piano").getParentComponent());
    hearRow(partOf<LeftShelf>(rig.page));
    hearRow(editBar);
    CHECK(heard.joinIntoString(", ") == order.joinIntoString(", "));
}

TEST_CASE("when a button goes grey while it has the keyboard, Tab goes on from the grid")
{
    for (const auto* name : {"Undo", "Redo", "Delete notes", "Tempo down", "Tempo up", "Octave down", "Octave up"}) {
        CAPTURE(std::string{name});
        FocusPage rig;
        const auto isSlower = juce::String{name} == "Tempo down";
        if (juce::String{name}.startsWith("Tempo"))
            test::click(rig.page, "Tempo");
        rig.edit(isSlower ? Tempo::lowest + 1 : Tempo::highest - 1);
        rig.put(0, 0, Note{Pitch{60}, InstrumentNumber{1}, Velocity{100}});
        if (juce::String{name} == "Redo")
            rig.app.workspace.undo();
        rig.settle();
        auto& button = test::find<juce::Button>(rig.page, name);
        button.grabKeyboardFocus();
        for (int press = 0; press < 20 && button.isEnabled(); ++press) {
            REQUIRE(rig.focused() == &button);
            rig.type(returnKey);
        }
        REQUIRE_FALSE(button.isEnabled());
        rig.checkThatTabStartsAtGrid();
    }
}

TEST_CASE("when a button in a panel goes grey while it has the keyboard, Tab stays in there until the panel closes")
{
    FocusPage rig;
    rig.open("Edit");
    test::click(*rig.panel(), "Next instrument");
    rig.settle();
    auto& previous = test::find<juce::Button>(*rig.panel(), "Previous instrument");
    previous.grabKeyboardFocus();
    rig.type(returnKey); // Back to the first one.
    REQUIRE_FALSE(previous.isEnabled());
    SUBCASE("Tab")
    {
        rig.type(tab);
        CHECK(rig.isInPanel());
        rig.type(escape);
        REQUIRE(rig.panel() == nullptr);
        CHECK(rig.focused() == rig.opener);
    }
    SUBCASE("Escape")
    {
        rig.type(escape);
        REQUIRE(rig.panel() == nullptr);
        rig.checkThatTabStartsAtGrid();
    }
}
