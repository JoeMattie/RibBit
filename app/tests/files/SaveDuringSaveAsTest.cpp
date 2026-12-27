#include "QuickPage.h"
#include "RealRig.h"
#include "files/SongWindow.h"

#include <atomic>

// A drive can need seconds for a Save as. Whoever saves again meanwhile means the new file. The old one is what they
// wanted to keep.

using namespace iconsequence;
using test::DeskRig;

namespace {
// Bus is saved with a tempo of 97. With 133 it is just being saved as Tram, and by now the tempo is 144.
template <typename Rig>
struct DuringSaveAs : Rig {
    DuringSaveAs()
    {
        this->addSong("Ferry");
        this->edit(97);
        this->saveOpenSongAs("Bus");
        this->edit(133);
        this->keeper->holdsSavesBack = true;
        this->desk.saveAs();
        this->settle();
        this->windows->choose(this->song("Tram"));
        this->settle();
        this->edit(144);
        REQUIRE(this->keeper->isSaving());
    }

    Tempo tempoIn(const juce::String& name) { return this->keeper->files.at(pathTo(this->song(name))).song.tempo; }
    void saveAsWorks()
    {
        this->keeper->holdsSavesBack = false;
        this->keeper->endSaveWell();
        this->settle();
    }
    void isAllInNewFile()
    {
        CHECK(this->desk.file() == this->song("Tram"));
        CHECK_FALSE(this->desk.hasUnsavedChanges());
        CHECK(tempoIn("Tram") == Tempo{144});
        CHECK(tempoIn("Bus") == Tempo{97});
    }
};
} // namespace

TEST_CASE("Save during a Save as waits for it and goes into the new file, however somebody saves")
{
    DuringSaveAs<test::QuickPage> rig;
    const juce::KeyPress saveKey{'s', juce::ModifierKeys::commandModifier, 0};
    const auto clickSave = [&] { rig.click(rig.placeOf(rig.button("Save"))); };
    SUBCASE("the Save button")
    {
        clickSave();
    }
    SUBCASE("the keys")
    {
        rig.type(saveKey);
    }
    SUBCASE("the keys twice, and then the button")
    {
        rig.type(saveKey);
        rig.type(saveKey);
        clickSave();
    }
    SUBCASE("Save in the SONG window")
    {
        rig.click(rig.placeOf(rig.button("Song")));
        auto* window = test::partOf<SongWindow>(rig.page);
        REQUIRE(window != nullptr);
        rig.click(rig.placeOf(test::PageRig::button(*window, "Save")));
    }
    CHECK(rig.keeper->allSaves.size() == 1); // Only the Save as. Nothing else is on its way.
    CHECK_FALSE(rig.windows->isOpen());
    rig.saveAsWorks();
    CHECK(rig.keeper->allSaves.size() > 1);
    rig.isAllInNewFile();
}

TEST_CASE("Save during a Save as that fails: the app says so, the old file stays, and so do the changes")
{
    DuringSaveAs<DeskRig> rig;
    rig.desk.save();
    rig.settle();
    rig.keeper->holdsSavesBack = false;
    rig.keeper->endSaveBadly(SaveTrouble::driveIsFull, "The drive is full.");
    rig.settle();
    CHECK(rig.asked() == questions::quoted("Tram.rib") + " was not saved.");
    CHECK(rig.keeper->allSaves.size() == 1);
    SUBCASE("Cancel")
    {
        rig.answer("Cancel");
        CHECK(rig.desk.question() == nullptr);
        CHECK(rig.keeper->allSaves.size() == 1);
        CHECK(rig.desk.file() == rig.song("Bus"));
        CHECK(rig.desk.hasUnsavedChanges());
        CHECK(rig.app.editor.song().tempo == Tempo{144});
        CHECK(rig.tempoIn("Bus") == Tempo{97});
    }
    SUBCASE("Try again")
    {
        rig.answer("Try again");
        rig.isAllInNewFile();
    }
}

TEST_CASE("Save in the question at New, Open and closing the app goes into the new file of a Save as that still runs")
{
    enum class Way { newSong, open, close };
    for (const auto way : {Way::newSong, Way::open, Way::close})
        for (const auto isSavePressedToo : {false, true}) {
            CAPTURE(static_cast<int>(way));
            CAPTURE(isSavePressedToo);
            DuringSaveAs<DeskRig> rig;
            auto hasClosed = false;
            if (isSavePressedToo)
                rig.desk.save();
            if (way == Way::newSong)
                rig.desk.newSong();
            else if (way == Way::open)
                rig.desk.open(rig.song("Ferry"));
            else
                rig.desk.close([&] { hasClosed = true; });
            rig.settle();
            rig.saveAsWorks();
            CHECK(rig.tempoIn("Bus") == Tempo{97});
            REQUIRE(rig.asked().contains("Save changes"));
            rig.answer("Save");
            CHECK(rig.tempoIn("Tram") == Tempo{144});
            CHECK(rig.tempoIn("Bus") == Tempo{97});
            CHECK(hasClosed == (way == Way::close));
            CHECK((rig.app.editor.song() == makeNewSong()) == (way == Way::newSong));
            CHECK((rig.app.editor.song().name == "Ferry") == (way == Way::open));
        }
}

TEST_CASE("a second Save while the first one still runs asks for no other name")
{
    DeskRig rig;
    rig.edit(97);
    rig.keeper->holdsSavesBack = true;
    rig.desk.save();
    rig.settle();
    rig.windows->choose(rig.song("Bus"));
    rig.settle();
    rig.desk.save();
    rig.settle();
    CHECK_FALSE(rig.windows->isOpen());
    rig.keeper->holdsSavesBack = false;
    rig.keeper->endSaveWell();
    rig.settle();
    CHECK_FALSE(rig.windows->isOpen());
    CHECK(rig.desk.file() == rig.song("Bus"));
}

TEST_CASE("Save during a Save as to a slow drive leaves the real old file as it was, byte for byte")
{
    const test::TemporaryFolder disk;
    const auto folders = disk.appFolders();
    const auto bus = folders.songs.getChildFile("Bus.rib"), tram = disk.folder.getChildFile("Stick/Tram.rib");
    REQUIRE(tram.getParentDirectory().createDirectory().wasOk());
    std::atomic<bool> isSlow = false, isAsked = false;
    test::RealRig rig{folders, {}, [&, stick = pathTo(tram.getParentDirectory())](auto& keeperDisk) {
                          keeperDisk.beforeMakeFile = [&, stick](const std::filesystem::path& file) {
                              if (file.parent_path() != stick)
                                  return;
                              isAsked = true;
                              while (isSlow)
                                  juce::Thread::sleep(1);
                          };
                      }};
    struct Answers { // Before the rig goes, which waits for the drive.
        ~Answers() { isSlow = false; }
        std::atomic<bool>& isSlow;
    } const answers{isSlow};
    rig.edit(97);
    rig.saveIn(bus);
    const auto busBefore = bus.loadFileAsString();
    const auto dateBefore = bus.getLastModificationTime();

    isSlow = true;
    rig.desk.saveAs();
    REQUIRE(rig.waitUntil([&] { return rig.windows->isOpen(); }));
    rig.windows->choose(tram);
    REQUIRE(rig.waitUntil([&] { return isAsked.load(); }));
    rig.edit(144);
    rig.desk.save();
    rig.waitUntil([] { return false; }, 50);
    isSlow = false;
    CHECK(rig.waitUntil([&] { return rig.desk.file() == tram && !rig.desk.hasUnsavedChanges(); }));
    CHECK(tram.loadFileAsString().contains("144"));
    CHECK(bus.loadFileAsString() == busBefore);
    CHECK(bus.getLastModificationTime() == dateBefore);
    CHECK(rig.desk.question() == nullptr);
}
