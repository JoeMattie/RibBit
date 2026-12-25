#include "../synth/HiddenWindow.h"
#include "ClickRun.h"
#include "PageRig.h"
#include "files/QuestionBox.h"
#include "grid/GridArea.h"
#include "mixer/TrackStrip.h"
#include "options/OptionsArea.h"
#include "shell/Drawer.h"
#include "shell/LargePanel.h"
#include "shell/LastInput.h"
#include "shell/RefusedClicks.h"
#include "synth/ControlTile.h"
#include "synth/NameEntry.h"
#include "synth/SynthArea.h"
#include "synth/ToText.h"

using namespace iconsequence;
using test::partOf;

namespace {
// The whole page. Clicks go the whole way through JUCE, so each of them lands on whatever lies there by then.
struct QuickPage : test::DeskRig {
    QuickPage()
    {
        juce::MouseEvent::setDoubleClickTimeout(1000);
        window.setWantsKeyboardFocus(true); // As the real one does.
    }
    ~QuickPage() { juce::MouseEvent::setDoubleClickTimeout(timeBefore); }

    void put(int track, int step, const Slot& slot)
    {
        REQUIRE(app.editor.apply(setSlot(app.workspace.shownPlace(), {track, step}, slot)).ok());
        settle();
    }
    Pitch pitchAt(int track, int step) const { return std::get<Note>(app.workspace.shownSlot({track, step})).pitch; }

    juce::Button& button(const juce::String& text) { return test::PageRig::button(page, text); }
    juce::String panel()
    {
        const auto* open = partOf<LargePanel>(page);
        return open != nullptr ? open->getTitle() : juce::String{};
    }

    juce::Point<int> placeOf(const juce::Component& part) const
    {
        return page.getLocalPoint(&part, part.getLocalBounds().getCentre());
    }
    void click(juce::Point<int> place, int millisecondsLater = 5000)
    {
        time += millisecondsLater;
        window.click(page, time, place - page.getLocalBounds().getCentre());
        settle();
    }
    void clickTimes(int times, juce::Point<int> place)
    {
        for (int click = 0; click < times; ++click)
            this->click(place, click == 0 ? 5000 : 150);
    }

    // Nothing on the page took the last press.
    bool wasLost() const
    {
        auto* part = lastPress.part.getComponent();
        return part == &page || dynamic_cast<RefusedClicks*>(part) != nullptr;
    }

    void type(const juce::KeyPress& key)
    {
        window.getPeer()->handleKeyPress(key);
        settle();
        window.getPeer()->handleKeyUpOrDown(false);
    }
    void type(const juce::String& text)
    {
        for (const auto letter : text)
            type(juce::KeyPress{static_cast<int>(letter), {}, letter});
    }
    void wait(int milliseconds)
    {
        const auto start = juce::Time::getMillisecondCounter();
        while (juce::Time::getMillisecondCounter() - start < static_cast<juce::uint32>(milliseconds)) {
            settle();
            juce::Thread::sleep(2);
        }
    }

    const int timeBefore = juce::MouseEvent::getDoubleClickTimeout();
    test::LastPress lastPress;
    juce::int64 time = 1'000'000;
    PageView page{model};
    test::HiddenWindow window{page};
};
} // namespace

TEST_CASE("a double or triple click on a button that opens a panel over itself presses nothing in the panel")
{
    for (const auto* text : {"Edit", "the name of the sound", "Sound settings", "About"}) {
        CAPTURE(text);
        for (const int clicks : {2, 3}) {
            CAPTURE(clicks);
            QuickPage rig;
            auto* name = partOf<SoundNameButton>(*partOf<SynthArea>(rig.page));
            const auto isName = juce::String(text) == "the name of the sound";
            const auto isInDrawer = juce::String(text) == "Sound settings" || juce::String(text) == "About";
            if (isInDrawer)
                rig.click(rig.placeOf(test::find<juce::Button>(rig.page, "Options")));
            const auto place = isName ? rig.placeOf(*name) : rig.placeOf(rig.button(text));
            const auto song = rig.app.editor.song();
            rig.clickTimes(clicks, place);
            CHECK(rig.wasLost());
            CHECK(rig.app.editor.song() == song);
            const auto* open = partOf<LargePanel>(rig.page);
            REQUIRE(open != nullptr);
            // Or this would show nothing.
            REQUIRE(rig.page.getLocalArea(open, open->getLocalBounds()).contains(place));

            juce::MouseEvent::setDoubleClickTimeout(0); // As if that time had gone by.
            rig.click(place);
            CHECK_FALSE(rig.wasLost());
        }
    }
}

TEST_CASE("a double or triple click on Save as presses nothing in the line for the name that comes up")
{
    for (const int clicks : {2, 3}) {
        CAPTURE(clicks);
        QuickPage rig;
        rig.click(rig.placeOf(rig.button("Edit")));
        const auto song = rig.app.editor.song();
        rig.clickTimes(clicks, rig.placeOf(test::PageRig::button(*partOf<LargePanel>(rig.page), "Save as")));
        CHECK(rig.wasLost());
        CHECK(partOf<NameEntry>(rig.page)->isVisible());
        CHECK(rig.app.editor.song() == song);
    }
}

// The button stays where it is, so each click is meant for it.
TEST_CASE("fast clicks on Mixer open and close it, and change nothing in the song")
{
    for (const int clicks : {2, 3, 4}) {
        CAPTURE(clicks);
        QuickPage rig;
        const auto song = rig.app.editor.song();
        const auto selection = rig.app.workspace.selection();
        rig.clickTimes(clicks, rig.placeOf(rig.button("Mixer")));
        CHECK(rig.panel() == (clicks % 2 == 1 ? "Mixer" : ""));
        CHECK(rig.app.editor.song() == song);
        CHECK(rig.app.workspace.selection() == selection);
    }
}

TEST_CASE("a double or triple click on Close opens nothing again")
{
    for (const int clicks : {2, 3}) {
        CAPTURE(clicks);
        QuickPage rig;
        rig.button("Edit").onClick();
        rig.settle();
        REQUIRE(rig.panel() == "Synth");
        rig.clickTimes(clicks, rig.placeOf(rig.button("Close")));
        CHECK(rig.panel().isEmpty());
    }
}

TEST_CASE("a question that comes up by itself is not answered by the second click on what was there before")
{
    QuickPage rig;
    juce::Point<int> place;
    SUBCASE("on the notes")
    {
        const auto& grid = *partOf<GridArea>(rig.page);
        place = rig.page.getLocalPoint(&grid, juce::Point{grid.getWidth() / 2, grid.getHeight() - 20});
    }
    SUBCASE("on the page itself, between its parts")
    {
        place = {2, 2};
    }
    rig.click(place);
    REQUIRE_FALSE(rig.wasLost());
    rig.desk.ask({.title = "Next?", .text = "Text", .lines = {}, .answers = {{"OK"}}}, {});
    rig.settle();
    REQUIRE(partOf<QuestionBox>(rig.page) != nullptr);
    rig.click(place, 150);
    CHECK(rig.wasLost());
    CHECK(partOf<QuestionBox>(rig.page) != nullptr);
}

TEST_CASE("clicks that go on after an answer never answer the question that comes next")
{
    const Question question{.title = "Next?", .text = "Text", .lines = {}, .answers = {{"OK"}}};
    int answers = 0;
    const auto clickFiveTimes = [&](QuickPage& rig, int pause) { // False when this machine was too slow.
        const auto place = rig.placeOf(test::PageRig::button(*partOf<QuestionBox>(rig.page), "OK"));
        test::ClickRun run;
        rig.click(place);
        REQUIRE(answers == 1);
        for (int number = 2; number <= 5; ++number) {
            if (!run.waitForNext(pause))
                return false;
            rig.click(place, pause);
            CAPTURE(number);
            CHECK(rig.wasLost());
            REQUIRE(answers == 1);
        }
        juce::MouseEvent::setDoubleClickTimeout(0); // As if that time had gone by.
        rig.click(place);
        CHECK(answers == 2);
        return true;
    };
    for (const int pause : {150, 300, 400}) { // Five clicks with the last two take longer than a double click.
        CAPTURE(pause);
        for (int tries = 1;; ++tries) {
            QuickPage rig;
            juce::MouseEvent::setDoubleClickTimeout(test::ClickRun::doubleClick);
            answers = 0;
            const auto askLast = [&] {
                ++answers;
                rig.desk.ask(question, {[&] { ++answers; }});
            };
            rig.desk.ask(question, {askLast});
            rig.settle();
            if (clickFiveTimes(rig, pause))
                break;
            REQUIRE(tries < 10);
        }
    }
}

namespace {
juce::uint32 now()
{
    return juce::Time::getMillisecondCounter();
}
} // namespace

TEST_CASE("clicks on another button count again when the pause after closing the SONG window ends")
{
    constexpr juce::uint32 pause = 500;
    QuickPage rig;
    juce::MouseEvent::setDoubleClickTimeout(pause);
    rig.put(0, 0, test::noteWith(40));
    rig.app.workspace.tapSlot({0, 0});
    rig.button("Song").onClick();
    rig.settle();
    REQUIRE(rig.panel() == "Song");

    const auto beforeClosing = now();
    rig.click(rig.placeOf(rig.button("Close")));
    const auto closed = now();
    REQUIRE(rig.panel().isEmpty());
    const auto up = rig.placeOf(test::find<juce::Button>(rig.page, "Transpose up a semitone"));
    while (now() - closed < 2000) {
        juce::Thread::sleep(150);
        const auto pitch = rig.pitchAt(0, 0);
        const auto pressed = now();
        CAPTURE(pressed - closed);
        rig.click(up, 150);
        const auto counts = rig.pitchAt(0, 0) != pitch;
        if (pressed - closed >= pause)
            CHECK(counts);
        if (now() - beforeClosing < pause)
            CHECK_FALSE(counts);
    }
}

TEST_CASE("somebody who goes on clicking where a panel has come up gets through after the double-click time")
{
    constexpr juce::uint32 doubleClick = 500;
    QuickPage rig;
    juce::MouseEvent::setDoubleClickTimeout(doubleClick);
    const auto place = rig.placeOf(rig.button("Edit"));
    const auto before = now();
    rig.click(place);
    const auto opened = now();
    REQUIRE(rig.panel() == "Synth");
    do {
        juce::Thread::sleep(150);
        rig.click(place, 150);
        if (now() - before < doubleClick)
            CHECK(rig.wasLost());
    } while (rig.wasLost() && now() - opened < 2000);
    CHECK_FALSE(rig.wasLost());
}

TEST_CASE("a double click at the edge of Options presses no switch of the drawer that comes up beside it")
{
    QuickPage rig;
    auto& options = test::find<juce::Button>(rig.page, "Options");
    const auto button = rig.page.getLocalArea(&options, options.getLocalBounds());
    rig.click(button.getCentre());
    REQUIRE(partOf<Drawer>(rig.page) != nullptr);
    juce::Rectangle<int> under; // A switch.
    for (auto* child : partOf<OptionsArea>(rig.page)->getChildren())
        if (const auto area = rig.page.getLocalArea(child, child->getLocalBounds());
            under.isEmpty() && area.getX() < button.getRight() - 1 && area.getRight() > button.getX() + 1)
            under = area;
    REQUIRE_FALSE(under.isEmpty());
    rig.click(button.getCentre());
    REQUIRE(partOf<Drawer>(rig.page) == nullptr);

    const auto switches = [&] {
        std::vector<int> all{static_cast<int>(rig.app.toggles.playheadStyle())};
        for (const auto& info : toggleTable())
            all.push_back(rig.app.toggles.isOn(info.toggle));
        return all;
    };
    const auto before = switches();
    const auto x = std::max(button.getX(), under.getX()) + 1;
    const juce::Point edge{x, button.getBottom() - 1}, onSwitch{x, under.getY() + 2};
    REQUIRE(onSwitch.y - edge.y < 25);
    rig.click(edge);
    REQUIRE(partOf<Drawer>(rig.page) != nullptr);
    rig.click(onSwitch, 150);
    CHECK(partOf<Drawer>(rig.page) != nullptr);
    CHECK(switches() == before);

    juce::MouseEvent::setDoubleClickTimeout(0); // As if that time had gone by.
    rig.click(onSwitch);
    CHECK(switches() != before);
}

TEST_CASE("after a double click on a number or a name, typing works as after one click")
{
    struct Field {
        const char* panel;
        const char* title;
        const char* typed;
    };
    const auto usedBy = [](QuickPage& rig, const Field& field) {
        const auto& song = rig.app.editor.song();
        if (juce::String(field.title) == "Title")
            return toText(song.name);
        if (juce::String(field.title) == "Save as")
            return toText(song.instruments.front().name);
        return test::find<juce::Label>(rig.page, field.title).getText();
    };
    for (const auto& field :
         {Field{"", "Tempo number", "77"}, Field{"", "Shuffle % number", "77"}, Field{"", "Velocity number", "77"},
          Field{"Mixer", "Track 1 volume number", "77"}, Field{"Mixer", "Master volume number", "77"},
          Field{"Song", "Title", "Bus"}, Field{"Edit", "Save as", "Bus"}}) {
        CAPTURE(field.title);
        for (const int gap : {60, 150, 300, 450}) {
            CAPTURE(gap);
            QuickPage rig;
            juce::MouseEvent::setDoubleClickTimeout(500);
            if (juce::String(field.panel).isNotEmpty()) {
                rig.button(field.panel).onClick();
                rig.settle();
            }
            REQUIRE_FALSE(usedBy(rig, field).contains(field.typed));
            const auto isButton =
                juce::String(field.title) == "Save as"; // The line for the name comes up in its place.
            const auto place =
                rig.placeOf(isButton ? rig.button(field.title) : test::find<juce::Component>(rig.page, field.title));
            rig.click(place);
            rig.wait(gap);
            rig.click(place, gap);
            rig.wait(20);
            rig.type(field.typed);
            rig.type(juce::KeyPress{juce::KeyPress::returnKey});
            for (int more = 0; more < 100 && !usedBy(rig, field).contains(field.typed); ++more)
                rig.wait(5); // A sound is written to the disk first.
            CHECK(usedBy(rig, field).contains(field.typed));
        }
    }
}

TEST_CASE("a click that the page refuses changes nothing, not even for somebody who is typing")
{
    QuickPage rig;
    rig.button("Song").onClick();
    rig.settle();
    rig.click(rig.placeOf(rig.button("Close"))); // For a second, the page refuses all clicks.
    REQUIRE(rig.panel().isEmpty());
    SUBCASE("a number that JUCE would close on any click")
    {
        test::find<juce::Label>(rig.page, "Tempo number").showEditor();
    }
    SUBCASE("a value of the synth")
    {
        rig.button("Edit").onClick();
        rig.settle();
        test::find<ControlTile>(rig.page, "Sound Tune").keyPressed(juce::KeyPress{juce::KeyPress::returnKey});
    }
    rig.settle();
    rig.type("77");
    const juce::Component::SafePointer<juce::Component> field = juce::Component::getCurrentlyFocusedComponent();
    REQUIRE(dynamic_cast<juce::TextEditor*>(field.getComponent()) != nullptr);

    rig.click({900, 300}, 150);
    REQUIRE(rig.wasLost());
    REQUIRE(field.getComponent() != nullptr);
    CHECK(field->hasKeyboardFocus(false));
    CHECK(dynamic_cast<juce::TextEditor*>(field.getComponent())->getText() == "77");
}

TEST_CASE("a click in the margin beside the page still ends typing")
{
    QuickPage rig;
    rig.page.setSize(layout::pageWidth, layout::pageHeight + 200);
    rig.window.setSize(rig.page.getWidth(), rig.page.getHeight());
    auto& tempo = test::find<juce::Label>(rig.page, "Tempo number");
    tempo.showEditor();
    rig.settle();
    rig.type("77");
    REQUIRE(tempo.isBeingEdited());
    rig.click({600, 20});
    REQUIRE(rig.lastPress.part.getComponent() == &rig.page);
    CHECK_FALSE(tempo.isBeingEdited());
    CHECK(rig.app.editor.song().tempo == Tempo{77});
}

namespace {
// A part of a page that can go and come again, always in the same memory.
class PartInOnePlace {
public:
    explicit PartInOnePlace(juce::Component& pageToJoin) : page(pageToJoin) { comeUp(); }
    ~PartInOnePlace() { part->~Component(); }

    juce::Component& comeUpAnew()
    {
        part->~Component();
        comeUp();
        return *part;
    }

private:
    void comeUp()
    {
        part = new (memory.data()) juce::Component;
        page.addAndMakeVisible(part);
    }

    juce::Component& page;
    alignas(juce::Component) std::array<std::byte, sizeof(juce::Component)> memory;
    juce::Component* part = nullptr;
};
} // namespace

TEST_CASE("a part that comes up in the memory of one that has gone counts as new")
{
    juce::Component page, button;
    page.setSize(200, 100);
    page.addAndMakeVisible(button);
    button.setBounds(0, 0, 100, 100);
    PartInOnePlace panel{page};
    LastInput input{page, [] { return nullptr; }};
    test::HiddenWindow window{page};
    window.click(button, 1000, {49, 0});
    REQUIRE_FALSE(input.wouldMissItsTarget({99, 50}));

    panel.comeUpAnew().setBounds(100, 0, 100, 100);
    CHECK(input.wouldMissItsTarget({101, 50}));
}

TEST_CASE("a Return counts after a window of the system has got the release of the one before")
{
    QuickPage rig;
    const auto ask = [&] {
        rig.desk.ask({.title = "Done.", .text = "Text", .lines = {}, .answers = {{"OK"}}}, {});
        rig.settle();
        REQUIRE(partOf<QuestionBox>(rig.page) != nullptr);
    };
    const juce::KeyPress returnKey{juce::KeyPress::returnKey};
    ask();
    rig.window.getPeer()->handleKeyPress(returnKey);
    rig.settle();
    REQUIRE(partOf<QuestionBox>(rig.page) == nullptr);
    SUBCASE("with such a window in between")
    {
        REQUIRE(juce::Component::getCurrentlyFocusedComponent() != nullptr); // Or else JUCE tells nobody.
        rig.window.loseFocus();
        rig.settle();
        rig.window.regainFocus();
        rig.settle();
        ask();
        juce::MouseEvent::setDoubleClickTimeout(0); // As if that time had gone by.
        rig.window.getPeer()->handleKeyPress(returnKey);
        rig.settle();
        CHECK(partOf<QuestionBox>(rig.page) == nullptr);
    }
    SUBCASE("without one, so that it is still held")
    {
        ask();
        juce::MouseEvent::setDoubleClickTimeout(0);
        rig.window.getPeer()->handleKeyPress(returnKey);
        rig.settle();
        CHECK(partOf<QuestionBox>(rig.page) != nullptr);
    }
}

namespace {
// "Save changes?" has just come. Remembers which answers have counted.
struct AskingPage : QuickPage {
    AskingPage()
    {
        const auto remember = [this](const char* answer) { return [this, answer] { given.add(answer); }; };
        desk.ask(questions::saveChanges("Bus"), {remember("Save"), remember("Don't save"), remember("Cancel")});
        settle();
        REQUIRE(isAsking());
        REQUIRE(answer("Save").hasKeyboardFocus(false));
    }

    bool isAsking() const { return desk.question() != nullptr; }
    juce::Button& answer(const juce::String& text) { return test::PageRig::button(*partOf<QuestionBox>(page), text); }
    void clickOn(const juce::String& text) { click(placeOf(answer(text))); }

    // Comes again and again while the key is held.
    void returnGoesDown()
    {
        window.getPeer()->handleKeyPress(juce::KeyPress{juce::KeyPress::returnKey});
        settle();
    }
    void returnGoesUp() { window.getPeer()->handleKeyUpOrDown(false); }

    juce::StringArray given;
};
} // namespace

TEST_CASE("a press on one answer that comes too early makes the other answers wait again too")
{
    AskingPage rig;
    juce::String first = "Save", second = "Don't save";
    SUBCASE("Save, and then Don't save") {}
    SUBCASE("Don't save, and then Save")
    {
        std::swap(first, second);
    }
    rig.clickOn(first);
    rig.wait(520); // The question has been there for half a second now, and the double-click time is a whole one.
    rig.clickOn(second);
    CHECK(rig.given.isEmpty());
    REQUIRE(rig.isAsking());
    rig.wait(1100);
    rig.clickOn(second);
    CHECK(rig.given == juce::StringArray{second});
}

TEST_CASE("right after a Return that was held, the next one does not answer either")
{
    AskingPage rig;
    for (int repeat = 0; repeat < 5; ++repeat) { // Longer than the wait that the first one has started.
        rig.returnGoesDown();
        rig.wait(repeat < 4 ? 300 : 0);
    }
    rig.returnGoesUp();
    rig.returnGoesDown();
    CHECK(rig.given.isEmpty());
    REQUIRE(rig.isAsking());
    rig.returnGoesUp();
    rig.wait(1100);
    rig.returnGoesDown();
    CHECK(rig.given == juce::StringArray{"Save"});
}

TEST_CASE("when the app comes back from behind another window, the question in front waits again")
{
    AskingPage rig;
    juce::MouseEvent::setDoubleClickTimeout(0); // So the wait after this Return is only half a second.
    rig.returnGoesDown();
    rig.window.loseFocus(); // From now on the app cannot hear whether the key is released.
    rig.settle();
    rig.wait(600);
    juce::MouseEvent::setDoubleClickTimeout(1000);
    rig.window.regainFocus();
    SUBCASE("Return, which is still held, until there has been a rest")
    {
        rig.settle();
        for (int repeat = 0; repeat < 3; ++repeat)
            rig.returnGoesDown();
        CHECK(rig.given.isEmpty());
        REQUIRE(rig.isAsking());
        rig.returnGoesUp();
        rig.wait(1100);
        rig.returnGoesDown();
        CHECK(rig.given == juce::StringArray{"Save"});
    }
    SUBCASE("Return, before JUCE has told about the focus")
    {
        rig.returnGoesDown();
        CHECK(rig.given.isEmpty());
    }
    SUBCASE("the click that brings it back")
    {
        rig.clickOn("Save");
        CHECK(rig.given.isEmpty());
    }
}

TEST_CASE("what changes nothing counts at once, also while the other answers wait again")
{
    const auto pressTooEarly = [](AskingPage& rig) { rig.clickOn("Save"); };
    const auto goAwayAndComeBack = [](AskingPage& rig) {
        rig.window.loseFocus();
        rig.settle();
        rig.window.regainFocus();
        rig.settle();
    };
    const auto clickOnCancel = [](AskingPage& rig) { rig.clickOn("Cancel"); };
    const auto pressEscape = [](AskingPage& rig) { rig.type(juce::KeyPress{juce::KeyPress::escapeKey}); };
    using Step = std::function<void(AskingPage&)>;
    for (const auto& startToWait : {Step{pressTooEarly}, Step{goAwayAndComeBack}})
        for (const auto& cancel : {Step{clickOnCancel}, Step{pressEscape}}) {
            AskingPage rig;
            startToWait(rig);
            REQUIRE(rig.given.isEmpty());
            cancel(rig);
            CHECK(rig.given == juce::StringArray{"Cancel"});
        }
}

TEST_CASE("a held Return closes a plain message at once when the app comes back from behind another window")
{
    QuickPage rig;
    rig.desk.ask({.title = "Done.", .text = "Text", .lines = {}, .answers = {{"OK"}}}, {});
    rig.settle();
    REQUIRE(partOf<QuestionBox>(rig.page) != nullptr);
    rig.window.loseFocus();
    rig.settle();
    rig.window.regainFocus();
    rig.settle();
    rig.window.getPeer()->handleKeyPress(juce::KeyPress{juce::KeyPress::returnKey});
    rig.settle();
    CHECK(partOf<QuestionBox>(rig.page) == nullptr);
}

TEST_CASE("while a panel has just opened, clicks anywhere else count at once")
{
    QuickPage rig;
    rig.click(rig.placeOf(rig.button("Mixer")));
    const auto selection = rig.app.workspace.selection();
    SUBCASE("in the grid")
    {
        rig.click({900, 300}, 100);
        CHECK(rig.app.workspace.selection() != selection);
    }
    SUBCASE("in the panel, beside the place of the click")
    {
        rig.click(rig.placeOf(test::PageRig::button(*partOf<mixer::TrackStrip>(rig.page), "MUTE")), 100);
        CHECK(rig.app.editor.song().tracks.front().mute);
    }
}

TEST_CASE("every click of a quick run counts while the same thing is there")
{
    QuickPage rig;
    rig.button("Mixer").onClick();
    rig.settle();
    const auto isMuted = [&] { return rig.app.editor.song().tracks.front().mute; };
    const auto place = rig.placeOf(test::PageRig::button(*partOf<mixer::TrackStrip>(rig.page), "MUTE"));
    for (int click = 1; click <= 5; ++click) {
        rig.click(place, 100);
        CHECK(isMuted() == (click % 2 == 1));
    }
}

TEST_CASE("the next click after one on a menu does not reach what was behind the menu")
{
    QuickPage rig;
    const juce::Point<int> place{900, 300};
    const auto selection = rig.app.workspace.selection();
    {
        // Stands in for a list with a window of its own, which goes away when something in it is chosen.
        juce::Component menu;
        menu.setSize(rig.page.getWidth(), rig.page.getHeight());
        test::HiddenWindow windowOfMenu{menu};
        windowOfMenu.click(menu, rig.time += 5000, place - menu.getLocalBounds().getCentre());
    }
    rig.click(place, 150);
    CHECK(rig.app.workspace.selection() == selection);

    juce::MouseEvent::setDoubleClickTimeout(0); // As if that time had gone by.
    rig.click(place);
    CHECK(rig.app.workspace.selection() != selection);
}
