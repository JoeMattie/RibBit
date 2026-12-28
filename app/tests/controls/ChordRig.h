#pragma once

#include "../Messages.h"
#include "HeldLetters.h"
#include "keyboard/TwoRowLayout.h"

#include <array>
#include <map>

namespace iconsequence::test {

using Source = juce::MouseInputSource::InputSourceType;

/// C-1, E-1, G-1, B-1 and D-2. All of them are in view at the start.
inline constexpr std::array chord{48, 52, 55, 59, 62};

/// The keys in a window, with Write off at first. Fingers count from 1, and so do tracks, as on the screen.
struct ChordRig : HeldLetters {
    explicit ChordRig(bool withTwoRows = true) : HeldLetters(withTwoRows)
    {
        isGerman = false;
        window.setWantsKeyboardFocus(true); // As the real one does.
        window.grabKeyboardFocus();
    }

    ~ChordRig() // JUCE has one mouse for all windows, so it must not stay down for the next test.
    {
        for (const auto& used : places)
            window.release(keys(), time += 100, used.second, used.first);
    }

    bool hasTwoRows() { return app.toggles.isOn(Toggle::twoRowKeyboard); }
    Piano& keys() { return find<Piano>(area, hasTwoRows() ? "Two rows of keys" : "Piano keys"); }
    void cursorOnTrack(int track) { app.workspace.tapSlot({track - 1, 0}); }

    /// A finger comes down on a key, or slides there.
    void touch(int finger, int pitch) { keys().touch(finger, Pitch(pitch)); }
    void lift(int finger) { keys().lift(finger); }
    void holdFingers(int count)
    {
        for (int finger = 1; finger <= count; ++finger)
            touch(finger, chord.at(static_cast<std::size_t>(finger - 1)));
    }

    /// The mouse goes down on a key, or slides there. In the two rows, that is a key of the bottom row.
    void mouseOn(int pitch, Source source = Source::mouse)
    {
        window.press(keys(), time += 1000, places[source] = fromMiddle(pitch), source);
    }
    void mouseUp(Source source = Source::mouse) { window.release(keys(), time += 100, places[source], source); }

    /// The tracks that sound now, such as "1 2 4".
    juce::String tracksHeard()
    {
        runSteps(1); // By then, what was let go has faded.
        app.engine.takeLevels();
        run(1000);
        const auto levels = app.engine.takeLevels();
        juce::StringArray heard;
        for (int track = 1; track <= trackCount; ++track)
            if (levels.tracks.at(static_cast<std::size_t>(track - 1)) > silent)
                heard.add(juce::String(track));
        return heard.joinIntoString(" ");
    }

    /// The keys that are drawn as held, from the lowest on, such as "C-1 E-1".
    juce::String keysDown()
    {
        const auto picture = pictureOfKeys();
        const TwoRowLayout twoRows;
        const PianoLayout onePiano;
        const KeyLayout& layout = hasTwoRows() ? static_cast<const KeyLayout&>(twoRows) : onePiano;
        std::map<int, int> pixels; // Of each key.
        for (const int y : {6, picture.getHeight() - 6})
            for (int x = 0; x < picture.getWidth(); ++x)
                if (picture.getPixelAt(x, y) == look::colour::active)
                    if (const auto key =
                            layout.keyAt(juce::Point{x, y}.toFloat(), keys().firstKey(), picture.getBounds().toFloat()))
                        ++pixels[key->pitch.value()];
        juce::StringArray names;
        for (const auto& [pitch, count] : pixels)
            if (count > 2) // Or it is only the edge of its neighbour.
                names.add(piano::nameOf(Pitch(pitch)));
        return names.joinIntoString(" ");
    }

    int notesWritten()
    {
        deliverChanges();
        int notes = 0;
        for (int track = 0; track < trackCount; ++track)
            for (int step = 0; step < stepCount; ++step)
                notes += noteAt(track, step) != nullptr ? 1 : 0;
        return notes;
    }

    /// Where the key is, counted from the middle of all keys.
    juce::Point<int> fromMiddle(int pitch)
    {
        const auto place = keys().getLocalBounds().toFloat();
        const Pitch first = keys().firstKey();
        const float width = place.getWidth() / 25.0f;
        const auto key =
            hasTwoRows() ? place.withWidth(width).translated(static_cast<float>(pitch - first.value() + 1) * width, 0)
                         : piano::keyBounds(Pitch(pitch), piano::whiteKeyOf(first), 14, place);
        return key.getCentre().withY(key.getBottom() - 5).roundToInt() - keys().getLocalBounds().getCentre();
    }

private:
    juce::int64 time = 1000;
    std::map<Source, juce::Point<int>> places;
};

// What can happen while keys are held.

inline void goBehind(ChordRig& rig)
{
    rig.window.loseFocus();
    deliverMessages();
    rig.waitUntil([&rig] { return rig.tracksHeard().isEmpty(); });
}

inline void playAndStop(ChordRig& rig)
{
    rig.app.workspace.togglePlay();
    rig.runSteps(2);
    rig.app.workspace.togglePlay();
    REQUIRE_FALSE(rig.app.workspace.isPlaying());
}

inline void comeBack(ChordRig& rig)
{
    rig.window.regainFocus();
    deliverMessages();
}

inline void swapKeys(ChordRig& rig)
{
    rig.app.toggles.set(Toggle::twoRowKeyboard, !rig.hasTwoRows());
}

inline void openAnotherSong(ChordRig& rig)
{
    rig.openTwoColumns();
}

} // namespace iconsequence::test
