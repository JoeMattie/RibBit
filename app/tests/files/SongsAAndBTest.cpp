#include "AAndBRig.h"
#include "RealRig.h"
#include "songfile/format/SongText.h"
#include "files/NewProject.h"

#include <atomic>
#include <map>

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

// Like a button, it only looks when it hears from the desk.
struct Follower : juce::ChangeListener {
    explicit Follower(SongDesk& used) : desk(used) { desk.changes.addChangeListener(this); }
    ~Follower() override { desk.changes.removeChangeListener(this); }
    void changeListenerCallback(juce::ChangeBroadcaster*) override
    {
        ++news;
        canChangeSongs = desk.canChangeSongs();
        playing = desk.songPlaying();
    }

    SongDesk& desk;
    int news = 0;
    bool canChangeSongs = true;
    std::optional<WhichSong> playing;
};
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
    CHECK(rig.app.editor.song() == makeNewProject());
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
    CHECK(rig.app.editor.song() == makeNewProject());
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
    CHECK(*rig.keeperB->current == makeNewProject());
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
    AAndBRig rig;
    Follower button{rig.desk};
    SUBCASE("the window for a new file closes") { rig.desk.saveAs(); }
    SUBCASE("the window for another folder closes") { rig.desk.chooseFolder(*rig.desk.chosenFolders()[0]); }
    rig.settle();
    REQUIRE(rig.windows->isOpen());
    rig.edit(133); // The dot shows, so the desk tells about something else.
    rig.settle();
    CHECK_FALSE(button.canChangeSongs);
    rig.windows->cancel();
    rig.settle();
    CHECK(rig.desk.canChangeSongs());
    CHECK(button.canChangeSongs);
}

TEST_CASE("the songs do not change places while a song gets another name, and its file keeps its own notes")
{
    AAndBRig rig;
    rig.edit(133);
    rig.keeper->holdsSavesBack = true;
    rig.desk.rename("Tram");
    rig.settle();
    REQUIRE(rig.keeper->isSaving());
    CHECK_FALSE(rig.desk.canChangeSongs());
    rig.desk.show(b);
    CHECK(rig.desk.songInView() == a);
    rig.keeper->endSaveWell();
    rig.settle();
    CHECK(rig.desk.title() == "Tram");
    rig.show(b);
    rig.edit(144);
    CHECK(rig.tempoIn("Tram") == 133);
    CHECK(rig.keeper->current->tempo == Tempo(133));
}

TEST_CASE("a Save that waited for a move saves its own song, also when the other one has come into view by then")
{
    AAndBRig rig;
    const auto drafts = rig.folders.songs.getChildFile("Drafts");
    REQUIRE(drafts.createDirectory().wasOk());
    const auto ferry = rig.addSong("Ferry"), lorry = rig.addSong("Lorry");
    DeskRig::putOnDisk(ferry, "ferry");
    DeskRig::putOnDisk(lorry, "lorry");
    auto movesMore = false, hasMovedMore = false;
    SUBCASE("and nothing else begins there") {}
    SUBCASE("and a move that begins there holds it up once more")
    {
        movesMore = true;
    }
    rig.edit(133);
    rig.desk.moveSongs({ferry}, drafts, [&](const SeveralFilesEnd&) {
        rig.keeper->whenNoSaveRuns([&] { // Right before the Save goes ahead.
            rig.desk.show(b);
            if (movesMore)
                rig.desk.moveSongs({lorry}, drafts,
                                   [&](const SeveralFilesEnd& end) { hasMovedMore = end.isWhole(); });
        });
    });
    rig.desk.save();
    REQUIRE(rig.keeper->allSaves.empty());
    rig.settle();
    CHECK(hasMovedMore == movesMore);
    REQUIRE(rig.desk.songInView() == b);
    CHECK(rig.tempoIn("Bus") == 133);
    CHECK_FALSE(rig.desk.hasUnsavedChanges(a));
    CHECK(rig.keeperB->allSaves.empty());
}

TEST_CASE("the desk says which song is heard, and tells when it is another one")
{
    AAndBRig rig;
    Follower button{rig.desk};
    const auto listen = [&rig](double seconds) {
        rig.hear(seconds);
        rig.model.refreshHeardPlayhead();
        rig.settle();
    };
    constexpr double partOfAStep = 0.02, severalSteps = 1;
    CHECK_FALSE(rig.desk.songPlaying());
    rig.app.workspace.togglePlay();
    listen(partOfAStep);
    CHECK(button.playing == a);
    rig.show(b);
    CHECK(rig.desk.songPlaying() == a);
    const auto newsBefore = button.news;
    listen(severalSteps);
    CHECK(button.news == newsBefore); // Each step is no news.

    rig.app.workspace.togglePlay();
    listen(partOfAStep);
    CHECK(rig.desk.songPlaying() == a); // To the end of its step.
    listen(severalSteps);
    CHECK(button.playing == b);
    rig.show(a);
    CHECK(rig.desk.songPlaying() == b);
    CHECK(rig.desk.isOpen(b)); // Nobody has done anything there but to play it.
    rig.show(b);
    rig.app.workspace.togglePlay();
    listen(partOfAStep);
    CHECK_FALSE(rig.desk.songPlaying());
    CHECK_FALSE(button.playing);
    rig.show(a);
    CHECK_FALSE(rig.desk.isOpen(b));
}

TEST_CASE("a song that opens in the place of the one that is heard stops it, and the one in the background plays on")
{
    AAndBRig rig;
    rig.addSong("Tram");
    auto expected = std::optional<WhichSong>{};
    rig.app.workspace.togglePlay();
    rig.hear(0.02);
    rig.model.refreshHeardPlayhead();
    SUBCASE("in its own place") {}
    SUBCASE("in the other place")
    {
        rig.show(b);
        expected = a;
    }
    Follower button{rig.desk};
    button.playing = b; // Which is wrong in both cases.
    rig.open(rig.song("Tram"));
    REQUIRE(rig.desk.title() == "Tram");
    CHECK(rig.desk.songPlaying() == expected);
    CHECK(button.playing == expected);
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
        CHECK(rig.asked() == isAlreadyOpen("Bus", "X"));
        rig.answer("OK");
        CHECK(rig.desk.songInView() == b);
        CHECK(rig.desk.title() == "Tram");
    }
    SUBCASE("Show A goes there")
    {
        rig.open(rig.song("Bus"));
        rig.answer("Show X");
        CHECK(rig.desk.songInView() == a);
        CHECK(rig.desk.title() == "Bus");
    }
    SUBCASE("the same the other way round")
    {
        rig.show(a);
        rig.open(rig.song("Tram"));
        CHECK(rig.asked() == isAlreadyOpen("Tram", "Y"));
        rig.answer("Show Y");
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
        if (!rig.song("Bus").createSymbolicLink(way, false)) {
            MESSAGE("Not tested, because this computer does not let the app make a link");
            return;
        }
    }
    rig.open(way);
    CHECK(rig.asked() == questions::quoted(way.getFileName()) + " is already open in X.");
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
        CHECK(rig.asked() == isAlreadyOpen(name, "X"));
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

TEST_CASE("the regular work on the disk goes on for both songs, whichever is in view")
{
    AAndBRig rig;
    rig.desk.start();
    rig.settle();
    rig.show(b);
    const auto before = std::pair{rig.keeper->ticks, rig.keeperB->ticks};
    const auto start = juce::Time::getMillisecondCounter();
    while ((rig.keeper->ticks == before.first || rig.keeperB->ticks == before.second) &&
           juce::Time::getMillisecondCounter() - start < 10'000) {
        test::deliverMessages();
        juce::Thread::sleep(1);
    }
    CHECK(rig.keeper->ticks > before.first);
    CHECK(rig.keeperB->ticks > before.second);
}

namespace {
// Bus is open in A and Tram in B, with real files. The test can hold back the saves, or let one fail.
struct RealSongs {
    RealSongs()
    {
        edit(101);
        rig.saveIn(bus);
        show(b);
        edit(102);
        rig.saveIn(tram);
    }
    ~RealSongs() { letGo(); }

    void show(WhichSong song)
    {
        REQUIRE(rig.waitUntil([this] { return rig.desk.canChangeSongs(); }));
        rig.desk.show(song);
        REQUIRE(rig.desk.songInView() == song);
    }
    void edit(int tempo) { rig.edit(tempo); }
    void save()
    {
        rig.desk.save();
        REQUIRE(rig.waitUntil([this] { return !rig.desk.isSaving() && !rig.desk.hasUnsavedChanges(); }));
    }
    void beginSlowSave(DiskResult end)
    {
        gate->end = end;
        gate->isClosed = true;
        rig.desk.save();
        REQUIRE(rig.waitUntil([this] { return gate->isReached.load(); }));
        gate->isClosed = false;
    }
    void letGo() { gate->mayGo.signal(); }

    static int tempoIn(const juce::File& file)
    {
        const auto read = songFromText(file.loadFileAsString().toStdString(), soundRulesOf(controlTable()));
        return read ? read.value().song.tempo.value() : 0;
    }
    // What a crash would leave behind now. The newest copy of each song counts.
    std::map<std::string, int> copies() const
    {
        std::map<std::string, int> tempos;
        auto files = folders.recovery.findChildFiles(juce::File::findFiles, true, "copy-*.song");
        files.sort();
        for (const auto& copy : files) {
            const auto facts = copy.withFileExtension("json").loadFileAsString();
            if (facts.isNotEmpty())
                tempos[facts.contains("openAs") ? "B" : "A"] = tempoIn(copy);
        }
        return tempos;
    }

    struct Gate {
        std::atomic<bool> isClosed = false, isReached = false;
        std::atomic<DiskResult> end = DiskResult::done;
        juce::WaitableEvent mayGo{true};
    };
    const std::shared_ptr<Gate> gate = std::make_shared<Gate>(); // The thread that saves can need it for longer.
    const test::TemporaryFolder disk;
    const AppFolders folders = disk.appFolders();
    const juce::File bus = folders.songs.getChildFile("Bus.rib"), tram = folders.songs.getChildFile("Tram.rib");
    RealRig rig{folders, {}, [this](test::DiskWithOthers& used) {
                    used.insteadOfMakeFile = [gate = gate, songs = pathTo(folders.songs)](
                                                 const auto& path) -> std::optional<DiskResult> {
                        if (!gate->isClosed || path.parent_path() != songs)
                            return std::nullopt;
                        gate->isReached = true;
                        gate->mayGo.wait();
                        return gate->end == DiskResult::done ? std::nullopt : std::optional{gate->end.load()};
                    };
                }};
};
} // namespace

TEST_CASE("with real files, each song is saved into its own")
{
    RealSongs songs;
    for (const auto song : {a, b}) {
        songs.show(song);
        songs.edit(song == a ? 155 : 166);
        songs.save();
    }
    CHECK(songs.tempoIn(songs.bus) == 155);
    CHECK(songs.tempoIn(songs.tram) == 166);
    songs.show(a);
    CHECK(songs.rig.desk.file() == songs.bus);
    CHECK(songs.rig.tempo() == Tempo(155));
}

TEST_CASE("with real files, a slow save ends while the other song is edited, and nothing on the disk mixes them")
{
    RealSongs songs;
    auto end = DiskResult::done;
    auto expected = 133;
    SUBCASE("it works") {}
    SUBCASE("it fails")
    {
        end = DiskResult::failed;
        expected = 101;
    }
    songs.show(a);
    songs.edit(133);
    songs.beginSlowSave(end);
    songs.edit(134); // Right before the change.
    songs.show(b);
    songs.edit(144);
    songs.letGo();
    if (end == DiskResult::done) {
        REQUIRE(songs.rig.waitUntil([&songs] { return songs.tempoIn(songs.bus) == 133; }));
    } else {
        songs.rig.waitForQuestion();
        CHECK(songs.rig.desk.question()->title == questions::quoted("Bus.rib") + " was not saved.");
        songs.rig.answer("Cancel");
    }
    using Copies = std::map<std::string, int>;
    songs.rig.waitUntil([&songs] { return songs.copies().size() == 2; }, 20'000);
    CHECK(songs.copies() == Copies{{"A", 134}, {"B", 144}});
    CHECK(songs.tempoIn(songs.bus) == expected);
    CHECK(songs.tempoIn(songs.tram) == 102);

    songs.save();
    songs.show(a);
    CHECK(songs.rig.tempo() == Tempo(134));
    songs.save();
    CHECK(songs.tempoIn(songs.tram) == 144);
    CHECK(songs.tempoIn(songs.bus) == 134);
}
