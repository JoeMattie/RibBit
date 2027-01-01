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
#include <utility>
#include <variant>
#include <vector>

// Instrument Track Lock Mode takes the instruments of the notes away, and switching it off does not bring them back. So
// the first save after that keeps the file as it was, whatever the mode is by then.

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

/// What the first note on track 1 plays in this file.
int instrumentIn(const FakeDisk& disk, const fs::path& file)
{
    const Song read = songFromText(disk.at(file).value(), rules).value().song;
    const auto& slot = slotAt(read, read.order.at(0), {0, 0});
    REQUIRE(std::holds_alternative<Note>(slot));
    return instrumentOn(read, 0, std::get<Note>(slot)).value();
}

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

    void switchOff()
    {
        REQUIRE(editor.apply(switchTrackLockOff()).ok());
        app->finishAll();
    }

    void undo()
    {
        REQUIRE(editor.undo());
        app->finishAll();
    }

    /// On track 1, where the instrument is 1 in the mode.
    void write(int step, int instrument)
    {
        REQUIRE(editor.apply(setSlot(0, {step, 0}, Note{.instrument = InstrumentNumber{instrument}})).ok());
        app->finishAll();
    }

    /// The app is killed once its recovery copy is there. The next run recovers the song.
    void killAndRecover()
    {
        app->wait(10);
        app.reset();
        disk.killApp();
        app.emplace(disk);
        const std::vector<LeftCopy> copies = app->leftCopies();
        REQUIRE(copies.size() == 1);
        app->recover(copies[0]);
    }

    /// A recovered song replaces its file only when the person agrees.
    SaveEnd saveRecovered() { return app->save(song, app->agree(song)); }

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

TEST_CASE("Rename after Track Lock went on leaves the song from before under its old name")
{
    const fs::path renamed = songs / "Night loop v2.rib";
    Rig rig;
    rig.switchOn();
    Agreed agreed;
    SUBCASE("the file is still the one that was opened") {}
    SUBCASE("another program has put that song there again")
    {
        REQUIRE(rig.app->save(song).saved);
        rig.disk.files.erase(kept);
        rig.disk.put(song, rig.old);
        CHECK_FALSE(rig.app->rename(renamed).save.saved); // Not without a question.
        CHECK(rig.disk.at(song) == rig.old);
        agreed = rig.app->agree(song);
    }
    const TestApp::Renamed end = rig.app->rename(renamed, agreed);
    REQUIRE(end.save.saved);
    CHECK(end.rename.renamed);
    CHECK(end.save.oldSong == kept);
    CHECK(end.save.oldSongReason == OldSongReason::beforeTrackLock);
    CHECK(rig.disk.at(kept) == rig.old);
    CHECK(songFromText(rig.disk.at(renamed).value(), rules).value().song.trackLock);
    CHECK_FALSE(rig.app->keeper->hasUnsavedChanges());

    // One copy is enough, and what comes now goes into the file with the new name.
    rig.write(1, 1);
    CHECK(rig.app->save(renamed).oldSong.empty());
    const Song edited = songFromText(rig.disk.at(renamed).value(), rules).value().song;
    CHECK(std::holds_alternative<Note>(slotAt(edited, edited.order.at(0), {1, 0})));
    CHECK(rig.app->rename(songs / "Night loop v3.rib").save.oldSong.empty());
    CHECK(rig.disk.filesIn(songs).size() == 2);
    CHECK(rig.disk.at(kept) == rig.old);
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

TEST_CASE("the mode on and off again before Save keeps a copy, because the instruments do not come back")
{
    Rig rig;
    rig.switchOn();
    rig.switchOff();
    const SaveEnd end = rig.app->save(song);
    CHECK(end.saved);
    CHECK(end.oldSong == kept);
    CHECK(end.oldSongReason == OldSongReason::beforeTrackLock);
    CHECK(rig.disk.at(kept) == rig.old);
    CHECK_FALSE(rig.isLockedInFile());
    CHECK(instrumentIn(rig.disk, song) == 1);
    CHECK(instrumentIn(rig.disk, kept) == 5);

    rig.app->openFile(song);
    CHECK(rig.app->save(song).oldSong.empty());
    CHECK(rig.disk.filesIn(songs).size() == 2);
}

TEST_CASE("after that copy, notes with other instruments need no further one")
{
    Rig rig;
    rig.switchOn();
    rig.switchOff();
    REQUIRE(rig.app->save(song).oldSong == kept);
    rig.write(1, 9);
    CHECK(rig.app->save(song).oldSong.empty());
    rig.write(2, 9);
    CHECK(rig.app->save(song).oldSong.empty());
    CHECK(rig.disk.filesIn(songs).size() == 2);

    rig.switchOn();
    rig.switchOff();
    CHECK(rig.app->save(song).oldSong == second);
    CHECK(rig.disk.at(kept) == rig.old);
}

TEST_CASE("on, off and on again before Save makes one copy, not two")
{
    Rig rig;
    rig.switchOn();
    rig.switchOff();
    rig.switchOn();
    CHECK(rig.app->save(song).oldSong == kept);
    CHECK(rig.disk.at(kept) == rig.old);
    CHECK(rig.isLockedInFile());
    rig.switchOff();
    CHECK(rig.app->save(song).oldSong.empty());
    CHECK(rig.disk.filesIn(songs).size() == 2);
}

TEST_CASE("when Undo has brought the instruments back, there is no copy")
{
    for (const bool wasOff : {false, true}) {
        for (const bool isKilled : {false, true}) {
            CAPTURE(wasOff);
            CAPTURE(isKilled);
            Rig rig;
            rig.switchOn();
            if (wasOff) {
                rig.switchOff();
                rig.undo();
            }
            rig.undo();
            rig.write(1, 9);
            if (isKilled)
                rig.killAndRecover();
            const SaveEnd end = isKilled ? rig.saveRecovered() : rig.app->save(song);
            CHECK(end.saved);
            CHECK(end.oldSong.empty());
            CHECK(instrumentIn(rig.disk, song) == 5);
            CHECK(rig.disk.filesIn(songs).size() == 1);
        }
    }
}

TEST_CASE("Save as leaves the old file as it was, and replacing that one later keeps a copy of it")
{
    const fs::path other = songs / "Other.rib";
    Rig rig;
    rig.switchOn();
    SUBCASE("the mode is still on") {}
    SUBCASE("the mode is off again") { rig.switchOff(); }
    CHECK(rig.app->save(other).oldSong.empty());
    CHECK(rig.disk.at(song) == rig.old);
    CHECK(rig.disk.filesIn(songs).size() == 2);

    CHECK(rig.app->save(song, rig.app->agree(song)).oldSong == kept);
    CHECK(rig.disk.at(kept) == rig.old);
}

TEST_CASE("a song that comes back through Recover keeps the copy, too")
{
    enum class Kills { once, twice, twiceWithAChange };
    for (const int switches : {1, 2, 3}) {
        for (const Kills kills : {Kills::once, Kills::twice, Kills::twiceWithAChange}) {
            CAPTURE(switches);
            CAPTURE(static_cast<int>(kills));
            Rig rig;
            for (int count = 0; count < switches; ++count)
                count % 2 == 0 ? rig.switchOn() : rig.switchOff();
            rig.killAndRecover();
            if (kills == Kills::twiceWithAChange) {
                Song changed = *rig.app->keeper->songToExport().song;
                changed.name = "Another name";
                rig.app->keeper->songChanged(std::make_shared<const Song>(std::move(changed)));
            }
            if (kills != Kills::once)
                rig.killAndRecover();

            CHECK(rig.disk.at(song) == rig.old);
            CHECK(rig.saveRecovered().oldSong == kept);
            CHECK(rig.disk.at(kept) == rig.old);
            CHECK(rig.app->save(song).oldSong.empty());
            CHECK(rig.disk.filesIn(songs).size() == 2);
        }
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
    bool isOff = false;
    SUBCASE("the mode is on") {}
    SUBCASE("the mode is off again") { isOff = true; }
    const auto change = [&](Rig& rig) {
        rig.switchOn();
        if (isOff)
            rig.switchOff();
        rig.disk.restart();
    };
    const int calls = [&] {
        Rig rig;
        change(rig);
        CHECK(rig.app->save(song).saved);
        return rig.disk.calls();
    }();
    REQUIRE(calls > 20);
    for (int call = 1; call <= calls; ++call) {
        CAPTURE(call);
        for (const auto moment : {FakeDisk::Moment::before, FakeDisk::Moment::during, FakeDisk::Moment::after}) {
            Rig rig;
            change(rig);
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

TEST_CASE("Save As keeps custom pad assignments with Track Lock on and off")
{
    for (bool locked : {false, true}) {
        Rig rig;
        if (locked)
            rig.switchOn();
        const auto original = songToText(rig.editor.song(), rules).value();
        CHECK(original.find("padAssignments") == std::string::npos);
        const auto plain = songFromText(original, rules).value().song;
        CHECK(songToText(plain, rules).value() == original);
        const auto mapped = test::with(original, R"("title":)",
            R"("padAssignments": [9,2,3,4,5,6,7,8,9,10,11,12,13,14,15,1], "title":)");
        auto opened = songFromText(mapped, rules);
        REQUIRE(opened.ok());
        REQUIRE_FALSE(opened.value().report.keepOriginal());
        CHECK(opened.value().song.pads.assigned(PadNumber{1}) == InstrumentNumber{9});
        CHECK(opened.value().song.pads.assigned(PadNumber{16}) == InstrumentNumber{1});
        Rig copy(opened.value().song);
        const auto destination = songs / "Pads.rib";
        REQUIRE(copy.app->save(destination).saved);
        const auto saved = copy.disk.at(destination).value();
        CHECK(saved.find("\"formatVersion\": 35,") != std::string::npos);
        CHECK(saved.find("\"oldestReader\": 35,") != std::string::npos);
        auto again = songFromText(saved, rules);
        REQUIRE(again.ok());
        CHECK(again.value().song == opened.value().song);
        CHECK(again.value().song.padInstrument(PadNumber{1}) == InstrumentNumber{locked ? 1 : 9});
    }
}

TEST_CASE("a recovered note offset survives Save As without changing the original")
{
    Rig rig;
    REQUIRE(rig.editor.apply(setOffset(0, SlotRect::single({0, 0}), NoteOffset{21})).ok());
    rig.app->finishAll();
    rig.killAndRecover();
    const auto destination = songs / "Offset.rib";
    REQUIRE(rig.app->save(destination).saved);
    CHECK(rig.disk.at(song) == rig.old);
    const auto reopened = songFromText(rig.disk.at(destination).value(), rules);
    REQUIRE(reopened.ok());
    CHECK(reopened.value().song == rig.editor.song());
}
