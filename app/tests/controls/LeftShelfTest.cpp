#include "../ButtonLook.h"
#include "../HiddenWindow.h"
#include "Checks.h"

#include "controls/LeftShelf.h"

#include <algorithm>
#include <set>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

struct ShelfRig : Rig {
    ShelfRig()
    {
        area.setSize(344, 286); // Standalone, with all five columns of shortcuts.
    }

    void press(const juce::String& title)
    {
        click(area, title);
        deliverChanges();
    }

    bool canPress(const juce::String& title) { return find(area, title).isEnabled(); }
    bool isLit(const juce::String& title) { return find(area, title).getToggleState(); }

    std::optional<int> pitchAt(int track, int step) const
    {
        const Note* note = noteAt(track, step);
        return note != nullptr ? std::optional{note->pitch.value()} : std::nullopt;
    }

    LeftShelf area{app};
};

struct PitchButton {
    const char* title;
    int semitones;
};
constexpr PitchButton pitchButtons[] = {
    {"Transpose up a semitone", 1},     {"Transpose up 2 semitones", 2},    {"Transpose up 3 semitones", 3},
    {"Transpose up 5 semitones", 5},    {"Transpose up an octave", 12},     {"Transpose down a semitone", -1},
    {"Transpose down 2 semitones", -2}, {"Transpose down 3 semitones", -3}, {"Transpose down 5 semitones", -5},
    {"Transpose down an octave", -12},
};

} // namespace

TEST_CASE("the buttons of the left shelf are named, explained, large enough to tap and do not overlap")
{
    ShelfRig rig;
    CHECK(rig.area.getTitle() == "Play and edit"); // What a screen reader calls all of them.
    checkButtons(rig.area);
}

TEST_CASE("the left shelf has five shortcut rows with the W position unused")
{
    ShelfRig rig;
    const std::array<std::array<const char*, 5>, 5> rows{{
        {"Back to start", "Play", "Loop", "Undo", "Redo"},
        {"Delete notes", "Clone notes", "Clone notes to the right", "Step back", "Step forward"},
        {"Rotate", nullptr, "Select between two slots", "Pattern break", "Stop note"},
        {"Transpose up a semitone", "Transpose up 2 semitones", "Transpose up 3 semitones", "Transpose up 5 semitones",
         "Transpose up an octave"},
        {"Transpose down a semitone", "Transpose down 2 semitones", "Transpose down 3 semitones",
         "Transpose down 5 semitones", "Transpose down an octave"},
    }};
    const auto placeOf = [&](std::size_t row, std::size_t column) {
        return find(rig.area, rows[row][column]).getBounds();
    };
    CHECK(std::ranges::count_if(rig.area.getChildren(), &juce::Component::isVisible) == 24);
    for (std::size_t row = 0; row < rows.size(); ++row)
        for (std::size_t column = 0; column < rows[row].size(); ++column) {
            if (!rows[row][column])
                continue;
            INFO(rows[row][column]);
            CHECK(placeOf(row, column).getY() == placeOf(row, 0).getY());
            CHECK(placeOf(row, column).getX() == placeOf(0, column).getX());
            if (row > 0 && rows[row - 1][column])
                CHECK(placeOf(row, column).getY() == placeOf(row - 1, column).getBottom());
            if (column > 0 && rows[row][column - 1])
                CHECK(placeOf(row, column).getX() == placeOf(row, column - 1).getRight());
        }
}

TEST_CASE("all 24 buttons are drawn equally large, in straight columns and rows with the same gaps between them")
{
    ShelfRig rig;
    std::set<int> columns, rows;
    for (auto* child : rig.area.getChildren()) {
        if (!child->isVisible())
            continue;
        auto& button = dynamic_cast<ToolButton&>(*child);
        INFO(button.getTitle());
        const auto drawn = button.drawnBounds() + button.getPosition();
        CHECK(drawn.getWidth() == 60);
        CHECK(drawn.getHeight() == 49);
        columns.insert(drawn.getX());
        rows.insert(drawn.getY());

        const auto isPlay = button.getTitle() == "Play", isRed = button.getTitle() == "Delete notes" && button.isEnabled();
        CHECK(edgeOf(button) == (isPlay  ? look::colour::ribbitGreen
                                 : isRed ? look::colour::ribbitRed
                                         : look::colour::outline));
        const auto whole = button.createComponentSnapshot(button.getLocalBounds());
        CHECK(whole.getPixelAt(whole.getWidth() / 2, 0).isTransparent()); // The gap, which belongs to the button.
        CHECK(whole.getPixelAt(0, whole.getHeight() / 2).isTransparent());
    }
    CHECK(columns == std::set{8, 75, 142, 209, 276});
    CHECK(rows == std::set{1, 58, 115, 172, 229});
}

TEST_CASE("Play lights up and turns into Stop")
{
    ShelfRig rig;
    rig.press("Play");
    CHECK(rig.app.workspace.isPlaying());
    auto& stop = find(rig.area, "Stop");
    CHECK(stop.getToggleState());
    CHECK(pointsIn(stop, look::colour::textOnActive) > 100); // The square of Stop has no colour of its own.
    CHECK(pointsIn(stop, look::colour::active) > stop.getWidth() * stop.getHeight() / 2);
    CHECK(edgeOf(stop) == look::colour::outline); // As on every lit button.
    rig.runSteps(3);
    rig.press("Stop");
    CHECK_FALSE(rig.app.workspace.isPlaying());
    CHECK_FALSE(find(rig.area, "Play").getToggleState());
}

TEST_CASE("the triangle and the edge of Play are green, and nothing else on the button has a colour")
{
    ShelfRig rig;
    checkSignAndEdge(find(rig.area, "Play"), look::colour::ribbitGreen, find(rig.area, "Back to start"));
}

TEST_CASE("the ring that shows where the keyboard is takes the place of the green edge of Play")
{
    ShelfRig rig;
    HiddenWindow window{rig.area};
    auto& play = find(rig.area, "Play");
    play.grabKeyboardFocus();
    REQUIRE(play.hasKeyboardFocus(false));
    CHECK(edgeOf(play) == look::colour::focus);
}

TEST_CASE("back to start and loop do their jobs")
{
    ShelfRig rig;
    rig.app.workspace.togglePlay();
    rig.runSteps(3);
    rig.app.workspace.togglePlay();
    REQUIRE(rig.app.workspace.playhead().step != 0);
    rig.press("Back to start");
    CHECK(rig.app.workspace.playhead().step == 0);
    rig.press("Loop");
    CHECK(rig.isLit("Loop"));
    CHECK(rig.app.workspace.isLooping());
    rig.press("Loop");
    CHECK_FALSE(rig.app.workspace.isLooping());
}

TEST_CASE("undo and redo can be pressed only when there is something to bring back")
{
    ShelfRig rig;
    CHECK_FALSE(rig.canPress("Undo"));
    CHECK_FALSE(rig.canPress("Redo"));
    rig.app.workspace.enterStop();
    rig.deliverChanges();
    CHECK(std::holds_alternative<Stop>(rig.at(0, 0)));
    rig.press("Undo");
    CHECK(std::holds_alternative<Empty>(rig.at(0, 0)));
    CHECK_FALSE(rig.canPress("Undo"));
    rig.press("Redo");
    CHECK(std::holds_alternative<Stop>(rig.at(0, 0)));
}

TEST_CASE("the space bar plays and stops, once for each press")
{
    ShelfRig rig;
    WindowKeys& keys = rig.area.windowKeys();
    bool isHeld = true;
    keys.isKeyDown = [&](int) { return isHeld; };
    const juce::KeyPress space(juce::KeyPress::spaceKey, {}, ' ');
    CHECK(keys.keyPressed(space, nullptr));
    CHECK(keys.keyPressed(space, nullptr)); // The computer repeats a held key.
    CHECK(rig.app.workspace.isPlaying());
    isHeld = false;
    keys.keyStateChanged(false, nullptr);
    CHECK(keys.keyPressed(space, nullptr));
    CHECK_FALSE(rig.app.workspace.isPlaying());
    CHECK_FALSE(keys.keyPressed(juce::KeyPress(juce::KeyPress::F12Key), nullptr)); // It has no button.
}

TEST_CASE("step, stop and clear do their jobs at the cursor")
{
    ShelfRig rig;
    CHECK_FALSE(rig.canPress("Delete notes"));
    rig.press("Step forward");
    CHECK(rig.app.workspace.cursor() == SlotPosition{0, 1});
    rig.press("Stop note");
    CHECK(std::holds_alternative<Stop>(rig.at(0, 1)));
    rig.press("Delete notes");
    CHECK(std::holds_alternative<Empty>(rig.at(0, 1)));
    CHECK_FALSE(rig.canPress("Delete notes"));
    rig.press("Step back");
    CHECK(rig.app.workspace.cursor() == SlotPosition{0, 0});
}

TEST_CASE("the Stop note button ends the notes on all selected tracks, and says so")
{
    ShelfRig rig;
    CHECK(find(rig.area, "Stop note").getTooltip().contains("selected tracks"));
    CHECK(find(rig.area, "Stop note").getTooltip().contains("step of the cursor"));
    for (const int track : {1, 2, 3})
        rig.put(track, 0, noteWith(48 + track));
    const Song before = rig.app.editor.song();
    rig.app.workspace.select(SlotRect::spanning({1, 4}, {3, 4}));
    rig.press("Stop note");
    for (int track = 0; track < tracksInPattern; ++track)
        CHECK(std::holds_alternative<Stop>(rig.at(track, 4)) == (track > 0));
    rig.app.workspace.undo();
    CHECK(rig.app.editor.song() == before);
}

TEST_CASE("Break ends the pattern at the cursor, and its tooltip says the whole name")
{
    ShelfRig rig;
    auto& button = find(rig.area, "Pattern break");
    CHECK(button.getButtonText() == "Break");
    CHECK(button.getTooltip().startsWith("Pattern break"));
    rig.press("Pattern break");
    CHECK(std::holds_alternative<PatternBreak>(rig.at(0, 0)));
}

TEST_CASE("Rotate turns off when the selection shrinks to one step")
{
    ShelfRig rig;
    rig.put(0, 0, noteWith(60));
    CHECK_FALSE(rig.canPress("Rotate"));
    rig.app.workspace.select(SlotRect::spanning({0, 0}, {0, 3}));
    rig.press("Rotate");
    rig.press("Step back");
    CHECK(rig.noteAt(0, 3));
    CHECK_FALSE(rig.noteAt(0, 0));
    rig.press("Step forward");
    CHECK(rig.noteAt(0, 0));
    CHECK_FALSE(rig.noteAt(0, 3));
    rig.app.workspace.tapSlot({0, 2});
    CHECK_FALSE(rig.isLit("Rotate"));
    CHECK_FALSE(rig.canPress("Rotate"));
}

TEST_CASE("after Rotate, Velocity is that of the note that is at the cursor now")
{
    ShelfRig rig;
    auto& workspace = rig.app.workspace;
    rig.put(0, 0, noteWith(60, 120));
    rig.put(0, 1, noteWith(62, 30));
    workspace.select(SlotRect::spanning({0, 0}, {0, 1}));
    REQUIRE(workspace.velocity() == Velocity{120});
    rig.press("Rotate");
    rig.press("Step back");
    CHECK(workspace.velocity() == Velocity{30});
    workspace.undo();
    CHECK(workspace.velocity() == Velocity{120});
    rig.press("Step forward");
    CHECK(workspace.velocity() == Velocity{30});
}

TEST_CASE("Clone to the right copies the selected note right behind it with each press, up to the last step")
{
    ShelfRig rig;
    auto& button = find(rig.area, "Clone notes to the right");
    CHECK(button.getButtonText().startsWith("Clone "));
    CHECK(button.getTooltip().contains("Gaps erase"));
    CHECK_FALSE(button.isEnabled());
    rig.put(0, stepCount - 3, noteWith(60));
    rig.app.workspace.tapSlot({0, stepCount - 3});
    CHECK(button.isEnabled());
    rig.press("Clone notes to the right");
    rig.press("Clone notes to the right");
    CHECK(rig.pitchAt(0, stepCount - 2) == 60);
    CHECK(rig.pitchAt(0, stepCount - 1) == 60);
    CHECK_FALSE(button.isEnabled());
}

TEST_CASE("Clone to the right can be pressed again as soon as a drag has ended, also one that has selected a box")
{
    ShelfRig rig;
    Workspace& workspace = rig.app.workspace;
    auto& button = find(rig.area, "Clone notes to the right");
    rig.put(0, 0, noteWith(60));
    workspace.setDragging(true);
    CHECK(button.isEnabled()); // Or it would flicker with every click in the grid.
    workspace.select(SlotRect::spanning({0, 0}, {0, 1})); // As when the mouse is let go. The drag ends after it.
    CHECK_FALSE(button.isEnabled());
    workspace.setDragging(false);
    CHECK(button.isEnabled());
}

TEST_CASE("each pitch button moves every selected note, silently and as one undo step")
{
    for (const auto& [title, semitones] : pitchButtons) {
        INFO(title);
        ShelfRig rig;
        rig.put(0, 0, noteWith(48));
        rig.put(1, 3, noteWith(60));
        rig.put(1, 4, noteWith(62)); // Beside the selection.
        rig.app.workspace.select(SlotRect::spanning({0, 0}, {1, 3}));
        const Song before = rig.app.editor.song();

        rig.press(title);
        CHECK(rig.pitchAt(0, 0) == 48 + semitones);
        CHECK(rig.pitchAt(1, 3) == 60 + semitones);
        CHECK(rig.pitchAt(1, 4) == 62);
        CHECK(rig.run(4800) == 0.0f);

        rig.app.workspace.undo();
        CHECK(rig.app.editor.song() == before);
    }
}

TEST_CASE("the pitch buttons show only their number and can be pressed only while a note is selected")
{
    ShelfRig rig;
    for (const auto& [title, semitones] : pitchButtons) {
        INFO(title);
        CHECK(find(rig.area, title).getButtonText().isEmpty());
        CHECK_FALSE(rig.canPress(title));
    }
    rig.app.workspace.enterStop();
    rig.deliverChanges();
    CHECK(rig.canPress("Delete notes"));
    CHECK_FALSE(rig.canPress(pitchButtons[0].title)); // A stop has no pitch.

    rig.put(2, 6, noteWith(60));
    rig.app.workspace.tapSlot({2, 6});
    for (const auto& [title, semitones] : pitchButtons)
        CHECK(rig.canPress(title));
    rig.press("Step forward");
    for (const auto& [title, semitones] : pitchButtons)
        CHECK_FALSE(rig.canPress(title));
}

TEST_CASE("while a finger holds the grid, only To start, Play and Loop do anything")
{
    ShelfRig rig;
    Workspace& workspace = rig.app.workspace;
    rig.put(0, 0, noteWith(60));
    rig.put(0, 1, noteWith(62));
    workspace.undo(); // So that Undo and Redo both have something to do.
    workspace.select(SlotRect::spanning({0, 0}, {0, 3}));
    const Song before = rig.app.editor.song();

    workspace.setDragging(true);
    std::vector<const char*> edits{"Undo",        "Redo",         "Delete notes",         "Clone notes to the right",
                                   "Rotate",      "Pattern break", "Stop note", "Step back", "Step forward"};
    for (const auto& button : pitchButtons)
        edits.push_back(button.title);
    for (const auto* title : edits) {
        INFO(title);
        find(rig.area, title).onClick(); // Also when it is grey.
        rig.deliverChanges();
        CHECK(rig.app.editor.song() == before);
        CHECK(workspace.cursor() == SlotPosition{0, 0});
    }

    rig.press("Loop");
    CHECK(workspace.isLooping());
    rig.press("Play");
    CHECK(workspace.isPlaying());
    rig.runSteps(3);
    REQUIRE(workspace.playhead().step != 0);
    rig.press("Stop");
    CHECK_FALSE(workspace.isPlaying());
    rig.press("Back to start");
    CHECK(workspace.playhead().step == 0);

    workspace.setDragging(false);
    rig.press("Delete notes");
    CHECK_FALSE(rig.noteAt(0, 0));
}

TEST_CASE("the X and the edge of Clear are red, and nothing else on the button has a colour")
{
    ShelfRig rig;
    rig.put(0, 0, noteWith(60));
    rig.app.workspace.tapSlot({0, 0});
    checkSignAndEdge(find(rig.area, "Delete notes"), look::colour::ribbitRed, find(rig.area, "Step back"));
}

TEST_CASE("the ring that shows where the keyboard is takes the place of the red edge of Clear")
{
    ShelfRig rig;
    HiddenWindow window{rig.area};
    rig.put(0, 0, noteWith(60));
    rig.app.workspace.tapSlot({0, 0});
    auto& clear = find(rig.area, "Delete notes");
    clear.grabKeyboardFocus();
    REQUIRE(clear.hasKeyboardFocus(false));
    CHECK(edgeOf(clear) == look::colour::focus);
}

TEST_CASE("the X and the edge have no colour of their own when Clear cannot be pressed")
{
    ShelfRig rig;
    REQUIRE_FALSE(rig.canPress("Delete notes"));
    REQUIRE_FALSE(rig.canPress("Transpose up a semitone"));
    CHECK(strongestColour(find(rig.area, "Delete notes")) ==
          doctest::Approx(strongestColour(find(rig.area, "Transpose up a semitone"))).epsilon(0.05));
    CHECK(edgeOf(find(rig.area, "Delete notes")) == look::colour::outline);
    CHECK(edgeOf(find(rig.area, "Transpose up a semitone")) == look::colour::outline);
}

namespace {
/// A chord of two notes is selected on step 7.
struct HalfDoneRig : ShelfRig {
    HalfDoneRig()
    {
        put(2, 6, noteWith(60));
        put(3, 6, noteWith(64));
        put(9, 9, noteWith(67));
        workspace.undo(); // So that Undo and Redo both have something to do.
        deliverChanges();
        workspace.select(chord);
        song = app.editor.snapshot();
    }

    void checkIsGreyAndDoesNothing(const char* title)
    {
        CAPTURE(title);
        CHECK_FALSE(canPress(title));
        find(area, title).onClick();
        deliverChanges();
        CHECK(app.editor.snapshot() == song);
        CHECK(workspace.selection() == chord);
        CHECK(workspace.isHalfDone());
    }

    static constexpr SlotRect chord{.track = 2, .step = 6, .tracks = 2, .steps = 1};
    static constexpr const char *cloneTitle = "Clone notes", *selectTitle = "Select between two slots";
    Workspace& workspace = app.workspace;
    std::shared_ptr<const Song> song;
};
const std::vector<const char*> buttonsThatWait{
    "Undo", "Redo", "Delete notes", "Clone notes to the right", "Rotate", "Pattern break", "Stop note"};
} // namespace

TEST_CASE("the Clone button takes the copy onto the pointer and puts it away again, and needs a note or a stop")
{
    HalfDoneRig rig;
    auto& clone = find(rig.area, rig.cloneTitle);
    rig.press(rig.cloneTitle);
    CHECK(rig.workspace.isCloning());
    CHECK(clone.getToggleState());
    rig.press(rig.cloneTitle);
    CHECK_FALSE(rig.workspace.isHalfDone());
    CHECK_FALSE(clone.getToggleState());

    rig.workspace.select(SlotRect::single({9, 9}));
    CHECK_FALSE(rig.canPress(rig.cloneTitle));
    CHECK(rig.canPress(rig.selectTitle));
}

TEST_CASE("the Select button marks a slot, Step marks another one, and Select again selects all between them")
{
    HalfDoneRig rig;
    auto& select = find(rig.area, rig.selectTitle);
    rig.press(rig.selectTitle);
    CHECK(rig.workspace.isSelecting());
    CHECK(select.getToggleState());
    for (const char* step : {"Step forward", "Step forward", "Step forward", "Step back"})
        rig.press(step);
    rig.press(rig.selectTitle);
    CHECK_FALSE(rig.workspace.isHalfDone());
    CHECK_FALSE(select.getToggleState());
    CHECK(rig.workspace.selection() == SlotRect{.track = 2, .step = 6, .tracks = 1, .steps = 3});
    CHECK(rig.app.editor.snapshot() == rig.song);
}

TEST_CASE("Clone and Select put an end to each other, so only one of the two buttons is ever on")
{
    HalfDoneRig rig;
    for (const auto& [on, off] : {std::pair{rig.cloneTitle, rig.selectTitle}, {rig.selectTitle, rig.cloneTitle},
                                  {rig.cloneTitle, rig.selectTitle}}) {
        CAPTURE(on);
        rig.press(on);
        CHECK(find(rig.area, on).getToggleState());
        CHECK_FALSE(find(rig.area, off).getToggleState());
    }
}

TEST_CASE("Clone ends a waiting Select also when there is nothing to clone, and is grey again after that")
{
    for (const Slot& slot : {Slot{Empty{}}, Slot{PatternBreak{}}}) {
        CAPTURE(slot.index());
        ShelfRig rig;
        Workspace& workspace = rig.app.workspace;
        rig.put(0, 0, slot);
        const SlotRect selected = workspace.selection();
        CHECK_FALSE(rig.canPress("Clone notes"));
        rig.press("Select between two slots");
        CHECK(rig.canPress("Clone notes"));
        rig.press("Clone notes");
        CHECK_FALSE(workspace.isHalfDone());
        CHECK_FALSE(rig.canPress("Clone notes"));
        CHECK(workspace.selection() == selected);
    }
}

TEST_CASE("while Clone or Select waits, the buttons that would change something are grey, and come back after it")
{
    for (const auto press : {&Workspace::pressClone, &Workspace::pressSelect}) {
        HalfDoneRig rig;
        rig.workspace.select(SlotRect{2, 6, 2, 2}); // Two steps, for Rotate.
        for (const char* title : buttonsThatWait)
            CHECK(rig.canPress(title));
        rig.workspace.select(rig.chord);
        (rig.workspace.*press)();
        CAPTURE(rig.workspace.isCloning());
        for (const char* title : buttonsThatWait)
            rig.checkIsGreyAndDoesNothing(title);
        for (const auto& button : pitchButtons)
            rig.checkIsGreyAndDoesNothing(button.title);
        for (const char* title : {"Step back", "Step forward"}) {
            if (rig.workspace.isCloning())
                rig.checkIsGreyAndDoesNothing(title);
            else
                CHECK(rig.canPress(title));
        }
        rig.press("Loop");
        CHECK(rig.workspace.isLooping());
        rig.press("Play");
        CHECK(rig.workspace.isPlaying());
        CHECK(rig.workspace.isHalfDone());
        rig.workspace.cancelHalfDone();
        for (const char* title : {"Undo", "Redo",
                                  "Delete notes", "Clone notes to the right", "Pattern break", "Stop note", "Step back",
                                  "Step forward", "Transpose up a semitone"})
            CHECK(rig.canPress(title));
    }
}

TEST_CASE("a waiting Clone or Select is red like Clear, and a bar at its top says so without the colour")
{
    HalfDoneRig rig;
    const auto pointsOfBar = [](juce::Button& button) {
        const auto picture = pictureOf(button);
        int found = 0;
        for (int x = 0; x < picture.getWidth(); ++x)
            found += picture.getPixelAt(x, 3) == look::colour::ribbitRed ? 1 : 0;
        return found;
    };
    for (const auto* title : {rig.cloneTitle, rig.selectTitle}) {
        CAPTURE(title);
        auto& button = find(rig.area, title);
        CHECK(edgeOf(button) == look::colour::outline);
        CHECK(pointsIn(button, look::colour::ribbitRed) == 0);
        CHECK(pointsOfBar(find(rig.area, "Delete notes")) < 10); // It has no bar, only the two sides of its edge.
        rig.press(title);
        checkSignAndEdge(button, look::colour::ribbitRed, find(rig.area, "Stop note"));
        CHECK(pointsOfBar(button) > button.getWidth() / 2);
        rig.press(title);
        CHECK(edgeOf(button) == look::colour::outline);
    }
}
