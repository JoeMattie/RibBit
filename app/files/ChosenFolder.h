#pragma once

#include "DriveWait.h"
#include "LatestAnswer.h"

#include <filesystem>

namespace iconsequence {

// Whether `inner` is in `outer`, at any depth, in another upper or lower case. It also reads Windows paths on a Mac,
// so that a test there can check another drive.
bool isFolderInside(const std::filesystem::path& inner, const std::filesystem::path& outer);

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
    std::function<void()> takesLong; // The disk has not answered at once. Somebody may be waiting for it.
    std::function<void()> onLook;    // It has looked, or there is another choice.
    juce::String whyNotInUsual;      // Why nobody can choose a folder inside the usual one. Empty when that is fine.
    // Nobody can choose the usual folder of this one either. Its list can show the folders in there as its own, and
    // whoever renames one of them there would take these files along.
    const ChosenFolder* otherList = nullptr;
    const Places& places() const { return now; }

    // Looks whether the chosen folder is there. A drive that takes too long counts as gone until it answers. `then`
    // comes once, also when the person chooses another folder meanwhile.
    void look(std::function<void()> then = {});
    // The same before new files go there. It does not wait again for a drive that still owes an answer.
    void lookBeforeUse(std::function<void()> then);
    // The choice counts once the app has seen that it can save there. `then` hears why it cannot, or an empty text.
    void choose(const juce::File&, std::function<void(const juce::String& whyNot)> then);
    void useUsual();

    // Whether it still waits for an answer of the disk. For tests, which have to wait as well.
    bool isWorking() const { return waitForLook.isOn() || waitForTry.isOn(); }

private:
    void keep(const juce::File& chosen);
    void found(bool isGone);
    void hasLooked();

    juce::PropertySet& settings;
    const juce::String setting;
    const juce::File home;
    const BrowsedDisk browsed;
    Places now;
    std::vector<std::function<void()>> afterLook;
    DriveWait waitForLook, waitForTry;
    LatestAnswer looking, trying; // Last, so that no answer arrives when the others are gone.
};

} // namespace iconsequence
