#include "PageWithButtons.h"
#include "controls/LeftShelf.h"
#include "core/edit/AutomationCommands.h"
#include "files/SynthRules.h"
#include "songfile/format/SongText.h"
#include "songs/ColumnBox.h"
#include "synth/engine/SongAutomation.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {
constexpr SlotPosition start = PageWithButtons::start;

songs::BlockFrame& showingPatternFrame(PageWithButtons& rig)
{
    auto frames = rig.all<songs::BlockFrame>();
    std::erase_if(frames, [](auto* frame) { return !frame->isShowing(); });
    REQUIRE(frames.size() == 1);
    return *frames.front();
}

void checkHighlight(juce::Component& part, juce::Rectangle<int> label)
{
    const auto image = part.createComponentSnapshot(label);
    int activePixels = 0;
    for (int y = 0; y < image.getHeight(); ++y)
        for (int x = 0; x < image.getWidth(); ++x)
            if (image.getPixelAt(x, y) == look::colour::active)
                ++activePixels;
    CHECK(activePixels > label.getWidth());
}
} // namespace

TEST_CASE("on the page, Select takes everything between the cursor and a clicked slot")
{
    PageWithButtons rig;
    SUBCASE("mouse")
    {
        rig.clickButton(selectTitle);
        CHECK(rig.workspace.isSelecting());
        rig.clickSlot({4, 9});
        CHECK(rig.workspace.selection() == SlotRect::single(start));
        rig.clickButton(selectTitle);
    }
    SUBCASE("touch")
    {
        rig.touchButton(selectTitle);
        CHECK(rig.workspace.isSelecting());
        rig.window.clickAt(rig.grid, rig.centreOf({4, 9}), rig.time += 1000, PageWithButtons::pen);
        deliverMessages();
        CHECK(rig.workspace.selection() == SlotRect::single(start));
        rig.touchButton(selectTitle);
    }
    CHECK(rig.workspace.selection() == SlotRect::spanning(start, {4, 9}));
    CHECK_FALSE(rig.workspace.isHalfDone());
    CHECK(rig.app.editor.song() == rig.song);
}

TEST_CASE("on the page, the two Step buttons move the second corner of Select")
{
    PageWithButtons rig;
    rig.clickButton(selectTitle);
    for (const char* title : {"Step forward", "Step forward", "Step forward", "Step back"})
        rig.clickButton(title);
    rig.clickButton(selectTitle);
    CHECK(rig.workspace.selection() == SlotRect::spanning(start, {1, 6}));
}

TEST_CASE("Select can be used with the keyboard alone, also while its button has the focus")
{
    PageWithButtons rig;
    find(rig.page, "Select all").grabKeyboardFocus();
    rig.type(juce::KeyPress::tabKey);
    REQUIRE(find(rig.page, selectTitle).hasKeyboardFocus(false));
    rig.type(juce::KeyPress::returnKey);
    REQUIRE(rig.workspace.isSelecting());
    for (const int key : {juce::KeyPress::rightKey, juce::KeyPress::rightKey, juce::KeyPress::downKey})
        rig.type(key);

    SUBCASE("a second press selects")
    {
        REQUIRE(find(rig.page, selectTitle).hasKeyboardFocus(false));
        rig.type(juce::KeyPress::returnKey);
        CHECK(rig.workspace.selection() == SlotRect::spanning(start, {2, 6}));
    }
    SUBCASE("Escape puts back what was selected")
    {
        rig.type(juce::KeyPress::escapeKey);
        CHECK(rig.workspace.selection() == SlotRect::single(start));
    }
    CHECK_FALSE(rig.workspace.isHalfDone());
    CHECK(find(rig.page, selectTitle).hasKeyboardFocus(false));
}

TEST_CASE("Escape ends Clone while its button has the focus")
{
    PageWithButtons rig;
    rig.pressWithReturn(cloneTitle);
    REQUIRE(rig.workspace.isCloning());
    rig.type(juce::KeyPress::escapeKey);
    CHECK_FALSE(rig.workspace.isHalfDone());
    CHECK(rig.app.editor.song() == rig.song);
}

TEST_CASE("on the page, Clone to the right goes on with every click")
{
    PageWithButtons rig;
    rig.clickButton("Clone notes to the right");
    rig.clickButton("Clone notes to the right");
    for (const int step : {5, 6})
        CHECK(rig.at(start.track, step) == rig.at(start.track, start.step));
    CHECK(rig.workspace.selection() == SlotRect::single({1, 6}));
}

TEST_CASE("a second finger on Clone or Select ends what the mouse holds on the grid, and starts nothing")
{
    for (const auto& [waiting, pressed] : {std::pair{cloneTitle, cloneTitle},
                                           {cloneTitle, selectTitle},
                                           {selectTitle, selectTitle},
                                           {selectTitle, cloneTitle}}) {
        CAPTURE(waiting);
        CAPTURE(pressed);
        PageWithButtons rig;
        constexpr SlotPosition target{4, 12};
        const SlotRect selected = rig.workspace.selection();
        rig.clickButton(waiting);
        rig.pressSlot(target);
        REQUIRE(rig.workspace.isHalfDone());
        rig.touchButton(pressed);
        CHECK_FALSE(rig.workspace.isHalfDone());
        rig.releaseSlot(target);
        CHECK_FALSE(rig.workspace.isHalfDone());
        CHECK(rig.app.editor.song() == rig.song);
        CHECK(rig.workspace.selection() == selected);
        rig.clickButton(pressed);
        CHECK(rig.workspace.isHalfDone()); // The next press counts again.
    }
}

TEST_CASE("a second finger on Step moves the corner that the mouse holds, and the release puts it under the mouse")
{
    PageWithButtons rig;
    constexpr SlotPosition target{4, 12};
    rig.clickButton(selectTitle);
    rig.pressSlot(target);
    for (const auto& [title, step] : {std::pair{"Step forward", 13}, {"Step forward", 14}, {"Step back", 13}}) {
        rig.touchButton(title);
        CHECK(rig.workspace.openSelection()->to == SlotPosition{4, step});
    }
    rig.releaseSlot(target);
    REQUIRE(rig.workspace.isSelecting());
    rig.clickButton("Step forward");
    rig.clickButton(selectTitle);
    CHECK(rig.workspace.selection() == SlotRect::spanning(start, {4, 13}));
    CHECK(rig.app.editor.song() == rig.song);
}

TEST_CASE("while RACK covers the notes, grid edit buttons and shortcuts stay off")
{
    PageWithButtons rig;
    rig.workspace.copy();
    rig.deliverChanges();
    const auto noteButtons = {"Delete notes", "Clone notes", "Clone notes to the right", "Step back", "Step forward",
                              "Cut",   "Copy",        "Paste",                    "Select all",
                              "Glide"};
    const auto checkThatTheyAreOn = [&](bool areOn) {
        for (const char* title : noteButtons) {
            CAPTURE(title);
            CHECK(find(rig.page, title).isEnabled() == areOn);
        }
        CHECK(find<juce::Slider>(rig.page, "Velocity").isEnabled() == areOn);
    };
    checkThatTheyAreOn(true);
    rig.clickButton("Mixer");
    rig.clickButton("RACK");
    REQUIRE(rig.workspace.isGridCovered());
    checkThatTheyAreOn(false);

    constexpr auto command = juce::ModifierKeys::commandModifier;
    for (const auto& key :
         {juce::KeyPress{juce::KeyPress::deleteKey}, juce::KeyPress{juce::KeyPress::backspaceKey},
          juce::KeyPress{juce::KeyPress::leftKey}, juce::KeyPress{juce::KeyPress::rightKey},
          juce::KeyPress{juce::KeyPress::upKey}, juce::KeyPress{juce::KeyPress::downKey},
          juce::KeyPress{juce::KeyPress::rightKey, juce::ModifierKeys::shiftModifier, 0},
          juce::KeyPress{'x', command, 0}, juce::KeyPress{'v', command, 0}, juce::KeyPress{'a', command, 0}}) {
        CAPTURE(key.getTextDescription());
        rig.type(key);
        CHECK(rig.app.editor.song() == rig.song);
        CHECK(rig.workspace.selection() == SlotRect::single(rig.start));
    }
    rig.clickSlot({4, 9});
    CHECK(rig.workspace.selection() == SlotRect::single(rig.start));
    CHECK(rig.isPanelOpen());

    rig.type(juce::KeyPress::escapeKey);
    CHECK_FALSE(rig.isPanelOpen());
    checkThatTheyAreOn(true);
}

TEST_CASE("the Mixer keeps Write on or off and the first key uses track 11")
{
    PageWithButtons rig;
    rig.put(10, start.step, noteWith(55));
    const Song before = rig.app.editor.song();
    bool write = true;
    SUBCASE("Write on replaces just the selected note") { REQUIRE(rig.workspace.isWriting()); }
    SUBCASE("Write off only previews")
    {
        rig.clickButton("Write notes");
        write = false;
    }
    rig.clickButton("Mixer");
    CHECK(find(rig.page, "Write notes").getToggleState() == write);
    rig.clickButton("Write on track 11");
    REQUIRE_FALSE(rig.workspace.isGridCovered());
    auto expected = rig.workspace.shownSlots();
    if (write)
        expected.at({10, start.step}) = rig.workspace.nextNote(Pitch{72});
    const Press press = rig.workspace.pressKey(Pitch{72});
    CHECK(press != Press::none);
    CHECK(rig.run(4800) > 0.0f);
    rig.workspace.letGo(press);
    CHECK(rig.workspace.shownSlots() == expected);
    if (write)
        rig.clickButton("Undo");
    CHECK(rig.app.editor.song() == before);
    rig.clickButton("Mixer");
    CHECK(find(rig.page, "Write notes").getToggleState() == write);
}

TEST_CASE("a recording goes on with the faders open")
{
    PageWithButtons rig;
    rig.clickButton("Follow");
    rig.workspace.togglePlay();
    rig.playStepByStep(2);
    rig.workspace.hearSteps();
    REQUIRE(rig.workspace.isRecording());
    rig.clickButton("Mixer");
    CHECK(rig.workspace.isRecording());

    const Press press = rig.workspace.pressKey(Pitch{72});
    rig.playStepByStep(3);
    rig.workspace.hearSteps();
    rig.workspace.letGo(press);
    CHECK(rig.app.editor.song() != rig.song);
}

TEST_CASE("Undo and Redo work with the faders open, by button and by key")
{
    PageWithButtons rig;
    rig.clickButton("Delete notes");
    const Song cleared = rig.app.editor.song();
    REQUIRE(cleared != rig.song);
    rig.clickButton("Mixer");
    rig.clickButton("Undo");
    CHECK(rig.app.editor.song() == rig.song);
    rig.clickButton("Redo");
    CHECK(rig.app.editor.song() == cleared);
    rig.type(juce::KeyPress{'z', juce::ModifierKeys::commandModifier, 0});
    CHECK(rig.app.editor.song() == rig.song);
    CHECK(rig.isPanelOpen());
}

TEST_CASE("the mixer puts Clone away, and nothing of it is left when it closes")
{
    PageWithButtons rig;
    rig.clickButton(cloneTitle);
    REQUIRE(rig.workspace.isCloning());
    rig.clickButton("Mixer");
    CHECK_FALSE(rig.workspace.isHalfDone());
    CHECK(rig.isPanelOpen());
    rig.type(juce::KeyPress::escapeKey);
    CHECK_FALSE(rig.isPanelOpen());
    CHECK(rig.app.editor.song() == rig.song);
}

TEST_CASE("a panel covers a button as a whole or not at all")
{
    struct WithoutTitle final : juce::Component, PanelWithoutTitle {};
    for (const bool hasTitle : {false, true}) {
        CAPTURE(hasTitle);
        PageWithButtons rig;
        const auto hosts = rig.all<PanelHost>();
        REQUIRE(hosts.size() == 1);
        std::unique_ptr<juce::Component> content = std::make_unique<juce::Component>();
        if (!hasTitle)
            content = std::make_unique<WithoutTitle>();
        const auto buttons = rig.all<ToolButton>();
        hosts.front()->openPanel("Test", std::move(content));
        REQUIRE(rig.isPanelOpen());
        auto& panel = *rig.all<LargePanel>().front();

        int covered = 0, coveredInShelf = 0;
        for (auto* button : buttons) {
            if (!button->isVisible())
                continue;
            CAPTURE(button->getTitle());
            const auto isCovered = [&](juce::Point<int> corner) {
                const auto place = panel.getLocalPoint(button, corner);
                return panel.hitTest(place.x, place.y);
            };
            const auto area = button->getLocalBounds();
            const bool isTopCovered = isCovered(area.getTopLeft());
            covered += isTopCovered ? 1 : 0;
            if (dynamic_cast<LeftShelf*>(button->getParentComponent()) != nullptr)
                coveredInShelf += isTopCovered ? 1 : 0;
            CHECK(isCovered({area.getRight() - 1, 0}) == isTopCovered);
            CHECK(isCovered({0, area.getBottom() - 1}) == isTopCovered);
            CHECK(isCovered({area.getRight() - 1, area.getBottom() - 1}) == isTopCovered);
        }
        // A panel without a title leaves the first bank row in reach.
        CHECK(coveredInShelf == (hasTitle ? 16 : 12));
        CHECK(covered >= coveredInShelf);
    }
}

TEST_CASE("Mixer numbers choose the write track on the current step without leaving the Mixer")
{
    PageWithButtons rig;
    rig.clickButton("Mixer");
    for (int number = 1; number <= trackCount; ++number) {
        const auto title = "Write on track " + juce::String(number);
        rig.clickButton(title);
        CHECK(rig.workspace.cursor() == SlotPosition{number - 1, start.step});
        CHECK(find(rig.page, title).getToggleState());
        CHECK_FALSE(rig.workspace.isGridCovered());
        CHECK(rig.app.editor.song() == rig.song);
    }
}

TEST_CASE("both grid labels and the Mixer share write track 11")
{
    PageWithButtons rig;
    SUBCASE("Note Grid") { rig.clickAt(rig.grid, rig.grid.slotPlaces().trackLabel(10).getCentre()); }
    SUBCASE("Automation Grid")
    {
        rig.clickButton("Automation");
        rig.clickAt(rig.grid, rig.grid.slotPlaces().trackLabel(10).getCentre());
        CHECK(rig.workspace.side() == PatternSide::automation);
    }
    SUBCASE("Mixer")
    {
        rig.clickButton("Mixer");
        rig.clickButton("Write on track 11");
        REQUIRE_FALSE(rig.workspace.isGridCovered());
        rig.clickButton("Mixer");
    }
    REQUIRE(rig.workspace.cursor().track == 10);
    rig.clickButton("Mixer");
    for (int number = 1; number <= trackCount; ++number)
        CHECK(find(rig.page, "Write on track " + juce::String(number)).getToggleState() == (number == 11));
    rig.clickButton("Mixer");
    for (int side = 0; side < 2; ++side) {
        const auto label = rig.grid.slotPlaces().trackLabel(10).toNearestInt();
        checkHighlight(rig.grid, label);
        rig.clickButton("Automation");
    }
}

TEST_CASE("Mixer numbers retarget Write at the same step without writing on selection")
{
    PageWithButtons rig;
    rig.clickButton("Automation");
    constexpr SlotPosition old{1, 4}, target{10, 4};
    rig.workspace.putAutomationNote(target);
    rig.workspace.putAutomationNote(old);
    REQUIRE(rig.workspace.isArmed());
    rig.clickButton("Mixer");
    const Song before = rig.app.editor.song();
    SUBCASE("directly from another armed note") { REQUIRE(rig.workspace.armedSlot() == old); }
    SUBCASE("an empty track keeps Write without editing the song or the previous note")
    {
        rig.clickButton("Write on track 16");
        CHECK(rig.workspace.cursor() == SlotPosition{15, 4});
        CHECK(rig.workspace.isArmed());
        CHECK_FALSE(rig.workspace.noteOnControls());
        CHECK(rig.app.editor.song() == before);
    }
    rig.clickButton("Write on track 11");
    REQUIRE_FALSE(rig.workspace.isGridCovered());
    REQUIRE(rig.workspace.isArmed());
    CHECK(rig.workspace.armedSlot() == target);
    CHECK(rig.app.editor.song() == before);
    rig.clickButton("Track 3 mute");
    const auto notes = rig.workspace.shownAutomation();
    CHECK(notes.at(target).changes == ControlChanges{{"track.3.mute", std::string{"on"}}});
    CHECK(notes.at(old).changes.empty());
    CHECK(rig.app.editor.song().tracks == before.tracks);
}

TEST_CASE("a silent track 11 still takes a click and shows the write track")
{
    PageWithButtons rig;
    rig.clickButton("Mixer");
    SUBCASE("muted") { rig.clickButton("Track 11 mute"); }
    SUBCASE("another track on solo") { rig.clickButton("Track 2 solo"); }
    rig.clickButton("Write on track 11");
    REQUIRE(rig.workspace.cursor() == SlotPosition{10, start.step});
    auto& number = find(rig.page, "Write on track 11");
    auto& board = *number.getParentComponent()->getParentComponent();
    checkHighlight(board, board.getLocalArea(&number, number.getLocalBounds()));
}

TEST_CASE("one Mixer drag writes track 11 across Follow steps above the faders")
{
    PageWithButtons rig;
    rig.clickButton("Automation");
    const AutomationNote later{.changes = {{"track.3.volume", 11.0}, {"track.2.mute", std::string{"on"}}}};
    REQUIRE(rig.workspace.change(setAutomationNote(0, {10, 2}, later)));
    rig.clickButton("Mixer");
    rig.clickButton("Write on track 11");
    const Song before = rig.app.editor.song();
    REQUIRE(rig.workspace.isArmed());
    rig.clickButton("Follow");
    REQUIRE(rig.workspace.isRecordOn());
    rig.workspace.togglePlay();
    rig.run(1000);
    deliverMessages();
    REQUIRE_FALSE(rig.workspace.isGridCovered());
    auto& fader = find<juce::Slider>(rig.page, "Track 3 volume");
    rig.window.press(fader, rig.time += 1000);
    deliverMessages();
    CHECK(rig.app.editor.song() == before);
    const auto centre = fader.getLocalBounds().toFloat().getCentre();
    for (int step = 0; step < 2; ++step) {
        REQUIRE(rig.workspace.playhead().step == step);
        rig.window.dragTo(fader, centre.translated(0, step == 0 ? 15.0f : 30.0f), rig.time += 20);
        deliverMessages();
        const auto notes = rig.workspace.shownAutomation();
        REQUIRE(notes.contains({10, step}));
        CHECK(notes.at({10, step}).changes == ControlChanges{{"track.3.volume", fader.getValue()}});
        rig.runSteps(1);
        deliverMessages();
    }
    REQUIRE(rig.workspace.playhead().step == 2);
    CHECK(rig.workspace.shownAutomation().at({10, 2}) == later);
    bool cancel = false;
    SUBCASE("Escape restores the song without changing the next step") { cancel = true; }
    SUBCASE("release keeps both steps") {}
    if (cancel)
        rig.type(juce::KeyPress::escapeKey);
    rig.window.release(fader, rig.time += 20, {0, 30});
    deliverMessages();
    CHECK(rig.workspace.shownAutomation().at({10, 2}) == later);
    if (!cancel) {
        CHECK(rig.workspace.shownAutomation().size() == 3);
        CHECK(rig.app.editor.song().tracks == before.tracks);
        rig.workspace.undo();
    }
    CHECK(rig.app.editor.song() == before);
}

TEST_CASE("the playing bank keeps the same four rows on piano and Keytar")
{
    PageWithButtons rig;
    auto& write = find(rig.page, "Write notes");
    REQUIRE(write.getToggleState());
    CHECK(std::ranges::count_if(rig.all<ToolButton>(), [](auto* button) {
        return button->getTitle() == "Write notes";
    }) == 1);
    for (const bool keytar : {false, true}) {
        CHECK(rig.app.toggles.isOn(Toggle::twoRowKeyboard) == keytar);
        const auto buttons = rig.all<ToolButton>();
        CHECK(std::ranges::count_if(buttons, [](auto* b) {
            return b->isShowing() && b->getTitle().startsWith("Transpose ");
        }) == 8);
        const auto box = [&](juce::String title) {
            auto& button = find(rig.page, title);
            REQUIRE(button.isShowing());
            return rig.page.getLocalArea(&button, button.getLocalBounds());
        };
        int bottom = 0;
        for (const auto& [interval, action] : {std::pair{"a semitone", "Stop note"}, {"3 semitones", "Pattern break"},
                                               {"5 semitones", "Auto Step"}, {"an octave", "Metronome"}}) {
            const auto down = box(juce::String("Transpose down ") + interval);
            const auto up = box(juce::String("Transpose up ") + interval);
            const auto third = box(action);
            CHECK(down.getY() >= bottom);
            CHECK(down.getY() == up.getY());
            CHECK(up.getY() == third.getY());
            CHECK(down.getRight() <= up.getX());
            CHECK(up.getRight() <= third.getX());
            CHECK(third.getX() == box("Metronome").getX());
            bottom = down.getBottom();
        }
        rig.clickButton("Transpose up 3 semitones");
        REQUIRE(rig.noteAt(start.track, start.step));
        CHECK(rig.noteAt(start.track, start.step)->pitch == Pitch{63});
        rig.clickButton("Transpose down 3 semitones");
        CHECK(rig.app.editor.song() == rig.song);
        const bool armed = !write.getToggleState();
        rig.pressWithReturn("Write notes");
        rig.clickButton("Mixer");
        CHECK(write.getToggleState() == armed);
        rig.clickButton("Mixer");
        rig.clickButton("Options");
        rig.clickButton("Keytar");
        rig.clickButton("Options");
        CHECK(rig.app.toggles.isOn(Toggle::twoRowKeyboard) != keytar);
        CHECK(write.getToggleState() == armed);
        CHECK(rig.workspace.isWriting() == armed);
        CHECK(rig.workspace.cursor() == start);
    }
    CHECK(write.getToggleState());
}

TEST_CASE("the playing bank advances from the last step to the first after a stop or a note")
{
    PageWithButtons rig;
    rig.clickButton("Auto Step");
    rig.workspace.tapSlot({1, stepCount - 1});
    rig.clickButton("Stop note");
    CHECK(rig.workspace.cursor() == SlotPosition{1, 0});
    rig.workspace.tapSlot({1, stepCount - 1});
    rig.workspace.letGo(rig.workspace.pressKey(Pitch{65}));
    CHECK(rig.workspace.cursor() == SlotPosition{1, 0});
    rig.app.toggles.set(Toggle::moveCursorAfterNote, false);
    CHECK_FALSE(find(rig.page, "Auto Step").getToggleState());
}

TEST_CASE("Mixer sweeps glide within a drag and hold between drags after reopening")
{
    PageWithButtons rig;
    auto& w = rig.workspace;
    rig.clickButton("Automation");
    REQUIRE(w.change(setAutomationNote(0, {10, 5}, {.changes = {{"track.3.volume", 50.0}}, .glide = true})));
    rig.clickButton("Mixer");
    rig.clickButton("Write on track 11");
    rig.clickButton("Follow");
    w.togglePlay();
    rig.run(1000);
    deliverMessages();
    auto& fader = find<juce::Slider>(rig.page, "Track 3 volume");
    const auto move = [&](int step, float distance) {
        REQUIRE(w.playhead().step == step);
        rig.window.dragTo(fader, fader.getLocalBounds().getCentre().toFloat().translated(0, distance), rig.time += 20);
        deliverMessages();
        return fader.getValue();
    };
    rig.window.press(fader, rig.time += 1000);
    const auto firstAmount = move(0, 10);
    rig.runSteps(2);
    deliverMessages();
    const auto end = move(2, 30);
    rig.window.release(fader, rig.time += 20, {0, 30});
    deliverMessages();
    REQUIRE(firstAmount > end);
    rig.runSteps(3);
    deliverMessages();
    rig.window.press(fader, rig.time += 1000);
    const auto next = move(5, -15);
    rig.window.release(fader, rig.time += 20, {0, -15});
    deliverMessages();
    REQUIRE(next > end);
    w.togglePlay();

    const auto rules = soundRulesOf(controlTable());
    const auto text = songToText(rig.app.editor.song(), rules);
    REQUIRE(text.ok());
    const auto opened = songFromText(text.value(), rules);
    REQUIRE(opened.ok());
    REQUIRE(w.openSong(opened.value().song).ok());
    const auto volume = automated::numberOf(*ControlName::from("track.3.volume")).value();
    w.togglePlay();
    for (int quarter = 1; quarter <= 22; ++quarter) {
        rig.run(Rig::framesPerStep / 4);
        const auto heard = rig.app.engine.heardValues().at(volume).value();
        CAPTURE(quarter);
        if (quarter <= 8)
            CHECK(heard == doctest::Approx(firstAmount + (end - firstAmount) * quarter / 8).epsilon(0.02));
        else if (quarter <= 20)
            CHECK(heard == end);
        else
            CHECK(heard == next);
    }
}

TEST_CASE("the piano bank steps the selected pattern number or the note pitch with the same buttons")
{
    PageWithButtons rig;
    auto& up = find(rig.page, "Transpose up a semitone");
    auto& down = find(rig.page, "Transpose down a semitone");
    const auto press = [&rig](juce::Button& button) {
        rig.clickAt(button, button.getLocalBounds().toFloat().getCentre());
    };
    const auto& target = find<juce::Component>(rig.page, "Edit target");
    rig.clickAt(find<juce::Component>(rig.page, "Song"), {42.0f, 22.0f});
    REQUIRE(target.getDescription() == "Patterns");
    REQUIRE(rig.workspace.selectedSlot() == OrderSlot{0, 0});
    auto next = rig.song;
    next.order.front().at(0) = patternWithNumber(1);
    CHECK_FALSE(down.isEnabled());
    CHECK(up.getTooltip().contains("pattern number"));
    press(up);
    REQUIRE(rig.app.editor.song() == next);
    CHECK(target.getDescription() == "Patterns");
    press(down);
    CHECK(rig.app.editor.song() == rig.song);
    rig.clickButton("Undo");
    CHECK(rig.app.editor.song() == next);
    rig.clickButton("Undo");
    CHECK(rig.app.editor.song() == rig.song);

    rig.clickButton("Transpose up 3 semitones");
    CHECK(rig.at(start.track, start.step) == Slot{noteWith(63)});
    rig.clickButton("Undo");
    CHECK(rig.app.editor.song() == rig.song);

    rig.clickSlot(start);
    REQUIRE(target.getDescription() == "Notes");
    CHECK(up.getTooltip().contains("semitone"));
    press(up);
    CHECK(rig.at(start.track, start.step) == Slot{noteWith(61)});
    press(down);
    CHECK(rig.app.editor.song() == rig.song);

    rig.clickAt(find<juce::Component>(rig.page, "Song"), {42.0f, 68.0f});
    rig.clickButton("Delete");
    REQUIRE_FALSE(rig.workspace.shownColumn().at(2));
    CHECK_FALSE(up.isEnabled());
    CHECK_FALSE(down.isEnabled());
}

TEST_CASE("a Pattern Grid box disables both pattern number buttons on the piano bank")
{
    PageWithButtons rig;
    auto& strip = find<juce::Component>(rig.page, "Song");
    rig.clickAt(strip, {42, 22});
    auto& up = find(rig.page, "Increase pattern number");
    auto& down = find(rig.page, "Decrease pattern number");
    rig.clickAt(up, up.getLocalBounds().toFloat().getCentre());
    REQUIRE(up.isEnabled());
    REQUIRE(down.isEnabled());
    rig.window.changeKeys(juce::ModifierKeys::shiftModifier);
    rig.window.pressAt(strip, {42.5f, 23.5f}, rig.time += 1000);
    rig.window.dragTo(strip, {42.5f, 46.5f}, rig.time += 100);
    rig.window.releaseAt(strip, {42.5f, 46.5f}, rig.time += 100);
    rig.window.changeKeys(0);
    deliverMessages();
    REQUIRE(find(rig.page, "Delete").getButtonText() == "DELETE BOX");
    CHECK_FALSE(up.isEnabled());
    CHECK_FALSE(down.isEnabled());
}

TEST_CASE("forward Delete removes only the active pattern selection")
{
    for (const auto& [box, computer] : {std::pair{false, false}, {false, true}, {true, false}, {true, true}}) {
        CAPTURE(box);
        CAPTURE(computer);
        PageWithButtons rig;
        rig.app.toggles.setComputerKeysPlayNotes(computer);
        rig.addPlace(1, patternWithNumber(0));
        rig.clickSlot(start);
        auto& strip = find<juce::Component>(rig.page, "Song");
        const auto before = rig.app.editor.song();
        auto expected = before;
        if (!box) {
            rig.clickAt(strip, {42.0f, 22.0f});
            REQUIRE(rig.workspace.selectedSlot() == OrderSlot{0, 0});
        } else {
            rig.window.changeKeys(juce::ModifierKeys::shiftModifier);
            rig.window.pressAt(strip, {42.5f, 23.5f}, rig.time += 1000);
            rig.window.dragTo(strip, {42.5f, 46.5f}, rig.time += 100);
            rig.window.releaseAt(strip, {42.5f, 46.5f}, rig.time += 100);
            rig.window.changeKeys(0);
            deliverMessages();
            REQUIRE(find(rig.page, "Delete").getButtonText() == "DELETE BOX");
            expected.order.front().at(1).reset();
        }
        expected.order.front().at(0).reset();
        rig.clickButton("Switch grid focus");
        rig.clickButton("Switch grid focus");
        REQUIRE(find<juce::Component>(rig.page, "Edit target").getDescription() == "Patterns");
        rig.window.releaseAt(rig.grid, rig.centreOf({4, 9}), rig.time += 1000);
        rig.type(juce::KeyPress::deleteKey);
        CHECK_FALSE(rig.workspace.shownColumn().at(0));
        CHECK(rig.app.editor.song().patterns.front().at(start) == Slot{noteWith(60)});
        CHECK(rig.app.editor.song() == expected);
        CHECK(rig.workspace.selection() == SlotRect::single(start));
        rig.type(juce::KeyPress{'z', juce::ModifierKeys::commandModifier, 0});
        CHECK(rig.app.editor.song() == before);
    }
}

TEST_CASE("Pattern Select extends with the pad and arrow keys, confirms and cancels without moving the notes")
{
    for (const int width : {960, 1280}) {
        CAPTURE(width);
        PageWithButtons rig;
        rig.page.setSize(width, width * 5 / 8);
        rig.window.setSize(width, width * 5 / 8);
        rig.openTwoColumns();
        rig.workspace.select({1, 4, 2, 3});
        rig.clickAt(find<juce::Component>(rig.page, "Song"), {42, 22});
        REQUIRE(rig.workspace.selectedSlot() == OrderSlot{0, 0});
        const auto notes = rig.workspace.selection();
        const auto before = rig.app.editor.snapshot();
        const auto& target = find<juce::Component>(rig.page, "Edit target");
        rig.clickButton(selectTitle);
        auto& frame = showingPatternFrame(rig);
        const auto edge = [&] {
            REQUIRE(frame.isShowing());
            const auto image = frame.createComponentSnapshot(frame.getLocalBounds());
            return image.getPixelAt(image.getWidth() / 2, 1);
        };
        const auto check = [&](songs::PatternBlock box, juce::Colour colour) {
            CHECK(target.getDescription() == "Patterns");
            CHECK(rig.workspace.selection() == notes);
            CHECK(rig.workspace.selectedSlot() == OrderSlot{0, 0});
            CHECK(rig.app.editor.snapshot() == before);
            CHECK(edge() == colour);
            CHECK(frame.block() == box);
        };
        check({{0, 0}, 0, 0}, juce::Colours::white);
        rig.clickButton("Step forward");
        rig.type(juce::KeyPress::downKey);
        rig.type(juce::KeyPress::rightKey);
        const songs::PatternBlock confirmed{{0, 1}, 0, 1};
        check(confirmed, juce::Colours::white);
        rig.type(juce::KeyPress::deleteKey);
        check(confirmed, juce::Colours::white);
        rig.clickButton(selectTitle);
        check(confirmed, look::colour::active);
        CHECK_FALSE(rig.workspace.isHalfDone());

        rig.pressWithReturn(selectTitle);
        rig.clickButton("Step down");
        rig.clickButton("Step down");
        rig.type(juce::KeyPress::upKey);
        check({{0, 0}, 0, 1}, juce::Colours::white);
        rig.type(juce::KeyPress::escapeKey);
        check(confirmed, look::colour::active);
        CHECK_FALSE(rig.workspace.isHalfDone());
        rig.touchButton("Switch grid focus");
        CHECK(edge() == look::colour::outline);
        CHECK(rig.workspace.selection() == notes);

        rig.touchButton("Switch grid focus");
        rig.clickButton("Step forward");
        rig.clickButton("Step down");
        REQUIRE(rig.workspace.selectedSlot() == OrderSlot{1, 1});
        rig.pressWithReturn(selectTitle);
        rig.type(juce::KeyPress::leftKey);
        rig.type(juce::KeyPress::upKey);
        CHECK(edge() == juce::Colours::white);
        CHECK(frame.block() == confirmed);
        rig.type(juce::KeyPress::returnKey);
        CHECK(edge() == look::colour::active);
        CHECK(frame.block() == confirmed);
        CHECK(rig.app.editor.snapshot() == before);
    }
}

TEST_CASE("Pattern Select left-drag on the page excludes the starting cell past 50%")
{
    PageWithButtons rig;
    rig.openTwoColumns();
    auto& strip = find<juce::Component>(rig.page, "Song");
    const auto spot = [](OrderSlot slot, float across, float down) {
        constexpr float rowNamesWidth = 23.0f;
        return juce::Point<float>{
            rowNamesWidth + (static_cast<float>(slot.place) + across) * static_cast<float>(songs::SlotBox::width),
            static_cast<float>(songs::NumberBox::height) +
                (static_cast<float>(slot.row) + down) * static_cast<float>(songs::SlotBox::height)};
    };
    rig.clickAt(strip, spot({0, 0}, 0.5f, 0.5f));
    REQUIRE(rig.workspace.selectedSlot() == OrderSlot{0, 0});
    const auto before = rig.app.editor.snapshot();
    rig.clickButton(selectTitle);
    REQUIRE(rig.workspace.openPatternSelection());
    auto& frame = showingPatternFrame(rig);
    rig.window.pressAt(strip, spot({0, 0}, 0.8f, 0.5f), rig.time += 1000);
    rig.window.dragTo(strip, spot({1, 0}, 0.8f, 0.5f), rig.time += 50);
    deliverMessages();
    CHECK(frame.isShowing());
    CHECK(frame.look() == songs::BlockFrame::Look::drawn);
    CHECK(frame.block() == songs::PatternBlock{{1, 1}, 0, 0});
    rig.window.releaseAt(strip, spot({1, 0}, 0.8f, 0.5f), rig.time += 50);
    deliverMessages();
    CHECK(frame.isShowing());
    CHECK(frame.look() == songs::BlockFrame::Look::done);
    CHECK(frame.block() == songs::PatternBlock{{1, 1}, 0, 0});
    CHECK_FALSE(rig.workspace.openPatternSelection());
    CHECK(rig.app.editor.snapshot() == before);
}

TEST_CASE("Write follows the automation cursor after deselection and playback stop")
{
    for (const int width : {960, 1280}) {
        CAPTURE(width);
        PageWithButtons rig;
        rig.page.setSize(width, width * 5 / 8);
        rig.window.setSize(width, width * 5 / 8);
        auto& w = rig.workspace;
        const auto notes = w.shownSlots();
        rig.clickButton("Automation");
        rig.clickButton("FX Shelf");
        auto& write = find(rig.page, "Write automation controls");
        REQUIRE(write.isShowing());
        REQUIRE(write.getToggleState());
        rig.clickButton("FX 1 Delay Ping-pong");
        const auto old = w.shownAutomation().at(start);
        REQUIRE(old.changes.contains("effect.1.delay.ping_pong"));
        constexpr SlotPosition next{1, 6};
        rig.clickSlot(next);
        REQUIRE(w.cursor() == next);
        REQUIRE(w.isArmed());
        w.togglePlay();
        rig.run(1000);
        w.togglePlay();
        deliverMessages();
        REQUIRE(w.isArmed());
        rig.clickButton("FX 1 Delay Ping-pong");
        CHECK(w.shownAutomation().at(start) == old);
        CHECK(w.shownAutomation().at(next).changes.contains("effect.1.delay.ping_pong"));
        CHECK(w.shownSlots() == notes);
        rig.clickButton("Write automation controls");
        CHECK_FALSE(write.getToggleState());
        CHECK(find(rig.page, "FX 1 Delay Ping-pong").isShowing());
        rig.clickSlot({1, 7});
        const auto before = w.shownAutomation();
        rig.clickButton("FX 1 Delay Ping-pong");
        CHECK(w.shownAutomation() == before);
        w.togglePlay();
        rig.run(1000);
        w.togglePlay();
        rig.clickButton("Automation");
        CHECK(&find(rig.page, "Write notes") == &write);
        CHECK_FALSE(write.getToggleState());
        rig.clickButton("Automation");
        CHECK_FALSE(write.getToggleState());
        rig.clickButton("Write automation controls");
        CHECK(write.getToggleState());
    }
}

TEST_CASE("Write routes only the visible grid during playback")
{
    for (const bool follow : {false, true}) {
        CAPTURE(follow);
        PageWithButtons rig;
        auto& w = rig.workspace;
        const auto level = *ControlName::from("track.3.volume");
        w.togglePlay();
        rig.run(1000);
        rig.clickButton("Automation");
        w.setRecordOn(follow);
        REQUIRE_FALSE(w.isRecording());
        const auto notes = w.shownSlots();
        const auto key = w.pressKey(Pitch{72});
        REQUIRE(key != Press::none);
        CHECK(rig.run(1000) > 0.0f);
        w.letGo(key);
        REQUIRE(w.moveControl(level, 40.0));
        rig.runSteps(1);
        REQUIRE(w.moveControl(level, 60.0));
        const auto events = w.shownAutomation();
        CHECK(events.size() == (follow ? 2 : 1));
        CHECK(events.at({start.track, follow ? 1 : start.step}).changes.at(level.text()) == ControlValue{60.0});
        CHECK(w.shownSlots() == notes);
        rig.clickButton("Write automation controls");
        CHECK_FALSE(w.isWriting());
        CHECK(w.isRecordOn() == follow);
        REQUIRE(w.moveControl(level, 70.0));
        rig.clickButton("Automation");
        CHECK_FALSE(find(rig.page, "Write notes").getToggleState());
        w.letGo(w.pressKey(Pitch{67}));
        CHECK(w.shownSlots() == notes);
        rig.clickButton("Write notes");
        REQUIRE(w.moveControl(level, 80.0));
        w.letGo(w.pressKey(Pitch{65}));
        rig.runSteps(2);
        CHECK(w.shownSlots() != notes);
        CHECK(w.shownAutomation() == events);
        rig.clickButton("Automation");
        CHECK(find(rig.page, "Write automation controls").getToggleState());
        w.togglePlay();
    }
}

TEST_CASE("Follow records a continuous pedal drag")
{
    bool follow = true;
    SUBCASE("Follow on before Automation") {}
    SUBCASE("Follow off") { follow = false; }
    for (int width : {960, 1280}) {
        CAPTURE(width);
        PageWithButtons rig;
        rig.page.setSize(width, width * 5 / 8);
        rig.window.setSize(width, width * 5 / 8);
        auto& w = rig.workspace;
        if (follow)
            rig.clickButton("Follow");
        rig.clickButton("Automation");
        CHECK(find(rig.page, "Follow").getToggleState() == follow);
        CHECK(w.isRecordOn() == follow);
        const std::string repeats = "effect.1.delay.repeats";
        const SlotPosition later = start;
        const AutomationNote existing{.changes = {{repeats, 12.0}, {"track.2.volume", 80.0}}};
        REQUIRE(w.change(setAutomationNote(0, later, existing)));
        const Song before = rig.app.editor.song();
        rig.clickButton("FX Shelf");
        w.setArmed(true);
        rig.clickButton("Play");
        rig.run(1000);
        deliverMessages();
        REQUIRE(w.isArmed());
        REQUIRE(w.isRecordOn() == follow);
        auto& box = find<juce::Slider>(rig.page, "FX 1 Delay Repeats");
        const auto centre = box.getLocalBounds().toFloat().getCentre();
        REQUIRE(box.isShowing());
        rig.window.pressAt(box, centre, rig.time += 1000);
        const auto drag = [&](int step, float distance) {
            REQUIRE(w.playhead().step == step);
            CHECK(w.cursor().step == (follow ? step : start.step));
            rig.window.dragTo(box, centre.translated(0, -distance), rig.time += 20);
            deliverMessages();
            const double value = box.getValue();
            rig.runSteps(1);
            deliverMessages();
            return value;
        };
        const double first = drag(0, 8);
        const double second = drag(1, 16);
        const double limit = drag(2, 60);
        REQUIRE(first < second);
        REQUIRE(second < limit);
        CHECK(drag(3, 70) == limit);
        CHECK(drag(4, 80) == limit);
        rig.window.releaseAt(box, centre.translated(0, -80), rig.time += 20);
        deliverMessages();
        w.togglePlay();
        const auto notes = w.shownAutomation();
        REQUIRE(notes.size() == (follow ? 4 : 1));
        CHECK(notes.at(later).changes == ControlChanges{{repeats, limit}, {"track.2.volume", 80.0}});
        if (follow) {
            CHECK(notes.at({start.track, 0}).changes == ControlChanges{{repeats, first}});
            CHECK(notes.at({start.track, 1}).changes == ControlChanges{{repeats, second}});
            CHECK(notes.at({start.track, 2}).changes == ControlChanges{{repeats, limit}});
            const auto index = automated::numberOf(*ControlName::from(repeats)).value();
            w.togglePlay();
            rig.run(1);
            for (double expected : {first, second, limit, limit, limit}) {
                CHECK(rig.app.engine.heardValues().at(index).value() == doctest::Approx(expected).epsilon(0.01));
                rig.runSteps(1);
            }
            w.togglePlay();
        }
        w.undo();
        CHECK(rig.app.editor.song() == before);
        rig.clickButton("Automation");
        CHECK(w.side() == PatternSide::notes);
        CHECK(find(rig.page, "Follow").getToggleState() == follow);
    }
}

TEST_CASE("Follow moves both cursors immediately through a loop with or without Write")
{
    for (int width : {960, 1280}) {
        for (bool write : {false, true}) {
            CAPTURE(width);
            CAPTURE(write);
            PageWithButtons rig;
            rig.page.setSize(width, width * 5 / 8);
            rig.window.setSize(width, width * 5 / 8);
            auto& w = rig.workspace;
            w.setWriting(write);
            const auto before = rig.app.editor.snapshot();
            rig.clickButton("Loop");
            REQUIRE(w.isLooping());
            rig.clickButton("Play");
            rig.run(1000);
            rig.runSteps(2);
            CHECK(w.cursor() == start);
            rig.clickButton("Follow");
            CHECK(w.cursor().step == 2);
            rig.clickButton("Automation");
            w.setArmed(write);
            rig.runSteps(1);
            CHECK(w.cursor().step == 3);
            rig.clickButton("Follow");
            rig.runSteps(2);
            CHECK(w.cursor().step == 3);
            rig.clickButton("Follow");
            CHECK(w.cursor().step == 5);
            rig.runSteps(stepCount - 6);
            CHECK(w.cursor().step == stepCount - 1);
            rig.runSteps(1);
            CHECK(w.cursor().step == 0);
            CHECK(w.isArmed() == write);
            rig.clickButton("Automation");
            rig.runSteps(1);
            CHECK(w.cursor().step == 1);
            CHECK(w.isWriting() == write);
            CHECK(rig.app.editor.snapshot() == before);
        }
    }
}

TEST_CASE("the first Note Grid click ends Pattern Select and selects the clicked slot")
{
    PageWithButtons rig;
    rig.clickAt(find<juce::Component>(rig.page, "Song"), {42, 22});
    rig.clickButton(selectTitle);
    REQUIRE(rig.workspace.openPatternSelection());
    rig.clickSlot({4, 9});
    CHECK_FALSE(rig.workspace.isHalfDone());
    CHECK(rig.workspace.selection() == SlotRect::single({4, 9}));
}

TEST_CASE("a screen reader can press Transpose only while the button is in reach")
{
    PageWithButtons rig;
    auto& up = find(rig.page, "Transpose up a semitone");
    REQUIRE(up.isAccessible());
    REQUIRE(up.isEnabled());
    SUBCASE("Mixer") { rig.clickButton("Mixer"); }
    SUBCASE("Instrument Edit") { rig.clickButton("Instrument Edit"); }
    SUBCASE("Song") { rig.type(juce::KeyPress::escapeKey); }
    REQUIRE(rig.isPanelOpen());
    const auto centre = rig.page.getLocalPoint(&up, up.getLocalBounds().getCentre());
    const bool covered = rig.page.getComponentAt(centre) != &up;
    CAPTURE(covered);
    if (up.isAccessible() && up.isEnabled()) {
        juce::Component& button = up;
        REQUIRE(button.createAccessibilityHandler()->getActions().invoke(juce::AccessibilityActionType::press));
        deliverMessages();
    }
    CHECK((rig.app.editor.song() == rig.song) == covered);
    rig.type(juce::KeyPress::escapeKey);
    CHECK(up.isAccessible());
    CHECK(up.isEnabled());
}
