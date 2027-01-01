// Keys that stay down while something else changes: the shortcut that they were pressed for, a modifier, what the
// letters do, or the language of the keyboard. All of it goes through the whole page, because most shortcuts are used
// up before the left shelf or the piano is asked.

#include "../files/QuickPage.h"
#include "PretendKeyboards.h"
#include "controls/LeftShelf.h"
#include "keyboard/ComputerKeyboard.h"
#include "keyboard/ComputerKeys.h"
#include "keyboard/KeyboardArea.h"
#include "keyboard/Piano.h"

#include <algorithm>
#include <array>
#include <optional>
#include <set>
#include <string_view>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

constexpr auto shift = juce::ModifierKeys::shiftModifier;

/// What the letters do. With both off, they press buttons of the shelf.
struct Letters {
    bool playNotes = false;
    bool asKeytar = false;
};

/// The key at a place, as JUCE reports it on the keyboard that this computer uses now.
juce::KeyPress keyAt(char place, int modifiers = 0)
{
    const auto key = keyAtPlace(place, [](char at) { return systemLetterAt(at); });
    const auto text = modifiers == 0 ? static_cast<juce::juce_wchar>(systemLetterAt(place)) : juce::juce_wchar{};
    return {key.keyCode, modifiers, text};
}

/// Write is on. Two notes are selected, so that every letter of the shelf has something to do.
struct HeldKeysPage : QuickPage {
    HeldKeysPage(Letters letters, bool reportsLikeMac) : isMac(reportsLikeMac)
    {
        app.workspace.setWriting(true);
        REQUIRE(app.editor.apply(setInstrumentDrum(InstrumentNumber{1}, false)).ok());
        use(letters);
        selectNotesOn(1);
        app.workspace.copy();
        for (int step = 0; step < 8; ++step) // Enough to undo while the key is held. The two notes have to stay.
            put(3, step, noteWith(48));
        saveOpenSongAs("Bus"); // So that Save asks for no name.
        for (auto* keys : {&partOf<FilesArea>(page)->windowKeys(), &partOf<LeftShelf>(page)->windowKeys(),
                           &partOf<KeyboardArea>(page)->windowKeys()}) {
            keys->isKeyDown = [this](int code) { return down.contains(code); };
            keys->isRepeat = [this] { return isRepeating; };
        }
    }

    void use(Letters letters)
    {
        app.toggles.set(Toggle::twoRowKeyboard, letters.asKeytar);
        app.toggles.setComputerKeysPlayNotes(letters.playNotes);
        inUse = letters;
        settle();
    }
    void selectNotesOn(int track)
    {
        put(track, 4, noteWith(60));
        put(track, 5, noteWith(64));
        app.workspace.select(SlotRect::spanning({track, 4}, {track, 5}));
        settle();
    }

    void press(const juce::KeyPress& key)
    {
        isRepeating = false;
        report(key);
    }
    void repeat(const juce::KeyPress& key)
    {
        isRepeating = true;
        for (int again = 0; again < 3; ++again)
            report(key);
    }
    void letGo()
    {
        down.clear();
        window.getPeer()->handleKeyUpOrDown(false);
        settle();
    }
    /// Shift, Ctrl, Alt or Cmd goes down or up. On a Mac, JUCE then forgets which other keys are held.
    void changeModifier(bool goesDown)
    {
        if (isMac)
            down.clear();
        window.getPeer()->handleKeyUpOrDown(isMac || goesDown);
        settle();
    }

    bool sounds() { return partOf<Piano>(page)->hasHeldKeys(); }
    const Song& songNow() const { return app.editor.song(); }

    /// Whether a new press of this key does what the page has for it now, and nothing else.
    bool actsOnNewPress(const juce::KeyPress& key)
    {
        constexpr int emptyTrack = 6;
        letGo();
        selectNotesOn(emptyTrack);
        const Song before = songNow();
        press(key);
        const bool changes = songNow() != before, plays = sounds();
        letGo();
        const bool shouldPlay = inUse.playNotes && isInRowsOfPiano(key);
        const bool shouldPressButton = !inUse.playNotes && isInRowsOfShelf(key);
        return plays == shouldPlay && changes == (shouldPlay || shouldPressButton); // What plays is written, too.
    }

private:
    void report(const juce::KeyPress& key)
    {
        down.insert(key.getKeyCode());
        window.getPeer()->handleKeyUpOrDown(true);
        window.getPeer()->handleKeyPress(key);
        if (isMac && key.getModifiers().isCommandDown()) { // JUCE says so right after the press.
            down.erase(key.getKeyCode());
            window.getPeer()->handleKeyUpOrDown(false);
        }
        settle();
    }
    bool isInRowsOfPiano(const juce::KeyPress& press) const
    {
        const auto letterAt = [](char place) { return systemLetterAt(place); };
        const auto keys =
            inUse.asKeytar ? computerKeysForTwoRows(Pitch{48}, letterAt) : computerKeysLikeAPiano(Pitch{48}, letterAt);
        return std::ranges::any_of(keys, [&](const auto& key) { return key.plays && key.isPressedBy(press); });
    }
    static bool isInRowsOfShelf(const juce::KeyPress& press)
    {
        const auto letterAt = [](char place) { return systemLetterAt(place); };
        return std::ranges::any_of(std::string_view{"QWASDFGZXCVB"},
                                   [&](char place) { return keyAtPlace(place, letterAt).isPressedBy(press); });
    }

    const bool isMac;
    bool isRepeating = false; ///< What the system says about a key press.
    std::set<int> down;       ///< The keys that JUCE takes for held.
    Letters inUse;
};

constexpr std::array everyUse{Letters{}, Letters{.playNotes = true}, Letters{.playNotes = true, .asKeytar = true}};

} // namespace

TEST_CASE("Scale only maps computer and MIDI keys to the same Keytar rows at both page sizes")
{
    for (const auto& [width, height] : {std::pair{960, 600}, {1280, 800}}) {
        CAPTURE(width);
        HeldKeysPage rig({.playNotes = true, .asKeytar = true}, true);
        rig.page.setSize(width, height);
        PretendKeyboards midi;
        midi.plugIn("Keyboard A");
        rig.model.openMidi(midi.inputs());
        rig.app.toggles.setRootAndScale({.root = 2, .scale = Scale::minor});
        click(rig.page, "Scale only");
        rig.app.toggles.set(Toggle::moveCursorAfterNote, true);
        rig.app.workspace.tapSlot({0, 0});
        int step = 0;
        const auto check = [&](char place, std::optional<int> number, int pitch) {
            CAPTURE(place);
            rig.press(keyAt(place));
            rig.letGo();
            CHECK(rig.pitchAt(0, step) == Pitch(pitch));
            ++step;
            if (number) {
                midi.send("Keyboard A", keyDown(*number));
                midi.send("Keyboard A", keyUp(*number));
                CHECK(rig.pitchAt(0, step) == Pitch(pitch));
                ++step;
            }
        };
        check('Z', 48, 48);
        check('X', 50, 50);
        check('C', 52, 52);
        check('V', 53, 53);
        check('A', std::nullopt, 52);
        check('S', 49, 53);
        check('D', 51, 55);
        check('G', 54, 58);

        rig.app.toggles.setRootAndScale({.root = 2, .scale = Scale::major});
        click(rig.page, "Octave up");
        check('Z', 48, 61);
        check('S', 49, 66);
        click(rig.page, "Scale only");
        check('X', 50, 61);
        check('D', 51, 66);
    }
}

TEST_CASE("a key that went down for a shortcut does nothing more once Ctrl, Cmd or Shift is up, until a new press")
{
    struct Shortcut {
        char letter;
        int modifiers;
    };
    constexpr std::array shortcuts{Shortcut{'Z', command},         Shortcut{'Y', command}, Shortcut{'X', command},
                                   Shortcut{'C', command},         Shortcut{'V', command}, Shortcut{'A', command},
                                   Shortcut{'S', command},         Shortcut{'A', shift},   Shortcut{'Z', shift},
                                   Shortcut{'Z', command | shift}};
    for (const auto letters : everyUse)
        for (const bool isMac : {true, false})
            for (const auto& [letter, modifiers] : shortcuts) {
                CAPTURE(letters.playNotes);
                CAPTURE(letters.asKeytar);
                CAPTURE(isMac);
                CAPTURE(letter);
                CAPTURE(modifiers);
                HeldKeysPage rig(letters, isMac);
                const juce::KeyPress shortcut{letter, modifiers, 0};
                const juce::KeyPress alone{letter, {}, static_cast<juce::juce_wchar>(letter + ('a' - 'A'))};

                rig.changeModifier(true);
                rig.press(shortcut);
                rig.repeat(shortcut);
                const Song after = rig.songNow();
                const bool canRedo = rig.app.editor.canRedo();
                rig.changeModifier(false);
                rig.repeat(alone);
                CHECK(rig.songNow() == after);
                CHECK(rig.app.editor.canRedo() == canRedo);
                CHECK_FALSE(rig.sounds());
                CHECK(rig.actsOnNewPress(alone));
            }
}

TEST_CASE("a hotkey that is held acts once, also when Shift, Ctrl, Alt or Cmd is tapped meanwhile")
{
    for (const bool isMac : {true, false})
        for (const int modifier : {shift, juce::ModifierKeys::ctrlModifier, juce::ModifierKeys::altModifier, command})
            for (const char place : {'D', 'G'}) { // No shortcut has their letters.
                CAPTURE(isMac);
                CAPTURE(modifier);
                CAPTURE(place);
                HeldKeysPage rig({}, isMac);
                const Song before = rig.songNow();
                rig.press(keyAt(place));
                const Song after = rig.songNow();
                REQUIRE(after != before);
                rig.repeat(keyAt(place));
                rig.changeModifier(true);
                rig.repeat(keyAt(place, modifier));
                rig.changeModifier(false);
                rig.repeat(keyAt(place));
                CHECK(rig.songNow() == after);
                CHECK(rig.actsOnNewPress(keyAt(place)));
            }
}

TEST_CASE("a key that is held while Computer or Keytar is switched does nothing more until a new press")
{
    for (const auto before : everyUse)
        for (const auto after : everyUse)
            for (const bool isMac : {true, false})
                for (const char place : {'Z', 'F'}) { // F plays only as a Keytar.
                    CAPTURE(before.playNotes);
                    CAPTURE(before.asKeytar);
                    CAPTURE(after.playNotes);
                    CAPTURE(after.asKeytar);
                    CAPTURE(isMac);
                    CAPTURE(place);
                    if (before.playNotes == after.playNotes && before.asKeytar == after.asKeytar)
                        continue;
                    HeldKeysPage rig(before, isMac);
                    REQUIRE(rig.actsOnNewPress(keyAt(place)));
                    rig.press(keyAt(place));
                    rig.use(after);
                    const Song song = rig.songNow();
                    rig.repeat(keyAt(place));
                    CHECK(rig.songNow() == song);
                    CHECK_FALSE(rig.sounds());
                    CHECK(rig.actsOnNewPress(keyAt(place)));
                }
}

TEST_CASE("a key that is held while the keyboard changes its language does nothing under its new letter")
{
    for (const auto letters : everyUse)
        for (const bool isMac : {true, false}) {
            CAPTURE(letters.playNotes);
            CAPTURE(letters.asKeytar);
            CAPTURE(isMac);
            HeldKeysPage rig(letters, isMac);
            const auto now = keyAt('Z'), afterwards = keyAt('C');
            rig.press(now);
            const Song song = rig.songNow();
            const auto* piano = partOf<Piano>(rig.page);
            const bool plays = piano->hasHeldKeys();
            CHECK(plays == letters.playNotes);
            rig.repeat(afterwards);
            CHECK(rig.songNow() == song);
            CHECK(piano->hasHeldKeys() == plays);
            CHECK(rig.actsOnNewPress(afterwards));
        }
}

TEST_CASE("what somebody types for a title, an author, a folder or a sound presses no button of the shelf")
{
    constexpr std::string_view places = "12345ASDFGZXCVB";
    const juce::String nameOfSound = "Name of the sound";
    for (const auto& field : {juce::String{"Title"}, juce::String{"Author"}, juce::String{"Path"}, nameOfSound}) {
        CAPTURE(field);
        HeldKeysPage rig({}, false);
        rig.button(field == nameOfSound ? "Edit" : "Song").onClick();
        rig.settle();
        if (field == nameOfSound) {
            PageRig::button(*partOf<LargePanel>(rig.page), "Save as").onClick();
            rig.settle();
        }
        auto& line = find<juce::TextEditor>(rig.page, field);
        line.grabKeyboardFocus();
        REQUIRE(line.hasKeyboardFocus(false));
        line.selectAll();

        const auto patterns = rig.songNow().patterns;
        juce::String typed;
        for (const char place : places) {
            typed += static_cast<juce::juce_wchar>(systemLetterAt(place));
            rig.press(keyAt(place));
            rig.letGo();
        }
        using Key = juce::KeyPress;
        for (const int code : {Key::F1Key, Key::F2Key, Key::F3Key, Key::F4Key}) {
            rig.press(Key{code});
            rig.letGo();
        }
        CHECK(line.getText() == typed);
        CHECK(rig.songNow().patterns == patterns);
        CHECK_FALSE(rig.app.workspace.isPlaying());
        CHECK_FALSE(rig.app.workspace.isLooping());
    }
}
