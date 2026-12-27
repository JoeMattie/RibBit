#pragma once

#include "DriveWait.h"
#include "LatestAnswer.h"

namespace iconsequence {

// Where new files of one kind go: into the usual folder, or into another one that the person has chosen in Settings.
//
// A choice counts for every copy of the app on this computer, so also after an update. One inside the home folder is
// kept as the way from there. So it moves along with a stick that gets another letter.
//
// While the chosen folder is not there, the usual one takes its place, and the choice stays. Nothing may ever make a
// chosen folder. Otherwise files would land in a new and empty one while the real one is on a stick in a drawer.
class ChosenFolder {
public:
    struct Places {
        juce::File usual;
        juce::File chosen = {}; // Empty while the usual one is in use.
        bool isGone = false;    // The chosen one, when the app looked last.

        const juce::File& inUse() const { return chosen == juce::File{} || isGone ? usual : chosen; }
    };

    // The files are named as in a sentence, such as "exports".
    ChosenFolder(juce::String files, juce::PropertySet&, juce::String nameOfSetting, const juce::File& home,
                 const juce::File& usual, const BrowsedDisk&);

    const juce::String files;
    juce::ChangeBroadcaster changes; // Tells its listeners about new places, a moment later.
    std::function<void()> onChoice;  // The person has chosen another folder or the usual one.
    const Places& places() const { return now; }

    // Looks whether the chosen folder is there. A drive that takes too long counts as gone until it answers. `then`
    // comes once, unless the app looks again before that.
    void look(std::function<void()> then = {});
    // The choice counts once the app has seen that it can save there. `then` hears why it cannot, or an empty text.
    void choose(const juce::File&, std::function<void(const juce::String& whyNot)> then);
    void useUsual();

    // Whether it still waits for an answer of the disk. For tests, which have to wait as well.
    bool isWorking() const { return waitForLook.isOn() || waitForTry.isOn(); }

private:
    void keep(const juce::File& chosen);
    void setGone(bool isGone);

    juce::PropertySet& settings;
    const juce::String setting;
    const juce::File home;
    const BrowsedDisk browsed;
    Places now;
    DriveWait waitForLook, waitForTry;
    LatestAnswer looking, trying; // Last, so that no answer arrives when the others are gone.
};

} // namespace iconsequence
