#include "FileToDelete.h"
#include "files/Paths.h"
#include "files/RecycleBin.h"

#include <atomic>
#include <memory>
#include <thread>

// Only for Windows, with its real Recycle Bin. A Mac says so itself when a file cannot go to the Trash.

using namespace iconsequence;
using test::FileToDelete;

namespace {
// On a thread of its own, as in the app.
bool isGoneAfterDeleting(const juce::File& file)
{
    bool isGone = false;
    std::thread{[&] {
        waitUntilFree(pathTo(file));
        isGone = moveToRecycleBin(pathTo(file));
    }}.join();
    return isGone;
}
} // namespace

TEST_CASE("a deleted song is in the Recycle Bin")
{
    const FileToDelete song;
    REQUIRE(song.inTheBin().isEmpty());
    CHECK(isGoneAfterDeleting(song.file));
    CHECK_FALSE(song.file.exists());
    CHECK(song.inTheBin().size() == 1);
}

TEST_CASE("a song that another program has open stays in its place, and goes once it is free")
{
    const FileToDelete song;
    {
        const juce::FileOutputStream writer{song.file};
        REQUIRE(writer.openedOk());
        CHECK_FALSE(isGoneAfterDeleting(song.file));
    }
    CHECK(song.isThere());
    CHECK(isGoneAfterDeleting(song.file));
}

TEST_CASE("a song that another program lets go of soon is deleted")
{
    const FileToDelete song;
    auto writer = std::make_unique<juce::FileOutputStream>(song.file);
    REQUIRE(writer->openedOk());
    std::atomic<bool> isGone = false;
    std::thread deleting{[&] { isGone = isGoneAfterDeleting(song.file); }};
    juce::Thread::sleep(300); // Without waiting, Windows has said no long before.
    writer.reset();
    deleting.join();
    CHECK(isGone);
    CHECK(song.inTheBin().size() == 1);
}

TEST_CASE("a song on another computer stays in its place, because no Recycle Bin takes it")
{
    const FileToDelete song;
    // The same file, reached through the network. Only an administrator of this computer can.
    const juce::File there{"\\\\localhost\\" + song.file.getFullPathName().replaceFirstOccurrenceOf(":", "$")};
    if (!there.existsAsFile()) {
        REQUIRE_FALSE(test::isAtGitHub()); // Nobody would see there that this was left out.
        MESSAGE("Not tested, because this computer does not let us in through the network");
        return;
    }
    CHECK_FALSE(isGoneAfterDeleting(there));
    CHECK(song.isThere());
}

TEST_CASE("a song that is gone already counts as deleted")
{
    const FileToDelete song;
    REQUIRE(song.file.deleteFile());
    CHECK(isGoneAfterDeleting(song.file));
}
