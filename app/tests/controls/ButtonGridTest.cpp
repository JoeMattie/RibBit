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

TEST_CASE("the button grid has three rows of five, in the order that Louie chose")
{
    ButtonsRig rig;
    const std::array<std::array<const char*, 5>, 3> rows{{
        {"Clear", "Pattern break", "Stop note", "Step back", "Step forward"},
        {"Transpose up a semitone", "Transpose up 2 semitones", "Transpose up 3 semitones", "Transpose up 5 semitones",
         "Transpose up an octave"},
        {"Transpose down a semitone", "Transpose down 2 semitones", "Transpose down 3 semitones",
         "Transpose down 5 semitones", "Transpose down an octave"},
    }};
    const auto placeOf = [&](std::size_t row, std::size_t column) {
        return find(rig.area, rows[row][column]).getBounds();
    };
    CHECK(rig.area.getNumChildComponents() == 15);
    for (std::size_t row = 0; row < rows.size(); ++row)
        for (std::size_t column = 0; column < rows[row].size(); ++column) {
            INFO(rows[row][column]);
            CHECK(placeOf(row, column).getY() == placeOf(row, 0).getY());
            CHECK(placeOf(row, column).getX() == placeOf(0, column).getX());
            CHECK(placeOf(row, column).getBottom() <= ButtonGrid::height);
            if (row > 0)
                CHECK(placeOf(row, column).getY() > placeOf(row - 1, column).getBottom());
            if (column > 0)
                CHECK(placeOf(row, column).getX() > placeOf(row, column - 1).getRight());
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
    workspace.tapSlot({0, 0});
    const Song before = rig.app.editor.song();

    workspace.setDragging(true);
    std::vector<const char*> edits{"Clear", "Pattern break", "Stop note", "Step back", "Step forward"};
    for (const auto& button : pitchButtons)
        edits.push_back(button.title);
    for (const auto* title : edits) {
        INFO(title);
        rig.press(title);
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

TEST_CASE("Step moves the second corner while Select waits for it, and the other buttons wait, as they do for Clone")
{
    ButtonsRig rig;
    auto& workspace = rig.app.workspace;
    rig.put(2, 6, noteWith(60));
    workspace.select(SlotRect::single({2, 6}));
    const auto song = rig.app.editor.snapshot();
    const auto checkOthersWait = [&] {
        for (const char* title : {"Clear", "Pattern break", "Stop note", "Transpose up a semitone"})
            rig.press(title);
        CHECK(rig.app.editor.snapshot() == song);
        CHECK(workspace.selection() == SlotRect::single({2, 6}));
    };

    workspace.pressSelect();
    checkOthersWait();
    for (const auto& [title, step] : {std::pair{"Step forward", 7}, {"Step forward", 8}, {"Step back", 7}}) {
        rig.press(title);
        REQUIRE(workspace.isSelecting());
        CHECK(workspace.openSelection()->to == SlotPosition{2, step});
    }
    checkOthersWait();

    workspace.pressClone();
    rig.press("Step forward");
    CHECK(workspace.isCloning());
    checkOthersWait();
}
