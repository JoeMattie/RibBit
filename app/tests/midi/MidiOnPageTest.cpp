#include "../files/ExportRig.h"
#include "../files/QuickPage.h"
#include "PretendKeyboards.h"
#include "files/ExportBox.h"
#include "shell/Picture.h"
#include "shell/LastInput.h"
#include "synth/ControlTile.h"

#include <chrono>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

constexpr float silent = 0.0001f;

struct AppInFront {
    static bool isInFront() { return true; }
    static bool isBehind() { return false; }
    AppInFront() { LastInput::isAppInFront = &isInFront; }
    ~AppInFront() { LastInput::isAppInFront = &isInFront; }
    static void set(bool inFront) { LastInput::isAppInFront = inFront ? &isInFront : &isBehind; }
};

LiveEngine::Clock::time_point at(int milliseconds)
{
    return LiveEngine::Clock::time_point{std::chrono::milliseconds{milliseconds}};
}

/// Stands in for a list of RibBit, such as the ones that the choice buttons open. JUCE closes a real one by itself when
/// its program is not in front, as in a test, and does so as soon as 50 ms have passed. A busy computer takes that long
/// between two lines. RibBit only looks at whether something is modal.
struct MenuOfRibBit {
    void open()
    {
        list.enterModalState(false);
        REQUIRE(isOpen());
    }
    bool isOpen() const { return list.isCurrentlyModal(false); }

    void close()
    {
        clickBeside();
        deliverMessages();
    }

    /// As with a real one, it has gone at once, and JUCE tells of the choice only with the next messages.
    void clickBeside() { end(0); }
    void chooseFirstLine() { end(1); }

    juce::Component list;

private:
    void end(int choice)
    {
        REQUIRE(isOpen());
        list.exitModalState(choice);
        REQUIRE(juce::Component::getNumCurrentlyModalComponents() == 0);
    }
};

/// The whole page with a song that can be exported, and a MIDI keyboard. Write is off.
struct MidiPage : Exporting<QuickPage> {
    explicit MidiPage(juce::String nameOfKeyboard = "Keyboard A") : name(std::move(nameOfKeyboard))
    {
        midi.plugIn(name);
        model.openMidi(midi.inputs());
        app.midi.clock = [this] { return nowInSeconds; };
        app.workspace.setWriting(false);
        hear(0.01);
    }

    void send(const juce::MidiMessage& message) { midi.send(name, message); }
    void sendOnly(const juce::MidiMessage& message) { midi.sendOnly(name, message); }
    void hit(int number) { send(keyDown(number)); }
    void letGo(int number) { send(keyUp(number)); }
    juce::MidiMessage aged(juce::MidiMessage message, int millisecondsOld) const
    {
        message.setTimeStamp(nowInSeconds - millisecondsOld * 0.001);
        return message;
    }
    const Note* noteAt(int track, int step) const
    {
        return std::get_if<Note>(&app.workspace.shownSlot({track, step}));
    }
    int undoAll()
    {
        int steps = 0;
        while (app.editor.canUndo()) {
            app.workspace.undo();
            ++steps;
        }
        return steps;
    }

    /// Whether anything sounds once everything that was let go has faded.
    bool sounds()
    {
        hear(3);
        return hear(0.5) > silent;
    }
    /// What a key does that is hit now. It goes up again.
    bool playsKey(int number)
    {
        hit(number);
        const bool isHeard = sounds();
        letGo(number);
        REQUIRE_FALSE(sounds());
        return isHeard;
    }

    juce::Label& midiLine() { return find<juce::Label>(page, "MIDI keyboard"); }
    void openMidiSettings()
    {
        for (const auto* text : {"Options", "Settings", "MIDI"}) {
            button(text).onClick();
            settle();
        }
        REQUIRE(panel() == "Settings");
    }

    const juce::String name;
    double nowInSeconds = 1000.0;
    PretendKeyboards midi;
};

/// A page with Write on, on which something closes at a time that the test knows.
struct ClosingMidiPage : MidiPage {
    static constexpr int closing = 20'000;

    ClosingMidiPage()
    {
        app.workspace.keyClock = [this] { return keyTime; };
        app.workspace.setWriting(true);
        goTo(10'000);
    }

    void goTo(int milliseconds) { keyTime = at(milliseconds); }

    /// RibBit gets half a second late to a hit that is too old and to a chord with 10 ms between its keys. Meanwhile
    /// the focus moves. Both times are milliseconds before the closing.
    void checkAfterClosing(int tooOld, int firstOfChord)
    {
        constexpr int late = 500;
        goTo(closing + late);
        const Song before = app.editor.song();
        send(aged(keyDown(60), late + tooOld));
        send(aged(keyUp(60), late));
        CHECK(app.editor.song() == before);
        CHECK_FALSE(app.editor.canUndo());

        const std::vector chord{48, 52, 55};
        int age = late + firstOfChord;
        for (const int number : chord) {
            send(aged(keyDown(number), age));
            partOf<GridArea>(page)->grabKeyboardFocus();
            deliverMessages();
            CHECK(sounds());
            age -= 10;
        }
        for (const int number : chord)
            send(aged(keyUp(number), 100));
        for (int track = 0; track < 3; ++track) {
            CAPTURE(track);
            REQUIRE(noteAt(track, 0) != nullptr);
            CHECK(noteAt(track, 0)->pitch == Pitch(chord.at(static_cast<std::size_t>(track))));
        }
        CHECK(undoAll() == 1);
    }

    LiveEngine::Clock::time_point keyTime{};
};

const juce::KeyPress escape{juce::KeyPress::escapeKey};

} // namespace

TEST_CASE("MIDI keys play and write while the Options drawer or a panel is open")
{
    MidiPage rig;
    REQUIRE(rig.playsKey(60));
    for (const char* name : {"Edit", "Mixer", "Options"}) {
        CAPTURE(name);
        rig.button(name).onClick();
        rig.settle();
        CHECK(rig.playsKey(60));
    }
    rig.type(escape);
    rig.openMidiSettings();
    CHECK(rig.playsKey(60));

    rig.app.workspace.setWriting(true);
    rig.app.workspace.tapSlot({3, 1});
    rig.hit(64);
    rig.letGo(64);
    CHECK(rig.pitchAt(3, 1) == Pitch(64));
}

TEST_CASE("the first MIDI key writes to Mixer track 11 with the grid above the faders")
{
    MidiPage rig;
    rig.app.workspace.setWriting(true);
    rig.app.workspace.tapSlot({3, 1});
    const auto before = rig.app.workspace.shownSlots();
    rig.button("Mixer").onClick();
    rig.settle();
    rig.click(rig.placeOf(find<juce::Button>(rig.page, "Write on track 11")));
    REQUIRE_FALSE(rig.app.workspace.isGridCovered());
    rig.hit(64);
    rig.letGo(64);
    REQUIRE(rig.noteAt(10, 1));
    CHECK(rig.pitchAt(10, 1) == Pitch(64));
    auto after = rig.app.workspace.shownSlots();
    after.at({10, 1}) = before.at({10, 1});
    CHECK(after == before);
}

TEST_CASE("one hand holds a MIDI chord while the other turns Width, and the next key still joins the chord")
{
    MidiPage rig;
    rig.app.workspace.keyClock = [] { return at(20'000); };
    rig.app.workspace.setWriting(true);
    rig.button("Edit").onClick();
    rig.settle();
    auto& width = find<ControlTile>(rig.page, "Sound Width");
    const auto turn = [&width](int key) { CHECK(width.keyPressed(juce::KeyPress{key})); };
    const auto pitches = [&rig] {
        std::vector<int> all;
        for (int track = 0; track < tracksInPattern; ++track)
            if (const auto* note = rig.noteAt(track, 0))
                all.push_back(note->pitch.value());
        return all;
    };
    rig.hit(48);
    turn(juce::KeyPress::upKey); // It stands at its highest.
    rig.hit(52);
    CHECK(pitches() == std::vector{48, 52});
    turn(juce::KeyPress::downKey);
    rig.hit(55);
    CHECK(pitches() == std::vector{48, 52, 55});
    CHECK(rig.undoAll() == 3);
}

TEST_CASE("in front of a window or a question, a held MIDI key sounds until it goes up, and new ones do nothing")
{
    MidiPage rig;
    rig.app.workspace.setWriting(true);
    rig.app.workspace.tapSlot({3, 1});
    rig.hit(60);
    REQUIRE(rig.sounds());
    std::function<void()> close;
    SUBCASE("the SONG window")
    {
        rig.button("Song").onClick();
        close = [&rig] { rig.type(escape); };
    }
    SUBCASE("a question")
    {
        rig.desk.ask(questions::saveChanges("Bus"), {[] {}, [] {}, [] {}});
        close = [&rig] { rig.answer("Cancel"); };
    }
    rig.settle();
    CHECK(rig.sounds());
    const Song before = rig.app.editor.song();
    rig.letGo(60);
    CHECK_FALSE(rig.sounds());
    CHECK_FALSE(rig.playsKey(64));
    rig.hit(67);

    close();
    rig.settle();
    CHECK_FALSE(rig.sounds()); // It is still held, but its hit has gone by.
    CHECK(rig.app.editor.song() == before);
    rig.letGo(67);
    CHECK(rig.playsKey(67));
    CHECK(rig.app.editor.song() != before);
}

TEST_CASE("while a song is being exported, MIDI keys do nothing")
{
    MidiPage rig;
    {
        Hold hold{rig.exportDisk, pathTo(rig.folders.exports)};
        rig.askForName();
        rig.windows->choose(rig.wav);
        rig.waitUntil([&] { return hold.isHeld() && partOf<ExportBox>(rig.page) != nullptr; });
        CHECK_FALSE(rig.playsKey(60));
    }
    rig.settle();
    REQUIRE(rig.asked().contains("Exported"));
    CHECK_FALSE(rig.playsKey(60));
    rig.answer("OK");
    CHECK(rig.playsKey(60));
}

TEST_CASE("a MIDI hit while the SONG window is open writes nothing when it comes after it closes")
{
    AppInFront front;
    LiveEngine::Clock::time_point keyTime{};
    MidiPage rig;
    rig.app.workspace.keyClock = [&keyTime] { return keyTime; };
    rig.app.workspace.setWriting(true);
    keyTime = at(10'000);
    rig.button("Song").onClick();
    rig.settle();
    Rig::waitForTimers();

    keyTime = at(20'000);
    const Song before = rig.app.editor.song();
    rig.sendOnly(rig.aged(keyDown(48, 100), 900));
    rig.sendOnly(rig.aged(keyUp(48), 850));
    rig.type(escape);
    Rig::waitForTimers();
    keyTime = at(20'500);
    deliverMessages();
    CHECK(rig.app.editor.song() == before);
    CHECK(rig.undoAll() == 0);
}

TEST_CASE("the first chord after a return without a focus callback sounds and writes once when it comes late")
{
    AppInFront front;
    LiveEngine::Clock::time_point keyTime{};
    MidiPage rig;
    rig.app.workspace.keyClock = [&keyTime] { return keyTime; };
    rig.app.workspace.setWriting(true);
    keyTime = at(10'000);
    rig.window.grabKeyboardFocus();
    AppInFront::set(false);
    rig.window.loseFocus();
    deliverMessages();
    AppInFront::set(true);
    rig.window.comeInFront();

    keyTime = at(20'000);
    rig.sendOnly(rig.aged(keyDown(48, 90), 200));
    rig.sendOnly(rig.aged(keyDown(52, 80), 200));
    deliverMessages();
    REQUIRE(rig.sounds());
    rig.sendOnly(rig.aged(keyUp(48), 100));
    rig.sendOnly(rig.aged(keyUp(52), 100));
    deliverMessages();
    REQUIRE(rig.noteAt(0, 0) != nullptr);
    CHECK(rig.noteAt(0, 0)->pitch == Pitch(48));
    REQUIRE(rig.noteAt(1, 0) != nullptr);
    CHECK(rig.noteAt(1, 0)->pitch == Pitch(52));
    CHECK(rig.undoAll() == 1);
}

TEST_CASE("a chord from after the last look at a menu or a system window counts whole, and an older hit does nothing")
{
    AppInFront front;
    ClosingMidiPage rig;
    MenuOfRibBit menu;
    std::function<void()> close;
    const Song before = rig.app.editor.song();
    rig.goTo(ClosingMidiPage::closing - 33); // RibBit looks for the last time before the closing.
    SUBCASE("a click on a line of a menu")
    {
        menu.open();
        rig.hit(64); // RibBit looks with each message.
        close = [&menu] { menu.chooseFirstLine(); };
    }
    SUBCASE("a click beside a menu")
    {
        menu.open();
        rig.hit(64);
        close = [&menu] { menu.clickBeside(); };
    }
    SUBCASE("a window of the system")
    {
        rig.window.grabKeyboardFocus();
        rig.window.loseFocus();
        deliverMessages();
        Rig::waitForTimers();
        rig.hit(64);
        close = [&rig] { rig.window.regainFocus(); };
    }
    SUBCASE("a window of the system, and nothing has the focus")
    {
        juce::Component::unfocusAllComponents();
        deliverMessages();
        rig.window.loseFocus();
        Rig::waitForTimers();
        close = [&rig] { rig.window.comeInFront(); }; // Nobody hears of it.
    }
    CHECK(rig.app.editor.song() == before);
    rig.goTo(ClosingMidiPage::closing);
    close();
    rig.checkAfterClosing(34, 10);
}

TEST_CASE("after the SONG window or a question has closed, a chord counts whole, and any older hit does nothing")
{
    AppInFront front;
    ClosingMidiPage rig;
    std::function<void()> close;
    SUBCASE("the SONG window")
    {
        rig.button("Song").onClick();
        close = [&rig] { rig.type(escape); };
    }
    SUBCASE("a question")
    {
        rig.desk.ask(questions::saveChanges("Bus"), {[] {}, [] {}, [] {}});
        close = [&rig] { rig.answer("Cancel"); };
    }
    rig.settle();
    juce::Component::unfocusAllComponents();
    deliverMessages();
    rig.goTo(ClosingMidiPage::closing);
    close();
    rig.checkAfterClosing(1, 0);
}

TEST_CASE("a key that is hit again in front of the SONG window ends its note, and the song keeps that one note")
{
    MidiPage rig;
    rig.app.workspace.setWriting(true);
    rig.hit(60);
    const Song before = rig.app.editor.song();
    rig.button("Song").onClick();
    rig.settle();
    REQUIRE(rig.sounds());

    rig.hit(60); // Nobody said that it went up.
    CHECK_FALSE(rig.sounds());
    rig.letGo(60);
    rig.type(escape);
    CHECK_FALSE(rig.sounds());
    CHECK(rig.app.editor.song() == before);
    CHECK(rig.pitchAt(0, 0) == Pitch(60));
    CHECK(rig.undoAll() == 1);
}

TEST_CASE("a held MIDI chord goes on after a choice from the menu of a sound control")
{
    AppInFront front;
    ClosingMidiPage rig;
    rig.button("Edit").onClick();
    rig.settle();
    rig.goTo(ClosingMidiPage::closing - 500);
    rig.hit(48);
    rig.hit(52);
    MenuOfRibBit menu;
    menu.open();
    rig.hit(64); // In front of the menu it does nothing.
    rig.goTo(ClosingMidiPage::closing);
    menu.chooseFirstLine();
    const Song before = rig.app.editor.song();
    CHECK(find<ControlTile>(rig.page, "Filter Type").keyPressed(juce::KeyPress{juce::KeyPress::upKey}));
    REQUIRE(rig.app.editor.song() != before);

    rig.goTo(ClosingMidiPage::closing + 200);
    rig.hit(55);
    rig.goTo(ClosingMidiPage::closing + 400);
    const std::vector chord{48, 52, 55};
    for (const int number : chord)
        rig.letGo(number);
    for (int track = 0; track < 3; ++track) {
        CAPTURE(track);
        REQUIRE(rig.noteAt(track, 0) != nullptr);
        CHECK(rig.noteAt(track, 0)->pitch == Pitch(chord.at(static_cast<std::size_t>(track))));
    }
    CHECK(rig.noteAt(3, 0) == nullptr);
    CHECK(rig.undoAll() == 3);
}

TEST_CASE("a held MIDI key survives a menu or dialog, and ends when another program comes in front")
{
    AppInFront front;
    SUBCASE("a menu")
    {
        LiveEngine::Clock::time_point keyTime{};
        MidiPage rig;
        rig.app.workspace.keyClock = [&keyTime] { return keyTime; };
        rig.app.workspace.setWriting(false);
        rig.hit(60);
        REQUIRE(rig.sounds());
        MenuOfRibBit menu;
        menu.open();
        Rig::waitForTimers();
        CHECK(rig.sounds());
        menu.close();
        Rig::waitForTimers();
        CHECK(rig.sounds());

        menu.open();
        Rig::waitForTimers();
        AppInFront::set(false);
        rig.window.loseFocus();
        Rig::waitForTimers();
        CHECK_FALSE(rig.sounds());
        AppInFront::set(true);
        menu.close();
        rig.letGo(60);
    }
    SUBCASE("a dialog")
    {
        LiveEngine::Clock::time_point keyTime{};
        MidiPage rig;
        rig.app.workspace.keyClock = [&keyTime] { return keyTime; };
        rig.app.workspace.setWriting(false);
        rig.hit(60);
        REQUIRE(rig.sounds());
        rig.window.grabKeyboardFocus();
        rig.window.loseFocus();
        Rig::waitForTimers();
        CHECK(rig.sounds());

        AppInFront::set(false);
        rig.window.loseFocus();
        Rig::waitForTimers();
        CHECK_FALSE(rig.sounds());
        AppInFront::set(true);
        rig.letGo(60);
    }
}

TEST_CASE("the settings have a line about MIDI keyboards, which follows what they send")
{
    LiveEngine::Clock::time_point keyTime{};
    MidiPage rig;
    rig.app.workspace.keyClock = [&keyTime] { return keyTime; };
    rig.openMidiSettings();
    auto& line = rig.midiLine();
    CHECK(line.getText() == "Connected: Keyboard A. Nothing has come from there yet.");
    rig.hit(48);
    CHECK(line.getText() == "Last from Keyboard A: key 48, velocity 100 (channel 1)");
    rig.send(juce::MidiMessage::midiClock());
    CHECK(line.getText() == "Last from Keyboard A: key 48, velocity 100 (channel 1)");
    rig.send(juce::MidiMessage::controllerEvent(12, 74, 53));
    CHECK(line.getText() == "Last from Keyboard A: knob 74, value 53 (channel 12)");
}

TEST_CASE("the line about MIDI keyboards lies inside the panel, below everything else, and has room for a long name")
{
    MidiPage rig{"A keyboard whose name has forty letters."};
    atEachPageSize([&rig](juce::Point<int> size) {
        rig.page.setSize(size.x, size.y);
        rig.openMidiSettings();
        rig.send(juce::MidiMessage::controllerEvent(16, 127, 127));
        const auto& line = rig.midiLine();
        const auto& panel = *line.getParentComponent();
        CHECK(panel.getLocalBounds().contains(line.getBounds()));
        CHECK(static_cast<float>(line.getHeight()) >= line.getFont().getHeight());
        CHECK(juce::GlyphArrangement::getStringWidth(line.getFont(), line.getText()) <
              static_cast<float>(line.getWidth() - line.getBorderSize().getLeftAndRight()));
        for (const auto* other : panel.getChildren())
            if (other != &line && other->isVisible())
                CHECK(other->getBottom() <= line.getY());
    });
}

//   ICONSEQUENCE_PICTURES=/tmp/pictures app_midi_tests -tc="pictures*"
TEST_CASE("pictures of the line about MIDI keyboards")
{
    const auto folder = juce::SystemStats::getEnvironmentVariable("ICONSEQUENCE_PICTURES", {});
    if (folder.isEmpty())
        return;
    look::AppLookAndFeel style;
    juce::LookAndFeel::setDefaultLookAndFeel(&style);
    {
        LiveEngine::Clock::time_point keyTime{};
        MidiPage rig;
        rig.app.workspace.keyClock = [&keyTime] { return keyTime; };
        rig.page.setSize(1280, 800);
        rig.openMidiSettings();
        CHECK(savePicture(rig.page, juce::File{folder}.getChildFile("midi-connected.png")).wasOk());
        rig.hit(48);
        CHECK(savePicture(rig.page, juce::File{folder}.getChildFile("midi-last.png")).wasOk());
    }
    juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
}

namespace {

struct NumberField {
    const char* panel;
    const char* title;
};
constexpr std::array numberFields{NumberField{"", "Tempo number"}, NumberField{"", "Shuffle % number"},
                                  NumberField{"", "Velocity number"}, NumberField{"Mixer", "Track 1 volume number"},
                                  NumberField{"Mixer", "Master volume number"}};

/// A page on which somebody has clicked a number and typed 78. The 8 is selected.
struct TypingMidiPage : MidiPage {
    explicit TypingMidiPage(const NumberField& field) : title(field.title)
    {
        if (juce::String(field.panel).isNotEmpty()) {
            button(field.panel).onClick();
            settle();
        }
        if (title == "Velocity number") {
            put(3, 2, noteWith(64, 100));
            REQUIRE(app.editor.open(app.editor.song()).ok());
            app.workspace.select(SlotRect::spanning({3, 1}, {3, 2})); // Keep the write slot empty.
        } else {
            app.workspace.tapSlot({3, 1});
        }
        if (juce::String(field.panel).isEmpty())
            test::click(page, title.upToLastOccurrenceOf(" number", false, false));
        numberBefore = number().getText();
        REQUIRE_FALSE(numberBefore.contains("78"));
    }

    void startTyping()
    {
        click(placeOf(number()));
        type("78");
        REQUIRE(number().getCurrentTextEditor() != nullptr);
        number().getCurrentTextEditor()->setHighlightedRegion({1, 2});
        checkField();
    }
    void checkField()
    {
        auto* editor = number().getCurrentTextEditor();
        REQUIRE(editor != nullptr);
        CHECK(editor->hasKeyboardFocus(false));
        CHECK(editor->getText() == "78");
        CHECK(editor->getHighlightedRegion() == juce::Range<int>{1, 2});
    }
    juce::Label& number() { return find<juce::Label>(page, title); }
    bool isWritten() const { return noteAt(3, 1) != nullptr; }

    const juce::String title;
    juce::String numberBefore;
};

const juce::KeyPress returnKey{juce::KeyPress::returnKey};

} // namespace

TEST_CASE("MIDI keys play and write while a number is typed, and the field stays as it is")
{
    for (const auto& field : numberFields)
        for (const bool writes : {false, true}) {
            TypingMidiPage rig{field};
            CAPTURE(rig.title);
            CAPTURE(writes);
            rig.app.workspace.setWriting(writes);
            rig.startTyping();
            CHECK(rig.playsKey(60));
            rig.checkField();
            CHECK(rig.isWritten() == writes);

            rig.type(returnKey);
            CHECK(rig.number().getText().startsWith("78"));
            if (writes && rig.isWritten()) {
                CHECK(rig.pitchAt(3, 1) == Pitch(60));
                rig.app.workspace.undo();
                rig.settle();
                CHECK_FALSE(rig.number().getText().startsWith("78"));
                CHECK(rig.isWritten());
                CHECK(rig.undoAll() == 1);
                CHECK_FALSE(rig.isWritten());
            }
        }
}

TEST_CASE("after a MIDI key, Escape in a number leaves the note and the number that counts by then")
{
    for (const auto& field : numberFields)
        for (const bool writes : {false, true}) {
            TypingMidiPage rig{field};
            CAPTURE(rig.title);
            CAPTURE(writes);
            rig.app.workspace.setWriting(writes);
            rig.startTyping();
            rig.send(keyDown(60, 90));
            rig.letGo(60);
            rig.checkField();

            rig.type(escape);
            REQUIRE_FALSE(rig.number().isBeingEdited());
            CHECK(rig.isWritten() == writes);
            const bool showsTheNote = writes && rig.title == "Velocity number"; // The cursor stands on it.
            CHECK(rig.number().getText() == (showsTheNote ? "90" : rig.numberBefore));
            CHECK(rig.undoAll() == (writes ? 1 : 0));
        }
}

TEST_CASE("a MIDI key that is held before a click into a number sounds until it goes up")
{
    for (const auto& field : numberFields) {
        TypingMidiPage rig{field};
        CAPTURE(rig.title);
        rig.hit(60);
        rig.startTyping();
        CHECK(rig.sounds());
        rig.letGo(60);
        CHECK_FALSE(rig.sounds());
        rig.checkField();
    }
}

TEST_CASE("a real menu is modal while it is open, like its stand-in in these tests")
{
    juce::Component place;
    place.setSize(1000, 700);
    juce::PopupMenu menu;
    menu.addItem(1, "One", true, false);
    menu.showMenuAsync(juce::PopupMenu::Options{}
                           .withTargetScreenArea(juce::Rectangle<int>{0, 0, 200, 200})
                           .withParentComponent(&place),
                       [](int) {});
    REQUIRE(place.getNumChildComponents() == 1);
    CHECK(place.getChildComponent(0)->isCurrentlyModal());
    REQUIRE(juce::PopupMenu::dismissAllActiveMenus());
    CHECK(juce::Component::getNumCurrentlyModalComponents() == 0); // At once, without any message.
    deliverMessages();
}

TEST_CASE("a menu or a question over a number that is typed keeps MIDI keys silent")
{
    for (const auto& field : numberFields) {
        TypingMidiPage rig{field};
        CAPTURE(rig.title);
        rig.app.workspace.setWriting(true);
        rig.startTyping();
        MenuOfRibBit menu;
        SUBCASE("a menu") { menu.open(); }
        SUBCASE("a question")
        {
            rig.desk.ask(questions::saveChanges("Bus"), {[] {}, [] {}, [] {}});
            rig.settle();
        }
        CHECK_FALSE(rig.playsKey(60));
        CHECK_FALSE(rig.isWritten());
        REQUIRE((menu.isOpen() || rig.desk.question() != nullptr)); // Or the silence says nothing.
    }
}

TEST_CASE("Return in a number while a MIDI key is held keeps the note and the number apart in Undo")
{
    TypingMidiPage rig{numberFields.front()};
    rig.app.workspace.setWriting(true);
    rig.startTyping();
    rig.hit(60);
    rig.type(returnKey);
    CHECK(rig.app.editor.song().tempo == Tempo{78});
    CHECK(rig.sounds());
    rig.letGo(60);
    CHECK_FALSE(rig.sounds());

    rig.app.workspace.undo();
    CHECK(rig.app.editor.song().tempo != Tempo{78});
    CHECK(rig.isWritten());
    CHECK(rig.undoAll() == 1);
}

TEST_CASE("a velocity that was opened and not typed over changes nothing, and then shows the note from a MIDI key")
{
    TypingMidiPage rig{{"", "Velocity number"}};
    rig.app.workspace.setWriting(true);
    rig.click(rig.placeOf(rig.number()));
    REQUIRE(rig.number().isBeingEdited());
    rig.send(keyDown(60, 90));
    rig.letGo(60);
    SUBCASE("Return") { rig.type(returnKey); }
    SUBCASE("Escape") { rig.type(escape); }
    SUBCASE("a click beside it") { rig.click(rig.placeOf(rig.number()).withY(1)); } // The top margin.
    REQUIRE_FALSE(rig.number().isBeingEdited());
    REQUIRE(rig.isWritten());
    CHECK(rig.noteAt(3, 1)->velocity == Velocity(90));
    CHECK(rig.number().getText() == "90");
    CHECK(rig.undoAll() == 1);
}
