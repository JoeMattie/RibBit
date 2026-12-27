#include "../AtGitHub.h"
#include "RealRig.h"
#include "files/FileThen.h"
#include "files/SongBrowser.h"
#include "songfile/storage/FolderReader.h"
#include "songfile/storage/FolderWork.h"
#include "songfile/storage/Places.h"
#include "songfile/storage/SongFile.h"

// Only for Windows. There, the top of a share, such as \\server\share, is a folder that the system treats in its own way,
// and there are four ways to write it. Nothing in it may get lost, whichever one leads there.

using namespace iconsequence;
using test::RealRig;
using Path = std::filesystem::path;

namespace {
bool runs(const juce::StringArray& command)
{
    juce::ChildProcess process;
    if (!process.start(command))
        return false;
    const auto said = process.readAllProcessOutput();
    const auto hasWorked = process.waitForProcessToFinish(20'000) && process.getExitCode() == 0;
    if (!hasWorked)
        MESSAGE(command.joinIntoString(" "), ": ", said);
    return hasWorked;
}

// This computer shares a folder of the test with itself, for as long as this exists. Only an administrator can do that.
struct Share {
    explicit Share(const juce::File& folder)
        : isThere(runs({"net", "share", name + "=" + folder.getFullPathName(), "/grant:everyone,full"}))
    {
    }
    ~Share()
    {
        if (isThere)
            runs({"net", "share", name, "/delete", "/y"});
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
    const bool isThere;
};
} // namespace

TEST_CASE("the top of a share: a song directly in it shows, opens and is saved, whichever way the share is written")
{
    const test::TemporaryFolder disk, shared;
    const Share share{shared.folder};
    if (!share.isThere) {
        REQUIRE_FALSE(test::isAtGitHub()); // Nobody would see there that this was left out.
        MESSAGE("Not tested, because only an administrator can share a folder of this computer");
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
            CHECK(leadsToOpenSong(real, song, real.resolved(other / "Bus.rib")) == LeadsToOpenSong::yes);
            CHECK(leadsToOpenSong(real, song, real.resolved(other / "Band/Bus.rib")) == LeadsToOpenSong::no);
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
        const auto saved = openSongFile(real, pathTo(shared.folder.getChildFile("Bus.rib")), soundRulesOf(controlTable()));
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
}
