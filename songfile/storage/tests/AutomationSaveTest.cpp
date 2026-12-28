// Automation notes through everything that happens to a song on its way to the disk and back.

#include "core/edit/Editor.h"
#include "songfile/format/SongText.h"
#include "songfile/format/tests/TestSongs.h"
#include "songfile/storage/SpareCopies.h"
#include "songfile/storage/tests/TestApp.h"

#include <doctest/doctest.h>

#include <chrono>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace iconsequence;
using test::FakeDisk;
using test::TestApp;

namespace {

namespace fs = std::filesystem;

const fs::path songs = fs::path("/") / "songs";
const fs::path file = songs / "Night loop.rib";
const fs::path otherFile = songs / "Night bus.rib";

const SoundRules& rules = test::synthRules();

/// What moving a control does while an automation note is armed.
Command changeOnBack(SlotPosition position, std::string control, ControlValue value)
{
    return {"Automation", 0, [=](Song& song) -> Status {
                song.patterns.at(0).automation[position].changes[control] = value;
                return Done{};
            }};
}

/// The sample song with automation is open, from its file.
struct Rig {
    Rig() : editor{songFromText(test::songWithAutomation(), rules).value().song}
    {
        disk.folders = {fs::path("/"), songs, fs::path("/") / "private"};
        disk.put(file, text());
        app.emplace(disk);
        app->openFile(file);
        REQUIRE_FALSE(dot());
        editor.markSaved();
        editor.onChange = [this] {
            app->keeper->songChanged(editor.snapshot());
            app->finishAll();
        };
    }

    void change() { REQUIRE(editor.apply(changeOnBack({2, 7}, "instrument.1.cutoff", 1234.5)).ok()); }

    std::string text() const { return songToText(editor.song(), rules).value(); }
    bool dot() { return app->keeper->hasUnsavedChanges(); }

    FakeDisk disk;
    std::optional<TestApp> app;
    Editor editor;
};

} // namespace

TEST_CASE("Undo and Redo of an automation change, with the sign for unsaved changes")
{
    Rig rig;
    const std::string before = rig.text();
    rig.change();
    const std::string after = rig.text();
    REQUIRE(after != before);
    CHECK(rig.dot());
    CHECK(rig.editor.hasUnsavedChanges());

    REQUIRE(rig.editor.undo());
    CHECK(rig.text() == before);
    CHECK_FALSE(rig.dot());
    CHECK_FALSE(rig.editor.hasUnsavedChanges());

    REQUIRE(rig.editor.redo());
    CHECK(rig.text() == after);
    CHECK(rig.dot());

    CHECK(rig.app->save(file).saved);
    CHECK_FALSE(rig.dot());
    CHECK(rig.disk.at(file) == after);
    REQUIRE(rig.editor.undo());
    CHECK(rig.dot());
}

TEST_CASE("after a crash, an automation change that was not saved comes back")
{
    Rig rig;
    rig.change();
    const std::string changed = rig.text();
    rig.app->wait(10);
    rig.app.reset();
    rig.disk.killApp();
    rig.app.emplace(rig.disk);
    const std::vector<LeftCopy> copies = rig.app->leftCopies();
    REQUIRE(copies.size() == 1);
    rig.app->recover(copies[0]);
    CHECK(rig.dot());
    CHECK(rig.app->save(file, rig.app->agree(file)).saved);
    CHECK(rig.disk.at(file) == changed);
}

TEST_CASE("Save as and Rename write the automation notes under the new name")
{
    Rig rig;
    const std::string before = rig.text();
    rig.change();
    SUBCASE("Save as leaves the old file alone")
    {
        CHECK(rig.app->save(otherFile).saved);
        CHECK(rig.disk.at(file) == before);
    }
    SUBCASE("Rename moves it")
    {
        const TestApp::Renamed end = rig.app->rename(otherFile);
        CHECK(end.save.saved);
        CHECK_FALSE(rig.disk.at(file));
    }
    CHECK(rig.disk.at(otherFile) == rig.text());
    CHECK_FALSE(rig.dot());
}

TEST_CASE("a spare copy of a song with automation is made, and it comes back whole")
{
    const HomeOfSongs old{fs::path("/") / "c" / "App 1"};
    const HomeOfSongs now{fs::path("/") / "c" / "App 2"};
    const fs::path privateFolder = fs::path("/") / "c" / "private";
    const UserFolders user{fs::path("/") / "c", fs::path("/") / "c" / "Documents", privateFolder / "Places"};
    FakeDisk disk;
    disk.folders = {fs::path("/"), fs::path("/") / "c", privateFolder, old.folder, old.at("Songs"), now.folder,
                    now.at("Songs")};
    disk.driveNumbers[fs::path("/")] = "computer";
    disk.driveNumbers[fs::path("/") / "c"] = "computer";
    disk.restart();
    const auto copiesFor = [&](const HomeOfSongs& home) {
        auto copies = std::make_unique<SpareCopies>(disk, privateFolder / "Spare", home, user);
        copies->today = [] { return std::chrono::sys_days(std::chrono::year(2027) / 1 / 5); };
        copies->isWhole = [](const std::string&, const std::string& contents) {
            return songFromText(contents, rules).ok();
        };
        return copies;
    };

    const std::string text = test::songWithAutomation();
    const fs::path song = old.at("Songs/Night loop.rib");
    disk.put(song, text);
    REQUIRE(copiesFor(old)->keep(song, std::nullopt, checksumOf(text)));
    for (const fs::path& each : disk.filesIn(old.folder))
        disk.takeAway(each);
    disk.folders.erase(old.at("Songs"));
    disk.folders.erase(old.folder);

    const auto copies = copiesFor(now);
    REQUIRE(copies->start());
    const auto asked = copies->nextToBringBack();
    REQUIRE(asked);
    CHECK(copies->bringBack(*asked).isComplete);
    CHECK(disk.at(now.at("Songs/Night loop.rib")) == text);
}
