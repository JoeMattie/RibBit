#include "RealRig.h"
#include "files/FileThen.h"
#include "files/OpenSong.h"
#include "files/SongBrowser.h"
#include "songfile/storage/FolderReader.h"
#include "songfile/storage/FolderWork.h"
#include "songfile/storage/Places.h"
#include "songfile/storage/SongFile.h"

#include <iostream>

// Only for Windows. There, the top of a share, such as \\server\share, is a folder that the system treats in its own
// way, and there are four ways to write it. Nothing in it may get lost, whichever one leads there.

using namespace iconsequence;
using test::RealRig;
using Path = std::filesystem::path;

namespace {
enum class RunState {
    ended,
    couldNotStart,
    hung,
};

struct RunResult {
    RunState state;
    int exitCode;
    juce::String output;
};

RunResult runs(const juce::StringArray& command, int limitMs = 20'000)
{
    juce::ChildProcess process;
    const auto shown = command.joinIntoString(" ");
    if (!process.start(command)) {
        MESSAGE(shown, ": could not start");
        return {RunState::couldNotStart, 0, {}};
    }
    if (!process.waitForProcessToFinish(limitMs)) {
        process.kill();
        MESSAGE(shown, ": hung");
        return {RunState::hung, 0, {}};
    }
    const auto exitCode = static_cast<int>(process.getExitCode());
    const auto output = process.readAllProcessOutput();
    if (exitCode != 0)
        MESSAGE(shown, ": ", output);
    return {RunState::ended, exitCode, output};
}

juce::String outcome(const RunResult& result)
{
    if (result.state == RunState::couldNotStart)
        return "could not start";
    if (result.state == RunState::hung)
        return "hung";
    return result.output.trim();
}

bool isOnGitHubHostedRunner()
{
    return juce::SystemStats::getEnvironmentVariable("RUNNER_ENVIRONMENT", {}) == "github-hosted";
}

// Shares a folder of the test with the account that runs the test, for as long as this exists, only on GitHub.
struct Share {
    explicit Share(const juce::File& folder)
    {
        if (!isOnGitHubHostedRunner())
            return;
        auto user = juce::SystemStats::getLogonName();
        const auto domain = juce::SystemStats::getEnvironmentVariable("USERDOMAIN", {});
        if (domain.isNotEmpty())
            user = domain + "\\" + user;
        const auto shared = runs({"net", "share", name + "=" + folder.getFullPathName(), "/grant:" + user + ",full"});
        isThere = shared.state == RunState::ended && shared.exitCode == 0;
        canBeThere = shared.state != RunState::couldNotStart; // Also when the command hung or failed.
    }
    ~Share()
    {
        if (!canBeThere)
            return;
        const auto removed = runs({"net", "share", name, "/delete", "/y"});
        const auto asked = runs({"net", "share", name});
        if (isThere && (removed.state != RunState::ended || removed.exitCode != 0))
            FAIL_CHECK("Could not remove the share ", name, ": ", outcome(removed));
        const bool isGone = asked.state == RunState::ended && asked.exitCode != 0 && asked.output.contains("2310");
        if (!isGone)
            FAIL_CHECK("The share ", name, " is still there or could not be checked: ", outcome(asked));
        else
            std::cout << "Found out: the share of the test is gone again" << std::endl;
    }
    Share(const Share&) = delete;
    Share& operator=(const Share&) = delete;

    std::vector<Path> waysToWriteIt() const
    {
        const auto text = name.toStdString();
        return {pathOf(R"(\\localhost\)" + text), pathOf(R"(\\localhost\)" + text + R"(\)"),
                pathOf(R"(\\?\UNC\localhost\)" + text), pathOf(R"(\\?\UNC\localhost\)" + text + R"(\)")};
    }

    const juce::String name = "ribbit-test-" + juce::String::toHexString(juce::Random::getSystemRandom().nextInt64());
    bool isThere = false;
    bool canBeThere = false;
};

// What the app knows of the open song after it has opened or saved this file.
SeenFile asOpenSong(const Path& file)
{
    auto& real = realDisk();
    return {real.resolved(file), contentNow(real, file), real.numberOfDrive(file.parent_path())};
}
} // namespace

TEST_CASE("the top of a share: a song directly in it shows, opens and is saved, whichever way the share is written")
{
    const test::TemporaryFolder disk, shared;
    const Share share{shared.folder};
    if (!share.isThere) {
        REQUIRE_FALSE(isOnGitHubHostedRunner()); // On a computer that GitHub hosts, failing to share is a failure.
        MESSAGE("Not tested, because this test shares a folder only on a computer that GitHub hosts "
                "(RUNNER_ENVIRONMENT=github-hosted)");
        return;
    }
    const auto folders = disk.appFolders();
    REQUIRE(shared.folder.getChildFile("Band").createDirectory().wasOk());
    {
        RealRig rig{folders};
        rig.saveIn(shared.folder.getChildFile("Bus.rib"));
        rig.saveIn(shared.folder.getChildFile("Band/Bus.rib"));
    }
    auto& real = realDisk();
    const auto ways = share.waysToWriteIt();
    for (const auto& way : ways) {
        CAPTURE(textOf(way));
        const auto found = readFolder(real, way);
        CHECK(found.state == FolderContents::State::read);
        REQUIRE(found.songs.size() == 1);
        CHECK(textOf(found.songs.front().file.filename()) == "Bus.rib");
        CHECK(found.folders.size() == 1);
        CHECK(real.look(way) == Found::folder);
        CHECK_FALSE(real.isLink(way));
        CHECK_FALSE(folderAbove(way).has_value());

        const auto song = found.songs.front().file;
        CHECK(real.look(song) == Found::file);
        CHECK_FALSE(real.isLink(song));
        CHECK(readFolder(real, song.parent_path()).songs.size() == 1);
        CHECK(isItStillThere(real, song, fileNow(real, {}, song)) == IsItStillThere::yes);
        CHECK(nameInHome(real, way, song) == "Bus.rib"); // A home folder can be anywhere.
        CHECK(isFileInFolder(real, way, song) == true);
        for (const auto& other : ways) {
            CAPTURE(textOf(other));
            CHECK(leadsToOpenSong(real, song, asOpenSong(other / "Bus.rib")) == LeadsToOpenSong::yes);
            CHECK(leadsToOpenSong(real, song, asOpenSong(other / "Band/Bus.rib")) == LeadsToOpenSong::no);
            CHECK(real.isSameFile(way, other) == true);
        }
    }

    auto tempo = 100;
    for (const auto& way : ways) {
        CAPTURE(textOf(way));
        RealRig rig{folders};
        SongBrowser browser{rig.desk};
        browser.goToTyped(toText(textOf(way)));
        CHECK(rig.waitUntil([&] { return browser.rows().size() == 2; }));
        CAPTURE(browser.message());
        REQUIRE(browser.rows().size() == 2);
        browser.choose(browser.rows().back().path);
        browser.openChosen();
        CHECK(rig.waitUntil([&] { return rig.desk.file().getFileName() == "Bus.rib"; }));
        CHECK(rig.waitUntil([&] { return !browser.rows().empty() && browser.isOpenSong(browser.rows().back()); }));
        rig.edit(++tempo);
        rig.desk.save();
        CHECK(rig.waitUntil([&] { return !rig.desk.hasUnsavedChanges(); }));
        CHECK(rig.desk.question() == nullptr);
        const auto saved =
            openSongFile(real, pathTo(shared.folder.getChildFile("Bus.rib")), soundRulesOf(controlTable()));
        REQUIRE(saved);
        CHECK(saved.value().song.tempo == Tempo{tempo});

        rig.saveIn(rig.desk.file().getSiblingFile("Tram.rib"));
        CHECK(shared.folder.getChildFile("Tram.rib").existsAsFile());
        browser.goHome();
        CHECK(rig.waitUntil([&] { return browser.rows().size() == 3; }));
        CHECK(rig.waitUntil([&] { return browser.chosen() != nullptr && browser.isOpenSong(*browser.chosen()); }));
        browser.goUp();
        CHECK_FALSE(browser.canGoUp()); // The list of drives.
        REQUIRE(shared.folder.getChildFile("Tram.rib").deleteFile());
    }
    std::cout << "Found out: a song at the top of a real share shows, opens and is saved, with " << ways.size()
              << " ways to write the share" << std::endl;
}
