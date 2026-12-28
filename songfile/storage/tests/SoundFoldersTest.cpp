#include "songfile/format/SoundText.h"
#include "songfile/format/tests/TestSongs.h"
#include "songfile/storage/SoundFolders.h"
#include "songfile/storage/tests/FakeDisk.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <string>
#include <vector>

using namespace iconsequence;
using test::FakeDisk;
using test::synthRules;

namespace {

namespace fs = std::filesystem;

const fs::path sounds = fs::path("/") / "documents" / "Sounds";
const fs::path drums = sounds / "Drums";

Instrument soundNamed(const std::string& name)
{
    Instrument sound = makeNewSong().instruments[0];
    sound.name = name;
    return finishedSound(sound, synthRules());
}

struct Rig {
    Rig() : saver(disk, fs::path("/") / "private")
    {
        disk.folders = {fs::path("/"), fs::path("/") / "documents", fs::path("/") / "private", sounds, drums};
    }

    OwnSound save(const std::string& name, const fs::path& folder = sounds)
    {
        const auto saved = saveOwnSound(disk, saver, folder, soundNamed(name), synthRules());
        REQUIRE(saved.sound);
        return *saved.sound;
    }

    MovedSound move(const OwnSound& sound, const fs::path& folder = drums)
    {
        return moveOwnSound(disk, saver, folder, sound);
    }

    FakeDisk disk;
    FileSaver saver;
};

std::string messageOf(const Status& status)
{
    return status ? "" : status.error().message;
}

} // namespace

TEST_CASE("a sound moves to another folder in one step, and its file stays as it is")
{
    Rig rig;
    const OwnSound bass = rig.save("Bass");
    const auto before = rig.disk.at(bass.file);
    int renames = 0;
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path&) { renames += kind == "rename"; };
    const MovedSound moved = rig.move(bass);
    CHECK(moved.end.renamed);
    CHECK(renames == 1);
    REQUIRE(moved.sound);
    CHECK(moved.sound->file == drums / "Bass.bit");
    CHECK(moved.sound->sound == bass.sound);
    CHECK(rig.disk.filesIn(sounds) == std::vector{drums / "Bass.bit"});
    CHECK(rig.disk.at(drums / "Bass.bit") == before);

    CHECK(rig.move(*moved.sound).end.renamed); // It is there already.
    CHECK(rig.disk.filesIn(sounds) == std::vector{drums / "Bass.bit"});
    CHECK(rig.move(*moved.sound, sounds).sound->file == bass.file);
}

TEST_CASE("a sound that moves replaces no file, also when another program takes the name just then")
{
    Rig rig;
    const OwnSound bass = rig.save("Bass");
    rig.disk.put(drums / "Bass.bit", "something else");
    SUBCASE("the next name is free") {}
    SUBCASE("until the last moment")
    {
        rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
            if (kind == "rename" && path == drums / "Bass 2.bit")
                rig.disk.put(path, "also something else");
        };
    }
    const bool isTakenLate = rig.disk.beforeCall != nullptr;
    const MovedSound moved = rig.move(bass);
    REQUIRE(moved.sound);
    CHECK(moved.sound->file == drums / (isTakenLate ? "Bass 3.bit" : "Bass 2.bit"));
    CHECK(moved.sound->sound.name == "Bass");
    CHECK(rig.disk.at(drums / "Bass.bit") == "something else");
    CHECK_FALSE(rig.disk.has(bass.file));
}

TEST_CASE("a sound that the app does not understand fully moves with all that is in it")
{
    Rig rig;
    OwnSound bass = rig.save("Bass");
    bass.report.newer = true;
    REQUIRE(bass.report.keepOriginal());
    const auto before = rig.disk.at(bass.file);
    CHECK(rig.move(bass).sound);
    CHECK(rig.disk.at(drums / "Bass.bit") == before);
}

TEST_CASE("a sound that is a link, or that something else has changed, stays where it is")
{
    Rig rig;
    const OwnSound bass = rig.save("Bass");
    std::string message;
    SUBCASE("a link")
    {
        rig.disk.links[bass.file] = fs::path("/") / "documents" / "Bass.bit";
        message = "This sound is a link to a file in another place. It can be used, but not moved.";
    }
    SUBCASE("changed")
    {
        rig.disk.put(bass.file, "something else");
        message = "The file has been changed by something else.";
    }
    const MovedSound moved = rig.move(bass);
    CHECK_FALSE(moved.end.renamed);
    CHECK_FALSE(moved.sound);
    CHECK(moved.end.error.message == message);
    CHECK(rig.disk.has(bass.file));
    CHECK(rig.disk.filesIn(drums).empty());
}

TEST_CASE("moving a sound fails at any call: its file is in one of the two folders, and the answer says in which")
{
    for (const DiskResult failure : {DiskResult::full, DiskResult::inUse, DiskResult::notAllowed})
        for (int call = 1; call < 40; ++call) {
            CAPTURE(call);
            Rig rig;
            const OwnSound bass = rig.save("Bass");
            const auto before = rig.disk.at(bass.file);
            rig.disk.restart();
            rig.disk.failFrom(call, failure);
            const MovedSound moved = rig.move(bass);
            rig.disk.repair();
            const auto left = rig.disk.filesIn(sounds);
            REQUIRE(left.size() == 1);
            CHECK(rig.disk.at(left[0]) == before);
            CHECK(moved.end.renamed == moved.sound.has_value());
            CHECK(left[0] == (moved.sound ? moved.sound->file : bass.file));
        }
}

TEST_CASE("a folder of sounds gets another name with everything in it")
{
    Rig rig;
    rig.save("Kick", drums);
    rig.disk.put(drums / "Notes.txt", "from somebody");
    REQUIRE(renameSoundFolder(rig.disk, drums, sounds / "Beats"));
    CHECK(rig.disk.filesIn(sounds) == std::vector{sounds / "Beats/Kick.bit", sounds / "Beats/Notes.txt"});
    CHECK_FALSE(rig.disk.folders.contains(drums));

    rig.disk.drivesThatIgnoreCase = {fs::path("/")};
    REQUIRE(renameSoundFolder(rig.disk, sounds / "Beats", sounds / "BEATS"));
    CHECK(rig.disk.filesIn(sounds) == std::vector{sounds / "BEATS/Kick.bit", sounds / "BEATS/Notes.txt"});
}

TEST_CASE("on a stick, where a rename is not one step, no sound moves and no folder of sounds gets another name")
{
    Rig rig;
    rig.disk.drivesThatRenameInSteps = {sounds, drums};
    const OwnSound bass = rig.save("Bass");
    rig.save("Kick", drums);
    const auto before = rig.disk.filesIn(sounds);
    REQUIRE(before.size() == 2);
    const MovedSound moved = rig.move(bass);
    CHECK_FALSE(moved.end.renamed);
    CHECK_FALSE(moved.sound);
    CHECK(moved.end.error.message == "Files cannot be renamed or moved safely on this drive. Save a new one instead.");
    CHECK(messageOf(renameSoundFolder(rig.disk, drums, sounds / "Beats")) ==
          "Folders cannot be renamed safely on this drive.");
    CHECK(rig.disk.filesIn(sounds) == before);

    const fs::path second = sounds / "Bass x.saving";
    rig.disk.keepsBothNames = true;
    rig.disk.files[second] = rig.disk.files.at(bass.file);
    CHECK(rig.move(bass).end.trouble == SaveTrouble::dataHasTwoNames);
    rig.disk.takeAway(second);
    CHECK(rig.disk.filesIn(sounds) == before);
    CHECK(rig.disk.folders.contains(drums));
}

TEST_CASE("a folder of sounds never gets the name of something else")
{
    Rig rig;
    rig.save("Kick", drums);
    rig.disk.folders.insert(sounds / "Bass");
    rig.disk.put(sounds / "Leads", "a file");
    for (const char* name : {"Bass", "Leads"})
        CHECK(messageOf(renameSoundFolder(rig.disk, drums, sounds / name)) ==
              "Something else already has this name. Choose another one.");
    CHECK(rig.disk.has(drums / "Kick.bit"));
    CHECK(rig.disk.at(sounds / "Leads") == "a file");
    CHECK(messageOf(renameSoundFolder(rig.disk, sounds / "Gone", sounds / "Pads")) ==
          "The folder cannot be found. Its drive may have been taken out.");
}

TEST_CASE("a folder goes when only the system has something in it, and stays with anything else")
{
    Rig rig;
    rig.disk.put(drums / ".DS_Store", "how Finder shows it");
    SUBCASE("empty")
    {
        CHECK(removeSoundFolder(rig.disk, drums));
        CHECK_FALSE(rig.disk.folders.contains(drums));
        CHECK(rig.disk.filesIn(sounds).empty());
        CHECK(removeSoundFolder(rig.disk, drums)); // It is gone already.
    }
    SUBCASE("with something else")
    {
        SUBCASE("a sound") { rig.save("Kick", drums); }
        SUBCASE("a file from somebody") { rig.disk.put(drums / "Notes.txt", "from somebody"); }
        SUBCASE("a folder") { rig.disk.folders.insert(drums / "Old"); }
        const auto before = rig.disk.filesIn(drums);
        CHECK(messageOf(removeSoundFolder(rig.disk, drums)) == "Something else is in this folder, so it stays.");
        CHECK(rig.disk.filesIn(drums) == before);
        CHECK(rig.disk.folders.contains(drums));
    }
}

TEST_CASE("a file that comes into a folder while it is being deleted stays, whenever it comes")
{
    const fs::path arrived = drums / "Arrived.bit";
    const auto removeWhileOneComes = [&](Rig& rig, int before) {
        rig.disk.put(drums / ".DS_Store", "how Finder shows it");
        int calls = 0;
        rig.disk.beforeCall = [&, before](const auto&, const auto&) {
            if (++calls == before)
                rig.disk.put(arrived, "from somebody");
        };
        const auto removed = removeSoundFolder(rig.disk, drums);
        rig.disk.beforeCall = nullptr;
        CHECK(removed.ok() == (before == 0));
        return calls;
    };
    Rig alone;
    const int calls = removeWhileOneComes(alone, 0);
    REQUIRE(calls > 4);
    for (int before = 1; before <= calls; ++before) {
        CAPTURE(before);
        Rig rig;
        removeWhileOneComes(rig, before);
        CHECK(rig.disk.at(arrived) == "from somebody");
        CHECK(rig.disk.folders.contains(drums));
    }
}
