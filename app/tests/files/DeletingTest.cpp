#include "DeskRig.h"
#include "files/Paths.h"

#if !JUCE_WINDOWS
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

using namespace iconsequence;
using test::DeskRig;

namespace {
// The open song is a file and has no unsaved changes, and the person has just said yes to deleting it.
struct Deleting : DeskRig {
    Deleting()
    {
        addSong("Tram");
        saveOpenSongAs("Bus");
        desk.deleteSong(song("Bus"));
        settle();
        REQUIRE(asked().contains("Move"));
        desk.answer(0);
    }

    // Everything that could save into the file that goes, or leave the song without a question.
    void tryEverything()
    {
        desk.save();
        desk.saveAs();
        desk.newSong();
        desk.chooseAndOpen();
        desk.exportProjectFile();
        desk.deleteSong(song("Bus"));
        desk.close([this] { hasClosed = true; });
        CHECK(keeper->allSaves.empty());
        CHECK_FALSE(windows->isOpen());
        CHECK_FALSE(hasClosed);
        CHECK(desk.question() == nullptr);
    }

    bool hasClosed = false;
};
} // namespace

TEST_CASE("nothing else begins between Delete and the moment when the app knows that the file is gone")
{
    Deleting rig;
    rig.tryEverything();
    rig.keeper->deliver(); // No save runs, so the file goes to the Recycle Bin now. The answer has not arrived yet.
    rig.tryEverything();
    rig.settle();
    CHECK(rig.recycled == std::vector{rig.song("Bus")});
    CHECK(rig.keeper->allSaves.empty());
    CHECK(rig.app.editor.song().name == "New song");

    CHECK(rig.desk.hasUnsavedChanges()); // It is nowhere on the disk.
    rig.desk.close([&] { rig.hasClosed = true; });
    rig.settle();
    CHECK_FALSE(rig.hasClosed);
    CHECK(rig.asked().contains("Save changes"));
}

TEST_CASE("a song that is dropped on the page while another one is being deleted opens afterwards")
{
    Deleting rig;
    rig.desk.open(rig.song("Tram"));
    rig.keeper->deliver();
    CHECK(rig.app.editor.song().name == "New song");
    rig.settle();
    CHECK(rig.asked().contains("Save changes"));
    rig.answer("Don't save");
    CHECK(rig.app.editor.song().name == "Tram");
}

TEST_CASE("after a file could not be deleted, everything can be done again")
{
    Deleting rig;
    rig.recycleBinWorks = false;
    rig.settle();
    CHECK(rig.asked().contains("was not deleted"));
    rig.answer("OK");
    rig.edit(133);
    rig.desk.save();
    rig.settle();
    CHECK(rig.keeper->allSaves.size() == 1);
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
}

TEST_CASE("a save or an export that is tried again waits until the file of the deleted song is gone")
{
    DeskRig rig;
    const auto bus = rig.song("Bus");
    rig.addSong("Bus");
    REQUIRE(rig.app.workspace.change(renameSong("Tram")));
    rig.keeper->holdsSavesBack = true;
    SUBCASE("a save")
    {
        rig.desk.saveAs();
    }
    SUBCASE("an export")
    {
        rig.desk.exportProjectFile();
    }
    rig.settle();
    rig.windows->choose(bus);
    rig.settle();
    rig.desk.deleteSong(bus);
    rig.settle();
    REQUIRE(rig.asked().contains("Move"));
    rig.desk.answer(0);
    rig.keeper->endSaveBadly(SaveTrouble::other);
    rig.keeper->holdsSavesBack = false;
    rig.keeper->deliver();
    REQUIRE(rig.asked().contains("was not saved"));
    rig.desk.answer(0); // Try again.
    rig.keeper->deliver();
    CHECK(rig.keeper->allSaves.size() == 1);
    rig.settle();
    CHECK(rig.recycled == std::vector{bus});
    CHECK(rig.keeper->allSaves.size() == 2);
    CHECK(rig.keeper->files.contains(pathTo(bus)));
}

#if !JUCE_WINDOWS
TEST_CASE("without spare copies, nobody reads a song before it goes to the Recycle Bin")
{
    DeskRig rig;
    const auto bus = rig.song("Bus");
    REQUIRE(bus.getParentDirectory().createDirectory());
    // Whoever opens it to read has to wait until somebody else opens it to write, as for a song in the cloud.
    REQUIRE(::mkfifo(bus.getFullPathName().toRawUTF8(), 0600) == 0);
    rig.desk.deleteSong(bus);
    rig.settle();
    REQUIRE(rig.asked().contains("Move"));
    rig.desk.answer(0);
    rig.keeper->deliver();
    bool wasRead = false;
    while (rig.desk.isLookingAtDisk()) {
        if (const int writer = ::open(bus.getFullPathName().toRawUTF8(), O_WRONLY | O_NONBLOCK); writer >= 0) {
            wasRead = true; // Only while somebody reads can it be opened at once.
            ::close(writer);
        }
        test::deliverMessages();
    }
    rig.settle();
    CHECK_FALSE(wasRead);
    CHECK(rig.recycled == std::vector{bus});
}
#endif
