// Our endings are not ours alone: a program for 3D films uses .rib, and tools for chips use .bit.
#include "songfile/format/FileLimits.h"
#include "songfile/format/SongText.h"
#include "songfile/format/tests/TestSongs.h"
#include "songfile/storage/FileSaver.h"
#include "songfile/storage/OwnSounds.h"
#include "songfile/storage/SongFile.h"
#include "songfile/storage/tests/TestApp.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

using namespace iconsequence;
using test::FakeDisk;
using test::songIn;
using test::songNamed;
using test::synthRules;
using test::TestApp;

namespace {

namespace fs = std::filesystem;

const fs::path songs = fs::path("/") / "documents" / "Songs";
const fs::path sounds = fs::path("/") / "documents" / "Sounds";
const fs::path song = songs / "Ball.rib";
const std::string notASong = "This is not a song from " ICONSEQUENCE_PRODUCT_NAME ".";
const std::string notASound = "This is not a sound from " ICONSEQUENCE_PRODUCT_NAME ".";

/// Written for this test, in the way that a program for 3D films describes a picture.
const std::string scene = "##RenderMan RIB-Structure 1.1\n"
                          "version 3.04\n"
                          "Display \"ball.tif\" \"file\" \"rgb\"\n"
                          "Projection \"perspective\" \"fov\" [40]\n"
                          "WorldBegin\n"
                          "  Translate 0 0 6\n"
                          "  Sphere 1 -1 1 360\n"
                          "WorldEnd\n";

/// Holds every value that a byte can have.
std::string binaryFile(std::size_t size)
{
    std::string bytes(size, '\0');
    for (std::size_t place = 0; place < size; ++place)
        bytes[place] = static_cast<char>((place * 7 + 166) % 256);
    return bytes;
}

FakeDisk diskWithFolders()
{
    FakeDisk disk;
    disk.folders = {fs::path("/"), fs::path("/") / "documents", songs, sounds, fs::path("/") / "private"};
    return disk;
}

Instrument soundNamed(const std::string& name)
{
    Instrument sound = makeNewSong().instruments[0];
    sound.name = name;
    return sound;
}

/// The disk as a killed app leaves it. The next one can start on it.
FakeDisk afterKilling(FakeDisk disk)
{
    disk.restart();
    disk.killApp();
    return disk;
}

} // namespace

TEST_CASE("another program's file with our ending is not a song, whatever is in it")
{
    FakeDisk disk = diskWithFolders();
    for (const std::string& contents : {scene, scene + binaryFile(100'000), binaryFile(300), binaryFile(5'000'000),
                                        binaryFile(largestFile + 1), std::string("[1, 2]"), std::string("{\"a\": 1}")}) {
        CAPTURE(contents.size());
        disk.put(song, contents);
        const auto opened = openSongFile(disk, song, synthRules());
        REQUIRE_FALSE(opened);
        CHECK(opened.error().kind == ErrorKind::notASongFile);
        CHECK(opened.error().message == notASong);
        CHECK(disk.at(song) == contents);
    }
}

TEST_CASE("a file of ours that has lost its contents is damaged, and not another program's")
{
    FakeDisk disk = diskWithFolders();
    const std::string whole = songToText(*songNamed("Bus"), synthRules()).value();
    for (const std::string& contents : {std::string(), std::string(300, '\0'), std::string(100'000, '\0'),
                                        whole.substr(0, whole.size() / 2), whole.substr(0, 1)}) {
        CAPTURE(contents.size());
        disk.put(song, contents);
        CHECK(openSongFile(disk, song, synthRules()).error().message ==
              "This song file is damaged and cannot be opened.");
    }
}

TEST_CASE("the list of songs holds other programs' files, too, and does not read any file")
{
    FakeDisk disk = diskWithFolders();
    disk.put(songs / "Scene.rib", scene);
    disk.put(songs / "Bus.rib", songToText(*songNamed("Bus"), synthRules()).value());
    disk.put(songs / "Large.rib", binaryFile(5'000'000));
    const auto found = listSongs(disk, songs);
    REQUIRE(found);
    CHECK(found.value().size() == 3);
    CHECK(disk.bytesRead == 0);
    CHECK(openSongFile(disk, songs / "Bus.rib", synthRules()));
}

TEST_CASE("other programs' files among the sounds are named, but not read to their end")
{
    FakeDisk disk = diskWithFolders();
    FileSaver saver(disk, fs::path("/") / "private");
    REQUIRE(saveOwnSound(disk, saver, sounds, soundNamed("Bass"), synthRules()).end.saved);
    REQUIRE(saveOwnSound(disk, saver, sounds, soundNamed("Pad"), synthRules()).end.saved);
    disk.put(sounds / "Chip.bit", binaryFile(20'000'000));
    disk.put(sounds / "Huge chip.bit", binaryFile(largestFile + 1));
    disk.put(sounds / "Text.bit", scene);

    disk.bytesRead = 0;
    const auto found = readOwnSounds(disk, sounds, synthRules());
    CHECK(disk.bytesRead < 50'000);
    REQUIRE(found);
    CHECK(found.value().sounds.size() == 2);
    REQUIRE(found.value().notOpened.size() == 3);
    for (const auto& file : found.value().notOpened)
        CHECK(file.error.message == notASound);
}

TEST_CASE("Save as replaces another program's file only when the person has agreed to that")
{
    for (const std::string& contents : {scene, binaryFile(5'000)}) {
        FakeDisk disk = diskWithFolders();
        disk.put(song, contents);
        TestApp app(disk);
        app.open("New song");
        app.change("Ball");
        CHECK(app.save(song).trouble == SaveTrouble::nameIsTaken);
        CHECK(app.saveCopy(song).trouble == SaveTrouble::nameIsTaken);
        CHECK(disk.at(song) == contents);
        CHECK(app.keeper->hasUnsavedChanges());

        const Agreed agreed = app.agree(song);
        disk.put(song, contents + "more"); // The other program goes on with it while the question is on the screen.
        CHECK(app.save(song, agreed).trouble == SaveTrouble::nameIsTaken);
        CHECK(disk.at(song) == contents + "more");
        CHECK(app.save(song, app.agree(song)).saved);
        CHECK(songIn(disk, song) == "Ball");
    }
}

TEST_CASE("Save does not write over another program's file that has taken the place of the song")
{
    FakeDisk disk = diskWithFolders();
    TestApp app(disk);
    app.open("New song");
    app.change("Ball");
    REQUIRE(app.save(song).saved);
    disk.put(song, scene);
    app.change("Ball 2");
    CHECK(app.save(song).trouble == SaveTrouble::nameIsTaken);
    CHECK(disk.at(song) == scene);
}

TEST_CASE("another program's file keeps its name when a sound is saved or renamed")
{
    FakeDisk disk = diskWithFolders();
    FileSaver saver(disk, fs::path("/") / "private");
    const std::string chip = binaryFile(5'000);
    disk.put(sounds / "Bass.bit", chip);
    const SavedSound bass = saveOwnSound(disk, saver, sounds, soundNamed("Bass"), synthRules());
    REQUIRE(bass.sound);
    CHECK(bass.sound->file == sounds / "Bass 2.bit");

    const SavedSound pad = saveOwnSound(disk, saver, sounds, soundNamed("Pad"), synthRules());
    REQUIRE(pad.sound);
    const SavedSound renamed = renameOwnSound(disk, saver, sounds, *pad.sound, "Bass", synthRules());
    REQUIRE(renamed.sound);
    CHECK(renamed.sound->file == sounds / "Bass 3.bit");
    CHECK(disk.at(sounds / "Bass.bit") == chip);
}

TEST_CASE("another program's file that has the name of a backup stays, and so does the song")
{
    FakeDisk disk = diskWithFolders();
    TestApp app(disk);
    app.open("New song");
    app.change("Ball");
    REQUIRE(app.save(song).saved);
    std::optional<fs::path> taken;
    disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
        if (kind != "rename" || taken || textOf(path.filename()).find(" backup") == std::string::npos)
            return;
        taken = path;
        disk.put(path, scene);
    };
    app.change("Ball 2");
    CHECK_FALSE(app.save(song).saved);
    disk.beforeCall = {};
    REQUIRE(taken);
    CHECK(disk.at(*taken) == scene);
    CHECK(songIn(disk, song) == "Ball");
    CHECK(app.save(song).saved);
    CHECK(disk.at(*taken) == scene);
}

TEST_CASE("another program takes the song's name after a crash: its file stays, and no song is lost")
{
    for (const std::string& contents : {scene, binaryFile(5'000)}) {
        bool hasEnded = false;
        for (int call = 1; !hasEnded; ++call) {
            CAPTURE(call);
            FakeDisk disk = diskWithFolders();
            FakeDisk left = disk;
            {
                TestApp app(disk);
                app.open("New song");
                app.change("Ball");
                REQUIRE(app.save(song).saved);
                app.change("Ball 2");
                app.wait(6); // It gets a recovery copy.
                disk.stopAt(disk.calls() + call, FakeDisk::Moment::after);
                try {
                    static_cast<void>(app.save(song));
                    hasEnded = true;
                } catch (const test::Stopped&) {
                }
                left = afterKilling(disk);
                disk.stopAt(0, FakeDisk::Moment::after); // The app still uses the disk while it closes.
            }
            const std::optional<std::string> before = songIn(left, song);
            left.put(song, contents);
            TestApp next(left);
            const auto copies = next.leftCopies();
            CHECK(left.at(song) == contents);
            if (!hasEnded && before != "Ball 2")
                CHECK((copies.size() == 1 && copies[0].title == "Ball 2"));
            if (!before) { // Killed between the two renames. The song from before is still there under its other name.
                const auto files = left.filesIn(songs);
                CHECK(std::ranges::any_of(files, [&](const fs::path& file) {
                    return textOf(file.filename()).find(" backup") != std::string::npos && songIn(left, file) == "Ball";
                }));
                CHECK(next.troubles.size() == 1);
            }
        }
    }
}
