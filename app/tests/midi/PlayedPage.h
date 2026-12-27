#pragma once

#include "../files/QuickPage.h"
#include "PretendKeyboards.h"
#include "keyboard/ComputerKeys.h"
#include "keyboard/KeyboardArea.h"
#include "keyboard/Piano.h"
#include "shell/LastInput.h"

#include <algorithm>
#include <set>

namespace iconsequence::test {

inline constexpr int c = 48;
inline constexpr int d = 50;
inline constexpr int e = 52;
inline constexpr int g = 55;
inline constexpr int a = 57;

enum class Keys { onScreen, ofComputer, midi };

/// The whole page with Write and Auto step on, and a hand that plays on one of three kinds of keys.
struct PlayedPage : QuickPage {
    explicit PlayedPage(Keys keysToPlay) : played(keysToPlay)
    {
        LastInput::isAppInFront = [] { return true; };
        midi.plugIn("Keyboard A");
        model.openMidi(midi.inputs());
        app.workspace.keyClock = [this] { return now; };
        app.workspace.setWriting(true);
        app.toggles.set(Toggle::moveCursorAfterNote, true);
        app.toggles.setComputerKeysPlayNotes(true);
        keyboard().windowKeys().isKeyDown = [this](int letter) { return lettersDown.contains(letter); };
        hear(0.01);
    }

    /// Goes along with every letter.
    bool isShiftDown = false;

    void open(const juce::String& panel)
    {
        button(panel).onClick();
        settle();
    }

    /// Only a MIDI key brings a velocity of its own.
    void down(int pitch, int velocity = 100)
    {
        if (played == Keys::onScreen)
            partOf<Piano>(page)->touch(pitch, Pitch{pitch});
        else if (played == Keys::midi)
            midi.send("Keyboard A", keyDown(pitch, velocity));
        else {
            const auto letter = letterOf(pitch);
            lettersDown.insert(letter);
            window.getPeer()->handleKeyUpOrDown(true);
            const int shift = isShiftDown ? juce::ModifierKeys::shiftModifier : 0;
            window.getPeer()->handleKeyPress(juce::KeyPress{letter, shift, static_cast<juce::juce_wchar>(letter)});
        }
    }
    void up(int pitch)
    {
        if (played == Keys::onScreen)
            partOf<Piano>(page)->lift(pitch);
        else if (played == Keys::midi)
            midi.send("Keyboard A", keyUp(pitch));
        else {
            lettersDown.erase(letterOf(pitch));
            window.getPeer()->handleKeyUpOrDown(false);
        }
    }
    /// Letters go all at once, as they do when Cmd comes down on a Mac.
    void letGoOfAll(const std::vector<int>& pitches)
    {
        if (played == Keys::ofComputer) {
            lettersDown.clear();
            window.getPeer()->handleKeyUpOrDown(true);
        } else {
            for (const int pitch : pitches)
                up(pitch);
        }
    }
    bool isAnyKeyDown() { return partOf<Piano>(page)->hasHeldKeys() || app.workspace.hasHeldNoteOwners(); }
    void after(int milliseconds)
    {
        now += std::chrono::milliseconds{milliseconds};
        if (app.workspace.isPlaying())
            hear(milliseconds * 0.001);
        settle();
    }

    std::vector<int> notesOn(int step) const
    {
        std::vector<int> pitches;
        for (int track = 0; track < tracksInPattern; ++track)
            if (const auto* note = std::get_if<Note>(&app.workspace.shownSlot({track, step})))
                pitches.push_back(note->pitch.value());
        return pitches;
    }
    std::vector<int> velocitiesOn(int step) const
    {
        std::vector<int> velocities;
        for (int track = 0; track < tracksInPattern; ++track)
            if (const auto* note = std::get_if<Note>(&app.workspace.shownSlot({track, step})))
                velocities.push_back(note->velocity.value());
        return velocities;
    }
    /// On a Mac, Cmd lets go of every letter, so there it is the button.
    void undo()
    {
        if (played == Keys::ofComputer)
            click(placeOf(button("Undo")));
        else
            type(juce::KeyPress{'z', command, 0});
    }
    void redo()
    {
        if (played == Keys::ofComputer)
            click(placeOf(button("Redo")));
        else
            type(juce::KeyPress{'y', command, 0});
    }
    int undoAll()
    {
        int steps = 0;
        for (; app.editor.canUndo(); ++steps)
            app.workspace.undo();
        return steps;
    }

private:
    KeyboardArea& keyboard() { return *partOf<KeyboardArea>(page); }
    /// On the keyboard that this computer uses now, because the page asks the system too.
    static int letterOf(int pitch)
    {
        const auto keys = computerKeysLikeAPiano(Pitch{c}, [](char place) { return systemLetterAt(place); });
        return std::ranges::find(keys, std::optional<Key>{Pitch{pitch}}, &ComputerKey::plays)->keyCode;
    }

    const Keys played;
    std::set<int> lettersDown;
    WaitingKeys::Time now{std::chrono::seconds{20}};
    PretendKeyboards midi;
};

} // namespace iconsequence::test
