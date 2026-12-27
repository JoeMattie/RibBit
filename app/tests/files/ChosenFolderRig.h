#pragma once

#include "DeskRig.h"

namespace iconsequence::test {

// Has to be there until the program ends, because nobody waits for the threads that use it.
inline DiskWithOthers& newDisk()
{
    static std::vector<std::unique_ptr<DiskWithOthers>> all;
    return *all.emplace_back(std::make_unique<DiskWithOthers>());
}

// A desk for which somebody chooses folders in Settings.
struct ChosenFolderRig : DeskRig {
    explicit ChosenFolderRig(const juce::PropertySet& settings = {},
                             std::optional<AppFolders> itsFolders = std::nullopt, DiskWithOthers& usedDisk = newDisk(),
                             int millisecondsUntilNoAnswer = 5'000)
        : DeskRig(std::make_unique<juce::PropertySet>(settings), std::move(itsFolders),
                  BrowsedDisk{.disk = usedDisk, .millisecondsUntilNoAnswer = millisecondsUntilNoAnswer}),
          chosenDisk(usedDisk)
    {
    }

    void start()
    {
        desk.start();
        settle();
    }
    ChosenFolder& songs() { return *desk.chosenFolders()[0]; }
    ChosenFolder& exports() { return *desk.chosenFolders()[1]; }
    juce::File make(const juce::String& name) const
    {
        const auto made = disk.folder.getChildFile(name);
        REQUIRE(made.createDirectory().wasOk());
        return made;
    }
    void openWindowFor(ChosenFolder& folder)
    {
        desk.chooseFolder(folder);
        settle();
        REQUIRE(windows->isOpen());
    }
    void choose(ChosenFolder& folder, const juce::File& chosen)
    {
        openWindowFor(folder);
        windows->choose(chosen);
        settle();
    }

    DiskWithOthers& chosenDisk; // Only for the folders in Settings and what the SONG window shows.
};

} // namespace iconsequence::test
