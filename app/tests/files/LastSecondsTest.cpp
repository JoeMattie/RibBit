#include "RealRig.h"
#include "files/LastSeconds.h"
#include "songfile/storage/SongFile.h"

#include <atomic>
#include <map>
#include <mutex>

using namespace iconsequence;
using test::RealRig;

// The app closes while a drive is slow or says nothing. These tests end a real process, with a real save under way.

namespace {
constexpr int never = 60'000; // The drive answers long after every test has given up.
constexpr int oldTempo = 100;
constexpr int newTempo = 133;

juce::File songIn(const AppFolders& folders)
{
    return folders.songs.getChildFile("Night bus.rib");
}

// Of a whole song file only.
std::optional<int> tempoIn(const juce::File& file)
{
    const auto opened = openSongFile(realDisk(), pathTo(file), soundRulesOf(controlTable()));
    return opened ? std::optional{opened.value().song.tempo.value()} : std::nullopt;
}

// One step of a save, such as "rename 2" for the second rename in the folder of the song, and how long it takes.
struct SlowStep {
    void makeSlow(test::DiskWithOthers& disk)
    {
        disk.beforeMakeFile = [this](const auto& path) { reached("make", path); };
        disk.beforeRename = [this](const auto&, const auto& to) {
            reached("rename", to);
            return std::nullopt;
        };
        disk.beforeRemoveOurs = [this](const auto& path) {
            reached("remove", path);
            return std::nullopt;
        };
    }
    void reached(const juce::String& kind, const std::filesystem::path& path)
    {
        if (!counts || path.parent_path() != folder)
            return;
        {
            const std::lock_guard guard(mutex);
            if (kind + " " + juce::String{++times[kind]} != name)
                return;
        }
        isUnderWay = true;
        juce::Thread::sleep(milliseconds);
    }

    const juce::String name;
    const int milliseconds;
    const std::filesystem::path folder;
    std::atomic<bool> counts = false;
    std::atomic<bool> isUnderWay = false;
    std::mutex mutex;
    std::map<juce::String, int> times;
};

// Starts one of the test cases that are skipped below in a process of its own. There, a song that was saved with the old
// tempo gets the new one, and the process ends as that test case says.
struct EndedApp {
    EndedApp(const juce::String& step, int millisecondsForStep, std::chrono::milliseconds most)
        : EndedApp("the app in its last seconds",
                   {step, juce::String{millisecondsForStep}, juce::String{static_cast<int>(most.count())}})
    {
    }
    explicit EndedApp(const juce::String& testCase, const juce::StringArray& plan = {})
    {
        {
            RealRig first{folders};
            first.edit(oldTempo);
            REQUIRE(first.app.workspace.change(renameSong("Night bus")));
            first.saveIn(songIn(folders));
        }
        const auto here = juce::File::getCurrentWorkingDirectory();
        REQUIRE(disk.folder.getChildFile("plan.txt").replaceWithText(plan.joinIntoString("\n")));
        juce::ChildProcess app;
        REQUIRE(disk.folder.setAsCurrentWorkingDirectory());
        const auto hasStarted = app.start(
            juce::StringArray{juce::File::getSpecialLocation(juce::File::currentExecutableFile).getFullPathName(),
                              "--test-case=" + testCase, "--no-skip"});
        REQUIRE(here.setAsCurrentWorkingDirectory());
        REQUIRE(hasStarted);
        const auto isClosing = [&] { return disk.folder.getChildFile("closing").exists(); };
        for (int tries = 0; tries < 6'000 && !isClosing() && app.isRunning(); ++tries)
            juce::Thread::sleep(5);
        const auto began = juce::Time::getMillisecondCounter();
        const auto hasEnded = app.waitForProcessToFinish(30'000);
        milliseconds = static_cast<int>(juce::Time::getMillisecondCounter() - began);
        if (!hasEnded)
            app.kill(); // Or reading what it said would never end.
        const auto said = app.readAllProcessOutput();
        INFO(said);
        REQUIRE(isClosing());
        REQUIRE(hasEnded);
        CHECK(app.getExitCode() == 0);
    }
    bool wasCutOff() const { return !disk.folder.getChildFile("closed").exists(); }

    test::TemporaryFolder disk;
    const AppFolders folders = disk.appFolders();
    int milliseconds = 0;
};

bool hasRecoveryCopy(const AppFolders& folders)
{
    return !folders.recovery.findChildFiles(juce::File::findFiles, true, "copy-*.song").isEmpty();
}
} // namespace

// A song is being saved when the window has gone, and the app ends as the program does it.
TEST_CASE("the app in its last seconds" * doctest::skip())
{
    const auto here = juce::File::getCurrentWorkingDirectory();
    juce::StringArray plan;
    here.getChildFile("plan.txt").readLines(plan);
    if (plan.size() < 3)
        return;
    const auto folders = test::TemporaryFolder::appFoldersIn(here);
    SlowStep slow{.name = plan[0], .milliseconds = plan[1].getIntValue(), .folder = pathTo(folders.songs)};
    {
        RealRig rig{folders, {}, [&](test::DiskWithOthers& disk) { slow.makeSlow(disk); }};
        rig.open(songIn(folders));
        rig.edit(newTempo);
        REQUIRE(rig.waitUntil([&] { return hasRecoveryCopy(folders); }, 20'000));
        slow.counts = true;
        rig.desk.save();
        REQUIRE(rig.waitUntil([&] { return slow.isUnderWay.load(); }));
        REQUIRE(here.getChildFile("closing").create());
        endAtTheLatestIn(std::chrono::milliseconds{plan[2].getIntValue()});
    } // The app waits for its files here.
    REQUIRE(here.getChildFile("closed").create());
}

// Somebody opens another song, says "Don't save", and then presses Cancel while its drive is still reading it.
TEST_CASE("the app is cut off right after Cancel" * doctest::skip())
{
    const auto here = juce::File::getCurrentWorkingDirectory();
    if (!here.getChildFile("plan.txt").exists())
        return;
    const auto folders = test::TemporaryFolder::appFoldersIn(here);
    const auto onStick = here.getChildFile("Stick/Tram.rib");
    REQUIRE(onStick.getParentDirectory().createDirectory());
    REQUIRE(songIn(folders).copyFileTo(onStick));
    RealRig rig{folders};
    rig.open(songIn(folders));
    rig.edit(newTempo);
    REQUIRE(rig.waitUntil([&] { return hasRecoveryCopy(folders); }, 20'000));
    rig.keeperDrive.stopAnswering(pathTo(onStick.getParentDirectory()));
    rig.desk.open(onStick);
    rig.answer("Don't save");
    REQUIRE(rig.waitUntil([&] { return rig.keeperDrive.isAsked(); }));
    rig.desk.stopWaiting();
    REQUIRE(here.getChildFile("closing").create());
    endProcess();
}

TEST_CASE("the app is cut off right after Cancel: the next start offers the song with all its changes")
{
    const EndedApp app{"the app is cut off right after Cancel"};
    CHECK(tempoIn(songIn(app.folders)) == oldTempo);
    RealRig next{app.folders};
    next.answer("Recover");
    CHECK(next.waitUntil([&] { return next.tempo() == Tempo{newTempo}; }));
    CHECK(next.app.editor.song().name == "Night bus");
}

TEST_CASE("the app closes while a slow drive needs 3 more seconds for a save: the song is saved as a whole")
{
    const EndedApp app{"make 1", 3'000, timeForLastFiles};
    CHECK_FALSE(app.wasCutOff());
    CHECK(app.milliseconds > 2'000);
    CHECK(tempoIn(songIn(app.folders)) == newTempo);
    RealRig next{app.folders};
    next.waitUntil([] { return false; }, 300);
    CHECK(next.desk.question() == nullptr);
}

TEST_CASE("the app closes while the drive of a save says nothing: it ends all the same, and no song is lost or cut off")
{
    juce::String step;
    std::chrono::milliseconds most{400};
    SUBCASE("before the new file is made")
    {
        step = "make 1";
    }
    SUBCASE("before the old file gives its name away")
    {
        step = "rename 1";
    }
    SUBCASE("before the new file gets the name, and for as long as it really takes")
    {
        step = "rename 2";
        most = timeForLastFiles;
    }
    SUBCASE("before the old file is removed")
    {
        step = "remove 1";
    }
    const EndedApp app{step, never, most};
    CHECK(app.wasCutOff());
    CHECK(app.milliseconds >= most.count() - 200);
    CHECK(app.milliseconds < most.count() + 10'000); // Long before the drive would answer.

    const auto song = songIn(app.folders);
    const auto isWhole = [](std::optional<int> tempo) { return tempo == oldTempo || tempo == newTempo; };
    if (song.exists()) // In the middle of the two renames, only the next start gives a file its name back.
        CHECK(isWhole(tempoIn(song)));
    RealRig next{app.folders};
    REQUIRE(next.waitUntil([&] { return song.exists(); }));
    const auto tempo = tempoIn(song);
    CHECK(isWhole(tempo));
    if (tempo != newTempo) {
        next.answer("Recover");
        CHECK(next.waitUntil([&] { return next.tempo() == Tempo{newTempo}; }));
    }
}

TEST_CASE("the app closes while the drive of a song that somebody opens says nothing: nothing waits for it")
{
    const test::TemporaryFolder disk;
    const auto folders = disk.appFolders();
    const auto onStick = disk.folder.getChildFile("Stick/Tram.rib");
    REQUIRE(onStick.getParentDirectory().createDirectory().wasOk());
    {
        RealRig first{folders};
        first.saveIn(onStick);
    }
    {
        RealRig rig{folders};
        rig.saveIn(songIn(folders));
        rig.keeperDrive.stopAnswering(pathTo(onStick.getParentDirectory()));
        rig.desk.open(onStick);
        REQUIRE(rig.waitUntil([&] { return rig.desk.waitsForDrive() != nullptr; }));
        rig.edit(newTempo);
        rig.desk.save();
        REQUIRE(rig.waitUntil([&] { return !rig.desk.hasUnsavedChanges(); }));
        auto hasEnded = false;
        rig.desk.close([&] { rig.desk.finishFiles([&] { hasEnded = true; }); });
        CHECK(rig.waitUntil([&] { return hasEnded; }));
        CHECK(rig.desk.file() == songIn(folders));
        CHECK(rig.keeperDrive.isAsked()); // And it still says nothing while the app goes.
    }
    CHECK(tempoIn(songIn(folders)) == newTempo);
}
