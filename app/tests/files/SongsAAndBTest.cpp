#include "AAndBRig.h"
#include "RealRig.h"

using namespace iconsequence;
using test::a;
using test::b;
using test::DeskRig;
using test::RealRig;
using test::AAndBRig;

// Two songs are open and one of them is in view. What is still on its way for one must never reach the other.

namespace {
juce::String isAlreadyOpen(const juce::String& name, const juce::String& letter)
{
    return questions::quoted(name + ".rib") + " is already open in " + letter + ".";
}
} // namespace

TEST_CASE("B is a new song at first, and each song keeps its file, its title and its changes")
{
    AAndBRig rig;
    CHECK(rig.desk.songInView() == a);
    CHECK(rig.desk.isOpen(a));
    CHECK_FALSE(rig.desk.isOpen(b));
    CHECK_FALSE(rig.desk.hasUnsavedChanges(b));
    CHECK(rig.keeperB == nullptr); // Nobody has to pay for it before.
    const auto songs = rig.desk.songsOpened();

    rig.show(b);
    CHECK(rig.desk.songsOpened() > songs);
    CHECK(rig.desk.isOpen(a));
    CHECK(rig.desk.file() == juce::File{});
    CHECK(rig.app.editor.song() == makeNewSong());
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
    rig.edit(133);
    CHECK(rig.desk.hasUnsavedChanges());
    CHECK_FALSE(rig.desk.hasUnsavedChanges(a));

    rig.show(a);
    CHECK(rig.desk.file() == rig.song("Bus"));
    CHECK(rig.desk.title() == "Bus");
    CHECK(rig.tempo() == 97);
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
    CHECK(rig.desk.hasUnsavedChanges(b));

    rig.show(b);
    CHECK(rig.tempo() == 133);
    rig.saveOpenSongAs("Tram");
    CHECK_FALSE(rig.desk.hasUnsavedChanges(b));
    CHECK(rig.tempoIn("Tram") == 133);
    CHECK(rig.tempoIn("Bus") == 97);
    CHECK(rig.keeper->allSaves.empty());
    rig.show(a);
    CHECK(rig.desk.title() == "Bus");
}

TEST_CASE("a Save that still runs at the change belongs to its own song")
{
    AAndBRig rig;
    rig.edit(133);
    rig.beginSave();
    rig.show(b);
    rig.edit(144);
    SUBCASE("it works") { rig.keeper->endSaveWell(); }
    SUBCASE("it fails, and Try again saves the same song")
    {
        rig.keeper->endSaveBadly(SaveTrouble::other);
        rig.settle();
        CHECK(rig.asked() == questions::quoted("Bus.rib") + " was not saved.");
        CHECK(rig.desk.hasUnsavedChanges(a));
        rig.answer("Try again");
    }
    rig.settle();
    CHECK(rig.desk.question() == nullptr);
    CHECK(rig.tempoIn("Bus") == 133);
    CHECK_FALSE(rig.desk.hasUnsavedChanges(a));
    CHECK(rig.desk.hasUnsavedChanges(b));
    CHECK(rig.keeperB->allSaves.empty());
    CHECK(rig.desk.file() == juce::File{});
    CHECK(rig.tempo() == 144);
    rig.show(a);
    CHECK(rig.tempo() == 133);
    CHECK(rig.desk.file() == rig.song("Bus"));
}

TEST_CASE("a Save of A that fails while B is left for a new song still asks")
{
    AAndBRig rig;
    rig.edit(133);
    rig.beginSave();
    rig.show(b);
    rig.edit(144);
    rig.desk.newSong();
    rig.settle();
    REQUIRE(rig.desk.question() != nullptr);
    rig.keeper->endSaveBadly(SaveTrouble::other);
    rig.settle();
    rig.answer("Don't save");
    CHECK(rig.asked() == questions::quoted("Bus.rib") + " was not saved.");
    rig.answer("Try again");
    CHECK(rig.tempoIn("Bus") == 133);
    CHECK(rig.desk.songInView() == b);
    CHECK(rig.app.editor.song() == makeNewSong());
}

TEST_CASE("what a hand had begun at the change ends in the song that it leaves, and is not saved there yet")
{
    struct Hand : Workspace::Listener {
        explicit Hand(Workspace& used) : workspace(used) { workspace.addListener(this); }
        ~Hand() override { workspace.removeListener(this); }
        void letGoOfKeys() override
        {
            if (!std::exchange(isDone, true))
                CHECK(workspace.change(setTempo(Tempo(151))));
        }
        Workspace& workspace;
        bool isDone = false;
    };
    AAndBRig rig;
    Hand hand{rig.app.workspace};
    rig.show(b);
    REQUIRE(hand.isDone);
    CHECK(rig.desk.hasUnsavedChanges(a));
    CHECK(rig.keeper->current->tempo == Tempo(151));
    CHECK_FALSE(rig.desk.hasUnsavedChanges(b));
    CHECK(*rig.keeperB->current == makeNewSong());
}

TEST_CASE("the songs do not change places while a question is open or a Save as runs")
{
    AAndBRig rig;
    rig.edit(133);
    SUBCASE("a question")
    {
        rig.desk.newSong();
        rig.settle();
        REQUIRE(rig.desk.question() != nullptr);
    }
    SUBCASE("a Save as") { rig.beginSaveAs("Tram"); }
    CHECK_FALSE(rig.desk.canChangeSongs());
    rig.desk.show(b);
    rig.settle();
    CHECK(rig.desk.songInView() == a);
    CHECK_FALSE(rig.desk.isOpen(b));
    CHECK(rig.tempo() == 133);
}

TEST_CASE("the desk tells when the songs can change places again")
{
    // Like a button, it only looks when it hears from the desk.
    struct Button : juce::ChangeListener {
        explicit Button(SongDesk& used) : desk(used) { desk.changes.addChangeListener(this); }
        ~Button() override { desk.changes.removeChangeListener(this); }
        void changeListenerCallback(juce::ChangeBroadcaster*) override { isOn = desk.canChangeSongs(); }
        SongDesk& desk;
        bool isOn = true;
    };
    AAndBRig rig;
    Button button{rig.desk};
    SUBCASE("the window for a new file closes") { rig.desk.saveAs(); }
    SUBCASE("the window for another folder closes") { rig.desk.chooseFolder(*rig.desk.chosenFolders()[0]); }
    rig.settle();
    REQUIRE(rig.windows->isOpen());
    rig.edit(133); // The dot shows, so the desk tells about something else.
    rig.settle();
    CHECK_FALSE(button.isOn);
    rig.windows->cancel();
    rig.settle();
    CHECK(rig.desk.canChangeSongs());
    CHECK(button.isOn);
}

TEST_CASE("a song that is open in the other place is not opened again")
{
    AAndBRig rig;
    rig.addSong("Tram");
    rig.show(b);
    rig.open(rig.song("Tram"));
    REQUIRE(rig.desk.title() == "Tram");
    rig.edit(133);
    rig.keeperB->events.clear();

    SUBCASE("OK changes nothing")
    {
        rig.open(rig.song("Bus"));
        CHECK(rig.asked() == isAlreadyOpen("Bus", "A"));
        rig.answer("OK");
        CHECK(rig.desk.songInView() == b);
        CHECK(rig.desk.title() == "Tram");
    }
    SUBCASE("Show A goes there")
    {
        rig.open(rig.song("Bus"));
        rig.answer("Show A");
        CHECK(rig.desk.songInView() == a);
        CHECK(rig.desk.title() == "Bus");
    }
    SUBCASE("the same the other way round")
    {
        rig.show(a);
        rig.open(rig.song("Tram"));
        CHECK(rig.asked() == isAlreadyOpen("Tram", "B"));
        rig.answer("Show B");
        CHECK(rig.desk.songInView() == b);
    }
    // Nobody was asked about the changes first, and nothing was read.
    CHECK(rig.desk.question() == nullptr);
    CHECK(rig.desk.hasUnsavedChanges(b));
    CHECK(rig.keeperB->events.empty());
}

TEST_CASE("another way to the file of the other place leads to the same answer")
{
    AAndBRig rig;
    DeskRig::putOnDisk(rig.song("Bus"), "bus");
    rig.show(b);
    auto way = rig.song("BUS");
    SUBCASE("other capital letters") {}
    SUBCASE("a link")
    {
        way = rig.folders.songs.getChildFile("Link.rib");
        if (!rig.song("Bus").createSymbolicLink(way, false))
            return; // Windows can forbid it.
    }
    rig.open(way);
    CHECK(rig.asked() == questions::quoted(way.getFileName()) + " is already open in A.");
    CHECK(rig.keeperB->events == std::vector<std::string>{"opened"}); // Only as a new song.
}

TEST_CASE("a file with the same name is not opened while nobody can say whether it is the other one")
{
    AAndBRig rig;
    const auto elsewhere = rig.folders.songs.getChildFile("Drafts/Bus.rib");
    rig.keeper->files.insert_or_assign(pathTo(elsewhere), ReadSong{test::songCalled("Bus"), {}, {}});
    rig.show(b);
    auto canCompare = false;
    rig.spareDisk.cannotCompare = [&canCompare](const auto&) { return !canCompare; };
    rig.open(elsewhere);
    CHECK(rig.asked() == questions::quoted("Bus.rib") + " was not opened.");
    CHECK(rig.askedText().contains("its drive does not answer"));
    rig.answer("OK");
    CHECK(rig.desk.file() == juce::File{});

    canCompare = true;
    DeskRig::putOnDisk(rig.song("Bus"), "bus");
    DeskRig::putOnDisk(elsewhere, "another bus");
    rig.open(elsewhere);
    CHECK(rig.desk.question() == nullptr);
    CHECK(rig.desk.file() == elsewhere);
}

TEST_CASE("a Save as of which nobody knows yet how it ended keeps its file for its own song")
{
    AAndBRig rig;
    rig.edit(133);
    rig.beginSaveAs("Tram");
    rig.keeper->endSaveUnfinished();
    rig.settle();
    rig.answer("Keep trying");
    rig.show(b);
    rig.edit(144);
    for (const auto* name : {"Tram", "Bus"}) {
        rig.open(rig.song(name));
        CHECK(rig.asked() == isAlreadyOpen(name, "A"));
        rig.answer("OK");
    }
    rig.keeper->endUnfinished(true);
    rig.settle();
    CHECK(rig.tempo() == 144);
    CHECK(rig.desk.file() == juce::File{});
    rig.show(a);
    CHECK(rig.desk.title() == "Tram");
    CHECK(rig.tempo() == 133);
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
}

TEST_CASE("B closes by itself when nobody has done anything there")
{
    AAndBRig rig;
    rig.show(b);
    const auto* keeper = rig.keeperB;
    rig.show(a);
    CHECK_FALSE(rig.desk.isOpen(b));

    rig.show(b);
    CHECK(rig.keeperB == keeper);
    rig.edit(133);
    rig.app.workspace.undo();
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
    rig.show(a);
    CHECK(rig.desk.isOpen(b));
    rig.show(b);
    rig.app.workspace.redo();
    CHECK(rig.tempo() == 133);
}

TEST_CASE("no file is moved before the saves of both songs have ended")
{
    AAndBRig rig;
    const auto drafts = rig.folders.songs.getChildFile("Drafts");
    REQUIRE(drafts.createDirectory().wasOk());
    const auto ferry = rig.addSong("Ferry");
    DeskRig::putOnDisk(ferry, "ferry");
    rig.edit(133);
    rig.beginSave();
    rig.show(b);
    auto hasEnded = false;
    rig.desk.moveSongs({ferry}, drafts, [&](const SeveralFilesEnd& end) { hasEnded = end.isWhole(); });
    rig.settle();
    CHECK_FALSE(hasEnded);
    CHECK(rig.keeper->files.contains(pathTo(ferry)));
    rig.keeper->endSaveWell();
    rig.settle();
    CHECK(hasEnded);
    CHECK(rig.keeper->files.contains(pathTo(drafts.getChildFile("Ferry.rib"))));
}

TEST_CASE("with real files, each song is saved into its own")
{
    const test::TemporaryFolder disk;
    RealRig rig{disk.appFolders()};
    const auto isSaved = [&rig] { return !rig.desk.isSaving() && !rig.desk.hasUnsavedChanges(); };
    const auto show = [&rig](WhichSong song) {
        REQUIRE(rig.waitUntil([&rig] { return rig.desk.canChangeSongs(); }));
        rig.desk.show(song);
        REQUIRE(rig.desk.songInView() == song);
    };
    const auto bus = rig.folders.songs.getChildFile("Bus.rib"), tram = rig.folders.songs.getChildFile("Tram.rib");
    rig.edit(133);
    rig.saveIn(bus);
    show(b);
    rig.edit(144);
    rig.saveIn(tram);
    for (const auto song : {a, b}) {
        show(song);
        rig.edit(song == a ? 155 : 166);
        rig.desk.save();
        REQUIRE(rig.waitUntil(isSaved));
    }
    CHECK(bus.loadFileAsString().contains("155"));
    CHECK(tram.loadFileAsString().contains("166"));
    show(a);
    CHECK(rig.desk.file() == bus);
    CHECK(rig.app.editor.song().tempo == Tempo(155));
}
