#include "../Contrast.h"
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

// How many points of a button have this colour. Edges of a shape are mixed with what is behind them and do not count.
int pointsIn(juce::Button& button, juce::Colour colour)
{
    look::AppLookAndFeel style;
    button.setLookAndFeel(&style);
    const auto image = button.createComponentSnapshot(button.getLocalBounds());
    button.setLookAndFeel(nullptr);
    int found = 0;
    for (int y = 0; y < image.getHeight(); ++y)
        for (int x = 0; x < image.getWidth(); ++x)
            found += image.getPixelAt(x, y) == colour ? 1 : 0;
    return found;
}

// How far the strongest colour in a button is from grey, from 0 to 1.
float strongestColour(juce::Button& button)
{
    look::AppLookAndFeel style;
    button.setLookAndFeel(&style);
    const auto image = button.createComponentSnapshot(button.getLocalBounds());
    button.setLookAndFeel(nullptr);
    float strongest = 0;
    for (int y = 0; y < image.getHeight(); ++y)
        for (int x = 0; x < image.getWidth(); ++x) {
            const auto pixel = image.getPixelAt(x, y);
            strongest = std::max(strongest, pixel.getSaturation() * pixel.getBrightness());
        }
    return strongest;
}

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
        {"Clear", "Step back", "Play", "Step forward", "Stop note"},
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

TEST_CASE("Play lights up and turns into Stop")
{
    ButtonsRig rig;
    rig.press("Play");
    CHECK(rig.app.workspace.isPlaying());
    CHECK(find(rig.area, "Stop").getToggleState());
    rig.runSteps(3);
    rig.press("Stop");
    CHECK_FALSE(rig.app.workspace.isPlaying());
    CHECK_FALSE(find(rig.area, "Play").getToggleState());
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

TEST_CASE("while a finger holds the grid, only Play works")
{
    ButtonsRig rig;
    Workspace& workspace = rig.app.workspace;
    rig.put(0, 0, noteWith(60));
    workspace.tapSlot({0, 0});
    const Song before = rig.app.editor.song();

    workspace.setDragging(true);
    std::vector<const char*> edits{"Clear", "Step back", "Step forward", "Stop note"};
    for (const auto& button : pitchButtons)
        edits.push_back(button.title);
    for (const auto* title : edits) {
        INFO(title);
        rig.press(title);
        CHECK(rig.app.editor.song() == before);
        CHECK(workspace.cursor() == SlotPosition{0, 0});
    }
    rig.press("Play");
    CHECK(workspace.isPlaying());
    rig.press("Stop");
    CHECK_FALSE(workspace.isPlaying());

    workspace.setDragging(false);
    rig.press("Clear");
    CHECK_FALSE(rig.noteAt(0, 0));
}

TEST_CASE("the triangle of Play is green and the X of Clear red, and nothing else on the buttons has a colour")
{
    ButtonsRig rig;
    rig.put(0, 0, noteWith(60));
    rig.app.workspace.tapSlot({0, 0});
    auto& play = find(rig.area, "Play");
    auto& clear = find(rig.area, "Clear");

    constexpr double easyToSee = 3.0; // For shapes rather than text.
    CHECK(contrast(look::colour::ribbitGreen, look::colour::control) >= easyToSee);
    CHECK(contrast(look::colour::clearSign, look::colour::control) >= easyToSee);
    constexpr int someOfTheSign = 30;
    CHECK(pointsIn(play, look::colour::ribbitGreen) > someOfTheSign);
    CHECK(pointsIn(clear, look::colour::clearSign) > someOfTheSign);
    const auto plain = strongestColour(find(rig.area, "Step back"));
    for (auto* button : {&play, &clear}) {
        // The word is below the sign, and the fill is the usual one.
        CHECK(pointsIn(*button, look::colour::control) > button->getWidth() * button->getHeight() / 2);
        CHECK(strongestColour(*button) > plain + 0.3f);
    }
}

TEST_CASE("the signs have no colour of their own when Clear cannot be pressed and while Play is lit")
{
    ButtonsRig rig;
    REQUIRE_FALSE(rig.canPress("Clear"));
    REQUIRE_FALSE(rig.canPress("Transpose up a semitone"));
    CHECK(strongestColour(find(rig.area, "Clear")) ==
          doctest::Approx(strongestColour(find(rig.area, "Transpose up a semitone"))).epsilon(0.05));

    rig.press("Play");
    auto& stop = find(rig.area, "Stop");
    CHECK(pointsIn(stop, look::colour::textOnActive) > 100);
    CHECK(pointsIn(stop, look::colour::active) > stop.getWidth() * stop.getHeight() / 2);
}
