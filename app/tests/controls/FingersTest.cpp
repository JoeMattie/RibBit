// Several fingers of a touch screen on the keys at the same time. No key may sound on after its finger, and the mouse,
// the letters and MIDI keys do what they do without a touch screen.

#include "RecordingRig.h"
#include "core/edit/InstrumentCommands.h"
#include "shell/LostReleases.h"

#include <random>

// ---- The only part that reaches into JUCE. A Mac has no touch screen, so JUCE makes no fingers there. This puts some
// into its private list. From then on they go the whole way through JUCE, as on Windows, where they are there already.
#include <juce_gui_basics/detail/juce_ScalingHelpers.h>
#include <juce_gui_basics/detail/juce_PointerState.h>
#include <juce_gui_basics/detail/juce_MouseInputSourceImpl.h>
#include <juce_gui_basics/detail/juce_MouseInputSourceList.h>

namespace {
using Pointers = std::unique_ptr<juce::detail::MouseInputSourceList>;
Pointers& pointersOf(juce::Desktop&);
template <Pointers juce::Desktop::* list>
struct Opened {
    friend Pointers& pointersOf(juce::Desktop& desktop) { return desktop.*list; }
};
template struct Opened<&juce::Desktop::mouseSources>; // Only here does C++ let a private name through.

void makeFingers(int count)
{
    auto& pointers = *pointersOf(juce::Desktop::getInstance());
    for (int index = 0; index < count; ++index)
        if (pointers.getOrCreateMouseInputSource(juce::MouseInputSource::InputSourceType::touch, index) == nullptr)
            pointers.addSource(index, juce::MouseInputSource::InputSourceType::touch);
}
} // namespace
// ---- End of that part.

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

constexpr int mostFingers = 5;

/// Sends what JUCE sends on Windows for each finger, in the same order. Fingers count from 1.
class TouchScreen {
public:
    explicit TouchScreen(HiddenWindow& touched) : window(touched) { makeFingers(mostFingers); }
    ~TouchScreen() // JUCE has the same fingers for all windows, so none may stay down for the next test.
    {
        while (!places.empty())
            up(places.begin()->first);
    }

    void down(int finger, const juce::Component& part, juce::Point<int> fromMiddle)
    {
        const auto place = window.getLocalPoint(&part, part.getLocalBounds().getCentre() + fromMiddle).toFloat();
        juce::ModifierKeys::currentModifiers = pressed;
        send(finger, place, {}); // In case JUCE has not heard of the last release.
        send(finger, place, pressed);
        places[finger] = place;
    }
    void moveTo(int finger, const juce::Component& part, juce::Point<int> fromMiddle)
    {
        places[finger] = window.getLocalPoint(&part, part.getLocalBounds().getCentre() + fromMiddle).toFloat();
        send(finger, places[finger], pressed);
    }
    void up(int finger)
    {
        const auto place = places.extract(finger).mapped();
        juce::ModifierKeys::currentModifiers = {}; // Also when others are down.
        send(finger, place, {});
        send(finger, juce::MouseInputSource::offscreenMousePos, {});
    }
    bool isDown(int finger) const { return places.contains(finger); }

private:
    void send(int finger, juce::Point<float> place, juce::ModifierKeys buttons)
    {
        window.getPeer()->handleMouseEvent(Source::touch, place, buttons, juce::MouseInputSource::defaultPressure,
                                           juce::MouseInputSource::defaultOrientation, time += 20, {}, finger - 1);
    }

    static constexpr auto pressed = juce::ModifierKeys::leftButtonModifier;

    HiddenWindow& window;
    std::map<int, juce::Point<float>> places; // Of the fingers that are down.
    juce::int64 time = 1000;
};

enum class Mode { heard, written, recorded };
constexpr std::array modes{Mode::heard, Mode::written, Mode::recorded};

/// The keys on a touch screen. Time goes by only in wait().
struct FingerRig : RecordingRig {
    FingerRig(Mode modeToUse, bool withTwoRows) : RecordingRig(stepCount, false), mode(modeToUse)
    {
        app.toggles.set(Toggle::twoRowKeyboard, withTwoRows);
        app.workspace.setWriting(mode != Mode::heard);
        if (mode != Mode::recorded)
            return;
        app.workspace.setRecordOn(true);
        play();
        wait(10);
    }

    void down(int finger, int pitch) { screen.down(finger, keys(), fromMiddle(pitch)); }
    void slide(int finger, int pitch) { screen.moveTo(finger, keys(), fromMiddle(pitch)); }
    void up(int finger) { screen.up(finger); }

    /// The tracks that sound now, such as "1 2 4". By then, what was let go has faded.
    std::string heard()
    {
        wait(150);
        app.engine.takeLevels();
        wait(20);
        const auto levels = app.engine.takeLevels().tracks;
        std::string tracks;
        for (std::size_t track = 0; track < levels.size(); ++track)
            if (levels.at(track) > silent)
                tracks += (tracks.empty() ? "" : " ") + std::to_string(track + 1);
        return tracks;
    }

    /// While the song plays, what was recorded comes round again. Without it, only a key can still sound.
    std::string heardWithoutNotes()
    {
        wait(150); // A recorded note can wait for its step.
        for (int place = 0; place < static_cast<int>(app.editor.song().order.size()); ++place)
            REQUIRE(app.editor.apply(clearSlots(place, SlotRect::wholeGrid())).ok());
        deliverChanges();
        return heard();
    }

    Mode mode;
    TouchScreen screen{window};
};

} // namespace

TEST_CASE("fingers on a touch screen hold a chord, one slides along the keys, and each ends only its own note")
{
    for (const Mode mode : modes)
        for (const bool hasTwoRows : {false, true}) {
            CAPTURE(static_cast<int>(mode));
            CAPTURE(hasTwoRows);
            FingerRig rig{mode, hasTwoRows};
            rig.down(1, 48);
            rig.down(2, 52);
            rig.down(3, 55);
            CHECK(rig.heard() == "1 2 3");
            CHECK(rig.keysDown() == "C-1 E-1 G-1");

            rig.slide(2, 53);
            CHECK(rig.heard() == "1 2 3");
            CHECK(rig.keysDown() == "C-1 F-1 G-1");
            rig.up(1);
            CHECK(rig.heard() == "2 3");
            CHECK(rig.keysDown() == "F-1 G-1");
            rig.slide(2, 57);
            rig.slide(2, 59);
            CHECK(rig.heard() == "2 3");
            CHECK(rig.keysDown() == "G-1 B-1");
            rig.up(3);
            CHECK(rig.heard() == "2");
            CHECK(rig.keysDown() == "B-1");
            rig.up(2);
            CHECK(rig.heard() == "");
            CHECK(rig.keysDown() == "");
            CHECK(juce::Desktop::getInstance().getNumDraggingMouseSources() == 0);
        }
}

TEST_CASE("fingers and the mouse hold keys together, and each ends only its own")
{
    for (const Mode mode : modes) {
        CAPTURE(static_cast<int>(mode));
        FingerRig rig{mode, false};
        rig.mouseOn(48);
        rig.down(1, 52);
        rig.down(2, 55);
        CHECK(rig.heard() == "1 2 3");
        CHECK(rig.keysDown() == "C-1 E-1 G-1");
        rig.up(1);
        CHECK(rig.heard() == "1 3");
        rig.mouseUp();
        CHECK(rig.heard() == "3");
        CHECK(rig.keysDown() == "G-1");
        rig.up(2);
        CHECK(rig.heard() == "");
        CHECK(rig.keysDown() == "");
    }
}

TEST_CASE("when JUCE has not heard that the mouse button went up, its key ends all the same, and no other")
{
    FingerRig rig{Mode::heard, false};
    rig.mouseOn(48);
    rig.down(1, 52);
    CHECK(rig.heard() == "1 2");
    releaseMouse(*rig.window.getPeer()); // Windows says so while the finger is down.
    CHECK(rig.heard() == "2");
    CHECK(rig.keysDown() == "E-1");
    releaseMouse(*rig.window.getPeer());
    CHECK(rig.heard() == "2");
    rig.up(1);
    CHECK(rig.heard() == "");
}

TEST_CASE("whatever fingers, the mouse, letters and MIDI keys do in any order, no key sounds on when all are up")
{
    constexpr int sequences = 25, actions = 14;
    constexpr std::array letters{'Z', 'C', 'B'};
    std::mt19937 random(20261227);
    const auto next = [&random](std::size_t count) { return static_cast<int>(random() % count); };
    for (const Mode mode : modes)
        for (int sequence = 0; sequence < sequences; ++sequence) {
            FingerRig rig{mode, sequence % 2 == 1};
            const bool hasArp = sequence % 4 > 1;
            if (hasArp)
                REQUIRE(rig.app.workspace.change(setInstrumentControl(InstrumentNumber{1}, "arpeggio", "on")));
            rig.deliverChanges();
            std::string trace;
            bool isMouseDown = false;
            std::set<int> held, struck; // Letters and MIDI keys.
            const auto letGoOfMidi = [&rig](int number) {
                rig.midi.send("Keyboard A", keyUp(number).withTimeStamp(rig.secondsNow()));
            };
            for (int action = 0; action < actions; ++action) {
                const int pitch = chord.at(static_cast<std::size_t>(next(chord.size())));
                const int who = next(10);
                trace += " " + std::to_string(who) + ":" + std::to_string(pitch);
                if (who < 6) { // One of the fingers, which come and go more often than the rest.
                    const int finger = 1 + who % mostFingers;
                    if (!rig.screen.isDown(finger))
                        rig.down(finger, pitch);
                    else if (next(2) == 0)
                        rig.slide(finger, pitch);
                    else
                        rig.up(finger);
                } else if (who == 6) {
                    if (isMouseDown && next(2) == 0)
                        rig.mouseUp();
                    else
                        rig.mouseOn(pitch);
                    isMouseDown = juce::Desktop::getInstance().getMainMouseSource().isDragging();
                } else if (who == 7) {
                    const int letter = letters.at(static_cast<std::size_t>(next(letters.size())));
                    if (held.erase(letter) > 0) {
                        rig.letGoOf(letter);
                    } else {
                        held.insert(letter);
                        rig.HeldLetters::press(letter);
                    }
                } else if (who == 8) {
                    if (struck.erase(pitch) > 0) {
                        letGoOfMidi(pitch);
                    } else {
                        struck.insert(pitch);
                        rig.midi.send("Keyboard A", keyDown(pitch).withTimeStamp(rig.secondsNow()));
                    }
                } else if (next(3) == 0) { // Another window comes in front for a moment.
                    trace += " behind";
                    rig.window.loseFocus();
                    deliverMessages();
                    rig.window.regainFocus();
                    deliverMessages();
                }
                rig.wait(std::array{0, 10, 60, 140}.at(static_cast<std::size_t>(next(4))));
            }
            for (int finger = 1; finger <= mostFingers; ++finger)
                if (rig.screen.isDown(finger))
                    rig.up(finger);
            if (isMouseDown)
                rig.mouseUp();
            for (const int letter : held)
                rig.letGoOf(letter);
            for (const int number : struck)
                letGoOfMidi(number);

            CAPTURE(static_cast<int>(mode));
            CAPTURE(hasArp);
            CAPTURE(trace);
            CHECK(rig.keysDown() == "");
            CHECK(rig.heardWithoutNotes() == "");
        }
}

TEST_CASE("the mouse, letters and MIDI keys sound and write the same after fingers were on the keys as before")
{
    for (const Mode mode : modes)
        for (const Keys kind : {Keys::screen, Keys::letters, Keys::midi})
            for (const bool hasTwoRows : {false, true}) {
                CAPTURE(static_cast<int>(mode));
                CAPTURE(static_cast<int>(kind));
                CAPTURE(hasTwoRows);
                const auto play = [&](bool withFingers) {
                    if (withFingers) {
                        FingerRig before{Mode::heard, hasTwoRows};
                        before.down(1, 48);
                        before.down(2, 52);
                        before.slide(2, 55);
                        before.up(1);
                        before.up(2);
                    }
                    FingerRig rig{mode, hasTwoRows};
                    const auto isMouse = kind == Keys::screen;
                    juce::StringArray story;
                    const auto look = [&] { story.add(juce::String(rig.heard()) + " | " + rig.keysDown()); };
                    isMouse ? rig.mouseOn(48) : rig.press(kind);
                    look();
                    isMouse ? rig.mouseOn(52) : rig.press(kind, true); // The mouse slides, and others hold both.
                    look();
                    isMouse ? rig.mouseUp() : rig.letGo(kind);
                    look();
                    if (!isMouse)
                        rig.letGo(kind, true);
                    look();
                    for (int track = 1; track <= tracksInPattern; ++track)
                        story.add(rig.steps(track));
                    story.add(rig.cursor());
                    return story.joinIntoString("\n");
                };
                const auto without = play(false);
                CHECK(without.contains("C-1"));
                CHECK(play(true) == without);
            }
}
