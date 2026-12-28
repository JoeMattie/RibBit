#pragma once

#include "../TimeGoesBy.h"
#include "DeskRig.h"
#include "files/Paths.h"

namespace iconsequence::test {

// Has to be there until the program ends, because nobody waits for the threads that use it.
inline DiskWithOthers& newDisk()
{
    static std::vector<std::unique_ptr<DiskWithOthers>> all;
    return *all.emplace_back(std::make_unique<DiskWithOthers>());
}

// A folder whose drive can stop answering, until the test lets it go on.
class SlowFolder {
public:
    SlowFolder(DiskWithOthers& disk, const juce::File& folder)
    {
        disk.isOut = [state = state, folder](const auto& path) {
            if (!liesIn(fileOf(path), folder))
                return false;
            ++state->timesAsked;
            state->mayGo.wait();
            return false;
        };
        answer();
    }
    ~SlowFolder() { answer(); }
    SlowFolder(const SlowFolder&) = delete;
    SlowFolder& operator=(const SlowFolder&) = delete;

    void stop() { state->mayGo.reset(); }
    void answer() { state->mayGo.signal(); }
    int timesAsked() const { return state->timesAsked; }

private:
    struct State {
        juce::WaitableEvent mayGo{true};
        std::atomic<int> timesAsked = 0;
    };
    std::shared_ptr<State> state = std::make_shared<State>(); // The other thread can need it for longer than this.
};

// A desk for which somebody chooses folders in Settings.
struct ChosenFolderRig : DeskRig {
    explicit ChosenFolderRig(const juce::PropertySet& settings = {},
                             std::optional<AppFolders> itsFolders = std::nullopt, DiskWithOthers& usedDisk = newDisk())
        : DeskRig(std::make_unique<juce::PropertySet>(settings), std::move(itsFolders), BrowsedDisk{.disk = usedDisk}),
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

    // The drive has not answered for so long that the app goes on without it.
    void waitInVain()
    {
        letTimeGoBy(6000);
        settle();
    }
    // For what a slow folder holds up. settle() would wait for its answer.
    void waitFor(const std::function<bool()>& isDone)
    {
        const auto start = juce::Time::getMillisecondCounter();
        while (!isDone() && juce::Time::getMillisecondCounter() - start < 4000) {
            keeper->deliver();
            deliverMessages();
            juce::Thread::sleep(1);
        }
        CHECK(isDone());
    }

    DiskWithOthers& chosenDisk; // Only for the folders in Settings and what the SONG window shows.
};

} // namespace iconsequence::test
