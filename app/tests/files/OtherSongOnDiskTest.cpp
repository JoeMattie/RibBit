#include "RealRig.h"
#include "songfile/format/SongText.h"

using namespace iconsequence;
using test::DeskRig;
using test::RealRig;

// The song that waits in the other place, with the real keepers and real files.

namespace {
int tempoIn(const juce::File& file)
{
    const auto read = songFromText(file.loadFileAsString().toStdString(), soundRulesOf(controlTable()));
    return read ? read.value().song.tempo.value() : 0;
}

// The song in A has this name and the tempo 101, and it waits. Tram is in view, in B, with 102 in its file and 144 on
// the page.
struct OtherWaits {
    explicit OtherWaits(const juce::String& name) : waiting(song(name))
    {
        rig.edit(101);
        rig.saveIn(waiting);
        show(WhichSong::b);
        rig.edit(102);
        rig.saveIn(tram);
        rig.edit(144);
    }

    juce::File song(const juce::String& name) const { return folders.songs.getChildFile(name + ".rib"); }
    void show(WhichSong which)
    {
        REQUIRE(rig.waitUntil([this] { return desk.canChangeSongs(); }));
        desk.show(which);
        REQUIRE(desk.songInView() == which);
    }
    // Does this until the desk is free for it and asks something.
    void askedAfter(const std::function<void()>& work)
    {
        REQUIRE(rig.waitUntil([&] {
            work();
            return desk.question() != nullptr;
        }));
    }
    void choose(const std::function<void()>& openWindow, const juce::File& file)
    {
        REQUIRE(rig.waitUntil([&] {
            openWindow();
            return rig.windows->isOpen();
        }));
        rig.windows->choose(file);
        rig.waitForQuestion();
    }
    void save()
    {
        desk.save();
        REQUIRE(rig.waitUntil([this] { return !desk.isSaving() && !desk.hasUnsavedChanges(); }));
        CHECK(desk.question() == nullptr);
    }
    void waitForFiles()
    {
        REQUIRE(rig.waitUntil([this] { return !desk.isChangingFiles() && !desk.isLookingAtDisk(); }));
    }
    // Both songs are still saved into their own files, and nobody is asked anything.
    void checkBothGoOn()
    {
        CHECK(desk.file() == tram);
        CHECK(tempoIn(tram) == 102);
        save();
        CHECK(tempoIn(tram) == 144);
        show(WhichSong::a);
        CHECK(desk.file() == waiting);
        CHECK(rig.tempo() == Tempo(101));
        CHECK_FALSE(desk.hasUnsavedChanges());
        rig.edit(155);
        save();
        CHECK(tempoIn(waiting) == 155);
        CHECK(tempoIn(tram) == 144);
    }

    const test::TemporaryFolder disk;
    const AppFolders folders = disk.appFolders();
    RealRig rig{folders};
    SongDesk& desk = rig.desk;
    const juce::File waiting, tram = song("Tram");
};
} // namespace

TEST_CASE("with real files, no way leads to a save or an export over the other song")
{
    OtherWaits songs{"Bus"};
    auto way = songs.waiting;
    auto isThere = true;
    SUBCASE("its own path") {}
    SUBCASE("other capital letters")
    {
        way = songs.song("BUS");
    }
    SUBCASE("a link to it")
    {
        way = songs.song("Link");
        if (!songs.waiting.createSymbolicLink(way, false)) {
            MESSAGE("Not tested, because this computer does not let the app make a link");
            return;
        }
    }
    SUBCASE("a link to its folder")
    {
        const auto link = songs.disk.folder.getChildFile("Way");
        if (!songs.folders.songs.createSymbolicLink(link, false)) {
            MESSAGE("Not tested, because this computer does not let the app make a link");
            return;
        }
        way = link.getChildFile("Bus.rib");
    }
    SUBCASE("its file is gone just now")
    {
        REQUIRE(songs.waiting.deleteFile());
        isThere = false;
    }
    const auto before = songs.waiting.loadFileAsString();
    const auto isRefused = [&songs, &way] {
        CHECK(songs.desk.question()->title == "Nothing was saved.");
        CHECK(songs.desk.question()->text.contains(questions::quoted(way.getFileName()) + " is open in A."));
        songs.rig.answer("Cancel");
    };
    songs.choose([&songs] { songs.desk.saveAs(); }, way);
    isRefused();
    songs.choose([&songs] { songs.desk.exportProjectFile(); }, way);
    isRefused();
    songs.askedAfter([&songs, &way] { songs.desk.overwrite(way, {}); });
    isRefused();
    CHECK(songs.waiting.existsAsFile() == isThere);
    CHECK(songs.waiting.loadFileAsString() == before);
    songs.checkBothGoOn();
}

TEST_CASE("with real files, a song does not get the name of the other one, and is not saved for that either")
{
    OtherWaits songs{"Bus"};
    songs.askedAfter([&songs] { songs.desk.rename("Bus"); });
    CHECK(songs.desk.question()->title == questions::quoted("Tram (B)") + " was not renamed.");
    songs.rig.answer("OK");
    CHECK(tempoIn(songs.waiting) == 101);
    CHECK(songs.desk.hasUnsavedChanges());
    songs.checkBothGoOn();
}

TEST_CASE("with real files, Delete and Move leave the other song where it is")
{
    OtherWaits songs{"Night v2"};
    const std::vector versions{songs.song("Night v1"), songs.waiting, songs.song("Night v3")};
    for (const auto& version : {versions.front(), versions.back()})
        REQUIRE(songs.waiting.copyFileTo(version));
    const auto drafts = songs.folders.songs.getChildFile("Drafts");
    REQUIRE(drafts.createDirectory().wasOk());
    auto areInDrafts = false;
    SUBCASE("Delete")
    {
        songs.rig.recycleBin = [](const juce::File& file) { return file.deleteFile(); };
        songs.askedAfter([&] { songs.desk.deleteVersions("Night", versions); });
        CHECK(songs.desk.question()->lines == juce::StringArray{"Night v1.rib", "Night v3.rib"});
        CHECK(songs.desk.question()->text.startsWith(questions::quoted("Night v2.rib") + " stays. It is open in A."));
        songs.rig.answer("Delete");
    }
    SUBCASE("Move")
    {
        REQUIRE(songs.rig.waitUntil([&songs] { return songs.desk.canChangeSongs(); }));
        songs.desk.moveSongs(versions, drafts, [](const SeveralFilesEnd&) {});
        songs.rig.waitForQuestion();
        CHECK(songs.desk.question()->lines == juce::StringArray{"Night v2.rib: It is open in A."});
        songs.rig.answer("OK");
        areInDrafts = true;
    }
    songs.waitForFiles();
    CHECK(songs.desk.question() == nullptr);
    CHECK(songs.waiting.existsAsFile());
    for (const auto& version : {versions.front(), versions.back()}) {
        CHECK_FALSE(version.existsAsFile());
        CHECK(drafts.getChildFile(version.getFileName()).existsAsFile() == areInDrafts);
    }
    songs.checkBothGoOn();
}
