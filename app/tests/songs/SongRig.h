#pragma once

#include "../controls/Rig.h"
#include "songs/SongsArea.h"

#include <initializer_list>
#include <string>
#include <vector>

namespace iconsequence::test {

// The mouse on the strip. Points are in the strip's own units, whatever has been scrolled.
class Mouse {
public:
    explicit Mouse(songs::SongStrip& stripToTouch) : strip(stripToTouch) {}

    void usePen();
    juce::MouseInputSource source = juce::Desktop::getInstance().getMainMouseSource();
    void press(juce::Point<float> point, int millisecondsLater = 1000); // Later than the press before it.
    void dragTo(juce::Point<float> point, int milliseconds = 16);
    // Stays where it is. The app goes on hearing about it, as it does from JUCE.
    void hold(int milliseconds);
    void release() { releaseAt(now); }
    void releaseAt(juce::Point<float> point); // The last bit of the way comes with the release alone.

    juce::ModifierKeys held = juce::ModifierKeys::leftButtonModifier; // Buttons, and keys such as Ctrl.

private:
    juce::MouseEvent event(bool isDrag) const;

    songs::SongStrip& strip;
    juce::Component* touched = nullptr;
    juce::Point<float> now, pressedAt;
    juce::int64 clock = 1000, pressedTime = 0;
};

// The middle of a slot in the strip, as long as nothing is scrolled.
juce::Point<float> pointInStrip(OrderSlot);

PatternId numbered(int number);

// The numbers of the patterns in one column, from the first row down. An empty slot is -1.
using ColumnNumbers = std::vector<int>;

// A song with these columns. Each pattern holds one note.
Song songWithColumns(const std::vector<ColumnNumbers>&);

// The same for a song that uses only the first row.
Song songPlaying(const std::vector<int>& numbers);

// The columns as text, such as "00 00/01 --/02": the rows from the first down, without the empty ones at the end.
std::string orderAsText(const Song&);

// The songs area with the whole app behind it, but no window and no sound device.
struct SongRig : Rig {
    explicit SongRig(const std::vector<int>& numbers = {0}) : SongRig(songPlaying(numbers)) {}
    explicit SongRig(const std::vector<ColumnNumbers>& columns) : SongRig(songWithColumns(columns)) {}
    // The same for numbers written out, which would fit a Song as well.
    explicit SongRig(std::initializer_list<int> numbers) : SongRig(std::vector<int>(numbers)) {}
    explicit SongRig(std::initializer_list<std::initializer_list<int>> columns)
        : SongRig(std::vector<ColumnNumbers>(columns.begin(), columns.end()))
    {
    }
    explicit SongRig(const Song&);

    void open(const Song&);

    // The columns as text, see orderAsText().
    std::string order() const;
    // The same, as the boxes in view show it. The gap for what is dragged is "__".
    std::string boxesInView();

    // The place on screen.
    int shown() const { return app.workspace.shownPlace(); }
    // What is selected, such as "2" for the whole second column or "2:1" for the slot in its first row.
    std::string selected() const;
    // The same, as the boxes in view show it.
    std::string selectedInView();

    // The mouse on a button.
    void press(const juce::String& title, int clicks = 1); // 2 for the second click of a double click
    void holdDown(const juce::String& title, int clicks = 1);
    void letGo(const juce::String& title);
    bool isGreyedOut(const juce::String& title) { return !find(area, title).isEnabled(); }
    juce::String tooltip(const juce::String& title) { return find(area, title).getTooltip(); }

    songs::ColumnBox* columnInView(int place);
    songs::NumberFace numberInView(int place);
    songs::SlotFace slotInView(OrderSlot);

    // The number above a column, and one slot.
    juce::Point<float> middleOf(int place);
    juce::Point<float> middleOf(OrderSlot);
    template <typename Part>
    void tap(Part part)
    {
        mouse.press(middleOf(part));
        mouse.release();
        deliverChanges();
    }
    template <typename Part>
    void drag(Part from, Part to)
    {
        const auto target = middleOf(to);
        mouse.press(middleOf(from));
        mouse.dragTo(target);
        mouse.release();
        deliverChanges();
    }

    // GROUP, and then the first and the last column.
    void selectGroup(int first, int last);

    void undo();
    void redo();

    // As it reaches the strip while the mouse holds something there.
    void type(const juce::KeyPress&);

    SongsArea area{app};
    songs::SongStrip& strip;
    Mouse mouse{strip};
};

} // namespace iconsequence::test
