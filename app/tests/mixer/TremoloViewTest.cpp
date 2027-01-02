// The large view of Milkshake (Tremolo): 16-step bar editor, painting, right-click, double-click, Length, Quick fills,
// Steps toggle with automation, live playhead, less-movement suppression, Undo/Redo, A/B copy, presets, and keyboard.

#include "../HiddenWindow.h"
#include "InMadeUpTime.h"
#include "MixerRig.h"
#include "core/edit/AutomationCommands.h"
#include "mixer/EffectPresets.h"
#include "mixer/TremoloPicture.h"
#include "mixer/pedals/DinerTremolo.h"
#include "tests/support/Songs.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {
struct TremoloRig : MixerRig {
    explicit TremoloRig(const Tremolo& initial = {})
    {
        set(4, initial);
    }

    void set(int place, const Effect& effect)
    {
        REQUIRE(app.workspace.change(setEffect(place - 1, effect)));
        deliverChanges();
    }
    Tremolo tremolo(int place = 4) const
    {
        return std::get<Tremolo>(app.editor.song().effects[static_cast<size_t>(place - 1)]);
    }
    juce::Button& button(const juce::String& name) { return find(*panel, name); }
    void press(const juce::String& name)
    {
        button(name).onClick();
        deliverChanges();
    }
    void pressInEditor(const juce::String& name)
    {
        find<juce::Button>(editor(), name).onClick();
        deliverChanges();
    }
    void open(int place = 4) { press("Edit FX " + juce::String(place)); }
    void undo()
    {
        app.workspace.undo();
        deliverChanges();
    }
    void redo()
    {
        app.workspace.redo();
        deliverChanges();
    }

    mixer::TremoloPicture* picture()
    {
        for (auto* child : board().getChildren())
            if (auto* found = dynamic_cast<mixer::TremoloPicture*>(child))
                return found;
        return nullptr;
    }
    mixer::TremoloPicture& editor()
    {
        REQUIRE(picture() != nullptr);
        return *picture();
    }
    juce::Point<float> pointInStep(int step, float levelShare)
    {
        const auto slot = editor().barSlot(step);
        const float y = static_cast<float>(slot.getBottom() - 3) -
                        levelShare * static_cast<float>(slot.getHeight() - 6);
        return {static_cast<float>(slot.getCentreX()), y};
    }
};

struct PlayingTremoloRig : InMadeUpTime<TremoloRig> {
    explicit PlayingTremoloRig(const Tremolo& tremolo, bool lessMovement = false)
    {
        panel->showsLessMovement = [lessMovement] { return lessMovement; };
        Song song = songWithFourPatterns();
        song.tempo = Tempo{60};
        song.effects[3] = tremolo;
        song.tracks[0].sends[3] = Volume{100};
        play(song);
        open();
    }

    mixer::EffectCard& card() { return find<mixer::EffectCard>(*panel, "FX 4"); }
};

bool areImagesSame(const juce::Image& one, const juce::Image& other)
{
    if (one.getBounds() != other.getBounds())
        return false;
    for (int y = 0; y < one.getHeight(); ++y)
        for (int x = 0; x < one.getWidth(); ++x)
            if (one.getPixelAt(x, y) != other.getPixelAt(x, y))
                return false;
    return true;
}
} // namespace

TEST_CASE("the neon screen of Milkshake opens and closes its 16-step large view, as do Close, All FX, and Escape")
{
    TremoloRig rig;
    auto& screen = rig.button("Edit FX 4");
    CHECK(screen.getWantsKeyboardFocus());
    CHECK(screen.isAccessible());
    CHECK(rig.picture() == nullptr);
    CHECK_FALSE(screen.getToggleState());

    rig.open();
    REQUIRE(rig.picture() != nullptr);
    CHECK(rig.editor().getWidth() == rig.board().getWidth());
    CHECK(screen.getToggleState());

    SUBCASE("the neon screen") { rig.open(); }
    SUBCASE("the header Close button") { rig.pressInEditor("Close Milkshake editor"); }
    SUBCASE("All FX") { find<juce::TextButton>(rig.board(), "Back to all effects").onClick(); }
    SUBCASE("Escape") { CHECK(rig.panel->goBack()); }
    SUBCASE("the effect is removed") { rig.set(4, NoEffect{}); }
    SUBCASE("another effect replaces it") { rig.set(4, Delay{}); }
    rig.deliverChanges();
    CHECK(rig.picture() == nullptr);
    CHECK_FALSE(screen.getToggleState());
}

TEST_CASE("painting bars by click and drag edits step levels in one Undo step, and Escape cancels an active drag")
{
    TremoloRig rig;
    rig.open();
    HiddenWindow window{rig.board()};
    const Tremolo before = rig.tremolo();

    // Drag across steps 0..4 from 100% down to 0%.
    const auto start = rig.pointInStep(0, 1.0f);
    const auto end = rig.pointInStep(4, 0.0f);
    window.pressAt(rig.editor(), start, 1000);
    window.dragTo(rig.editor(), end, 1010);
    window.releaseAt(rig.editor(), end, 1020);
    rig.deliverChanges();

    const Tremolo painted = rig.tremolo();
    CHECK(painted.stepLevels[0] == TremoloStepLevel{100});
    CHECK(painted.stepLevels[2].value() == doctest::Approx(50).epsilon(4));
    CHECK(painted.stepLevels[4] == TremoloStepLevel{0});
    CHECK(painted.stepLevels[5] == before.stepLevels[5]);

    // Entire multi-bar drag undoes and redoes as a single step.
    rig.undo();
    CHECK(rig.tremolo() == before);
    rig.redo();
    CHECK(rig.tremolo() == painted);

    // Pressing Escape during a drag reverts cleanly without leaving an undo step.
    const auto undoBefore = rig.app.editor.undoStepNumber();
    const auto p0 = rig.pointInStep(10, 0.2f);
    const auto p1 = rig.pointInStep(13, 0.9f);
    window.pressAt(rig.editor(), p0, 2000);
    window.dragTo(rig.editor(), p1, 2010);
    REQUIRE(rig.tremolo() != painted);
    CHECK(window.getPeer()->handleKeyPress(juce::KeyPress{juce::KeyPress::escapeKey}));
    rig.deliverChanges();
    CHECK(rig.tremolo() == painted);
    window.releaseAt(rig.editor(), p1, 2020);
    CHECK(rig.tremolo() == painted);
    CHECK(rig.app.editor.undoStepNumber() == undoBefore);
    CHECK(rig.picture() != nullptr); // Escape cancelled drag, did not close editor.
}

TEST_CASE("right-click sets a step to 0%, double-click sets it to 100%, and no-op clicks add no undo step")
{
    TremoloRig rig;
    rig.open();
    HiddenWindow window{rig.board()};
    REQUIRE(rig.tremolo().stepLevels[0] == TremoloStepLevel{100});
    REQUIRE(rig.tremolo().stepLevels[1] == TremoloStepLevel{0});

    // Right-click step 0 (currently 100%) -> 0%.
    const auto sendMouse = [&](juce::Point<float> pos, int mods, int clicks, bool isDouble) {
        const juce::MouseEvent event{juce::Desktop::getInstance().getMainMouseSource(), pos,
                                     juce::ModifierKeys{mods}, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                     &rig.editor(), &rig.editor(), juce::Time::getCurrentTime(), pos,
                                     juce::Time::getCurrentTime(), clicks, false};
        if (isDouble)
            rig.editor().mouseDoubleClick(event);
        else {
            rig.editor().mouseDown(event);
            rig.editor().mouseUp(event);
        }
    };
    const auto pos0 = rig.pointInStep(0, 0.5f);
    sendMouse(pos0, juce::ModifierKeys::rightButtonModifier, 1, false);
    rig.deliverChanges();
    CHECK(rig.tremolo().stepLevels[0] == TremoloStepLevel{0});

    // Right-clicking an already-0% step adds no undo step.
    const auto stepCountAfterZero = rig.app.editor.undoStepNumber();
    sendMouse(pos0, juce::ModifierKeys::rightButtonModifier, 1, false);
    CHECK(rig.app.editor.undoStepNumber() == stepCountAfterZero);

    // Double-click step 1 (currently 0%) -> 100%.
    const auto pos1 = rig.pointInStep(1, 0.4f);
    sendMouse(pos1, juce::ModifierKeys::leftButtonModifier, 2, true);
    rig.deliverChanges();
    CHECK(rig.tremolo().stepLevels[1] == TremoloStepLevel{100});

    rig.undo();
    CHECK(rig.tremolo().stepLevels[1] == TremoloStepLevel{0});
    rig.undo();
    CHECK(rig.tremolo().stepLevels[0] == TremoloStepLevel{100});
}

TEST_CASE("Length selector switches 4/8/12/16 while preserving all 16 step levels, and undoes cleanly")
{
    Tremolo initial{};
    initial.stepLevels[15] = TremoloStepLevel{83};
    TremoloRig rig{initial};
    rig.open();

    for (const auto& [label, expected] : {std::pair{"4", TremoloPatternLength::of4},
                                          {"8", TremoloPatternLength::of8},
                                          {"12", TremoloPatternLength::of12},
                                          {"16", TremoloPatternLength::of16}}) {
        CAPTURE(label);
        rig.pressInEditor("Pattern length " + juce::String{label} + " steps");
        CHECK(rig.tremolo().patternLength == expected);
        CHECK(rig.tremolo().stepLevels[15] == TremoloStepLevel{83});
        CHECK(find<juce::Button>(rig.editor(), "Pattern length " + juce::String{label} + " steps").getToggleState());
    }

    rig.undo();
    CHECK(rig.tremolo().patternLength == TremoloPatternLength::of12);
    rig.undo();
    CHECK(rig.tremolo().patternLength == TremoloPatternLength::of8);
    rig.redo();
    CHECK(rig.tremolo().patternLength == TremoloPatternLength::of12);
}

TEST_CASE("Quick fills apply All 100%, Alternating, and Clear with Undo and Redo")
{
    TremoloRig rig;
    rig.open();
    const Tremolo before = rig.tremolo();

    rig.pressInEditor("Fill all steps to 100%");
    CHECK(rig.tremolo().stepLevels == mixer::TremoloPicture::allFullLevels());

    rig.pressInEditor("Alternating step pattern");
    CHECK(rig.tremolo().stepLevels == mixer::TremoloPicture::alternatingLevels());
    CHECK(rig.tremolo().stepLevels[0] == TremoloStepLevel{100});
    CHECK(rig.tremolo().stepLevels[1] == TremoloStepLevel{0});
    CHECK(rig.tremolo().stepLevels[14] == TremoloStepLevel{100});
    CHECK(rig.tremolo().stepLevels[15] == TremoloStepLevel{0});

    rig.pressInEditor("Clear all steps");
    CHECK(rig.tremolo().stepLevels == mixer::TremoloPicture::clearedLevels());

    rig.undo();
    CHECK(rig.tremolo().stepLevels == mixer::TremoloPicture::alternatingLevels());
    rig.undo();
    CHECK(rig.tremolo().stepLevels == mixer::TremoloPicture::allFullLevels());
    rig.undo();
    CHECK(rig.tremolo() == before);
    rig.redo();
    CHECK(rig.tremolo().stepLevels == mixer::TremoloPicture::allFullLevels());
}

TEST_CASE("Steps toggle syncs between pedal and large view, supports automation arming, and bars refuse while armed")
{
    TremoloRig rig;
    rig.open();
    auto& pedalSteps = rig.button("FX 4 Tremolo Steps");
    auto& viewSteps = find<mixer::RackButton>(rig.editor(), "Steps");

    CHECK_FALSE(pedalSteps.getToggleState());
    CHECK_FALSE(viewSteps.getToggleState());
    CHECK(viewSteps.getButtonText() == "Steps: Off");

    viewSteps.onClick();
    rig.deliverChanges();
    CHECK(rig.tremolo().useSteps);
    CHECK(pedalSteps.getToggleState());
    CHECK(viewSteps.getToggleState());
    CHECK(viewSteps.getButtonText() == "Steps: On");

    // Arm an automation note: toggling Steps writes into the note, while Length / Quick fills refuse safely.
    constexpr SlotPosition slot{5, 0};
    rig.app.workspace.showSide(PatternSide::automation);
    rig.app.workspace.putAutomationNote(slot);
    rig.app.workspace.setArmed(true);
    rig.deliverChanges();

    viewSteps.onClick();
    rig.deliverChanges();
    const auto changes = rig.app.workspace.shownAutomation().at(slot).changes;
    CHECK(changes == ControlChanges{{"effect.4.tremolo.steps", std::string{"off"}}});
    CHECK(viewSteps.isInNote());
    CHECK(rig.tremolo().useSteps); // Song value stayed On.

    const Tremolo songBefore = rig.tremolo();
    rig.pressInEditor("Pattern length 8 steps");
    rig.pressInEditor("Clear all steps");
    CHECK(rig.tremolo() == songBefore);

    // Right-clicking Steps removes it from the automation note.
    CHECK(viewSteps.rightClick.action());
    rig.deliverChanges();
    CHECK(rig.app.workspace.shownAutomation().at(slot).changes.empty());
    CHECK_FALSE(viewSteps.isInNote());
}

TEST_CASE("live playhead moves across steps on pedal and large view, clears on Stop, and respects less-movement mode")
{
    Tremolo stepped{};
    stepped.useSteps = true;
    stepped.steps = TremoloSteps{1};
    stepped.patternLength = TremoloPatternLength::of8;

    SUBCASE("moves during playback and clears on Stop")
    {
        PlayingTremoloRig rig{stepped, false};
        rig.hear(100);
        const auto first = rig.editor().playheadStep();
        REQUIRE(first.has_value());
        CHECK(*first >= 0);
        CHECK(*first < 8);
        const auto viewAtFirst = rig.editor().createComponentSnapshot(rig.editor().getLocalBounds());
        const auto pedalAtFirst = rig.card().createComponentSnapshot(mixer::dinerTremolo()->screen);

        rig.hear(500);
        const auto later = rig.editor().playheadStep();
        REQUIRE(later.has_value());
        CHECK(*later != *first);
        CHECK_FALSE(areImagesSame(rig.editor().createComponentSnapshot(rig.editor().getLocalBounds()), viewAtFirst));
        CHECK_FALSE(areImagesSame(rig.card().createComponentSnapshot(mixer::dinerTremolo()->screen), pedalAtFirst));

        // Stop clears playhead immediately.
        rig.app.workspace.togglePlay();
        rig.hear(100);
        CHECK_FALSE(rig.editor().playheadStep().has_value());
    }

    SUBCASE("suppressed completely when less-movement mode is enabled")
    {
        PlayingTremoloRig rig{stepped, true};
        const auto viewBefore = rig.editor().createComponentSnapshot(rig.editor().getLocalBounds());
        const auto pedalBefore = rig.card().createComponentSnapshot(mixer::dinerTremolo()->screen);
        for (int tick = 0; tick < 6; ++tick) {
            rig.hear(200);
            CHECK_FALSE(rig.editor().playheadStep().has_value());
        }
        CHECK(areImagesSame(rig.editor().createComponentSnapshot(rig.editor().getLocalBounds()), viewBefore));
        CHECK(areImagesSame(rig.card().createComponentSnapshot(mixer::dinerTremolo()->screen), pedalBefore));
    }
}

TEST_CASE("keyboard navigation edits focused step levels and header controls expose clear tooltips")
{
    TremoloRig rig;
    rig.open();
    HiddenWindow window{rig.board()};
    rig.editor().grabKeyboardFocus();
    REQUIRE(rig.editor().hasKeyboardFocus(false));
    CHECK(rig.editor().focusedStep() == 0);

    // Move to step 1 (currently 0%), nudge up by 5% then Shift+Up by 1%, Home -> 100%, Delete -> 0%.
    CHECK(rig.editor().keyPressed(juce::KeyPress{juce::KeyPress::rightKey}));
    CHECK(rig.editor().focusedStep() == 1);
    CHECK(rig.editor().keyPressed(juce::KeyPress{juce::KeyPress::upKey}));
    rig.deliverChanges();
    CHECK(rig.tremolo().stepLevels[1] == TremoloStepLevel{5});

    CHECK(rig.editor().keyPressed(juce::KeyPress{juce::KeyPress::upKey, juce::ModifierKeys::shiftModifier, 0}));
    rig.deliverChanges();
    CHECK(rig.tremolo().stepLevels[1] == TremoloStepLevel{6});

    CHECK(rig.editor().keyPressed(juce::KeyPress{juce::KeyPress::homeKey}));
    rig.deliverChanges();
    CHECK(rig.tremolo().stepLevels[1] == TremoloStepLevel{100});

    CHECK(rig.editor().keyPressed(juce::KeyPress{juce::KeyPress::deleteKey}));
    rig.deliverChanges();
    CHECK(rig.tremolo().stepLevels[1] == TremoloStepLevel{0});

    // Header buttons do not grab keyboard focus on click and carry descriptive tooltips.
    for (const juce::String& title : {"Steps", "Pattern length 4 steps", "Pattern length 8 steps",
                                      "Pattern length 12 steps", "Pattern length 16 steps",
                                      "Fill all steps to 100%", "Alternating step pattern", "Clear all steps",
                                      "Close Milkshake editor"}) {
        auto& control = find<juce::Button>(rig.editor(), title);
        CAPTURE(title.toStdString());
        CHECK_FALSE(control.getMouseClickGrabsKeyboardFocus());
        CHECK(control.getTooltip().isNotEmpty());
    }

    // Sliders adapt tooltips when Steps is switched on.
    CHECK(shownOf(rig, 4, "Speed", "Tremolo").getTooltip().contains("one wave to the next"));
    rig.pressInEditor("Steps");
    CHECK(shownOf(rig, 4, "Speed", "Tremolo").getTooltip().contains("length of one step"));
}

TEST_CASE("Tremolo step presets and A/B song swap keep step patterns intact in the large view")
{
    TremoloRig rig;
    rig.open();

    // Built-in step presets exist and load cleanly.
    const auto& presets = mixer::defaultPresetsFor(Tremolo{});
    const auto gatePreset = std::ranges::find_if(
        presets, [](const mixer::EffectPreset& each) { return each.name == "Trance gate"; });
    REQUIRE(gatePreset != presets.end());
    const auto& gateTremolo = std::get<Tremolo>(gatePreset->settings);
    CHECK(gateTremolo.useSteps);
    rig.set(4, gateTremolo);
    CHECK(find<juce::Button>(rig.editor(), "Steps").getToggleState());

    // Edit Song A, copy to Song B, edit Song B, swap back -> Song A keeps its custom pattern.
    rig.pressInEditor("Pattern length 12 steps");
    rig.pressInEditor("Alternating step pattern");
    const Tremolo songATremolo = rig.tremolo();

    SongAside songB;
    Song copyB = rig.app.editor.song();
    copyB.identity = Identity{};
    REQUIRE(rig.app.workspace.openAside(songB, copyB).ok());
    rig.app.workspace.swapSong(songB);
    rig.deliverChanges();
    CHECK(rig.tremolo() == songATremolo);
    CHECK(rig.picture() == nullptr); // Switching to another song closes the previous song's large view.

    rig.open();
    rig.pressInEditor("Pattern length 4 steps");
    rig.pressInEditor("Clear all steps");
    CHECK(rig.tremolo().patternLength == TremoloPatternLength::of4);

    rig.app.workspace.swapSong(songB);
    rig.deliverChanges();
    CHECK(rig.tremolo() == songATremolo);
}

TEST_CASE("Milkshake undoes a double-click on a bar in one step")
{
    TremoloRig rig;
    rig.open();
    HiddenWindow window{rig.board()};
    const auto pos = rig.pointInStep(1, 0.4f);
    const auto before = rig.tremolo();
    window.clickAt(rig.editor(), pos, 1000);
    rig.deliverChanges();
    window.clickAt(rig.editor(), pos, 1050);
    rig.deliverChanges();
    REQUIRE(rig.tremolo().stepLevels[1] == TremoloStepLevel{100});
    rig.undo();
    CHECK(rig.tremolo() == before);
}

TEST_CASE("Milkshake undoes rapid nudges of one bar together")
{
    TremoloRig rig;
    rig.open();
    const auto before = rig.tremolo();
    HiddenWindow window{rig.board()};
    SUBCASE("arrow") {
        for (int i = 0; i < 2; ++i) {
            REQUIRE(rig.editor().keyPressed(juce::KeyPress{juce::KeyPress::downKey}));
            rig.deliverChanges();
        }
    }
    SUBCASE("wheel") {
        juce::MouseWheelDetails wheel{};
        wheel.deltaY = -1.0f;
        for (int i = 0; i < 2; ++i) {
            window.turnWheelAt(rig.editor(), rig.pointInStep(0, 0.5f), wheel, 1000 + i * 50);
            rig.deliverChanges();
        }
    }
    REQUIRE(rig.tremolo().stepLevels[0] == TremoloStepLevel{90});
    rig.undo();
    CHECK(rig.tremolo() == before);
}
