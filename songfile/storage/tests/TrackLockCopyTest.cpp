#include "core/edit/Editor.h"
#include "core/edit/SlotCommands.h"
#include "core/edit/TrackLockCommands.h"
#include "songfile/format/SongText.h"
#include "songfile/format/SoundText.h"
#include "songfile/format/tests/TestSongs.h"
#include "songfile/storage/tests/TestApp.h"

#include <doctest/doctest.h>

#include <memory>
#include <optional>
#include <string>

// Instrument Track Lock Mode takes the instruments of the notes away. So the first save with it keeps the file as it was.

using namespace iconsequence;
using test::FakeDisk;
using test::TestApp;

namespace {

namespace fs = std::filesystem;

const fs::path songs = fs::path("/") / "songs";
const fs::path song = songs / "Night loop.rib";
const fs::path kept = songs / "Night loop (before lock mode).rib";
const fs::path second = songs / "Night loop (before lock mode) 2.rib";

const SoundRules& rules = test::synthRules();

/// One note on track 1, which plays this instrument. The song has nine of them.
Song songWithNote(int instrument)
{
    Song made = makeNewSong();
    while (made.instruments.size() < 9) {
        made.instruments.push_back(made.instruments.front());
        made.instruments.back().sound = Identity();
    }
    Editor editor(made);
    REQUIRE(editor.apply(setSlot(0, {0, 0}, Note{.instrument = InstrumentNumber{instrument}})).ok());
    return finishedSong(editor.song(), rules);
}

struct Rig {
    explicit Rig(const Song& inFile = songWithNote(5)) : old{songToText(inFile, rules).value()}, editor{inFile}
    {
        disk.folders = {fs::path("/"), songs, fs::path("/") / "private"};
        disk.put(song, old);
        app.emplace(disk);
        app->openFile(song);
        editor.onChange = [this] { app->keeper->songChanged(editor.snapshot()); };
    }

    void switchOn()
    {
        REQUIRE(editor.apply(switchTrackLockOn(finishedSound({.name = "Start", .controls = {}}, rules))).ok());
        app->finishAll();
    }

    bool isLockedInFile() const { return songFromText(disk.at(song).value(), rules).value().song.trackLock; }

    std::string old;
    FakeDisk disk;
    std::optional<TestApp> app;
    Editor editor;
};

} // namespace

TEST_CASE("the first save after Track Lock went on keeps a copy of the file, and later ones do not")
{
    Rig rig;
    rig.switchOn();
    CHECK(rig.app->keeper->hasUnsavedChanges());
    const SaveEnd end = rig.app->save(song);
    CHECK(end.saved);
    CHECK(end.oldSong == kept);
    CHECK(end.oldSongReason == OldSongReason::beforeTrackLock);
    CHECK(rig.disk.at(kept) == rig.old);
    CHECK(rig.isLockedInFile());
    CHECK_FALSE(rig.app->keeper->hasUnsavedChanges());

    REQUIRE(rig.editor.apply(setSlot(0, {1, 0}, Note{})).ok());
    CHECK(rig.app->save(song).oldSong.empty());
    CHECK(rig.disk.filesIn(songs).size() == 2);
}

TEST_CASE("a song that was saved in this run of the app gets its copy, too")
{
    Rig rig;
    REQUIRE(rig.editor.apply(setSlot(0, {1, 0}, Note{.instrument = InstrumentNumber{9}})).ok());
    CHECK(rig.app->save(song).oldSong.empty());
    const auto before = rig.disk.at(song);
    rig.switchOn();
    CHECK(rig.app->save(song).oldSong == kept);
    CHECK(rig.disk.at(kept) == before);
}

TEST_CASE("Undo, Save, on again and Save finds the copy that is there already, and another song gets a number")
{
    Rig rig;
    rig.switchOn();
    REQUIRE(rig.app->save(song).saved);
    REQUIRE(rig.editor.undo());
    CHECK(rig.app->save(song).oldSong.empty());
    rig.switchOn();
    CHECK(rig.app->save(song).oldSong == kept);
    CHECK(rig.disk.filesIn(songs).size() == 2);

    REQUIRE(rig.editor.undo());
    REQUIRE(rig.editor.apply(setSlot(0, {1, 0}, Note{.instrument = InstrumentNumber{9}})).ok());
    REQUIRE(rig.app->save(song).saved);
    rig.switchOn();
    CHECK(rig.app->save(song).oldSong == second);
    CHECK(rig.disk.at(kept) == rig.old);
}

TEST_CASE("there is no copy when no note loses its instrument, and none for a new name")
{
    SUBCASE("the notes had the instruments of their tracks")
    {
        Rig rig{songWithNote(1)};
        rig.switchOn();
        CHECK(rig.app->save(song).oldSong.empty());
        CHECK(rig.disk.filesIn(songs).size() == 1);
    }
    SUBCASE("a new name replaces nothing")
    {
        Rig rig;
        rig.switchOn();
        CHECK(rig.app->save(songs / "Other.rib").oldSong.empty());
        CHECK(rig.disk.at(song) == rig.old);
    }
    SUBCASE("the mode is off again")
    {
        Rig rig;
        rig.switchOn();
        REQUIRE(rig.editor.undo());
        REQUIRE(rig.editor.apply(setSlot(0, {1, 0}, Note{})).ok());
        CHECK(rig.app->save(song).oldSong.empty());
    }
}

TEST_CASE("without the copy, a song with Track Lock on is not saved")
{
    Rig rig;
    rig.switchOn();
    rig.disk.failEvery("make file", "Night loop (before lock mode)", DiskResult::full);
    const SaveEnd end = rig.app->save(song);
    CHECK_FALSE(end.saved);
    CHECK(end.error.message.find("before Instrument Track Lock Mode") != std::string::npos);
    CHECK(rig.disk.at(song) == rig.old);
    CHECK(rig.app->keeper->hasUnsavedChanges());
    rig.disk.repair();
    CHECK(rig.app->save(song).oldSong == kept);
}

TEST_CASE("an app that is killed at any moment of that save leaves the song as it was in one of the two files")
{
    const int calls = [] {
        Rig rig;
        rig.switchOn();
        rig.disk.restart();
        CHECK(rig.app->save(song).saved);
        return rig.disk.calls();
    }();
    REQUIRE(calls > 20);
    for (int call = 1; call <= calls; ++call) {
        CAPTURE(call);
        for (const auto moment : {FakeDisk::Moment::before, FakeDisk::Moment::during, FakeDisk::Moment::after}) {
            Rig rig;
            rig.switchOn();
            rig.disk.restart();
            rig.disk.stopAt(call, moment);
            try {
                static_cast<void>(rig.app->save(song));
            } catch (const test::Stopped&) {
            }
            FakeDisk after = rig.disk;
            after.restart();
            after.killApp();
            TestApp next(after);
            static_cast<void>(next.leftCopies()); // Settles what the save left.
            CHECK((after.at(song) == rig.old || after.at(kept) == rig.old));
            CHECK(after.has(song));
        }
    }
}
