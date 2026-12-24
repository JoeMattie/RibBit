#include "HiddenWindow.h"
#include "SynthRig.h"

using namespace iconsequence;
using test::Pointer;
using test::SynthRig;

namespace {
const juce::KeyPress up{juce::KeyPress::upKey};
const juce::KeyPress down{juce::KeyPress::downKey};
const juce::KeyPress returnKey{juce::KeyPress::returnKey};

int undoStepsIn(Editor& editor)
{
    int steps = 0;
    while (editor.undo())
        ++steps;
    for (int step = 0; step < steps; ++step)
        editor.redo();
    return steps;
}

// The settings that differ between two sounds.
std::vector<std::string> changedSettings(const Instrument& before, const Instrument& after)
{
    std::vector<std::string> changed;
    for (const auto& [id, value] : after.controls)
        if (const auto old = before.controls.find(id); old == before.controls.end() || old->second != value)
            changed.push_back(id);
    return changed;
}

// Changes a control the way a person would: a tap on another button, or a drag to where there is room.
void changeByHand(SynthRig& rig, const ControlInfo& info)
{
    const auto value = rig.instrument.value(info);
    if (auto* choices = rig.choices(info.id)) {
        const auto other = static_cast<size_t>(value == 0 ? 1 : 0);
        const auto name =
            juce::String::fromUTF8(info.choices[other].name.data(), static_cast<int>(info.choices[other].name.size()));
        for (auto* child : choices->getChildren())
            if (auto* button = dynamic_cast<juce::Button*>(child); button->getButtonText() == name)
                button->onClick();
        return;
    }
    auto* tile = rig.tile(info.id);
    REQUIRE(tile != nullptr);
    Pointer pointer{*tile};
    pointer.press();
    pointer.moveBy(0, value == info.highest ? 60.0f : -60.0f);
    pointer.release();
}
} // namespace

TEST_CASE("every control in the real table is on the page and changes its own setting only")
{
    SynthRig rig{controlTable(), builtInPresets()};
    rig.openPage();
    for (const auto& info : controlTable()) {
        CAPTURE(info.id);
        if (info.shownWhen) {
            rig.instrument.set(controlInfo(info.shownWhen->control), info.shownWhen->value);
            rig.settle();
        }
        const auto before = rig.sound();
        changeByHand(rig, info);
        CHECK(changedSettings(before, rig.sound()) == std::vector{std::string{info.id}});
        const auto value = rig.instrument.value(info);
        CHECK(value >= info.lowest);
        CHECK(value <= info.highest);
    }
}

TEST_CASE("the length has one knob, in milliseconds or in steps, and each keeps its own value")
{
    SynthRig rig{controlTable(), builtInPresets()};
    rig.openPage();
    REQUIRE(rig.tile("length_ms") != nullptr);
    CHECK(rig.tile("length_steps") == nullptr);
    CHECK(isOff(controlInfo(Control::lengthMs), rig.valueOf("length_ms")));

    rig.instrument.set(controlInfo(Control::lengthMs), 250);
    rig.instrument.set(controlInfo(Control::lengthSync), 1);
    rig.settle();
    CHECK(rig.tile("length_ms") == nullptr);
    REQUIRE(rig.tile("length_steps") != nullptr);
    CHECK(rig.sound().controls.at("length_ms") == ControlValue(250.0));

    rig.instrument.set(controlInfo(Control::lengthSteps), 9);
    rig.instrument.set(controlInfo(Control::lengthSync), 0);
    rig.settle();
    CHECK(rig.tile("length_ms") != nullptr);
    CHECK(rig.valueOf("length_ms") == 250);
    CHECK(rig.sound().controls.at("length_steps") == ControlValue("1_steps"));
}

TEST_CASE("a length stays in a sound that is chosen, changed and saved")
{
    const std::map<std::string, ControlValue> length{
        {"length_sync", "on"}, {"length_ms", 250.0}, {"length_steps", "4_steps"}};
    SynthRig rig{controlTable(), builtInPresets()};
    REQUIRE(rig.own.save({{.name = "Short", .isDrum = false, .controls = length}}).ok());
    rig.openPage(SynthPage::Shows::sounds);
    const auto choose = [&](const char* name) {
        test::press(*rig.page, name);
        rig.settle();
    };
    const auto checkLength = [&](const Instrument& sound) {
        for (const auto& [id, value] : length) {
            CAPTURE(id);
            REQUIRE(sound.controls.contains(id));
            CHECK(sound.controls.at(id) == value);
        }
    };
    choose("Short");
    checkLength(rig.sound());

    rig.instrument.set(controlInfo(Control::release), 200);
    checkLength(rig.sound());
    REQUIRE(rig.instrument.saveAs("Shorter").ok());
    rig.settle();
    REQUIRE(rig.own.all().size() == 2);
    for (const auto& own : rig.own.all())
        checkLength(own.sound);

    choose("Short");
    choose("Shorter");
    checkLength(rig.sound());
    CHECK(rig.valueOf("release") == doctest::Approx(200));
}

TEST_CASE("a screen reader steps the length down from Off to 10 seconds, and back up to Off")
{
    SynthRig rig{controlTable(), builtInPresets()};
    rig.openPage();
    auto* tile = rig.tile("length_ms");
    REQUIRE(tile != nullptr);
    const auto handler = tile->createAccessibilityHandler();
    REQUIRE(handler != nullptr);
    auto* value = handler->getValueInterface();
    REQUIRE(value != nullptr);
    const auto step = value->getRange().getInterval();
    REQUIRE(step > 0);
    CHECK(value->getCurrentValueAsString() == "Off");

    value->setValue(value->getCurrentValue() - step);
    rig.settle();
    CHECK(value->getCurrentValueAsString() == "10 s");

    value->setValue(value->getCurrentValue() - step);
    rig.settle();
    CHECK(value->getCurrentValueAsString() == "9.9 s");

    value->setValueAsString("10 s");
    rig.settle();
    CHECK(value->getCurrentValueAsString() == "10 s");
    value->setValue(value->getCurrentValue() + step);
    rig.settle();
    CHECK(value->getCurrentValueAsString() == "Off");
}

TEST_CASE("one key press leaves Off, also with Shift for small steps")
{
    SynthRig rig{controlTable(), builtInPresets()};
    rig.openPage();
    auto* tile = rig.tile("length_ms");
    REQUIRE(tile != nullptr);
    for (const auto shift : {false, true}) {
        CAPTURE(shift);
        rig.instrument.set(controlInfo(Control::lengthMs), controlInfo(Control::lengthMs).highest);
        const auto modifiers = shift ? juce::ModifierKeys::shiftModifier : juce::ModifierKeys::noModifiers;
        CHECK(tile->keyPressed(juce::KeyPress{juce::KeyPress::downKey, modifiers, 0}));
        CHECK(rig.valueOf("length_ms") > 9000);
        CHECK(rig.valueOf("length_ms") < 10000);
        test::wait(400); // The next press is a new turn.
    }
}

TEST_CASE("a control that is added to the table appears without new code")
{
    std::vector<ControlInfo> table{test::smallTable().begin(), test::smallTable().end()};
    table.push_back({.control = static_cast<Control>(250),
                     .id = "sparkle",
                     .name = "Sparkle",
                     .group = "New",
                     .explanation = "Nobody knows yet.",
                     .unit = "sparks",
                     .highest = 100,
                     .defaultValue = 10});
    SynthRig rig{table};
    rig.openPage();
    auto* tile = rig.tile("sparkle");
    REQUIRE(tile != nullptr);
    CHECK(tile->getTitle() == "New Sparkle");
    CHECK(tile->getTooltip().contains("Nobody knows yet."));
    changeByHand(rig, table.back());
    CHECK(rig.valueOf("sparkle") > 10);
}

TEST_CASE("every control has a name for screen readers and a tooltip")
{
    SynthRig rig{controlTable(), builtInPresets()};
    REQUIRE(rig.instrument.saveAs("Mine").ok()); // Also shows the buttons for own sounds.
    rig.openPage();
    test::press(rig.page->titleRow(), "Save as");
    int checked = 0;
    const std::function<void(juce::Component&)> check = [&](juce::Component& parent) {
        for (auto* child : parent.getChildren()) {
            const auto isControl = dynamic_cast<ControlTile*>(child) || dynamic_cast<juce::Button*>(child);
            if (isControl && child->isVisible()) {
                CHECK(test::nameOf(*child).isNotEmpty());
                CAPTURE(test::nameOf(*child));
                CHECK(dynamic_cast<juce::TooltipClient&>(*child).getTooltip().isNotEmpty());
                ++checked;
            }
            check(*child);
        }
    };
    check(*rig.page);
    check(rig.page->titleRow());
    CHECK(checked > 50);
}

TEST_CASE("one drag is one undo step, and the page follows undo and redo")
{
    SynthRig rig;
    rig.openPage();
    auto* tile = rig.tile("tune");
    Pointer pointer{*tile};
    pointer.press();
    for (int movement = 0; movement < 20; ++movement) {
        pointer.moveBy(0, -5);
        rig.settle();
    }
    pointer.release();
    const auto reached = rig.valueOf("tune");
    CHECK(reached > 5);
    CHECK(undoStepsIn(rig.app.editor) == 1);

    rig.app.workspace.undo();
    rig.settle();
    CHECK(rig.valueOf("tune") == 0);
    CHECK(rig.sound() == test::smallPresets()[0].sound);
    rig.app.workspace.redo();
    rig.settle();
    CHECK(rig.valueOf("tune") == reached);
}

TEST_CASE("undo in the middle of a drag sticks, and the rest of the drag is a step of its own")
{
    SynthRig rig;
    rig.openPage();
    Pointer pointer{*rig.tile("tune")};
    pointer.press();
    pointer.moveBy(0, -60);
    rig.app.workspace.undo();
    CHECK(rig.valueOf("tune") == 0);
    pointer.moveBy(0, 40);
    pointer.release();
    CHECK(rig.valueOf("tune") < 0);
    CHECK(undoStepsIn(rig.app.editor) == 1);
}

TEST_CASE("two fingers on two controls make one undo step between them")
{
    SynthRig rig;
    rig.openPage();
    Pointer first{*rig.tile("tune")};
    Pointer second{*rig.tile("fade")};
    first.press();
    second.press();
    first.moveBy(0, -60);
    second.moveBy(0, -60);
    first.release();
    second.moveBy(0, -10);
    second.release();
    CHECK(undoStepsIn(rig.app.editor) == 1);
}

TEST_CASE("limits hold however far a control is dragged, turned or stepped")
{
    SynthRig rig;
    rig.openPage();
    for (const auto* id : {"tune", "brightness", "fade", "speed"}) {
        CAPTURE(id);
        const auto& info = test::smallTableControl(id);
        Pointer pointer{*rig.tile(id)};
        pointer.press();
        pointer.moveBy(0, -5000);
        CHECK(rig.valueOf(id) == doctest::Approx(info.highest));
        pointer.moveBy(0, 9000);
        CHECK(rig.valueOf(id) == doctest::Approx(info.lowest));
        pointer.release();
        for (int press = 0; press < 5; ++press)
            CHECK(rig.tile(id)->keyPressed(down));
        pointer.turnWheel(-5);
        CHECK(rig.valueOf(id) == doctest::Approx(info.lowest));
    }
}

TEST_CASE("the wheel and the arrow keys move a control by a step, and a short burst is one undo step")
{
    SynthRig rig;
    rig.openPage();
    auto* tile = rig.tile("tune");
    for (int press = 0; press < 3; ++press)
        CHECK(tile->keyPressed(up));
    CHECK(rig.valueOf("tune") == 3);
    test::wait(400);
    CHECK(undoStepsIn(rig.app.editor) == 1);

    Pointer{*tile}.turnWheel(2);
    CHECK(rig.valueOf("tune") == 5);
    test::wait(400);
    CHECK(undoStepsIn(rig.app.editor) == 2);
}

TEST_CASE("a value can be typed")
{
    SynthRig rig;
    rig.openPage();
    auto* tile = rig.tile("fade");
    CHECK(tile->keyPressed(juce::KeyPress{'2', {}, '2'}));
    REQUIRE(tile->isTyping());
    auto& editor = test::find<juce::TextEditor>(*tile, tile->getTitle());

    SUBCASE("and Return takes it")
    {
        editor.setText("2 s");
        editor.keyPressed(returnKey);
        rig.settle();
        CHECK(rig.valueOf("fade") == 2000);
        CHECK(undoStepsIn(rig.app.editor) == 1);
    }
    SUBCASE("and Escape leaves it as it was")
    {
        editor.setText("2 s");
        CHECK(test::typeKey(editor, juce::KeyPress{juce::KeyPress::escapeKey}));
        rig.settle();
        CHECK(rig.valueOf("fade") == 50);
    }
    SUBCASE("and nonsense changes nothing")
    {
        editor.setText("loud");
        editor.keyPressed(returnKey);
        rig.settle();
        CHECK(rig.valueOf("fade") == 50);
    }
    CHECK_FALSE(tile->isTyping());
}

TEST_CASE("looking at a value without typing does not round it")
{
    SynthRig rig;
    rig.openPage();
    auto* tile = rig.tile("fade");
    rig.instrument.set(tile->control(), 1234.5);
    tile->startTyping();
    test::find<juce::TextEditor>(*tile, tile->getTitle()).keyPressed(returnKey);
    rig.settle();
    CHECK_FALSE(tile->isTyping());
    CHECK(rig.valueOf("fade") == 1234.5);
}

TEST_CASE("a tap types, but the first half of a double tap does not")
{
    SynthRig rig;
    rig.instrument.load(test::smallPresets()[1].sound); // Tune is -12.
    rig.openPage();
    auto* tile = rig.tile("tune");
    rig.instrument.set(tile->control(), 7);

    Pointer{*tile}.doubleTap();
    CHECK(rig.valueOf("tune") == -12);
    test::wait(400);
    CHECK_FALSE(tile->isTyping());

    Pointer{*tile}.tap();
    CHECK_FALSE(tile->isTyping());
    test::wait(400);
    CHECK(tile->isTyping());
}

namespace {
// Tune is 7 and would go back to -12. The mouse clicks go the whole way through JUCE.
struct ClickedPage : SynthRig {
    explicit ClickedPage(double (*systemTime)() = [] { return 500.0; })
    {
        instrument.load(test::smallPresets()[1].sound);
        openPage();
        window = std::make_unique<test::HiddenWindow>(*page);
        tune = tile("tune");
        instrument.set(tune->control(), 7);
        settle();
        useSystemDoubleClickTime(systemTime);
    }
    ~ClickedPage() { juce::MouseEvent::setDoubleClickTimeout(timeBefore); }

    void clickTuneUntilFieldOpens()
    {
        window->click(*tune, start);
        test::wait(400);
        REQUIRE(tune->isTyping());
    }
    juce::TextEditor& field() { return test::find<juce::TextEditor>(*tune, tune->getTitle()); }

    static constexpr juce::int64 start = 1'000'000;
    const int timeBefore = juce::MouseEvent::getDoubleClickTimeout();
    std::unique_ptr<test::HiddenWindow> window;
    ControlTile* tune = nullptr;
};

// The real controls, so that Tune has Fine beside it. Tune is 7 and would go back to 0.
struct ClickedRealPage : SynthRig {
    ClickedRealPage() : SynthRig(controlTable(), builtInPresets())
    {
        openPage();
        window = std::make_unique<test::HiddenWindow>(*page);
        tune = tile("tune");
        fine = tile("fine_tune");
        instrument.set(tune->control(), 7);
        settle();
        useSystemDoubleClickTime([] { return 500.0; });
    }
    ~ClickedRealPage() { juce::MouseEvent::setDoubleClickTimeout(timeBefore); }

    static constexpr juce::int64 start = 1'000'000;
    const int timeBefore = juce::MouseEvent::getDoubleClickTimeout();
    std::unique_ptr<test::HiddenWindow> window;
    ControlTile* tune = nullptr;
    ControlTile* fine = nullptr;
};

// An offset from the middle of one control at the edge it shares with another.
juce::Point<int> nearSharedEdge(const juce::Component& target, const juce::Component& other)
{
    const auto centre = target.getLocalBounds().getCentre();
    const auto otherCentre = target.getLocalPoint(&other, other.getLocalBounds().getCentre());
    auto point = centre;
    if (std::abs(otherCentre.x - centre.x) > std::abs(otherCentre.y - centre.y))
        point.x =
            otherCentre.x > centre.x ? target.getLocalBounds().getRight() - 1 : target.getLocalBounds().getX() + 1;
    else
        point.y =
            otherCentre.y > centre.y ? target.getLocalBounds().getBottom() - 1 : target.getLocalBounds().getY() + 1;
    return point - centre;
}
} // namespace

TEST_CASE("a slow double click goes back to the preset within the double-click time of the system")
{
    struct Case {
        double (*systemTime)();
        int waited; // From press to press, in milliseconds.
        bool goesBack;
    };
    constexpr auto usual = [] { return 500.0; };
    constexpr auto quick = [] { return 250.0; };
    for (const auto& [systemTime, waited, goesBack] :
         {Case{usual, 200, true}, Case{usual, 300, true}, Case{usual, 350, true}, Case{usual, 400, true},
          Case{usual, 480, true}, Case{usual, 600, false}, Case{quick, 200, true}, Case{quick, 350, false},
          Case{quick, 600, false}}) {
        CAPTURE(systemTime());
        CAPTURE(waited);
        ClickedPage rig{systemTime};
        if (waited > 280)
            rig.clickTuneUntilFieldOpens();
        else
            rig.window->click(*rig.tune, rig.start);
        rig.window->click(*rig.tune, rig.start + waited);
        test::wait(400);
        CHECK(rig.valueOf("tune") == (goesBack ? -12 : 7));
        CHECK(rig.tune->isTyping() == !goesBack);
        CHECK(rig.tune->hasKeyboardFocus(true));
        CHECK(undoStepsIn(rig.app.editor) == (goesBack ? 3 : 2));
    }
}

TEST_CASE("a slow second click beside the open field goes back to the preset too")
{
    ClickedPage rig;
    const juce::Point<int> name{0, -rig.tune->getHeight() / 2 + 8};
    rig.window->click(*rig.tune, rig.start, name);
    test::wait(400);
    REQUIRE(rig.tune->isTyping());
    rig.window->click(*rig.tune, rig.start + 350, name);
    test::wait(400);
    CHECK(rig.valueOf("tune") == -12);
    CHECK_FALSE(rig.tune->isTyping());
}

TEST_CASE("a click into the field after typing is for the field")
{
    ClickedPage rig;
    juce::int64 waited = 200;
    SUBCASE("typed before the field was open")
    {
        rig.window->click(*rig.tune, rig.start);
        REQUIRE(rig.tune->keyPressed(juce::KeyPress{'5', {}, '5'}));
    }
    SUBCASE("typed in the open field")
    {
        rig.clickTuneUntilFieldOpens();
        rig.field().insertTextAtCaret("5");
        rig.settle();
        waited = 350;
    }
    REQUIRE(rig.tune->isTyping());
    rig.window->click(*rig.tune, rig.start + waited);
    test::wait(400);
    REQUIRE(rig.tune->isTyping());
    CHECK(rig.field().getText() == "5");
    CHECK(rig.valueOf("tune") == 7);
}

TEST_CASE("a click on another control in between ends a double click")
{
    ClickedPage rig;
    int time = 0;
    for (const auto* id : {"tune", "fade", "tune"})
        rig.window->click(*rig.tile(id), rig.start + 100 * time++);
    CHECK(rig.valueOf("tune") == 7);
    test::wait(400);
    CHECK(rig.tune->isTyping());
}

TEST_CASE("a second press that becomes a drag does not go back to the preset")
{
    ClickedPage rig;
    const juce::Point<int> above{0, -60};
    SUBCASE("before the field opens it turns the control")
    {
        rig.window->click(*rig.tune, rig.start);
        rig.window->press(*rig.tune, rig.start + 100);
        rig.window->press(*rig.tune, rig.start + 150, above);
        rig.window->release(*rig.tune, rig.start + 200, above);
        CHECK(rig.valueOf("tune") > 7);
    }
    SUBCASE("in the open field it marks text")
    {
        const juce::Point<int> right{20, 0};
        const juce::Point<int> left{-20, 0};
        rig.window->click(*rig.tune, rig.start, right);
        test::wait(400);
        REQUIRE(rig.tune->isTyping());
        rig.window->press(*rig.tune, rig.start + 350, right);
        CHECK(rig.valueOf("tune") == 7);
        rig.window->press(*rig.tune, rig.start + 400, left);
        rig.window->release(*rig.tune, rig.start + 450, left);
        CHECK(rig.valueOf("tune") == 7);
        CHECK(rig.tune->isTyping());
        CHECK_FALSE(rig.field().getHighlightedRegion().isEmpty());
    }
    SUBCASE("in the open field when the movement arrives with the release only")
    {
        rig.clickTuneUntilFieldOpens();
        rig.window->press(*rig.tune, rig.start + 350);
        rig.window->release(*rig.tune, rig.start + 450, above);
        test::wait(400);
        CHECK(rig.valueOf("tune") == 7);
        CHECK(rig.tune->isTyping());
    }
}

TEST_CASE("a double click in a field that was open for longer marks a word as usual")
{
    ClickedPage rig;
    rig.clickTuneUntilFieldOpens();
    rig.window->click(*rig.tune, rig.start + 2000);
    rig.window->click(*rig.tune, rig.start + 2200);
    CHECK(rig.tune->isTyping());
    CHECK(rig.valueOf("tune") == 7);
    CHECK_FALSE(rig.field().getHighlightedRegion().isEmpty());
}

TEST_CASE("typing while the second press is held keeps the field and the value")
{
    for (const auto& key : {juce::KeyPress{'5', {}, '5'}, juce::KeyPress{juce::KeyPress::leftKey}}) {
        CAPTURE(key.getKeyCode());
        ClickedPage rig;
        rig.window->press(*rig.tune, rig.start);
        rig.window->release(*rig.tune, rig.start + 80);
        test::wait(400);
        REQUIRE(rig.tune->isTyping());

        rig.window->press(*rig.tune, rig.start + 455);
        REQUIRE(test::typeKey(rig.field(), key));
        rig.window->release(*rig.tune, rig.start + 645);
        rig.settle();

        CHECK(rig.valueOf("tune") == 7);
        REQUIRE(rig.tune->isTyping());
        if (key.getTextCharacter() == '5')
            CHECK(rig.field().getText().contains("5"));
        else
            CHECK(rig.field().getText() == "+7 st");
    }
}

TEST_CASE("a slow double click does not count when another control was pressed in between")
{
    std::vector<juce::MouseInputSource::InputSourceType> sources{juce::MouseInputSource::InputSourceType::mouse};
#if !JUCE_MAC
    sources.push_back(juce::MouseInputSource::InputSourceType::touch); // A Mac has no touch mouse source.
#endif
    for (const auto source : sources) {
        CAPTURE(source);
        ClickedRealPage rig;
        const auto onTune = nearSharedEdge(*rig.tune, *rig.fine);
        const auto onFine = nearSharedEdge(*rig.fine, *rig.tune);
        rig.window->press(*rig.tune, rig.start, {}, source);
        rig.window->release(*rig.tune, rig.start + 80, {}, source);
        test::wait(150);
        rig.window->press(*rig.fine, rig.start + 290, onFine, source);
        rig.window->release(*rig.fine, rig.start + 340, onFine, source);
        for (int attempt = 0; attempt < 50 && !rig.tune->isTyping(); ++attempt)
            test::wait(5);
        REQUIRE(rig.tune->isTyping());

        rig.window->press(*rig.tune, rig.start + 515, onTune, source);
        rig.window->release(*rig.tune, rig.start + 580, onTune, source);
        CHECK(rig.valueOf("tune") == 7);
        CHECK(rig.tune->isTyping());
    }
}

TEST_CASE("a press just beside a control and the next one on it are no double click")
{
    enum class Beside { background, button, otherControl };
    std::vector<juce::MouseInputSource::InputSourceType> sources{juce::MouseInputSource::InputSourceType::mouse};
#if !JUCE_MAC
    sources.push_back(juce::MouseInputSource::InputSourceType::touch); // A Mac has no touch mouse source.
#endif
    for (const auto source : sources)
        for (const auto beside : {Beside::background, Beside::button, Beside::otherControl})
            for (const auto fieldIsOpen : {true, false}) {
                CAPTURE(source);
                CAPTURE(beside);
                CAPTURE(fieldIsOpen);
                ClickedRealPage rig;
                const auto left = rig.tune->getLocalBounds().getX() - rig.tune->getLocalBounds().getCentreX();
                auto onTune = juce::Point<int>{left + 2, 0};
                auto notOnTune = juce::Point<int>{left - 3, 0};
                juce::TextButton button;
                if (beside == Beside::button) {
                    button.setWantsKeyboardFocus(false); // So the field stays open.
                    rig.tune->getParentComponent()->addAndMakeVisible(button);
                    button.setBounds(rig.tune->getBounds().withWidth(10).translated(-11, 0));
                }
                if (beside == Beside::otherControl) {
                    onTune = nearSharedEdge(*rig.tune, *rig.fine);
                    notOnTune = rig.tune->getLocalPoint(rig.fine, rig.fine->getLocalBounds().getCentre() +
                                                                      nearSharedEdge(*rig.fine, *rig.tune)) -
                                rig.tune->getLocalBounds().getCentre();
                }

                auto time = rig.start;
                if (fieldIsOpen) {
                    rig.window->click(*rig.tune, time, {}, source);
                    test::wait(400);
                    REQUIRE(rig.tune->isTyping());
                    time += 2000;
                }
                rig.window->click(*rig.tune, time, notOnTune, source);
                rig.settle(); // The field may have lost the focus.
                rig.window->click(*rig.tune, time + 225, onTune, source);
                CHECK(rig.valueOf("tune") == 7);
                test::wait(400);
                CHECK(rig.valueOf("tune") == 7);
                CHECK(rig.tune->isTyping());

                // Two presses on the control itself count again.
                rig.tune->letGo();
                rig.window->click(*rig.tune, time + 4000, {}, source);
                test::wait(400);
                rig.window->click(*rig.tune, time + 4350, {}, source);
                CHECK(rig.valueOf("tune") == 0);
            }
}

TEST_CASE("a third quick click after a slow double click changes nothing more")
{
    ClickedPage rig;
    rig.clickTuneUntilFieldOpens();
    rig.window->click(*rig.tune, rig.start + 350);
    REQUIRE(rig.valueOf("tune") == -12);
    rig.window->click(*rig.tune, rig.start + 550);
    test::wait(400);
    CHECK(rig.valueOf("tune") == -12);
    CHECK_FALSE(rig.tune->isTyping());
}

TEST_CASE("quick taps on two controls across the edge they share open both and reset neither")
{
    std::vector<juce::MouseInputSource::InputSourceType> sources{juce::MouseInputSource::InputSourceType::mouse};
#if !JUCE_MAC
    sources.push_back(juce::MouseInputSource::InputSourceType::touch); // A Mac has no touch mouse source.
#endif
    for (const auto source : sources)
        for (const auto between : {150, 225, 450})
            for (const auto comesBack : {false, true}) {
                CAPTURE(source);
                CAPTURE(between);
                CAPTURE(comesBack);
                ClickedRealPage rig;
                rig.instrument.set(rig.fine->control(), rig.fine->control().highest / 2);
                const auto fineBefore = rig.valueOf("fine_tune");
                REQUIRE(fineBefore != rig.instrument.presetValue(rig.fine->control()));
                const auto onTune = nearSharedEdge(*rig.tune, *rig.fine);
                const auto onFine = nearSharedEdge(*rig.fine, *rig.tune);
                const auto fieldOpens = between > 280;

                rig.window->click(*rig.tune, rig.start, onTune, source);
                if (fieldOpens)
                    test::wait(400);
                CHECK(rig.tune->isTyping() == fieldOpens);
                rig.window->click(*rig.fine, rig.start + between, onFine, source);
                if (fieldOpens || !comesBack)
                    test::wait(400);
                CHECK(rig.fine->isTyping() == (fieldOpens || !comesBack));
                if (comesBack) {
                    rig.window->click(*rig.tune, rig.start + 2 * between, onTune, source);
                    test::wait(400);
                    CHECK(rig.tune->isTyping());
                }
                CHECK(rig.valueOf("tune") == 7);
                CHECK(rig.valueOf("fine_tune") == fineBefore);
            }
}

TEST_CASE("movement that only arrives with the release still counts")
{
    SynthRig rig;
    rig.openPage();
    auto* tile = rig.tile("tune");

    SUBCASE("after a drag")
    {
        Pointer pointer{*tile};
        pointer.press();
        pointer.moveBy(0, -60);
        const auto before = rig.valueOf("tune");
        pointer.releaseAfter(0, -60);
        CHECK(rig.valueOf("tune") > before);
        rig.app.workspace.undo();
        CHECK(rig.valueOf("tune") == 0); // Still one step.
    }
    SUBCASE("without any movement before it")
    {
        Pointer pointer{*tile};
        pointer.press();
        pointer.releaseAfter(0, -60);
        CHECK(rig.valueOf("tune") > 0);
        test::wait(400);
        CHECK_FALSE(tile->isTyping()); // It was no tap.
    }
    SUBCASE("on a control that a tap would switch")
    {
        Pointer pointer{*rig.tile("sync")};
        pointer.press();
        pointer.releaseAfter(0, 60); // It is off, and down is further off.
        CHECK(rig.valueOf("sync") == 0);
    }
}

TEST_CASE("a tap switches a control with two choices, and the controls that hang on it change places")
{
    SynthRig rig;
    rig.openPage();
    CHECK(rig.tile("speed") != nullptr);
    CHECK(rig.tile("length") == nullptr);

    Pointer{*rig.tile("sync")}.tap();
    rig.settle();
    CHECK(rig.valueOf("sync") == 1);
    CHECK(rig.tile("speed") == nullptr);
    CHECK(rig.tile("length") != nullptr);

    rig.app.workspace.undo();
    rig.settle();
    CHECK(rig.tile("speed") != nullptr);
    CHECK(rig.tile("length") == nullptr);
}

TEST_CASE("choices are stored by name, and the buttons show the one that is chosen")
{
    SynthRig rig;
    rig.openPage();
    test::press(*rig.page, "Tone Saw");
    rig.settle();
    CHECK(std::get<std::string>(rig.sound().controls.at("tone")) == "saw");
    CHECK(test::buttonNamed(*rig.page, "Tone Saw").getToggleState());
    CHECK_FALSE(test::buttonNamed(*rig.page, "Tone Square").getToggleState());

    CHECK(rig.choices("tone")->keyPressed(juce::KeyPress{juce::KeyPress::rightKey}));
    CHECK(std::get<std::string>(rig.sound().controls.at("tone")) == "a");
}

TEST_CASE("a setting from a newer app shows nothing and is kept until it is changed")
{
    SynthRig rig;
    auto newer = test::smallPresets()[0].sound;
    newer.name = "From the future";
    newer.controls = {{"tone", "crystal"}, {"fade", UnknownValue{"[1, 2]"}}, {"unheard_of", 3.0}};
    rig.instrument.load(newer);
    rig.openPage();
    rig.settle();
    CHECK(rig.sound() == newer);
    CHECK_FALSE(rig.instrument.isReadable(test::smallTableControl("fade")));
    for (const auto& choice : test::smallTableControl("tone").choices)
        CHECK_FALSE(test::buttonNamed(*rig.page, "Tone " + juce::String{std::string{choice.name}}).getToggleState());

    changeByHand(rig, test::smallTableControl("tune"));
    REQUIRE(rig.instrument.saveAs("Mine").ok());
    CHECK(rig.own.all()[0].sound.controls.at("fade") == newer.controls.at("fade"));
    CHECK(rig.own.all()[0].sound.controls.at("tone") == newer.controls.at("tone"));
    CHECK(rig.own.all()[0].sound.controls.at("unheard_of") == newer.controls.at("unheard_of"));

    changeByHand(rig, test::smallTableControl("fade"));
    CHECK(rig.instrument.isReadable(test::smallTableControl("fade")));
}
