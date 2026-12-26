#include "DeskRig.h"
#include "files/Paths.h"

using namespace iconsequence;
using test::DeskRig;

namespace {
// The three ways to leave the open song. Each ends with something that can be checked.
enum class Way { newSong, open, close };

struct LeavingRig : DeskRig {
    explicit LeavingRig(Way wayToLeave) : way(wayToLeave) { addSong("Tram"); }

    void leave()
    {
        switch (way) {
        case Way::newSong:
            desk.newSong();
            break;
        case Way::open:
            desk.open(song("Tram"));
            break;
        case Way::close:
            desk.close([this] { hasClosed = true; });
            break;
        }
        settle();
    }

    bool hasLeft() const
    {
        switch (way) {
        case Way::newSong:
            return app.editor.song() == makeNewSong();
        case Way::open:
            return app.editor.song().name == "Tram";
        case Way::close:
            return hasClosed;
        }
        return false;
    }

    const Way way;
    bool hasClosed = false;
};

// Subcases of the test go inside, because doctest does not combine those that stand side by side.
template <typename Test>
void inEachWay(Test test)
{
    SUBCASE("New")
    {
        test(Way::newSong);
    }
    SUBCASE("Open")
    {
        test(Way::open);
    }
    SUBCASE("closing the app")
    {
        test(Way::close);
    }
}
} // namespace

TEST_CASE("New starts an empty song")
{
    DeskRig rig;
    rig.saveOpenSongAs("Bus");
    REQUIRE(rig.app.workspace.change(renameSong("Bus")));
    rig.saveOpenSongAs("Bus");
    rig.app.workspace.togglePlay();
    rig.desk.newSong();
    rig.settle();
    const auto& song = rig.app.editor.song();
    CHECK(song.order.size() == 1);
    CHECK(song.patterns.size() == rowCount);
    CHECK(song.instruments.size() == 1);
    CHECK(song.tempo == Tempo{120});
    CHECK(song.shuffle == Shuffle{0});
    CHECK(rig.desk.file() == juce::File{});
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
    CHECK_FALSE(rig.app.workspace.isPlaying());
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("Open takes a song from the system's window")
{
    DeskRig rig;
    const auto song = rig.addSong("Tram");
    rig.app.workspace.togglePlay();
    rig.desk.chooseAndOpen();
    rig.settle();
    REQUIRE(rig.windows->isOpen());
    CHECK(rig.windows->startedAt == rig.folders.songs);

    SUBCASE("a song")
    {
        rig.windows->choose(song);
        rig.settle();
        CHECK(rig.app.editor.song().name == "Tram");
        CHECK(rig.desk.file() == song);
        CHECK(rig.desk.title() == "Tram");
        CHECK_FALSE(rig.desk.hasUnsavedChanges());
        CHECK_FALSE(rig.app.workspace.isPlaying()); // Open stops it.
        CHECK(rig.desk.question() == nullptr);
    }
    SUBCASE("cancel")
    {
        rig.windows->cancel();
        rig.settle();
        CHECK(rig.app.workspace.isPlaying());
        CHECK(rig.desk.file() == juce::File{});
    }
}

TEST_CASE("without unsaved changes nothing is asked")
{
    inEachWay([](Way way) {
        LeavingRig rig{way};
        rig.leave();
        CHECK(rig.desk.question() == nullptr);
        CHECK(rig.hasLeft());
    });
}

TEST_CASE("with unsaved changes, New, Open and closing the app ask first")
{
    inEachWay([](Way way) {
        LeavingRig rig{way};
        rig.saveOpenSongAs("Bus");
        REQUIRE(rig.app.workspace.change(renameSong("Night bus")));
        const auto before = rig.app.editor.song();
        rig.leave();
        CHECK_FALSE(rig.hasLeft());
        constexpr juce::juce_wchar opening = 0x201c, closing = 0x201d;
        CHECK(rig.asked() == "Save changes to " + juce::String::charToString(opening) + "Night bus" +
                                 juce::String::charToString(closing) + "?");

        SUBCASE("Save")
        {
            rig.answer("Save");
            CHECK(rig.hasLeft());
            CHECK(rig.keeper->files.at(pathTo(rig.song("Bus"))).song == before);
            CHECK(std::ranges::count(rig.keeper->events, "drop") == 0);
        }
        SUBCASE("Save, which fails")
        {
            rig.keeper->nextTroubles = {SaveTrouble::other};
            rig.answer("Save");
            CHECK_FALSE(rig.hasLeft());
            rig.answer("Cancel");
            CHECK_FALSE(rig.hasLeft());
            CHECK(rig.app.editor.song() == before);
            CHECK(rig.desk.hasUnsavedChanges());
            rig.leave(); // It can be tried again.
            CHECK(rig.asked().contains("Save changes"));
        }
        SUBCASE("Save, which works the second time")
        {
            rig.keeper->nextTroubles = {SaveTrouble::other};
            rig.answer("Save");
            rig.answer("Try again");
            CHECK(rig.hasLeft());
        }
        SUBCASE("Don't save")
        {
            rig.answer("Don't save");
            CHECK(rig.hasLeft());
            CHECK(rig.keeper->allSaves.empty());
            CHECK(std::ranges::count(rig.keeper->events, "drop") == 1);
        }
        SUBCASE("Cancel")
        {
            rig.answer("Cancel");
            CHECK_FALSE(rig.hasLeft());
            CHECK(rig.app.editor.song() == before);
            CHECK(rig.desk.hasUnsavedChanges());
            CHECK(rig.desk.question() == nullptr);
            CHECK(rig.keeper->events.empty());
        }
    });
}

TEST_CASE("a song that was never saved asks for a name before the next one opens")
{
    inEachWay([](Way way) {
        LeavingRig rig{way};
        rig.edit();
        rig.leave();
        rig.answer("Save");
        REQUIRE(rig.windows->isOpen());
        CHECK_FALSE(rig.hasLeft());
        SUBCASE("a name")
        {
            rig.windows->choose(rig.song("Bus"));
            rig.settle();
            CHECK(rig.hasLeft());
            CHECK(rig.keeper->files.contains(pathTo(rig.song("Bus"))));
        }
        SUBCASE("cancel")
        {
            rig.windows->cancel();
            rig.settle();
            CHECK_FALSE(rig.hasLeft());
            CHECK(rig.desk.hasUnsavedChanges());
        }
    });
}

TEST_CASE("an unchanged song whose Save as is taken while leaving asks about the name")
{
    inEachWay([](Way way) {
        LeavingRig rig{way};
        rig.edit(97);
        rig.saveOpenSongAs("Bus");
        const auto before = rig.app.editor.song();
        const auto wanted = rig.song("B");
        DeskRig::putOnDisk(wanted, "An older song");
        rig.keeper->nextTroubles = {SaveTrouble::nameIsTaken};
        rig.desk.saveAs();
        rig.settle();
        rig.windows->choose(wanted, false);
        rig.leave();
        CHECK_FALSE(rig.hasLeft());
        CHECK(rig.asked().contains("There already is a file called"));

        SUBCASE("Replace")
        {
            rig.answer("Replace");
            CHECK(rig.hasLeft());
            REQUIRE(rig.keeper->files.contains(pathTo(wanted)));
            CHECK(rig.keeper->files.at(pathTo(wanted)).song == before);
        }
        SUBCASE("Other name")
        {
            rig.answer("Other name");
            REQUIRE(rig.windows->isOpen());
            CHECK_FALSE(rig.hasLeft());
            const auto other = rig.song("C");
            rig.windows->choose(other, false);
            rig.settle();
            CHECK(rig.hasLeft());
            REQUIRE(rig.keeper->files.contains(pathTo(other)));
            CHECK(rig.keeper->files.at(pathTo(other)).song == before);
        }
        SUBCASE("Cancel")
        {
            rig.answer("Cancel");
            CHECK(rig.hasLeft());
            CHECK_FALSE(rig.keeper->files.contains(pathTo(wanted)));
            CHECK_FALSE(rig.keeper->files.contains(pathTo(rig.song("C"))));
            CHECK(rig.keeper->allSaves.size() == 1);
        }
    });
}

TEST_CASE("an unchanged song whose Save as fails on a full drive while leaving asks first")
{
    inEachWay([](Way way) {
        LeavingRig rig{way};
        rig.edit(97);
        rig.saveOpenSongAs("Bus");
        const auto before = rig.app.editor.song();
        const auto wanted = rig.song("B");
        rig.keeper->nextTroubles = {SaveTrouble::other};
        rig.desk.saveAs();
        rig.settle();
        rig.windows->choose(wanted, false);
        rig.leave();
        CHECK_FALSE(rig.hasLeft());
        CHECK(rig.asked().contains("was not saved"));

        SUBCASE("Try again")
        {
            rig.answer("Try again");
            CHECK(rig.hasLeft());
            REQUIRE(rig.keeper->files.contains(pathTo(wanted)));
            CHECK(rig.keeper->files.at(pathTo(wanted)).song == before);
        }
        SUBCASE("Other place")
        {
            rig.answer("Other place");
            REQUIRE(rig.windows->isOpen());
            CHECK_FALSE(rig.hasLeft());
            const auto other = rig.song("C");
            rig.windows->choose(other, false);
            rig.settle();
            CHECK(rig.hasLeft());
            REQUIRE(rig.keeper->files.contains(pathTo(other)));
            CHECK(rig.keeper->files.at(pathTo(other)).song == before);
        }
        SUBCASE("Cancel")
        {
            rig.answer("Cancel");
            CHECK(rig.hasLeft());
            CHECK_FALSE(rig.keeper->files.contains(pathTo(wanted)));
            CHECK_FALSE(rig.keeper->files.contains(pathTo(rig.song("C"))));
            CHECK(rig.keeper->allSaves.size() == 1);
        }
    });
}

TEST_CASE("leaving goes on after each way out of a failed Save as, and nothing waits for that later")
{
    inEachWay([](Way way) {
        LeavingRig rig{way};
        ReadReport report;
        report.newer = true;
        report.losesParts = true; // So Save as has one question more.
        rig.desk.open(rig.addSong("Bus", report));
        rig.settle();
        rig.answer("OK");
        rig.desk.saveAs();
        rig.answer("Save as");
        rig.keeper->nextTroubles = {SaveTrouble::nameIsTaken};
        rig.windows->choose(rig.song("B"), false);
        rig.leave();
        CHECK(rig.asked().contains("There already is a file called"));

        SUBCASE("cancel at once")
        {
            rig.answer("Cancel");
        }
        SUBCASE("cancel in the question about lost parts")
        {
            rig.answer("Other name");
            CHECK(rig.asked() == "Part of this song cannot be saved.");
            CHECK_FALSE(rig.hasLeft());
            rig.answer("Cancel");
        }
        SUBCASE("cancel in the system's window")
        {
            rig.answer("Other name");
            rig.answer("Save as");
            REQUIRE(rig.windows->isOpen());
            CHECK_FALSE(rig.hasLeft());
            rig.windows->cancel();
            rig.settle();
        }
        SUBCASE("cancel after the next name is taken too")
        {
            rig.keeper->nextTroubles = {SaveTrouble::nameIsTaken};
            rig.answer("Other name");
            rig.answer("Save as");
            rig.windows->choose(rig.song("C"), false);
            rig.settle();
            CHECK(rig.asked().contains("C.rib"));
            CHECK_FALSE(rig.hasLeft());
            rig.answer("Cancel");
        }
        CHECK(rig.hasLeft());
        CHECK(rig.desk.question() == nullptr);
        if (way == Way::close)
            return;
        rig.desk.open(rig.song("Bus"));
        rig.settle();
        CHECK(rig.app.editor.song().name == "Bus");
    });
}

TEST_CASE("Save of a changed song that fails while leaving asks only about saving the changes")
{
    inEachWay([](Way way) {
        LeavingRig rig{way};
        rig.saveOpenSongAs("Bus");
        rig.edit(133);
        rig.keeper->holdsSavesBack = true;
        rig.desk.save();
        rig.leave();
        CHECK_FALSE(rig.hasLeft());
        CHECK(rig.desk.question() == nullptr);
        rig.keeper->endSaveBadly(SaveTrouble::other);
        rig.settle();
        CHECK(rig.asked().contains("Save changes"));
        CHECK(rig.desk.questionNumber() == 1);
        rig.answer("Cancel");
        CHECK_FALSE(rig.hasLeft());
        CHECK(rig.desk.question() == nullptr);
        CHECK(rig.app.editor.song().tempo == Tempo{133});
    });
}

TEST_CASE("an edit while a failed Save as is answered before New keeps the new file")
{
    LeavingRig rig{Way::newSong};
    rig.edit(97);
    rig.saveOpenSongAs("Bus");
    const auto wanted = rig.song("B");
    DeskRig::putOnDisk(wanted, "An older song");
    rig.keeper->nextTroubles = {SaveTrouble::nameIsTaken};
    rig.desk.saveAs();
    rig.settle();
    rig.windows->choose(wanted, false);
    rig.leave();
    REQUIRE(rig.asked().contains("There already is a file called"));
    rig.keeper->holdsSavesBack = true;
    rig.answer("Replace");
    CHECK_FALSE(rig.hasLeft());
    rig.edit(150);
    rig.keeper->endSaveWell();
    rig.settle();
    CHECK(rig.asked().contains("Save changes"));
    rig.answer("Cancel");
    CHECK_FALSE(rig.hasLeft());
    CHECK(rig.desk.file() == wanted);
    CHECK(rig.app.editor.song().tempo == Tempo{150});
    CHECK(rig.desk.hasUnsavedChanges());
}

TEST_CASE("New, Open and closing the app wait for a save that runs")
{
    inEachWay([](Way way) {
        LeavingRig rig{way};
        rig.saveOpenSongAs("Bus");
        rig.edit();
        rig.keeper->holdsSavesBack = true;
        rig.desk.save();
        rig.leave();
        CHECK_FALSE(rig.hasLeft());
        CHECK(rig.desk.question() == nullptr);

        SUBCASE("it works, so there is nothing to ask")
        {
            rig.keeper->endSaveWell();
            rig.settle();
            CHECK(rig.hasLeft());
        }
        SUBCASE("it fails, so there is")
        {
            rig.keeper->endSaveBadly(SaveTrouble::other);
            rig.settle();
            CHECK(rig.asked().contains("Save changes"));
            rig.answer("Cancel");
            CHECK(rig.desk.question() == nullptr);
        }
    });
}

TEST_CASE("a recovery copy that cannot be deleted keeps the song open until "
          "the person decides")
{
    inEachWay([](Way way) {
        LeavingRig rig{way};
        rig.edit();
        rig.leave();
        rig.keeper->failingDrops = 1;
        rig.answer("Don't save");
        CHECK(rig.asked() == "The recovery copy could not be deleted.");
        CHECK_FALSE(rig.hasLeft());
        SUBCASE("Try again")
        {
            rig.answer("Try again");
            CHECK(rig.hasLeft());
        }
        SUBCASE("Cancel")
        {
            rig.answer("Cancel");
            CHECK_FALSE(rig.hasLeft());
            CHECK(rig.desk.hasUnsavedChanges());
        }
        SUBCASE("Close anyway")
        {
            rig.answer("Close anyway");
            CHECK(rig.hasLeft());
        }
    });
}

TEST_CASE("an edit while the recovery copies are being deleted is asked about before the song goes")
{
    inEachWay([](Way way) {
        LeavingRig rig{way};
        rig.edit(133);
        rig.leave();
        rig.keeper->holdsDropsBack = true;
        rig.answer("Don't save");
        rig.edit(150); // Nobody has agreed to lose this.
        rig.keeper->letDropGo();
        rig.settle();
        CHECK_FALSE(rig.hasLeft());
        CHECK(rig.asked().contains("Save changes"));
        CHECK(rig.app.editor.song().tempo == Tempo{150});
        CHECK(rig.keeper->writesCopies); // Also for as long as the question is open.

        SUBCASE("Don't save")
        {
            rig.keeper->holdsDropsBack = false;
            rig.answer("Don't save");
            CHECK(rig.hasLeft());
        }
        SUBCASE("Cancel")
        {
            rig.answer("Cancel");
            CHECK_FALSE(rig.hasLeft());
            CHECK(rig.desk.hasUnsavedChanges());
            CHECK(rig.desk.question() == nullptr);
        }
    });
}

TEST_CASE("an edit after the answer is never lost")
{
    DeskRig rig;
    rig.addSong("Tram");
    rig.edit(133);
    rig.desk.open(rig.song("Tram"));
    rig.settle();
    REQUIRE(rig.desk.question() != nullptr);

    SUBCASE("while the other song is read")
    {
        rig.desk.answer(1); // Don't save. The keeper has not read the file yet.
        rig.edit(150);
        rig.settle();
    }
    SUBCASE("while the save runs")
    {
        rig.keeper->holdsSavesBack = true;
        rig.answer("Save");
        rig.windows->choose(rig.song("Bus"));
        rig.settle();
        rig.edit(150);
        rig.keeper->endSaveWell();
        rig.settle();
    }
    CHECK(rig.app.editor.song().tempo == Tempo{150});
    CHECK(rig.asked().contains("Save changes"));
}

TEST_CASE("a file that does not open changes nothing")
{
    DeskRig rig;
    rig.saveOpenSongAs("Bus");
    rig.edit();
    rig.app.workspace.togglePlay();
    const auto before = rig.app.editor.song();

    rig.desk.open(rig.song("Not there"));
    rig.settle();
    rig.answer("Don't save");
    CHECK(rig.asked().contains("was not opened"));
    CHECK(rig.askedText().startsWith("The file is not there."));
    rig.answer("OK");

    CHECK(rig.app.editor.song() == before);
    CHECK(rig.app.workspace.isPlaying());
    CHECK(rig.desk.file() == rig.song("Bus"));
    CHECK(rig.desk.hasUnsavedChanges());
    CHECK(std::ranges::count(rig.keeper->events, "drop") == 0); // It costs nobody their recovery copy.
    CHECK(rig.app.editor.canUndo());
}

TEST_CASE("a song that the editor refuses leaves the open one alone, with its "
          "recovery copies")
{
    DeskRig rig;
    auto broken = test::songCalled("Broken");
    broken.order.clear();
    rig.keeper->files.insert_or_assign(pathTo(rig.song("Broken")), ReadSong{broken, {}, {}});
    rig.edit(133);
    rig.desk.open(rig.song("Broken"));
    rig.settle();
    rig.answer("Don't save");
    CHECK(rig.asked().contains("was not opened"));
    rig.answer("OK");
    CHECK(rig.app.editor.song().tempo == Tempo{133});
    CHECK(rig.desk.hasUnsavedChanges());
    REQUIRE(rig.keeper->current != nullptr);
    CHECK(rig.keeper->current->tempo == Tempo{133});
}

TEST_CASE("a newer or repaired file says so, and is never saved over")
{
    DeskRig rig;
    ReadReport report;
    SUBCASE("repaired")
    {
        report.repairs.add("Track 3: volume");
    }
    SUBCASE("newer")
    {
        report.newer = true;
        report.newerParts.add("Instrument 2: waveform");
    }
    const auto expected = report.newer ? "made with a newer version" : "has been repaired";
    const auto line = report.newer ? "Instrument 2: waveform" : "Track 3: volume";
    const auto file = rig.addSong("Tram", report);
    REQUIRE(rig.folders.songs.createDirectory().wasOk());
    REQUIRE(file.create().wasOk());
    rig.desk.open(file);
    rig.settle();
    CHECK(rig.app.editor.song().name == "Tram");
    CHECK(rig.askedText().contains(expected));
    CHECK(rig.desk.question()->lines == juce::StringArray{line});
    rig.answer("OK");

    rig.edit();
    rig.desk.save();
    rig.settle();
    REQUIRE(rig.windows->isOpen());
    CHECK(rig.windows->startedAt.getFileName() == "Tram 2.rib");
    rig.windows->choose(rig.windows->startedAt);
    rig.settle();
    CHECK(rig.desk.file().getFileName() == "Tram 2.rib");
}

TEST_CASE("a song with parts that cannot be saved says so before the first save")
{
    DeskRig rig;
    ReadReport report;
    report.newer = true;
    report.losesParts = true;
    rig.desk.open(rig.addSong("Tram", report));
    rig.settle();
    rig.answer("OK");
    rig.desk.save();
    rig.settle();
    CHECK(rig.asked() == "Part of this song cannot be saved.");
    CHECK_FALSE(rig.windows->isOpen());
    SUBCASE("Cancel")
    {
        rig.answer("Cancel");
        CHECK_FALSE(rig.windows->isOpen());
        rig.desk.exportProjectFile();
        CHECK(rig.asked() == "Part of this song cannot be saved."); // The same goes for a copy.
    }
    SUBCASE("Save as")
    {
        rig.answer("Save as");
        rig.windows->choose(rig.song("Tram 2"));
        rig.settle();
        rig.edit();
        rig.desk.save(); // The new file never had those parts.
        rig.settle();
        CHECK(rig.desk.question() == nullptr);
        CHECK_FALSE(rig.desk.hasUnsavedChanges());
    }
}

TEST_CASE("a file that arrives while a question is open waits for the answer")
{
    DeskRig rig;
    rig.addSong("Tram");
    rig.edit();
    rig.desk.newSong();
    rig.settle();
    rig.desk.open(rig.song("Tram"));
    rig.settle();
    CHECK(rig.asked().contains("Save changes"));
    rig.answer("Don't save");
    CHECK(rig.app.editor.song().name == "Tram");
}

TEST_CASE("of the files that arrive while a song is being read, the last one is open at the end")
{
    DeskRig rig;
    const auto tram = rig.addSong("Tram");
    const auto bus = rig.addSong("Bus");
    rig.desk.open(tram);
    rig.desk.open(bus);
    SUBCASE("another one")
    {
        rig.settle();
        CHECK(rig.app.editor.song().name == "Bus");
    }
    SUBCASE("the one that is being read")
    {
        rig.desk.open(tram);
        rig.settle();
        CHECK(rig.app.editor.song().name == "Tram");
        CHECK(std::ranges::count(rig.keeper->events, "opened") == 1);
    }
}

TEST_CASE("a file that has been repaired opens when it arrives again while the app says that it did not")
{
    DeskRig rig;
    const auto tram = rig.addSong("Tram");
    const auto whole = std::exchange(rig.keeper->files, {});
    rig.desk.open(tram);
    rig.settle();
    REQUIRE(rig.asked().contains("was not opened"));

    rig.keeper->files = whole;
    rig.desk.open(tram);
    rig.settle();
    rig.answer("OK");
    CHECK(rig.app.editor.song().name == "Tram");
    CHECK(rig.desk.question() == nullptr);
}

TEST_CASE("the list holds the songs in the folder, the newest first")
{
    DeskRig rig;
    rig.desk.lookForSongs();
    rig.settle();
    CHECK(rig.app.songFinder.songs().empty()); // There is no folder yet.
    CHECK_FALSE(rig.folders.songs.exists());

    REQUIRE(rig.folders.songs.createDirectory().wasOk());
    const auto now = juce::Time::getCurrentTime();
    for (const auto& [name, daysAgo] : {std::pair{"Old", 9}, std::pair{"New", 0}, std::pair{"Middle", 3}}) {
        REQUIRE(rig.song(name).create().wasOk());
        REQUIRE(rig.song(name).setLastModificationTime(now - juce::RelativeTime::days(daysAgo)));
    }
    REQUIRE(rig.folders.songs.getChildFile("Notes.txt").create().wasOk());
    rig.desk.lookForSongs();
    rig.settle();
    juce::StringArray names;
    for (const auto& song : rig.app.songFinder.songs())
        names.add(fileOf(song.file).getFileNameWithoutExtension());
    CHECK(names == juce::StringArray{"New", "Middle", "Old"});
}

TEST_CASE("Delete asks first and then moves the file to the Recycle Bin")
{
    DeskRig rig;
    rig.saveOpenSongAs("Bus");
    const auto other = rig.addSong("Tram");
    for (const auto* name : {"Bus", "Tram"}) // The desk looks at the real files.
        DeskRig::putOnDisk(rig.song(name), name);

    SUBCASE("Delete")
    {
        rig.askToDelete(other);
        CHECK(rig.asked().contains("Move"));
        CHECK(rig.recycled.empty());
        rig.answer("Delete");
        CHECK(rig.recycled == std::vector{other});
        CHECK_FALSE(rig.desk.hasUnsavedChanges());
    }
    SUBCASE("Cancel")
    {
        rig.askToDelete(other);
        rig.answer("Cancel");
        CHECK(rig.recycled.empty());
    }
    SUBCASE("the song that is open")
    {
        rig.askToDelete(rig.song("Bus"));
        CHECK(rig.askedText().contains("the song that is open"));
        rig.answer("Delete");
        CHECK(rig.desk.hasUnsavedChanges()); // It is nowhere on the disk now.
        rig.desk.save();
        rig.settle();
        CHECK_FALSE(rig.windows->isOpen()); // Gone: Save writes it again.
        CHECK(rig.keeper->files.contains(pathTo(rig.song("Bus"))));
        CHECK_FALSE(rig.desk.hasUnsavedChanges());
    }
    SUBCASE("it does not work")
    {
        rig.recycleBinWorks = false;
        rig.askToDelete(other);
        rig.answer("Delete");
        CHECK(rig.asked().contains("was not deleted"));
        CHECK(rig.keeper->files.contains(pathTo(other)));
        rig.answer("OK");
    }
}
