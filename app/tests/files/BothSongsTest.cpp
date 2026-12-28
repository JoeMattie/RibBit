#include "AAndBRig.h"
#include "RealRig.h"
#include "songfile/format/SongText.h"
#include "songfile/storage/LeftCopies.h"

#include <algorithm>

using namespace iconsequence;
using test::a;
using test::b;
using test::DeskRig;
using test::RealRig;
using test::AAndBRig;

// What the app says about two open songs at its end, and what it brings back after a crash.

namespace {
juce::String saveQuestion(const juce::String& title, const juce::String& letter)
{
    return "Save changes to " + questions::quoted(title + " (" + letter + ")") + "?";
}

// Bus is open in A with the tempo 133, and Tram in B with 144. Neither is saved. Tram is in view.
struct ClosingBoth : AAndBRig {
    ClosingBoth()
    {
        edit(133);
        show(b);
        edit(120);
        saveOpenSongAs("Tram");
        edit(144);
        keeper->events.clear();
        keeperB->events.clear();
    }

    void close()
    {
        desk.close([this] { hasClosed = true; });
        settle();
    }
    bool hasDropped(const test::FakeKeeper* its) const
    {
        return std::ranges::find(its->events, "drop") != its->events.end();
    }

    bool hasClosed = false;
};

// The app starts, and an earlier run left these unsaved songs behind.
struct AfterCrash : DeskRig {
    struct Left {
        std::string title;
        WhichSong openAs;
        juce::String file;
        int hour = 0; // A higher one is newer.
    };
    explicit AfterCrash(const std::vector<Left>& songs)
    {
        for (const auto& [title, openAs, file, hour] : songs) {
            LeftCopy copy;
            copy.title = title;
            copy.secondsSince1970 = 1'782'000'000 + 3600 * hour;
            copy.original = pathTo(song(file));
            copy.openAs = openAs;
            keeper->leftCopies.push_back(copy);

            ReadSong read{test::songCalled(title), {}, {}};
            read.origin.file = copy.original;
            read.origin.recoveredIn = std::shared_ptr<SongFolder>{std::shared_ptr<void>{}, somewhere()};
            keeper->recoverable.insert_or_assign(title, read);
        }
    }

    void start()
    {
        desk.start();
        settle();
    }
    // The desk only looks whether there is a folder, never into it.
    static SongFolder* somewhere()
    {
        static int place = 0;
        return reinterpret_cast<SongFolder*>(&place);
    }
};

juce::String recoverQuestion(const juce::String& title)
{
    return "Recover " + questions::quoted(title) + "?";
}
} // namespace

TEST_CASE("closing with two songs asks about both, and says where each of them is")
{
    ClosingBoth rig;
    rig.close();
    CHECK(rig.asked() == saveQuestion("Tram", "B"));
    rig.answer("Save");
    CHECK_FALSE(rig.hasClosed);
    CHECK(rig.asked() == saveQuestion("Bus", "A"));
    rig.answer("Save");
    CHECK(rig.hasClosed);
    CHECK(rig.tempoIn("Tram") == 144);
    CHECK(rig.tempoIn("Bus") == 133);
    CHECK(rig.desk.question() == nullptr);
}

TEST_CASE("closing with two songs takes a message as read, and then asks about both")
{
    const auto message = questions::nothingToExport({ErrorKind::refused, "No notes."});
    for (const auto isAboutSong : {false, true}) { // Then it also says which of the two it is about.
        CAPTURE(isAboutSong);
        ClosingBoth rig;
        isAboutSong ? rig.desk.askAboutSong(message, {}) : rig.desk.ask(message, {});
        rig.settle();
        REQUIRE(rig.asked().isNotEmpty());
        rig.close();
        CHECK(rig.asked() == saveQuestion("Tram", "B"));
        rig.answer("Save");
        CHECK(rig.asked() == saveQuestion("Bus", "A"));
        CHECK_FALSE(rig.hasClosed);
        rig.answer("Don't save");
        CHECK(rig.hasClosed);
        CHECK(rig.tempoIn("Tram") == 144);
        CHECK(rig.tempoIn("Bus") == 97);
    }
}

TEST_CASE("closing with two songs: every pair of answers")
{
    for (const juce::String first : {"Save", "Don't save", "Cancel"})
        for (const juce::String second : {"Save", "Don't save", "Cancel"}) {
            if (first == "Cancel" && second != "Cancel")
                continue; // There is no second question then.
            CAPTURE(first);
            CAPTURE(second);
            ClosingBoth rig;
            rig.close();
            rig.answer(first);
            if (first != "Cancel") {
                // The answer about the other song can still be Cancel, and then this one needs its copies.
                CHECK_FALSE(rig.hasDropped(rig.keeperB));
                rig.answer(second);
            }
            const auto isCancelled = first == "Cancel" || second == "Cancel";
            CHECK(rig.hasClosed != isCancelled);
            CHECK(rig.desk.question() == nullptr);
            CHECK(rig.tempoIn("Tram") == (first == "Save" ? 144 : 120));
            CHECK(rig.tempoIn("Bus") == (second == "Save" ? 133 : 97));
            CHECK(rig.hasDropped(rig.keeperB) == (first == "Don't save" && !isCancelled));
            CHECK(rig.hasDropped(rig.keeper) == (second == "Don't save" && !isCancelled));
            if (!isCancelled)
                continue;
            CHECK(rig.keeper->writesCopies);
            CHECK(rig.keeperB->writesCopies);
            CHECK(rig.desk.songInView() == b);
            CHECK(rig.tempo() == 144);
            rig.show(a);
            CHECK(rig.tempo() == 133);
            CHECK(rig.desk.hasUnsavedChanges());
        }
}

TEST_CASE("closing asks only about a song with changes, and names no place when only one is open")
{
    AAndBRig rig;
    auto hasClosed = false;
    const auto close = [&] {
        rig.desk.close([&hasClosed] { hasClosed = true; });
        rig.settle();
    };
    SUBCASE("neither has any")
    {
        rig.show(b);
        close();
    }
    SUBCASE("only the one that waits")
    {
        rig.edit(133);
        rig.show(b);
        close();
        CHECK(rig.asked() == saveQuestion("Bus", "A"));
        rig.answer("Don't save");
    }
    SUBCASE("B has closed by itself")
    {
        rig.show(b);
        rig.show(a);
        rig.edit(133);
        close();
        CHECK(rig.asked() == "Save changes to " + questions::quoted("Bus") + "?");
        rig.answer("Don't save");
    }
    CHECK(rig.desk.question() == nullptr);
    CHECK(hasClosed);
    CHECK(rig.tempoIn("Bus") == 97);
}

TEST_CASE("closing stops the song that plays, also when it is not in view")
{
    ClosingBoth rig;
    const auto listen = [&rig] {
        rig.hear(0.02);
        rig.model.refreshHeardPlayhead();
    };
    rig.show(a);
    rig.app.workspace.togglePlay();
    listen();
    rig.show(b);
    REQUIRE(rig.desk.songPlaying() == a);
    rig.close();
    listen();
    CHECK(rig.desk.question() != nullptr);
    CHECK_FALSE(rig.desk.songPlaying());
}

TEST_CASE("closing: when the copies of the second song stay, Cancel gives the first one its copies back")
{
    ClosingBoth rig;
    rig.close();
    rig.answer("Don't save");
    rig.keeper->failingDrops = 1;
    rig.answer("Don't save");
    CHECK(rig.asked() == "The recovery copy could not be deleted.");
    CHECK_FALSE(rig.keeperB->writesCopies);
    SUBCASE("Cancel")
    {
        rig.answer("Cancel");
        CHECK_FALSE(rig.hasClosed);
        CHECK(rig.keeperB->writesCopies);
        CHECK(rig.keeper->writesCopies);
        CHECK(rig.desk.canChangeSongs());
    }
    SUBCASE("Try again")
    {
        rig.answer("Try again");
        CHECK(rig.hasClosed);
    }
}

TEST_CASE("closing: an edit after both answers is never lost, and both songs have their copies again")
{
    ClosingBoth rig;
    rig.keeper->holdsDropsBack = true;
    rig.close();
    rig.answer("Don't save");
    rig.answer("Don't save");
    CHECK_FALSE(rig.hasClosed);
    rig.edit(155);
    rig.keeper->holdsDropsBack = false;
    rig.keeper->letDropGo();
    rig.settle();
    CHECK_FALSE(rig.hasClosed);
    CHECK(rig.asked() == saveQuestion("Tram", "B"));
    CHECK(rig.keeper->writesCopies);
    CHECK(rig.keeperB->writesCopies);
    rig.answer("Save");
    CHECK(rig.tempoIn("Tram") == 155);
    rig.answer("Save");
    CHECK(rig.tempoIn("Bus") == 133);
    CHECK(rig.hasClosed);
}

TEST_CASE("closing: an edit while the other song is still being saved never loses its recovery copy")
{
    ClosingBoth rig;
    rig.keeper->holdsSavesBack = true;
    rig.close();
    rig.answer("Don't save");
    rig.answer("Save");
    rig.edit(155);
    rig.keeper->holdsSavesBack = false;
    rig.keeper->endSaveWell();
    rig.settle();
    CHECK_FALSE(rig.hasDropped(rig.keeperB));
    CHECK(rig.keeperB->writesCopies);
    CHECK_FALSE(rig.hasClosed);
    CHECK(rig.asked() == saveQuestion("Tram", "B"));
    rig.answer("Save");
    CHECK(rig.desk.question() == nullptr); // Bus is saved already.
    CHECK(rig.hasClosed);
    CHECK(rig.tempoIn("Tram") == 155);
    CHECK(rig.tempoIn("Bus") == 133);
}

TEST_CASE("closing: a save of the song that waits fails, and the question about its changes still comes")
{
    ClosingBoth rig;
    rig.show(a);
    rig.beginSave();
    rig.show(b);
    rig.close();
    CHECK(rig.asked() == saveQuestion("Tram", "B"));
    rig.keeper->endSaveBadly(SaveTrouble::other);
    rig.settle();
    rig.answer("Save");
    CHECK(rig.asked() == saveQuestion("Bus", "A"));
    rig.answer("Save");
    CHECK(rig.desk.question() == nullptr);
    CHECK(rig.hasClosed);
    CHECK(rig.tempoIn("Bus") == 133);
}

TEST_CASE("closing: the app waits for the save of the song that is not in view")
{
    ClosingBoth rig;
    rig.show(a);
    rig.beginSave();
    rig.show(b);
    rig.close();
    rig.answer("Don't save");
    CHECK(rig.desk.question() == nullptr);
    CHECK_FALSE(rig.hasClosed);
    SUBCASE("it works, and nobody is asked about that song")
    {
        rig.keeper->endSaveWell();
        rig.settle();
    }
    SUBCASE("it fails, and the song is not lost")
    {
        rig.keeper->endSaveBadly(SaveTrouble::other);
        rig.settle();
        CHECK_FALSE(rig.hasClosed);
        CHECK(rig.asked() == saveQuestion("Bus", "A"));
        rig.answer("Save");
    }
    CHECK(rig.desk.question() == nullptr);
    CHECK(rig.hasClosed);
    CHECK(rig.tempoIn("Bus") == 133);
    CHECK(rig.tempoIn("Tram") == 120);
}

TEST_CASE("after a crash, each song comes back in its own place")
{
    AfterCrash rig{{{"Tram", b, "Tram"}, {"Bus", a, "Bus"}, {"Older bus", a, "Older bus"}}};
    rig.start();
    CHECK(rig.asked() == recoverQuestion("Bus"));
    CHECK_FALSE(rig.askedText().contains("comes back in B"));
    rig.answer("Recover");
    CHECK(rig.desk.title() == "Bus");
    CHECK(rig.asked() == recoverQuestion("Tram")); // One song for each place. The rest comes at the next start.
    CHECK(rig.askedText().contains("It comes back in B."));
    CHECK_FALSE(rig.desk.canChangeSongs());
    rig.answer("Recover");
    CHECK(rig.desk.question() == nullptr);
    CHECK(rig.desk.songInView() == b);
    CHECK(rig.desk.title() == "Tram");
    CHECK_FALSE(rig.app.workspace.isPlaying());
    CHECK(rig.desk.hasUnsavedChanges(a));
    CHECK(rig.desk.hasUnsavedChanges(b));
    CHECK(rig.keeper->current->name == "Bus");
    CHECK(rig.keeperB->current->name == "Tram");
    CHECK(rig.keeper->events == std::vector<std::string>{"opened"});
    rig.desk.show(a);
    CHECK(rig.desk.title() == "Bus");
    CHECK_FALSE(rig.app.workspace.isPlaying());
}

TEST_CASE("after a crash with several copies for one place, the newest is offered first, and no other one is lost")
{
    AfterCrash rig{{{"Oldest bus", a, "Oldest bus", 1},
                    {"Older tram", b, "Older tram", 4},
                    {"Bus", a, "Bus", 3},
                    {"Older bus", a, "Older bus", 2},
                    {"Tram", b, "Tram", 5}}};
    rig.start();
    CHECK(rig.asked() == recoverQuestion("Bus"));
    juce::String title = "Bus";
    std::vector<std::string> deleted;
    SUBCASE("the newest comes back") {}
    SUBCASE("Later")
    {
        rig.answer("Later");
        title = "Older bus";
    }
    SUBCASE("Delete")
    {
        rig.answer("Delete");
        title = "Older bus";
        deleted.push_back("delete copy of Bus");
    }
    CHECK(rig.asked() == recoverQuestion(title));
    CHECK(rig.keeper->events == deleted);
    rig.answer("Recover");
    CHECK(rig.desk.title() == title);
    CHECK(rig.asked() == recoverQuestion("Tram"));
    rig.answer("Recover");
    CHECK(rig.desk.question() == nullptr); // The rest is offered at the next start.
    CHECK(rig.desk.title() == "Tram");
    deleted.push_back("opened");
    CHECK(rig.keeper->events == deleted);
    CHECK(rig.keeperB->events == std::vector<std::string>{"opened", "opened"}); // The empty song of a new B came first.
}

TEST_CASE("after a crash, B stays closed when its song does not come back")
{
    AfterCrash rig{{{"Tram", b, "Tram"}}};
    auto label = juce::String{"Later"};
    SUBCASE("Later") {}
    SUBCASE("Delete") { label = "Delete"; }
    SUBCASE("its copy cannot be read")
    {
        rig.keeper->recoverable.insert_or_assign("Tram", Error{ErrorKind::cannotRead, "It is damaged."});
        label = "Recover";
    }
    rig.start();
    CHECK(rig.asked() == recoverQuestion("Tram"));
    rig.answer(label);
    if (label == "Recover") {
        CHECK(rig.asked() == questions::quoted("Tram") + " could not be recovered.");
        rig.answer("OK");
    }
    CHECK(rig.desk.question() == nullptr);
    CHECK(rig.desk.songInView() == a);
    CHECK_FALSE(rig.desk.isOpen(b));
    CHECK(rig.desk.canChangeSongs());
}

TEST_CASE("after a crash, work whose file is open in the other place comes back without a file")
{
    auto isCertain = true;
    SUBCASE("for certain") {}
    SUBCASE("or perhaps, because its drive does not answer")
    {
        isCertain = false;
    }
    AfterCrash rig{{{"Bus", a, "Bus"}, {"Bus of last week", b, isCertain ? "Bus" : "Another way/Bus"}}};
    rig.spareDisk.cannotCompare = [isCertain](const auto&) { return !isCertain; };
    rig.start();
    rig.answer("Recover");
    CHECK(rig.asked() == recoverQuestion("Bus of last week"));
    rig.answer("Recover");
    CHECK(rig.asked() == questions::quoted("Bus of last week (B)") + " came back without its file.");
    CHECK(rig.askedText().startsWith(questions::isOpenIn(questions::quoted("Bus.rib"), a, isCertain)));
    rig.answer("OK");
    CHECK(rig.desk.songInView() == b);
    CHECK(rig.desk.title() == "Bus of last week");
    CHECK(rig.desk.file() == juce::File{});
    CHECK(rig.desk.hasUnsavedChanges());
    rig.desk.save();
    rig.settle();
    CHECK(rig.desk.question() == nullptr);
    REQUIRE(rig.windows->isOpen()); // It asks for a name.
    rig.windows->cancel();
    rig.settle();
    rig.desk.show(a);
    CHECK(rig.desk.file() == rig.song("Bus"));
}

TEST_CASE("after a crash, a Save new from before the question goes ahead when the other song comes back later")
{
    AfterCrash rig{{{"Tram", a, "Tram"}}};
    rig.desk.start();
    rig.edit(133);
    rig.desk.saveNew(pathTo(rig.folders.songs), "Ferry");
    rig.settle();
    REQUIRE(rig.asked() == recoverQuestion("Tram"));
    CHECK(rig.keeper->allSaves.empty());
    rig.answer("Later");
    CHECK(rig.desk.file() == rig.song("Ferry"));
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
    CHECK(rig.desk.question() == nullptr);
}

TEST_CASE("after a crash, a Save new from before the question saves the new song before the other one comes back")
{
    AfterCrash rig{{{"Tram", a, "Tram"}}};
    rig.desk.start();
    rig.edit(133);
    rig.desk.saveNew(pathTo(rig.folders.songs), "Ferry");
    rig.settle();
    rig.answer("Recover");
    CHECK(rig.desk.question() == nullptr);
    REQUIRE(rig.keeper->allSaves.size() == 1);
    CHECK(rig.keeper->files.at(pathTo(rig.song("Ferry"))).song.tempo == Tempo{133});
    CHECK(rig.desk.file() == rig.song("Tram"));
    CHECK(rig.desk.hasUnsavedChanges());
}

TEST_CASE("after a crash, a second Save while RibBit looks for the file of the song asks nothing twice")
{
    AfterCrash rig{{{"Bus", a, "Bus"}}};
    DeskRig::putOnDisk(rig.song("Bus"), "bus");
    rig.start();
    rig.answer("Recover");
    CHECK(rig.desk.question() == nullptr); // It has its file, so there is nothing to say.
    rig.desk.save();
    rig.desk.save();
    rig.settle();
    CHECK(rig.asked() == questions::replaceWithRecovered("Bus.rib").title);
    rig.answer("Cancel");
    CHECK(rig.desk.question() == nullptr);
    CHECK(rig.desk.hasUnsavedChanges());
    CHECK(rig.keeper->allSaves.empty());
}

TEST_CASE("after a crash, a song does not replace its own file when that one is open in the other place by then")
{
    AfterCrash rig{{{"Bus of last week", a, "Old bus"}}};
    const auto bus = rig.addSong("Bus");
    DeskRig::putOnDisk(bus, "bus");
    rig.start();
    rig.answer("Recover");
    rig.desk.show(b);
    rig.settle();
    rig.desk.open(bus);
    rig.settle();
    REQUIRE(rig.desk.file() == bus);
    rig.desk.show(a);
    rig.settle();
    rig.keeper->foundAt = pathTo(bus); // Only now does the app find out what its old file is called here.
    rig.desk.save();
    rig.settle();
    REQUIRE(rig.desk.file() == bus);
    rig.answer("Replace");
    CHECK(rig.asked() == "Nothing was saved.");
    CHECK(rig.askedText().contains(questions::quoted("Bus.rib") + " is open in B."));
    rig.answer("Other place");
    rig.windows->choose(rig.song("Ferry"));
    rig.settle();
    CHECK(rig.desk.question() == nullptr);
    CHECK(rig.desk.file() == rig.song("Ferry"));
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
    REQUIRE(rig.keeper->allSaves.size() == 1);
    CHECK(rig.keeper->allSaves.front().file == pathTo(rig.song("Ferry")));
}

TEST_CASE("with real files, two songs come back after one crash and after the next one")
{
    const test::TemporaryFolder disk;
    const auto folders = disk.appFolders();
    const auto leave = [&folders](const juce::String& title, WhichSong openAs, int tempo) {
        auto song = test::songCalled(title.toStdString());
        song.tempo = Tempo{tempo};
        SongFolder stopped{realDisk(), RunFolder::make(realDisk(), pathTo(folders.recovery)), {}};
        CopyFacts facts;
        facts.title = title.toStdString();
        facts.openAs = openAs;
        REQUIRE(stopped.copies.write(1, songToText(song, soundRulesOf(controlTable())).value(), facts));
    };
    leave("Tram", b, 144);
    leave("Bus", a, 133);
    const auto isSongInEachFolder = [&folders] {
        const auto all = folders.recovery.findChildFiles(juce::File::findDirectories, false);
        return std::ranges::all_of(all, [](const juce::File& each) {
            return each.getNumberOfChildFiles(juce::File::findFiles, "copy-*.song") > 0;
        });
    };
    for (const auto start : {1, 2}) {
        CAPTURE(start);
        RealRig rig{folders}; // It goes without closing.
        rig.waitForQuestion();
        CHECK(rig.desk.question()->title == recoverQuestion("Bus"));
        rig.answer("Recover");
        rig.waitForQuestion();
        CHECK(rig.desk.question()->title == recoverQuestion("Tram"));
        rig.answer("Recover");
        REQUIRE(rig.waitUntil([&rig] { return rig.desk.canChangeSongs(); }));
        CHECK(rig.desk.songInView() == b);
        CHECK(rig.tempo() == Tempo{144});
        CHECK(rig.desk.hasUnsavedChanges(a));
        rig.desk.show(a);
        CHECK(rig.tempo() == Tempo{133});
        CHECK(rig.desk.hasUnsavedChanges(b));
        CHECK(rig.waitUntil(isSongInEachFolder)); // Nothing stays of the folders from before.
    }
}
