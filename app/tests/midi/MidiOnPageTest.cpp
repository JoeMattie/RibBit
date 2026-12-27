#include "../files/ExportRig.h"
#include "../files/QuickPage.h"
#include "PretendKeyboards.h"
#include "files/ExportBox.h"
#include "shell/Picture.h"
#include "shell/LastInput.h"
#include "sound/SoundSettings.h"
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

/// A list of RibBit like the ones that the choice buttons open, kept inside a component in the test.
struct MenuOfRibBit {
    MenuOfRibBit() { place.setSize(1000, 700); }

    void open()
    {
        juce::PopupMenu menu;
        menu.addItem(1, "One", true, false);
        menu.showMenuAsync(juce::PopupMenu::Options{}
                               .withTargetScreenArea(juce::Rectangle<int>{0, 0, 200, 200})
                               .withParentComponent(&place),
                           [](int) {});
        REQUIRE(juce::Component::getNumCurrentlyModalComponents() > 0);
    }

    void close()
    {
        REQUIRE(juce::PopupMenu::dismissAllActiveMenus());
        deliverMessages();
        REQUIRE(juce::Component::getNumCurrentlyModalComponents() == 0);
    }

    juce::Component place;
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
    void openSoundSettings()
    {
        button("Options").onClick();
        settle();
        button("Sound settings").onClick();
        settle();
        REQUIRE(panel() == "Sound settings");
    }

    const juce::String name;
    double nowInSeconds = 1000.0;
    PretendKeyboards midi;
};

/// A page whose time and writing are ready for a chord right after something has closed.
struct ClosingMidiPage : MidiPage {
    ClosingMidiPage()
    {
        app.workspace.keyClock = [this] { return keyTime; };
        app.workspace.setWriting(true);
    }

    void goTo(int milliseconds) { keyTime = at(milliseconds); }

    void checkAfterClosing()
    {
        const Song before = app.editor.song();
        goTo(20'500);
        sendOnly(aged(keyDown(48, 100), 900));
        sendOnly(aged(keyUp(48), 850));
        deliverMessages();
        CHECK(app.editor.song() == before);
        CHECK(undoAll() == 0);

        sendOnly(aged(keyDown(48, 90), 300));
        sendOnly(aged(keyDown(52, 80), 300));
        deliverMessages();
        REQUIRE(sounds());
        sendOnly(aged(keyUp(48), 200));
        sendOnly(aged(keyUp(52), 200));
        deliverMessages();
        REQUIRE(noteAt(0, 0) != nullptr);
        CHECK(noteAt(0, 0)->pitch == Pitch(48));
        REQUIRE(noteAt(1, 0) != nullptr);
        CHECK(noteAt(1, 0)->pitch == Pitch(52));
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
    rig.openSoundSettings();
    CHECK(rig.playsKey(60));

    rig.app.workspace.setWriting(true);
    rig.app.workspace.tapSlot({3, 1});
    rig.hit(64);
    rig.letGo(64);
    CHECK(rig.pitchAt(3, 1) == Pitch(64));
}

TEST_CASE("one hand holds a MIDI chord while the other turns Width: the chord goes on until Width really changes")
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
    rig.hit(55); // At the cursor, as after any change of the song.
    CHECK(pitches() == std::vector{55, 52});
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

TEST_CASE("a MIDI hit just before a menu closes does nothing, and the first chord just after it writes once")
{
    AppInFront front;
    {
        LiveEngine::Clock::time_point keyTime{};
        MidiPage rig;
        rig.app.workspace.keyClock = [&keyTime] { return keyTime; };
        rig.app.workspace.setWriting(true);
        keyTime = at(10'000);
        MenuOfRibBit menu;
        menu.open();
        Rig::waitForTimers();
        keyTime = at(20'000);
        menu.close();
        Rig::waitForTimers();

        const Song before = rig.app.editor.song();
        keyTime = at(20'500);
        rig.sendOnly(rig.aged(keyDown(48, 100), 900));
        rig.sendOnly(rig.aged(keyUp(48), 850));
        deliverMessages();
        CHECK(rig.app.editor.song() == before);
        CHECK(rig.undoAll() == 0);
    }
    {
        LiveEngine::Clock::time_point keyTime{};
        MidiPage rig;
        rig.app.workspace.keyClock = [&keyTime] { return keyTime; };
        rig.app.workspace.setWriting(true);
        keyTime = at(10'000);
        MenuOfRibBit menu;
        menu.open();
        Rig::waitForTimers();
        keyTime = at(20'000);
        menu.close();
        Rig::waitForTimers();

        keyTime = at(20'500);
        rig.sendOnly(rig.aged(keyDown(48, 90), 300));
        rig.sendOnly(rig.aged(keyDown(52, 80), 300));
        deliverMessages();
        REQUIRE(rig.sounds());
        rig.sendOnly(rig.aged(keyUp(48), 200));
        rig.sendOnly(rig.aged(keyUp(52), 200));
        deliverMessages();
        REQUIRE(rig.noteAt(0, 0) != nullptr);
        CHECK(rig.noteAt(0, 0)->pitch == Pitch(48));
        REQUIRE(rig.noteAt(1, 0) != nullptr);
        CHECK(rig.noteAt(1, 0)->pitch == Pitch(52));
        CHECK(rig.undoAll() == 1);
    }
}

TEST_CASE("the first chord after a return, a menu or a dialog sounds and writes once when it comes late")
{
    AppInFront front;
    SUBCASE("after leaving without a focus callback")
    {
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
    SUBCASE("after a menu")
    {
        LiveEngine::Clock::time_point keyTime{};
        MidiPage rig;
        rig.app.workspace.keyClock = [&keyTime] { return keyTime; };
        rig.app.workspace.setWriting(true);
        keyTime = at(10'000);
        MenuOfRibBit menu;
        menu.open();
        Rig::waitForTimers();
        keyTime = at(20'000);
        menu.close();
        Rig::waitForTimers();

        keyTime = at(20'500);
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
    SUBCASE("after a dialog")
    {
        LiveEngine::Clock::time_point keyTime{};
        MidiPage rig;
        rig.app.workspace.keyClock = [&keyTime] { return keyTime; };
        rig.app.workspace.setWriting(true);
        keyTime = at(10'000);
        rig.window.grabKeyboardFocus();
        rig.window.loseFocus();
        deliverMessages();
        Rig::waitForTimers();
        keyTime = at(20'000);
        rig.window.regainFocus();
        deliverMessages();

        keyTime = at(20'500);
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
}

TEST_CASE("a chord just after a menu closes counts without another look, and a hit from before the closing does not")
{
    AppInFront front;
    ClosingMidiPage rig;
    rig.goTo(10'000);
    MenuOfRibBit menu;
    menu.open();
    Rig::waitForTimers();
    rig.goTo(20'000);
    REQUIRE(juce::PopupMenu::dismissAllActiveMenus());
    rig.checkAfterClosing();
}

TEST_CASE("a chord just after the SONG window closes counts without another look, and a hit before does not")
{
    AppInFront front;
    ClosingMidiPage rig;
    rig.goTo(10'000);
    rig.button("Song").onClick();
    rig.settle();
    Rig::waitForTimers();
    juce::Component::unfocusAllComponents();
    deliverMessages();
    rig.goTo(20'000);
    rig.type(escape);
    rig.checkAfterClosing();
}

TEST_CASE("a chord just after a question closes counts without another look, and a hit before does not")
{
    AppInFront front;
    ClosingMidiPage rig;
    rig.goTo(10'000);
    rig.desk.ask(questions::saveChanges("Bus"), {[] {}, [] {}, [] {}});
    rig.settle();
    Rig::waitForTimers();
    juce::Component::unfocusAllComponents();
    deliverMessages();
    rig.goTo(20'000);
    rig.answer("Cancel");
    rig.checkAfterClosing();
}

TEST_CASE("a chord just after a dialog closes counts without another look, and a hit before does not")
{
    AppInFront front;
    ClosingMidiPage rig;
    rig.goTo(10'000);
    rig.window.grabKeyboardFocus();
    rig.window.loseFocus();
    deliverMessages();
    Rig::waitForTimers();
    rig.goTo(20'000);
    rig.window.regainFocus();
    deliverMessages();
    rig.checkAfterClosing();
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

TEST_CASE("Sound settings has a line about MIDI keyboards, which follows what they send")
{
    LiveEngine::Clock::time_point keyTime{};
    MidiPage rig;
    rig.app.workspace.keyClock = [&keyTime] { return keyTime; };
    rig.openSoundSettings();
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
        rig.openSoundSettings();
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
        rig.openSoundSettings();
        CHECK(savePicture(rig.page, juce::File{folder}.getChildFile("midi-connected.png")).wasOk());
        rig.hit(48);
        CHECK(savePicture(rig.page, juce::File{folder}.getChildFile("midi-last.png")).wasOk());
    }
    juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
}
