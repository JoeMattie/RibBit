#pragma once

#include "../controls/Rig.h"
#include "songs/SongsArea.h"

#include <string>
#include <vector>

namespace iconsequence::test {

// The mouse on the strip. Points are in the strip's own units, whatever has been scrolled.
class Mouse {
public:
    explicit Mouse(songs::SongStrip& stripToTouch) : strip(stripToTouch) {}

    void press(juce::Point<float> point);
    void dragTo(juce::Point<float> point, int milliseconds = 16);
    // Stays where it is. The app goes on hearing about it, as it does from JUCE.
    void hold(int milliseconds);
    void release();

private:
    juce::MouseEvent event(bool isDrag) const;

    songs::SongStrip& strip;
    juce::Component* touched = nullptr;
    juce::Point<float> now, pressedAt;
    juce::int64 clock = 1000, pressedTime = 0;
};

PatternId numbered(int number);

// A song that plays the patterns with these numbers. Each pattern holds one note.
Song songPlaying(const std::vector<int>& numbers);

// The songs area with the whole app behind it, but no window and no sound device.
struct SongRig : Rig {
    explicit SongRig(const std::vector<int>& numbers = {0});

    void open(const Song&);

    // The order as text, such as "00 01 01".
    std::string order() const;
    // The same, as the boxes in view show it. The gap for a dragged box is "__".
    std::string boxesInView();

    // The place on screen, or -1.
    int shown() const { return app.workspace.shownOrderIndex().value_or(-1); }

    // The mouse on a button.
    void press(const juce::String& title);
    void holdDown(const juce::String& title);
    void letGo(const juce::String& title);
    bool isGreyedOut(const juce::String& title) { return !find(area, title).isEnabled(); }
    juce::String tooltip(const juce::String& title) { return find(area, title).getTooltip(); }

    songs::PositionBox* boxInView(int place);
    juce::Point<float> middleOf(int place);
    void tap(int place);
    void drag(int from, int to);
    void selectGroup(int first, int last);

    void undo();
    void redo();

    SongsArea area{app};
    songs::SongStrip& strip;
    Mouse mouse{strip};
};

} // namespace iconsequence::test
