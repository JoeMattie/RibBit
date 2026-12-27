#include "../ButtonLook.h"
#include "../synth/HiddenWindow.h"
#include "Checks.h"

#include "controls/ButtonGrid.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

struct ButtonsRig : Rig {
    ButtonsRig()
    {
        const auto place = layout::areaBounds().buttons;
        area.setSize(place.getWidth(), place.getHeight());
    }

    void press(const juce::String& title)
    {
        click(area, title);
        deliverChanges();
    }

    bool canPress(const juce::String& title) { return find(area, title).isEnabled(); }

    std::optional<int> pitchAt(int track, int step) const
    {
        const Note* note = noteAt(track, step);
        return note != nullptr ? std::optional{note->pitch.value()} : std::nullopt;
    }

    ButtonGrid area{app};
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

TEST_CASE("the button grid is named, explained, large enough to tap and does not overlap")
{
    ButtonsRig rig;
    checkButtons(rig.area);
}

TEST_CASE("the button grid has four rows of five, in the order that Louie chose, and no gap that a finger could hit")
{
    ButtonsRig rig;
    const std::array<std::array<const char*, 5>, 4> rows{{
        {"Clear", "Clone notes", "Clone notes to the right", "Step back", "Step forward"},
        {"Rotate left", "Rotate right", "Select between two slots", "Pattern break", "Stop note"},
        {"Transpose up a semitone", "Transpose up 2 semitones", "Transpose up 3 semitones", "Transpose up 5 semitones",
         "Transpose up an octave"},
        {"Transpose down a semitone", "Transpose down 2 semitones", "Transpose down 3 semitones",
         "Transpose down 5 semitones", "Transpose down an octave"},
    }};
    const auto placeOf = [&](std::size_t row, std::size_t column) {
        return find(rig.area, rows[row][column]).getBounds();
    };
    CHECK(rig.area.getNumChildComponents() == 20);
    for (std::size_t row = 0; row < rows.size(); ++row)
        for (std::size_t column = 0; column < rows[row].size(); ++column) {
            INFO(rows[row][column]);
            CHECK(placeOf(row, column).getY() == placeOf(row, 0).getY());
            CHECK(placeOf(row, column).getX() == placeOf(0, column).getX());
            CHECK(placeOf(row, column).getBottom() <= ButtonGrid::height);
            if (row > 0)
                CHECK(placeOf(row, column).getY() == placeOf(row - 1, column).getBottom());
            if (column > 0)
                CHECK(placeOf(row, column).getX() == placeOf(row, column - 1).getRight());
        }
}

TEST_CASE("every button in the grid is 58 units high to hit and is drawn 60 by 52, with room between it and the next")
{
    ButtonsRig rig;
    for (auto* child : rig.area.getChildren()) {
        auto& button = dynamic_cast<ToolButton&>(*child);
        INFO(button.getTitle());
        CHECK(button.getHeight() == 58);
        CHECK(button.drawnBounds().getWidth() == 60);
        CHECK(button.drawnBounds().getHeight() == 52);
        CHECK(edgeOf(button) ==
              (button.getTitle() == "Clear" && button.isEnabled() ? look::colour::ribbitRed : look::colour::outline));
        const auto whole = button.createComponentSnapshot(button.getLocalBounds());
        CHECK(whole.getPixelAt(whole.getWidth() / 2, 0).isTransparent()); // The gap, which belongs to the button.
        CHECK(whole.getPixelAt(0, whole.getHeight() / 2).isTransparent());
    }
}

TEST_CASE("step, stop and clear do their jobs at the cursor")
{
    ButtonsRig rig;
    CHECK_FALSE(rig.canPress("Clear"));
    rig.press("Step forward");
    CHECK(rig.app.workspace.cursor() == SlotPosition{0, 1});
    rig.press("Stop note");
    CHECK(std::holds_alternative<Stop>(rig.at(0, 1)));
    rig.press("Clear");
    CHECK(std::holds_alternative<Empty>(rig.at(0, 1)));
    CHECK_FALSE(rig.canPress("Clear"));
    rig.press("Step back");
    CHECK(rig.app.workspace.cursor() == SlotPosition{0, 0});
}

TEST_CASE("the Stop note button ends the notes on all selected tracks, and says so")
{
    ButtonsRig rig;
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
    ButtonsRig rig;
    auto& button = find(rig.area, "Pattern break");
    CHECK(button.getButtonText() == "Break");
    CHECK(button.getTooltip().startsWith("Pattern break"));
    rig.press("Pattern break");
    CHECK(std::holds_alternative<PatternBreak>(rig.at(0, 0)));
}

TEST_CASE("the Rotate buttons move the selected steps round, and can be pressed only with several steps selected")
{
    ButtonsRig rig;
    rig.put(0, 0, noteWith(60));
    for (const auto* title : {"Rotate left", "Rotate right"})
        CHECK_FALSE(rig.canPress(title));
    rig.app.workspace.select(SlotRect::spanning({0, 0}, {0, 3}));
    rig.press("Rotate left");
    CHECK(rig.noteAt(0, 3));
    CHECK_FALSE(rig.noteAt(0, 0));
    rig.press("Rotate right");
    CHECK(rig.noteAt(0, 0));
    CHECK_FALSE(rig.noteAt(0, 3));
}

TEST_CASE("Clone to the right copies the selected note right behind it with each press, up to the last step")
{
    ButtonsRig rig;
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
    ButtonsRig rig;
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
        ButtonsRig rig;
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
    ButtonsRig rig;
    for (const auto& [title, semitones] : pitchButtons) {
        INFO(title);
        CHECK(find(rig.area, title).getButtonText().isEmpty());
        CHECK_FALSE(rig.canPress(title));
    }
    rig.app.workspace.enterStop();
    rig.deliverChanges();
    CHECK(rig.canPress("Clear"));
    CHECK_FALSE(rig.canPress(pitchButtons[0].title)); // A stop has no pitch.

    rig.put(2, 6, noteWith(60));
    rig.app.workspace.tapSlot({2, 6});
    for (const auto& [title, semitones] : pitchButtons)
        CHECK(rig.canPress(title));
    rig.press("Step forward");
    for (const auto& [title, semitones] : pitchButtons)
        CHECK_FALSE(rig.canPress(title));
}

TEST_CASE("while a finger holds the grid, none of these buttons does anything")
{
    ButtonsRig rig;
    Workspace& workspace = rig.app.workspace;
    rig.put(0, 0, noteWith(60));
    workspace.select(SlotRect::spanning({0, 0}, {0, 3}));
    const Song before = rig.app.editor.song();

    workspace.setDragging(true);
    std::vector<const char*> edits{"Clear",         "Clone notes to the right",
                                   "Rotate left",   "Rotate right",
                                   "Pattern break", "Stop note",
                                   "Step back",     "Step forward"};
    for (const auto& button : pitchButtons)
        edits.push_back(button.title);
    for (const auto* title : edits) {
        INFO(title);
        find(rig.area, title).onClick(); // Also when it is grey.
        rig.deliverChanges();
        CHECK(rig.app.editor.song() == before);
        CHECK(workspace.cursor() == SlotPosition{0, 0});
    }

    workspace.setDragging(false);
    rig.press("Clear");
    CHECK_FALSE(rig.noteAt(0, 0));
}

TEST_CASE("the X and the edge of Clear are red, and nothing else on the button has a colour")
{
    ButtonsRig rig;
    rig.put(0, 0, noteWith(60));
    rig.app.workspace.tapSlot({0, 0});
    checkSignAndEdge(find(rig.area, "Clear"), look::colour::ribbitRed, find(rig.area, "Step back"));
}

TEST_CASE("the ring that shows where the keyboard is takes the place of the red edge of Clear")
{
    ButtonsRig rig;
    HiddenWindow window{rig.area};
    rig.put(0, 0, noteWith(60));
    rig.app.workspace.tapSlot({0, 0});
    auto& clear = find(rig.area, "Clear");
    clear.grabKeyboardFocus();
    REQUIRE(clear.hasKeyboardFocus(false));
    CHECK(edgeOf(clear) == look::colour::focus);
}

TEST_CASE("the X and the edge have no colour of their own when Clear cannot be pressed")
{
    ButtonsRig rig;
    REQUIRE_FALSE(rig.canPress("Clear"));
    REQUIRE_FALSE(rig.canPress("Transpose up a semitone"));
    CHECK(strongestColour(find(rig.area, "Clear")) ==
          doctest::Approx(strongestColour(find(rig.area, "Transpose up a semitone"))).epsilon(0.05));
    CHECK(edgeOf(find(rig.area, "Clear")) == look::colour::outline);
    CHECK(edgeOf(find(rig.area, "Transpose up a semitone")) == look::colour::outline);
}

namespace {
/// A chord of two notes is selected on step 7.
struct HalfDoneRig : ButtonsRig {
    HalfDoneRig()
    {
        put(2, 6, noteWith(60));
        put(3, 6, noteWith(64));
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
    "Clear", "Clone notes to the right", "Rotate left", "Rotate right", "Pattern break", "Stop note"};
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
        ButtonsRig rig;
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
        rig.workspace.cancelHalfDone();
        for (const char* title : {"Clear", "Clone notes to the right", "Pattern break", "Stop note", "Step back",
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
        CHECK(pointsOfBar(find(rig.area, "Clear")) < 10); // It has no bar, only the two sides of its edge.
        rig.press(title);
        checkSignAndEdge(button, look::colour::ribbitRed, find(rig.area, "Stop note"));
        CHECK(pointsOfBar(button) > button.getWidth() / 2);
        rig.press(title);
        CHECK(edgeOf(button) == look::colour::outline);
    }
}
