#pragma once

#include "core/edit/Editor.h"

#include <array>
#include <random>
#include <string>
#include <vector>

namespace iconsequence {

/// Something that somebody does while the song plays. Places count in the song of that moment.
struct Act {
    enum class Kind { play, stop, jumpToStep, tapBox, loopOff, loopPlace, loopGroup, switchRepeat, changeDevice };
    Kind kind;
    int place = 0;
    int lastPlace = 0; ///< For a group.
    int step = 0;
    int sampleRate = 0;
};

/// Somebody who changes the playing order and the patterns of a song at random, with undo and redo. Every filled
/// pattern has a tag of its own, which is the velocity of all its notes on the first of its tracks, and ends early.
class RandomArranger {
public:
    using SampleRates = std::array<int, 4>; ///< Of the devices that somebody changes between.

    explicit RandomArranger(unsigned seed, const SampleRates& ratesOfDevices = {8000, 44100, 48000, 96000});

    const Song& song() const { return editor.song(); }
    int between(int low, int high);
    bool oneIn(int chances) { return between(1, chances) == 1; }

    /// Makes one change, undo or redo. The song is sound afterwards.
    void edit();
    void undo();
    Act act();
    Act actOf(Act::Kind kind);

    /// The last things that happened, and the playing order now.
    std::string story() const;

private:
    int places() const { return static_cast<int>(song().order.size()); }
    int anyPlace() { return between(0, places() - 1); }
    PatternId anyPattern();
    OrderSlot anySlot() { return {anyPlace(), between(0, rowCount - 1)}; }
    /// One that has a pattern.
    OrderSlot anyFullSlot();
    int patternsAt(int place) const;
    void editColumns();
    void editSlots();
    void editPatterns();
    void apply(const std::string& what, const Command& command);
    /// Adds a column whose patterns have notes of their own, but not always all of them. It is one step for undo.
    void addFilledColumn(int place);
    void fillColumn(int place);
    Command fill(PatternId pattern);
    Command changeSlots(PatternId pattern);
    void write(OrderSlot slot);
    void dragPlace();
    void dragPattern(OrderSlot slot);
    void undoOrRedo();
    void tell(const std::string& what) { told.push_back(what); }

    std::mt19937 dice;
    SampleRates sampleRates;
    Editor editor;
    int lastTag = 0;
    std::vector<std::string> told;
};

} // namespace iconsequence
