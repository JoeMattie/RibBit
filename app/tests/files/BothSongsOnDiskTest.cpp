#include "RealRig.h"
#include "songfile/format/SongText.h"
#include "songfile/storage/LeftCopies.h"

using namespace iconsequence;
using test::RealRig;

// Closing and a crash with two open songs, with the real keepers and real files.

namespace {
constexpr auto a = WhichSong::a, b = WhichSong::b;

std::string textOfSong(const std::string& title, int tempo)
{
    auto song = test::songCalled(title);
    song.tempo = Tempo{tempo};
    return songToText(song, soundRulesOf(controlTable())).value();
}

int tempoIn(const juce::File& file)
{
    const auto read = songFromText(file.loadFileAsString().toStdString(), soundRulesOf(controlTable()));
    return read ? read.value().song.tempo.value() : 0;
}

juce::String recoverQuestion(const juce::String& title)
{
    return "Recover " + questions::quoted(title) + "?";
}

struct Songs {
    juce::File song(const juce::String& name) const { return folders.songs.getChildFile(name + ".rib"); }
    int copies() const { return folders.recovery.findChildFiles(juce::File::findFiles, true, "copy-*.song").size(); }

    // What a crash leaves behind of a song that has come from Bus. mustStay says that not all of that file could be
    // read, and when is the time of the copy.
    void leaveWorkOfBus(const std::string& title, WhichSong openAs, int tempo, bool mustStay = false,
                        std::int64_t when = 0) const
    {
        SongFolder stopped{realDisk(), RunFolder::make(realDisk(), pathTo(folders.recovery)), {}};
        CopyFacts facts;
        facts.title = title;
        facts.original = pathTo(bus);
        facts.keepOriginal = mustStay;
        facts.openAs = openAs;
        facts.secondsSince1970 = when;
        REQUIRE(stopped.copies.write(1, textOfSong(title, tempo), facts));
    }

    const test::TemporaryFolder disk;
    const AppFolders folders = disk.appFolders();
    const juce::File bus = song("Bus"), tram = song("Tram");
};

void waitUntilFree(RealRig& rig)
{
    REQUIRE(rig.waitUntil([&rig] { return rig.desk.canChangeSongs() && !rig.desk.isLookingAtDisk(); }));
}

void show(RealRig& rig, WhichSong song)
{
    waitUntilFree(rig);
    rig.desk.show(song);
    REQUIRE(rig.desk.songInView() == song);
}

void answer(RealRig& rig, const juce::String& question, const juce::String& label)
{
    rig.waitForQuestion();
    REQUIRE(rig.desk.question()->title == question);
    rig.answer(label);
}

void recoverBoth(RealRig& rig, const juce::String& first, const juce::String& second, bool isOfOneFile = false)
{
    answer(rig, recoverQuestion(first), "Recover");
    answer(rig, recoverQuestion(second), "Recover");
    if (isOfOneFile)
        answer(rig, questions::quoted(second + " (B)") + " came back without its file.", "OK");
    waitUntilFree(rig);
    REQUIRE(rig.desk.songInView() == b);
}
} // namespace

TEST_CASE("with real files, Cancel at the second song keeps the copies of both, and closing leaves none behind")
{
    const Songs songs;
    const auto saveTram = "Save changes to " + questions::quoted("Tram (B)") + "?";
    const auto saveBus = "Save changes to " + questions::quoted("Bus (A)") + "?";
    {
        RealRig rig{songs.folders};
        rig.edit(101);
        rig.saveIn(songs.bus);
        rig.edit(133);
        show(rig, b);
        rig.edit(102);
        rig.saveIn(songs.tram);
        rig.edit(144);
        REQUIRE(rig.waitUntil([&songs] { return songs.copies() == 2; }, 20'000));

        auto hasClosed = false;
        waitUntilFree(rig);
        rig.desk.close([&hasClosed] { hasClosed = true; });
        answer(rig, saveTram, "Don't save");
        answer(rig, saveBus, "Cancel");
        waitUntilFree(rig);
        CHECK_FALSE(hasClosed);
        CHECK(songs.copies() == 2);
    } // It goes without closing, as in a crash.
    {
        RealRig rig{songs.folders};
        recoverBoth(rig, "Bus", "Tram");
        CHECK(rig.desk.file() == songs.tram);
        CHECK(rig.tempo() == Tempo(144));
        show(rig, a);
        CHECK(rig.desk.file() == songs.bus);
        CHECK(rig.tempo() == Tempo(133));

        auto hasClosed = false;
        waitUntilFree(rig);
        rig.desk.close([&hasClosed] { hasClosed = true; });
        answer(rig, saveBus, "Save");
        answer(rig, "Replace " + questions::quoted("Bus.rib") + " with the recovered song?", "Replace");
        answer(rig, saveTram, "Don't save");
        CHECK(rig.waitUntil([&hasClosed] { return hasClosed; }));
    }
    CHECK(tempoIn(songs.bus) == 133);
    CHECK(tempoIn(songs.tram) == 102);
    CHECK(songs.copies() == 0);

    RealRig last{songs.folders};
    waitUntilFree(last);
    CHECK(last.desk.question() == nullptr);
    CHECK_FALSE(last.desk.isOpen(b));
}

TEST_CASE("with real files, Save after Recover asks nothing when the file was moved away, and writes it again")
{
    const Songs songs;
    REQUIRE(songs.folders.songs.createDirectory().wasOk());
    songs.leaveWorkOfBus("Bus", a, 133);

    RealRig rig{songs.folders};
    answer(rig, recoverQuestion("Bus"), "Recover");
    waitUntilFree(rig);
    CHECK(rig.desk.file() == songs.bus);
    rig.desk.save();
    REQUIRE(rig.waitUntil([&rig] { return rig.desk.question() != nullptr || !rig.desk.hasUnsavedChanges(); }));
    CHECK(rig.desk.question() == nullptr);
    CHECK(tempoIn(songs.bus) == 133);
}

TEST_CASE("with real files, work of the same file in both places comes back, and only one of them keeps that file")
{
    const Songs songs;
    REQUIRE(songs.folders.songs.createDirectory().wasOk());
    REQUIRE(songs.bus.replaceWithText(textOfSong("Bus", 101)));
    songs.leaveWorkOfBus("Bus", a, 133);
    songs.leaveWorkOfBus("Bus of last week", b, 144);

    RealRig rig{songs.folders};
    recoverBoth(rig, "Bus", "Bus of last week", true);
    CHECK(rig.desk.file() == juce::File{});
    CHECK(rig.desk.hasUnsavedChanges());
    CHECK(rig.tempo() == Tempo(144));
    const auto other = songs.song("Bus of last week");
    rig.saveIn(other);
    CHECK(tempoIn(other) == 144);
    CHECK(tempoIn(songs.bus) == 101);

    show(rig, a);
    CHECK(rig.desk.file() == songs.bus);
    CHECK(rig.tempo() == Tempo(133));
    rig.desk.save();
    answer(rig, "Replace " + questions::quoted("Bus.rib") + " with the recovered song?", "Replace");
    CHECK(rig.waitUntil([&rig] { return !rig.desk.hasUnsavedChanges(); }));
    CHECK(tempoIn(songs.bus) == 133);
    CHECK(tempoIn(other) == 144);
}

TEST_CASE("with real files, the newest of several copies for A comes back, and the others at the next starts")
{
    const Songs songs;
    REQUIRE(songs.folders.songs.createDirectory().wasOk());
    REQUIRE(songs.bus.replaceWithText(textOfSong("Bus", 101)));
    // Their folders have random names, so the order on the disk is another one each time.
    songs.leaveWorkOfBus("First bus", a, 111, false, 1'000);
    songs.leaveWorkOfBus("Third bus", a, 133, false, 3'000);
    songs.leaveWorkOfBus("Second bus", a, 122, false, 2'000);
    const auto closeWith = [&songs](const juce::String& title, int tempo) {
        CAPTURE(title);
        RealRig rig{songs.folders};
        answer(rig, recoverQuestion(title), "Recover");
        waitUntilFree(rig);
        CHECK(rig.desk.question() == nullptr);
        CHECK_FALSE(rig.desk.isOpen(b));
        CHECK(rig.tempo() == Tempo(tempo));
        auto hasClosed = false;
        rig.desk.close([&hasClosed] { hasClosed = true; });
        answer(rig, "Save changes to " + questions::quoted("Bus") + "?", "Don't save");
        CHECK(rig.waitUntil([&hasClosed] { return hasClosed; }));
    };
    closeWith("Third bus", 133);
    CHECK(songs.copies() == 2);
    closeWith("Second bus", 122);
    CHECK(songs.copies() == 1);
    closeWith("First bus", 111);
    CHECK(songs.copies() == 0);
    CHECK(tempoIn(songs.bus) == 101);
}

TEST_CASE("with real files, a song that comes back without its file still cannot replace it when it has to stay")
{
    const Songs songs;
    REQUIRE(songs.folders.songs.createDirectory().wasOk());
    REQUIRE(songs.bus.replaceWithText(textOfSong("Bus", 101)));
    songs.leaveWorkOfBus("Bus", a, 133);
    songs.leaveWorkOfBus("Bus of last week", b, 144, true);

    RealRig rig{songs.folders};
    recoverBoth(rig, "Bus", "Bus of last week", true);
    CHECK(rig.desk.file() == juce::File{});
    show(rig, a);
    rig.desk.newSong(); // Bus is not open in A any more after this.
    answer(rig, "Save changes to " + questions::quoted("Bus (A)") + "?", "Don't save");
    REQUIRE(rig.waitUntil([&rig] { return rig.desk.file() == juce::File{}; }));

    show(rig, b);
    rig.desk.saveAs();
    REQUIRE(rig.waitUntil([&rig] { return rig.windows->isOpen(); }));
    rig.windows->choose(songs.bus);
    rig.waitForQuestion();
    CHECK(rig.desk.question()->title == "Nothing was saved.");
    CHECK(rig.desk.question()->text.contains("not everything is as it was"));
    rig.answer("Cancel");
    CHECK(tempoIn(songs.bus) == 101);
    CHECK(rig.desk.hasUnsavedChanges());
}
