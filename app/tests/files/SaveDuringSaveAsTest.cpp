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

TEST_CASE("Save during a Save as is not lost when somebody opens the window for the name once more and cancels it")
{
    DuringSaveAs<DeskRig> rig;
    rig.desk.save();
    rig.desk.saveAs();
    rig.settle();
    REQUIRE(rig.windows->isOpen());
    rig.windows->cancel();
    rig.settle();
    rig.saveAsWorks();
    rig.isAllInNewFile();
}

TEST_CASE("Save during a Save as is not lost when somebody cancels Overwrite meanwhile")
{
    DuringSaveAs<DeskRig> rig;
    DeskRig::putOnDisk(rig.song("Ferry"), "ferry");
    rig.desk.save();
    rig.desk.overwrite(rig.song("Ferry"), {});
    rig.settle();
    rig.answer("Cancel");
    rig.saveAsWorks();
    rig.isAllInNewFile();
}

TEST_CASE("Save during the first Save as of a new song is not lost when somebody cancels a second Save as")
{
    DeskRig rig;
    const auto song = rig.song("Tram");
    rig.edit(133);
    rig.keeper->holdsSavesBack = true;
    rig.desk.saveAs();
    rig.settle();
    rig.windows->choose(song);
    rig.settle();
    rig.edit(144);
    rig.desk.save();
    rig.desk.saveAs();
    rig.settle();
    REQUIRE(rig.windows->isOpen());
    rig.windows->cancel();
    rig.settle();
    rig.keeper->holdsSavesBack = false;
    rig.keeper->endSaveWell();
    rig.settle();
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
    CHECK(rig.keeper->files.at(pathTo(song)).song.tempo == Tempo{144});
}

TEST_CASE("Save during a Save as goes into the new file after the answer when the app has something to say meanwhile")
{
    DuringSaveAs<DeskRig> rig;
    rig.desk.save();
    rig.desk.ask({.title = "Done.", .text = "Text", .lines = {}, .answers = {{"OK"}}}, {});
    rig.saveAsWorks();
    CHECK(rig.asked() == "Done.");
    CHECK(rig.keeper->allSaves.size() == 1);
    CHECK(rig.desk.hasUnsavedChanges());
    rig.answer("OK");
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

namespace {
const auto notFinished = "Saving " + questions::quoted("Tram.rib") + " is not finished.";

// The drive with Tram goes away during the Save as, and somebody has pressed Save meanwhile.
struct UnfinishedSaveAs : DuringSaveAs<DeskRig> {
    UnfinishedSaveAs()
    {
        desk.save();
        settle();
        keeper->holdsSavesBack = false;
        keeper->endSaveUnfinished();
        settle();
        REQUIRE(asked() == notFinished);
    }
    void isNothingWritten()
    {
        CHECK(keeper->allSaves.size() == 1);
        CHECK(desk.file() == song("Bus"));
        CHECK(desk.hasUnsavedChanges());
        CHECK(app.editor.song().tempo == Tempo{144});
        CHECK(tempoIn("Bus") == Tempo{97});
    }
};
} // namespace

TEST_CASE("Save during a Save as that is not finished waits until somebody knows how that one ended")
{
    UnfinishedSaveAs rig;
    rig.isNothingWritten();
    SUBCASE("it works after all, and the newest changes are in the new file")
    {
        rig.answer("Keep trying");
        rig.isNothingWritten();
        SUBCASE("without another word") {}
        SUBCASE("after Cancel at Overwrite")
        {
            DeskRig::putOnDisk(rig.song("Ferry"), "ferry");
            rig.desk.overwrite(rig.song("Ferry"), {});
            rig.settle();
            rig.answer("Cancel");
            rig.isNothingWritten();
        }
        SUBCASE("after a second Save, which asks again and writes nothing")
        {
            rig.desk.save();
            rig.settle();
            CHECK(rig.asked() == notFinished);
            rig.isNothingWritten();
            rig.answer("Keep trying");
            rig.isNothingWritten();
        }
        rig.keeper->endUnfinished(true);
        rig.settle();
        rig.isAllInNewFile();
        CHECK(rig.desk.question() == nullptr);
    }
    SUBCASE("it works before anybody has answered")
    {
        rig.keeper->endUnfinished(true);
        rig.settle();
        CHECK(rig.keeper->allSaves.size() == 1);
        SUBCASE("Keep trying")
        {
            rig.answer("Keep trying");
        }
        SUBCASE("Give up, which comes too late")
        {
            rig.answer("Give up");
        }
        rig.isAllInNewFile();
    }
    SUBCASE("it does not work, and the app says so")
    {
        rig.answer("Keep trying");
        rig.keeper->endUnfinished(false);
        rig.settle();
        CHECK(rig.asked() == questions::quoted("Tram.rib") + " was not saved.");
        rig.isNothingWritten();
        SUBCASE("Cancel")
        {
            rig.answer("Cancel");
            rig.isNothingWritten();
        }
        SUBCASE("Try again")
        {
            rig.answer("Try again");
            rig.isAllInNewFile();
        }
    }
    SUBCASE("somebody gives up, and then saves the open song on purpose")
    {
        rig.answer("Give up");
        CHECK(rig.keeper->givenUp.size() == 1);
        rig.isNothingWritten();
        rig.desk.save();
        rig.settle();
        CHECK(rig.desk.question() == nullptr);
        CHECK(rig.tempoIn("Bus") == Tempo{144});
        CHECK_FALSE(rig.desk.hasUnsavedChanges());
    }
    SUBCASE("somebody saves under a third name")
    {
        rig.answer("Keep trying");
        rig.desk.saveAs();
        rig.settle();
        rig.windows->choose(rig.song("Van"));
        rig.settle();
        CHECK(rig.desk.file() == rig.song("Van"));
        CHECK(rig.tempoIn("Van") == Tempo{144});
        CHECK(rig.tempoIn("Bus") == Tempo{97});
        rig.edit(155);
        rig.desk.save();
        rig.settle();
        CHECK(rig.desk.question() == nullptr);
        CHECK(rig.tempoIn("Van") == Tempo{155});
    }
}

TEST_CASE("a Save as that is not finished and does not work in the end says so, also when nobody has pressed Save")
{
    DuringSaveAs<DeskRig> rig;
    rig.keeper->holdsSavesBack = false;
    rig.keeper->endSaveUnfinished();
    rig.settle();
    REQUIRE(rig.asked() == notFinished);
    SUBCASE("after Keep trying")
    {
        rig.answer("Keep trying");
        CHECK(rig.desk.question() == nullptr);
        rig.keeper->endUnfinished(false);
        rig.settle();
    }
    SUBCASE("before anybody has answered")
    {
        rig.keeper->endUnfinished(false);
        rig.settle();
        rig.answer("Keep trying");
    }
    CHECK(rig.asked() == questions::quoted("Tram.rib") + " was not saved.");
    CHECK(rig.desk.file() == rig.song("Bus"));
    CHECK(rig.desk.hasUnsavedChanges());
    CHECK(rig.keeper->allSaves.size() == 1);
}

TEST_CASE("Save in the question at New, Open and closing the app waits, too, for a Save as that is not finished")
{
    enum class Way { newSong, open, close };
    for (const auto way : {Way::newSong, Way::open, Way::close}) {
        CAPTURE(static_cast<int>(way));
        UnfinishedSaveAs rig;
        auto hasClosed = false;
        rig.answer("Keep trying");
        const auto leave = [&] {
            if (way == Way::newSong)
                rig.desk.newSong();
            else if (way == Way::open)
                rig.desk.open(rig.song("Ferry"));
            else
                rig.desk.close([&] { hasClosed = true; });
            rig.settle();
            REQUIRE(rig.asked().contains(way == Way::open ? "lose changes" : "Save changes"));
        };
        leave();
        rig.answer(way == Way::open ? "Save and open" : "Save");
        CHECK(rig.asked() == notFinished);
        rig.answer("Keep trying");
        CHECK(rig.desk.question() == nullptr);
        CHECK_FALSE(hasClosed);
        rig.isNothingWritten();

        leave();
        rig.answer(way == Way::open ? "Lose changes" : "Don't save");
        CHECK(rig.tempoIn("Bus") == Tempo{97});
        CHECK(hasClosed == (way == Way::close));
        if (way == Way::close)
            continue;
        rig.edit(66); // Of the next song, to which nothing of this belongs.
        rig.keeper->endUnfinished(false);
        rig.settle();
        CHECK(rig.desk.question() == nullptr);
        CHECK(rig.keeper->allSaves.size() == 1);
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
            CHECK((rig.desk.question() == nullptr) == isSavePressedToo); // Nobody is asked about the same twice.
            if (!isSavePressedToo) {
                REQUIRE(rig.asked().contains(way == Way::open ? "lose changes" : "Save changes"));
                rig.answer(way == Way::open ? "Save and open" : "Save");
            }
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

namespace {
// Bus.rib is saved with a tempo of 97. The keeper's disk is just making Tram.rib on a stick and waits there, and by now
// the tempo is 144.
struct RealSaveAs {
    RealSaveAs()
    {
        REQUIRE(tram.getParentDirectory().createDirectory().wasOk());
        rig.edit(97);
        rig.saveIn(bus);
        busBefore = bus.loadFileAsString();
        dateBefore = bus.getLastModificationTime();
        isSlow = true;
        rig.desk.saveAs();
        REQUIRE(rig.waitUntil([&] { return rig.windows->isOpen(); }));
        rig.windows->choose(tram);
        REQUIRE(rig.waitUntil([&] { return isAsked.load(); }));
        rig.edit(144);
    }
    ~RealSaveAs() { isSlow = false; } // Before the rig goes, which waits for the drive.

    void prepare(test::DiskWithOthers& keeperDisk)
    {
        const auto isOnStick = [stick = pathTo(tram.getParentDirectory())](const std::filesystem::path& file) {
            return file == stick || file.parent_path() == stick;
        };
        keeperDisk.isOut = [this, isOnStick](const auto& file) { return isGone && isOnStick(file); };
        keeperDisk.beforeRename = [this, isOnStick](const auto&, const auto& to) {
            return isGone && isOnStick(to) ? std::optional{DiskResult::unreachable} : std::nullopt;
        };
        keeperDisk.beforeMakeFile = [this, isOnStick](const auto& file) {
            if (!isOnStick(file))
                return;
            isAsked = true;
            while (isSlow)
                juce::Thread::sleep(1);
        };
    }
    void isOldFileAsItWas()
    {
        CHECK(bus.loadFileAsString() == busBefore);
        CHECK(bus.getLastModificationTime() == dateBefore);
    }

    const test::TemporaryFolder disk;
    const AppFolders folders = disk.appFolders();
    const juce::File bus = folders.songs.getChildFile("Bus.rib"), tram = disk.folder.getChildFile("Stick/Tram.rib");
    std::atomic<bool> isSlow = false, isAsked = false, isGone = false;
    juce::String busBefore;
    juce::Time dateBefore;
    test::RealRig rig{folders, {}, [this](auto& keeperDisk) { prepare(keeperDisk); }};
};
} // namespace

TEST_CASE("Save during a Save as to a slow drive leaves the real old file as it was, byte for byte")
{
    RealSaveAs save;
    auto& rig = save.rig;
    rig.desk.save();
    rig.waitUntil([] { return false; }, 50);
    save.isSlow = false;
    CHECK(rig.waitUntil([&] { return rig.desk.file() == save.tram && !rig.desk.hasUnsavedChanges(); }));
    CHECK(save.tram.loadFileAsString().contains("144"));
    save.isOldFileAsItWas();
    CHECK(rig.desk.question() == nullptr);
}

TEST_CASE("Save during a Save as to a drive that goes away writes nothing into the old file")
{
    RealSaveAs save;
    auto& rig = save.rig;
    rig.desk.save();
    save.isGone = true;
    save.isSlow = false;
    rig.waitForQuestion();
    CHECK(rig.desk.question()->title == "Saving " + questions::quoted("Tram.rib") + " is not finished.");
    const auto isStillUnsaved = [&] {
        CHECK_FALSE(rig.waitUntil([&] { return !rig.desk.hasUnsavedChanges() || rig.desk.isSaving(); }, 300));
        CHECK(rig.desk.file() == save.bus);
        save.isOldFileAsItWas();
    };
    isStillUnsaved();
    SUBCASE("Keep trying")
    {
        rig.answer("Keep trying");
        isStillUnsaved();

        save.isGone = false; // The drive is back. The app looks every ten seconds, and then it finishes the Save as.
        REQUIRE(rig.waitUntil([&] { return rig.desk.file() == save.tram; }, 30'000));
        CHECK(rig.desk.question() == nullptr);
        CHECK(rig.desk.hasUnsavedChanges());
        CHECK(save.tram.existsAsFile());
        CHECK_FALSE(save.tram.loadFileAsString().contains("144")); // That came after the Save as.
        save.isOldFileAsItWas();
        rig.desk.save();
        CHECK(rig.waitUntil([&] { return !rig.desk.hasUnsavedChanges(); }));
        CHECK(save.tram.loadFileAsString().contains("144"));
        save.isOldFileAsItWas();
    }
    SUBCASE("Give up")
    {
        rig.answer("Give up");
        isStillUnsaved();
    }
}
