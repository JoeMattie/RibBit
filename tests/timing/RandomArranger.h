#pragma once

#include "core/model/Song.h"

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

/// Somebody who changes the playing order and the patterns of a song at random, with undo and redo. Every
/// pattern has a tag of its own, which is the velocity of all its notes on track 1, and ends early.
class RandomArranger {
public:
    explicit RandomArranger(unsigned seed);

    const Song& song() const { return current; }
    int between(int low, int high);
    bool oneIn(int chances) { return between(1, chances) == 1; }

    /// Makes one change, undo or redo. The song is sound afterwards.
    void edit();
    /// Every place of the group that loops was deleted. The app then has to send other options.
    bool lostGroup() const;
    /// Call it for every block: from now on, the group has all places from its first to its last one.
    void heardBlock();
    Act act();
    Act actOf(Act::Kind kind);

    /// The last things that happened, and the playing order now.
    std::string story() const;

private:
    int places() const { return static_cast<int>(current.order.size()); }
    int anyPlace() { return between(0, places() - 1); }
    PatternId anyPattern();
    PatternId addPattern();
    void fill(Pattern& pattern);
    void insertPlace(PatternId pattern);
    void deletePlace();
    void movePlace();
    void changePlace();
    void removePattern();
    void changeSlots();
    void changeTiming();
    void undoOrRedo();
    void rememberGroup(int first, int last);
    void tell(const std::string& what) { told.push_back(what); }

    std::mt19937 dice;
    Song current;
    std::vector<Song> past;
    int now = 0;
    std::vector<Identity> group;
    int lastTag = 0;
    std::vector<std::string> told;
};

} // namespace iconsequence
