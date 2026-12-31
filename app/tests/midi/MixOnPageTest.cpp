// One hand plays with Write and Auto step on, on the keys of the screen, on the computer's keyboard and on a MIDI
// keyboard. The other one changes the tempo, the shuffle and Velocity, in every way that the page has. The mixer is
// closed, because it covers the notes and keys only sound while it is open.

#include "../TimeGoesBy.h"
#include "PlayedPage.h"

#include <map>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

constexpr std::array melody{c, e, d, g, a};

/// What the other hand does goes the whole way through JUCE.
struct MixingPage : PlayedPage {
    using PlayedPage::PlayedPage;

    void reveal(const juce::String& name)
    {
        auto& slider = find<juce::Slider>(page, name);
        if (!slider.isShowing())
            test::click(page, name);
        REQUIRE(slider.isShowing());
    }

    void clickOn(const juce::String& title)
    {
        reveal(title.endsWith(" number") ? title.dropLastCharacters(7) : juce::String{"Tempo"});
        click(placeOf(find<juce::Component>(page, title)));
    }
    void doubleClick(const juce::String& title)
    {
        reveal(title);
        clickTimes(2, placeOf(find<juce::Slider>(page, title)));
    }
    void drag(const juce::String& title, juce::Point<int> distance)
    {
        grab(title);
        pull(title, distance);
        letGoOf(title, distance);
    }
    void grab(const juce::String& title)
    {
        reveal(title);
        window.press(find<juce::Slider>(page, title), time += 5000);
        settle();
    }
    void pull(const juce::String& title, juce::Point<int> fromStart)
    {
        window.press(find<juce::Slider>(page, title), time += 20, fromStart);
        settle();
    }
    void letGoOf(const juce::String& title, juce::Point<int> fromStart)
    {
        window.release(find<juce::Slider>(page, title), time += 20, fromStart);
        settle();
    }
    void turnWheel(const juce::String& title)
    {
        reveal(title);
        const auto& slider = find<juce::Slider>(page, title);
        time += 5000;
        window.getPeer()->handleMouseWheel(juce::MouseInputSource::InputSourceType::mouse,
                                           page.getLocalPoint(&slider, slider.getLocalBounds().getCentre()).toFloat(),
                                           time, {0.0f, -60.0f / 256.0f, false, false, false});
        settle();
    }
    /// Each click opens the field with all of its text selected.
    void typeNumber(const juce::String& title, const juce::String& digits, int closingKey = juce::KeyPress::returnKey)
    {
        clickOn(title + " number");
        type(digits);
        type(juce::KeyPress{closingKey});
    }
    void pressKeyOn(const juce::String& title, int key)
    {
        reveal(title == "Tempo up" ? "Tempo" : title);
        auto& part = find<juce::Component>(page, title);
        part.setWantsKeyboardFocus(true); // Tab does not stop at every part, but a screen reader can.
        part.grabKeyboardFocus();
        type(juce::KeyPress{key});
        part.giveAwayKeyboardFocus();
    }
};

struct Change {
    std::string name;
    std::function<void(MixingPage&)> happens;
    int steps = 1; // For Undo.
};

std::vector<Change> allChanges()
{
    std::vector<Change> changes{
        {"a click on Faster", [](auto& rig) { rig.clickOn("Tempo up"); }},
        {"a click on Slower", [](auto& rig) { rig.clickOn("Tempo down"); }},
        {"Return on Faster", [](auto& rig) { rig.pressKeyOn("Tempo up", juce::KeyPress::returnKey); }},
        {"a tempo and a click beside the field",
         [](auto& rig) {
             rig.clickOn("Tempo number");
             rig.type("97");
             rig.click(rig.placeOf(find<juce::Component>(rig.page, "Tempo")).withY(1));
         }},
        {"a tempo and Tab", [](auto& rig) { rig.typeNumber("Tempo", "97", juce::KeyPress::tabKey); }}};
    struct Fader {
        juce::String name;
        juce::Point<int> distance;
    };
    for (const auto& [name, distance] :
         {Fader{"Tempo", {-9, 0}}, Fader{"Shuffle %", {9, 0}}, Fader{"Velocity", {-9, 0}}}) {
        const auto add = [&changes, &name](const char* way, std::function<void(MixingPage&)> happens, int steps = 1) {
            changes.push_back({(name + way).toStdString(), std::move(happens), steps});
        };
        add(" by a drag", [=](auto& rig) { rig.drag(name, distance); });
        add(" by the wheel", [=](auto& rig) { rig.turnWheel(name); });
        add(" by an arrow key", [=](auto& rig) { rig.pressKeyOn(name, juce::KeyPress::downKey); });
        add(" as a number", [=](auto& rig) { rig.typeNumber(name, "41"); });
        // The first click moves it to the mouse and is a step of its own.
        add(" by a double click", [=](auto& rig) { rig.doubleClick(name); }, 2);
    }
    return changes;
}

/// The same song at the start of each. Nothing in it stands where a double click brings it.
void forAllChanges(const std::function<void(MixingPage&, const Change&)>& check)
{
    for (const auto keys : {Keys::onScreen, Keys::ofComputer, Keys::midi})
        for (const auto isPlaying : {false, true}) {
            CAPTURE(static_cast<int>(keys));
            CAPTURE(isPlaying);
            MixingPage rig{keys};
            for (const auto& command : {setTempo(Tempo{130}), setShuffle(Shuffle{20})})
                REQUIRE(rig.app.editor.apply(command).ok());
            REQUIRE(rig.app.editor.open(rig.app.editor.song()).ok()); // Without anything to undo.
            rig.settle();
            if (isPlaying)
                rig.app.workspace.togglePlay();
            for (const auto& change : allChanges()) {
                CAPTURE(change.name);
                rig.app.workspace.setVelocity(Velocity{90}); // Undo leaves the one for the next note as it is.
                const auto before = rig.app.editor.song();
                rig.app.workspace.tapSlot({0, 0});
                check(rig, change);
                rig.undoAll();
                CHECK(rig.app.editor.song() == before);
            }
            CHECK(rig.app.workspace.isPlaying() == isPlaying);
        }
}

} // namespace

TEST_CASE("a key joins a held chord after a change of the tempo, the shuffle or Velocity, and Auto step comes once")
{
    forAllChanges([](MixingPage& rig, const Change& change) {
        rig.down(c);
        rig.after(10);
        rig.down(e);
        rig.after(300);
        const auto before = rig.app.editor.song();
        change.happens(rig);
        REQUIRE(rig.app.editor.song() != before);
        CHECK(rig.notesOn(0) == std::vector{c, e});
        rig.after(300);
        rig.down(g);
        rig.after(200);
        for (const auto pitch : {c, e, g}) {
            CHECK(rig.app.workspace.cursor() == SlotPosition{0, 0});
            rig.up(pitch);
            CHECK(rig.notesOn(0) == std::vector{c, e, g});
        }
        CHECK(rig.app.workspace.cursor() == SlotPosition{0, 1});
        CHECK(rig.undoAll() == 2 + change.steps);
    });
}

TEST_CASE("a key joins a held chord after Undo and Redo of a change of the tempo, the shuffle or Velocity")
{
    forAllChanges([](MixingPage& rig, const Change& change) {
        rig.down(c);
        rig.after(10);
        rig.down(e);
        rig.after(300);
        const auto before = rig.app.editor.song();
        change.happens(rig);
        const auto after = rig.app.editor.song();
        REQUIRE(after != before);
        for (const auto goesBack : {true, false, true}) {
            for (int step = 0; step < change.steps; ++step)
                goesBack ? rig.undo() : rig.redo();
            REQUIRE(rig.app.editor.song() == (goesBack ? before : after));
        }
        rig.after(300);
        rig.down(g);
        rig.after(200);
        for (const auto pitch : {c, e, g})
            rig.up(pitch);
        CHECK(rig.notesOn(0) == std::vector{c, e, g});
        CHECK(rig.app.workspace.cursor() == SlotPosition{0, 1});
        CHECK(rig.undoAll() == 2);
    });
}

TEST_CASE("a melody of five overlapping keys keeps every note when the tempo, the shuffle or Velocity changes in it")
{
    forAllChanges([](MixingPage& rig, const Change& change) {
        for (std::size_t note = 0; note < melody.size(); ++note) {
            rig.down(melody[note]);
            rig.after(50);
            if (note > 0)
                rig.up(melody[note - 1]);
            rig.after(50);
            if (note == 2)
                change.happens(rig);
            rig.after(50);
        }
        rig.up(melody.back());
        for (std::size_t note = 0; note < melody.size(); ++note)
            CHECK(rig.notesOn(static_cast<int>(note)) == std::vector{melody[note]});
        CHECK(rig.app.workspace.cursor() == SlotPosition{0, 5});
        CHECK(rig.undoAll() == 5 + change.steps);
    });
}

namespace {

/// What the hand on Velocity does at which millisecond of the melody.
using Hand = std::map<int, std::vector<std::function<void(MixingPage&)>>>;

struct WayOfHand {
    std::string name;
    std::function<Hand(int start)> from;
};

/// Another step of the slider each 20 ms.
Hand dragOfVelocity(int start, int moves)
{
    const auto fromStart = [](int move) { return juce::Point{-2 * move, 0}; };
    Hand hand{{start, {[](auto& rig) { rig.grab("Velocity"); }}}};
    for (int move = 1; move <= moves; ++move)
        hand[start + 20 * move] = {[=](auto& rig) { rig.pull("Velocity", fromStart(move)); }};
    hand[start + 20 * moves + 10] = {[=](auto& rig) { rig.letGoOf("Velocity", fromStart(moves)); }};
    return hand;
}

const std::vector<WayOfHand>& waysOfHand()
{
    static const std::vector<WayOfHand> ways{
        {"a number", [](int start) { return Hand{{start, {[](auto& rig) { rig.typeNumber("Velocity", "41"); }}}}; }},
        {"a notch of the wheel",
         [](int start) { return Hand{{start, {[](auto& rig) { rig.turnWheel("Velocity"); }}}}; }},
        {"an arrow key",
         [](int start) {
             return Hand{{start, {[](auto& rig) { rig.pressKeyOn("Velocity", juce::KeyPress::downKey); }}}};
         }},
        {"a drag of 0.1 s", [](int start) { return dragOfVelocity(start, 5); }},
        {"a drag of 0.6 s", [](int start) { return dragOfVelocity(start, 30); }}};
    return ways;
}

constexpr int apart = 150, overlap = 50; // Milliseconds.
constexpr int ofMidiKey = 100;           // The velocity of its hits here.

/// The melody and the hand together. Each key goes up a little after the next one has come. Returns the velocity that
/// each note should have: the one that is set when its key goes down, and then what the hand sets while the cursor is
/// on the note. With Auto step, that is from the moment on when the key before it is up.
std::vector<int> playMelody(MixingPage& rig, Keys keys, Hand hand)
{
    std::vector<int> expected;
    std::size_t keysUp = 0;
    Hand all;
    for (int note = 0; note < static_cast<int>(melody.size()); ++note) {
        const auto pitch = melody[static_cast<std::size_t>(note)];
        all[note * apart].push_back([&expected, keys, pitch](auto& page) {
            expected.push_back(keys == Keys::midi ? ofMidiKey : page.app.workspace.velocity().value());
            page.down(pitch);
        });
        all[(note + 1) * apart + overlap].push_back([&keysUp, pitch](auto& page) {
            page.up(pitch);
            ++keysUp;
        });
    }
    for (auto& [when, moves] : hand)
        for (auto& move : moves)
            all[when].push_back([&expected, &keysUp, move](auto& page) {
                const auto before = page.app.workspace.velocity();
                move(page);
                if (page.app.workspace.velocity() != before && keysUp < expected.size())
                    expected[keysUp] = page.app.workspace.velocity().value();
            });
    for (int now = 0; const auto& [when, actions] : all) {
        rig.after(when - std::exchange(now, when));
        for (const auto& action : actions)
            action(rig);
    }
    rig.after(1000);
    if (rig.app.workspace.hasOpenUndoGroup())
        letTimeGoBy(1000); // The pause after the wheel goes by another clock than the keys.
    CHECK_FALSE(rig.app.workspace.hasHeldNoteOwners());
    CHECK_FALSE(rig.app.workspace.hasOpenUndoGroup());
    return expected;
}

/// The hand begins at 16 moments of the melody, in each way and with each kind of keys.
void forAllMoments(const std::function<void(Keys, const Hand&)>& check)
{
    constexpr int tries = 16, last = 750;
    for (const auto& way : waysOfHand())
        for (const auto keys : {Keys::onScreen, Keys::ofComputer, Keys::midi})
            for (int start = 0; start < tries; ++start) {
                CAPTURE(way.name);
                CAPTURE(static_cast<int>(keys));
                CAPTURE(start);
                check(keys, way.from(10 + start * (last - 10) / tries));
            }
}

} // namespace

TEST_CASE("a melody keeps every note on a step of its own, with the velocity of its moment, whenever Velocity moves")
{
    forAllMoments([](Keys keys, const Hand& hand) {
        MixingPage rig{keys};
        const auto before = rig.app.editor.song();
        const auto expected = playMelody(rig, keys, hand);
        for (std::size_t note = 0; note < melody.size(); ++note) {
            CAPTURE(note);
            const auto step = static_cast<int>(note);
            CHECK(rig.notesOn(step) == std::vector{melody[note]});
            CHECK(rig.velocitiesOn(step) == std::vector{expected[note]});
        }
        CHECK(rig.app.workspace.cursor() == SlotPosition{0, 5});
        const auto after = rig.app.editor.song();
        rig.undoAll();
        CHECK(rig.app.editor.song() == before);
        while (rig.app.editor.canRedo())
            rig.app.workspace.redo();
        CHECK(rig.app.editor.song() == after);
    });
}

TEST_CASE("without Auto step or without Write, a melody leaves the same notes when Velocity moves as when it does not")
{
    for (const auto isWriting : {true, false}) {
        CAPTURE(isWriting);
        forAllMoments([isWriting](Keys keys, const Hand& hand) {
            MixingPage rig{keys};
            if (!isWriting) {
                rig.put(0, 0, noteWith(60, 90));
                rig.app.workspace.select(SlotRect::single({0, 0}));
            }
            rig.app.workspace.setWriting(isWriting);
            rig.app.toggles.set(Toggle::moveCursorAfterNote, !isWriting);
            playMelody(rig, keys, hand);
            CHECK(rig.notesOn(0) == (isWriting ? std::vector{melody.back()} : std::vector{60}));
            for (int step = 1; step < stepCount; ++step)
                CHECK(rig.notesOn(step).empty());
            CHECK(rig.app.workspace.cursor() == SlotPosition{0, 0});
        });
    }
}

TEST_CASE("with C and E held, Velocity changes only C under the cursor, and G joins with the velocity of its moment")
{
    for (const auto keys : {Keys::onScreen, Keys::ofComputer, Keys::midi})
        for (const auto hasAutoStep : {true, false})
            for (const auto& way : waysOfHand()) {
                CAPTURE(static_cast<int>(keys));
                CAPTURE(hasAutoStep);
                CAPTURE(way.name);
                MixingPage rig{keys};
                rig.app.toggles.set(Toggle::moveCursorAfterNote, hasAutoStep);
                rig.down(c);
                rig.after(10);
                rig.down(e);
                rig.after(300);
                const auto old = rig.velocitiesOn(0);
                for (const auto& [when, moves] : way.from(0))
                    for (const auto& move : moves)
                        move(rig);
                const auto now = rig.app.workspace.velocity().value();
                REQUIRE(now != old.front());
                CHECK(rig.velocitiesOn(0) == std::vector{now, old.back()});
                rig.after(300);
                rig.down(g);
                rig.after(300);
                for (const auto pitch : {c, e, g}) {
                    CHECK(rig.app.workspace.cursor() == SlotPosition{0, 0});
                    rig.up(pitch);
                }
                CHECK(rig.notesOn(0) == std::vector{c, e, g});
                CHECK(rig.velocitiesOn(0) == std::vector{now, old.back(), keys == Keys::midi ? ofMidiKey : now});
                CHECK(rig.app.workspace.cursor() == SlotPosition{0, hasAutoStep ? 1 : 0});
                CHECK(rig.undoAll() == 3);
            }
}

TEST_CASE("Velocity stays when Undo or Redo takes the note at the cursor away, and shows the note when it comes back")
{
    enum class Hand { holdsKey, holdsKeyWithoutAutoStep, cameBackToNote };
    for (const auto keys : {Keys::onScreen, Keys::ofComputer, Keys::midi})
        for (const auto hand : {Hand::holdsKey, Hand::holdsKeyWithoutAutoStep, Hand::cameBackToNote})
            for (const auto& before : {Slot{Empty{}}, Slot{Stop{}}, Slot{PatternBreak{}}}) {
                CAPTURE(static_cast<int>(keys));
                CAPTURE(static_cast<int>(hand));
                CAPTURE(before.index());
                MixingPage rig{keys};
                auto& workspace = rig.app.workspace;
                const SlotPosition slot{0, 0};
                const auto slider = [&] { return workspace.velocity().value(); };
                rig.app.toggles.set(Toggle::moveCursorAfterNote, hand != Hand::holdsKeyWithoutAutoStep);
                REQUIRE(workspace.change(setSlot(0, slot, before)));
                workspace.setVelocity(Velocity{96});
                rig.down(c, 40);
                rig.after(300);
                if (hand == Hand::cameBackToNote) {
                    rig.up(c);
                    workspace.select(SlotRect::single(slot));
                }
                REQUIRE(workspace.cursor() == slot);
                const int ofNote = keys == Keys::midi ? 40 : 96;
                REQUIRE(rig.velocitiesOn(0) == std::vector{ofNote});
                const int shown = slider();
                CHECK(shown == (hand == Hand::holdsKey ? 96 : ofNote));

                rig.undo();
                CHECK(workspace.shownSlot(slot) == before);
                CHECK(slider() == shown);
                workspace.setVelocity(Velocity{70}); // No note selected, so the footer hides Velocity.
                rig.redo();
                CHECK(rig.velocitiesOn(0) == std::vector{ofNote});
                CHECK(slider() == ofNote);
                rig.undo();
                CHECK(workspace.shownSlot(slot) == before);
                CHECK(slider() == ofNote);
                rig.redo();

                workspace.clear();
                workspace.setVelocity(Velocity{70});
                rig.undo();
                CHECK(rig.velocitiesOn(0) == std::vector{ofNote});
                CHECK(slider() == ofNote);
                rig.redo(); // This time, Redo takes it away.
                CHECK(rig.velocitiesOn(0).empty());
                CHECK(slider() == ofNote);
            }
}

TEST_CASE("when the mixer opens, a held chord stays as it is, and what is played then only sounds")
{
    for (const auto keys : {Keys::onScreen, Keys::ofComputer, Keys::midi}) {
        CAPTURE(static_cast<int>(keys));
        MixingPage rig{keys};
        const auto before = rig.app.editor.song();
        rig.down(c);
        rig.after(10);
        rig.down(e);
        rig.after(300);
        REQUIRE(rig.notesOn(0) == std::vector{c, e});
        const auto withChord = rig.app.editor.song();

        rig.open("Mixer");
        rig.up(c);
        rig.up(e);
        rig.after(300);
        CHECK_FALSE(rig.isAnyKeyDown());
        rig.down(g);
        rig.after(200);
        CHECK(rig.app.workspace.hasHeldNoteOwners());
        rig.up(g);
        rig.after(200);
        CHECK_FALSE(rig.isAnyKeyDown());
        CHECK(rig.app.editor.song() == withChord);
        rig.undoAll();
        CHECK(rig.app.editor.song() == before);
    }
}

TEST_CASE("a new title in the SONG window leaves a held MIDI key in its chord")
{
    MixingPage rig{Keys::midi};
    rig.down(c);
    rig.after(300);
    rig.open("Song");
    auto& title = find<juce::TextEditor>(rig.page, "Title");
    title.grabKeyboardFocus();
    rig.type("Night bus");
    REQUIRE(rig.app.editor.song().name.ends_with("Night bus"));
    rig.type(juce::KeyPress{juce::KeyPress::escapeKey});
    rig.after(300);
    rig.down(e);
    rig.after(200);
    rig.up(c);
    rig.up(e);
    CHECK(rig.notesOn(0) == std::vector{c, e});
    CHECK(rig.app.workspace.cursor() == SlotPosition{0, 1});
}
