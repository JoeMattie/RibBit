// What a version of the app leaves in its private folder, the next one must find, whatever the app is called by then and
// however its files end. So everything here is written out. Never change it to make a test pass once a release has
// saved songs.
#include "songfile/format/FileKind.h"
#include "songfile/format/SongText.h"
#include "songfile/format/tests/TestSongs.h"
#include "songfile/storage/tests/TestApp.h"

#include <doctest/doctest.h>

#include <string>
#include <string_view>
#include <vector>

using namespace iconsequence;
using test::FakeDisk;
using test::songIn;
using test::songNamed;
using test::TestApp;

namespace {

namespace fs = std::filesystem;

const fs::path songs = fs::path("/") / "documents" / "Another name" / "Songs";
const fs::path song = songs / "Bus.oldsong";

/// Another app with another name has saved this.
std::string songText(const std::string& name)
{
    const std::string text = songToText(*songNamed(name), test::synthRules()).value();
    const std::string start = "\"savedBy\": \"";
    const std::size_t from = text.find(start) + start.size();
    return text.substr(0, from) + "Another name 0.9" + text.substr(text.find('"', from));
}

struct Rig {
    Rig()
    {
        disk.folders = {fs::path("/"),        fs::path("/") / "documents", songs.parent_path(), songs,
                        fs::path("/") / "private", TestApp::privateFolder, run,                 run / "saves"};
        disk.put(run / "in-use", "");
        disk.put(run / "copy-7.song", newText);
        disk.put(run / "copy-7.json", "{\n"
                                      "  \"title\": \"Night bus\",\n"
                                      "  \"original\": \"/documents/Another name/Songs/Bus.oldsong\",\n"
                                      "  \"keepOriginal\": false,\n"
                                      "  \"songBegan\": 3,\n"
                                      "  \"written\": 5,\n"
                                      "  \"content\": \"" + checksumOf(newText).toText() + "\"\n"
                                      "}\n");
    }

    const fs::path run = TestApp::privateFolder / "app-1-2";
    const std::string oldText = songText("Bus");
    const std::string newText = songText("Night bus");
    FakeDisk disk;
};

} // namespace

TEST_CASE("the private folder, the settings and the files have a name that does not change with that of the app")
{
    CHECK(neutralName == "PatternSequencer");
    CHECK(neutralName.find(ICONSEQUENCE_PRODUCT_NAME) == std::string_view::npos);
    const std::string file = songToText(*songNamed("Bus"), test::synthRules()).value();
    CHECK(file.find("\"savedBy\": \"PatternSequencer ") != std::string::npos);
    CHECK(file.find(ICONSEQUENCE_PRODUCT_NAME) == std::string::npos);
}

TEST_CASE("another version's recovery copy is offered with its title and its place")
{
    Rig rig;
    rig.disk.put(song, rig.oldText);
    TestApp app(rig.disk);
    const auto copies = app.leftCopies();
    REQUIRE(copies.size() == 1);
    CHECK(copies[0].title == "Night bus");
    CHECK(copies[0].original == song);
    CHECK(copies[0].secondsSince1970 == 5);
    CHECK(copies[0].originalSaved);

    app.recover(copies[0]);
    CHECK(app.keeper->hasUnsavedChanges());
    CHECK(app.save(song, app.agree(song)).saved);
    CHECK(songIn(rig.disk, song) == "Night bus");
    CHECK(rig.disk.filesIn(songs) == std::vector{song});
    CHECK(app.troubles.empty());
}

TEST_CASE("another version's save that a crash cut short is put right")
{
    const std::string temporary = "Bus 4f2a.saving";
    const std::string backup = "Bus 4f2a backup.oldsong";
    for (const bool hasNewName : {false, true}) {
        CAPTURE(hasNewName);
        Rig rig;
        rig.disk.put(songs / backup, rig.oldText);
        rig.disk.put(hasNewName ? song : songs / temporary, rig.newText);
        rig.disk.put(rig.run / "saves" / "save-9.note",
                     "\n{\"folder\":\"/documents/Another name/Songs\",\"name\":\"Bus.oldsong\",\"temporary\":\"" +
                         temporary + "\",\"backup\":\"" + backup + "\",\"replaces\":\"" +
                         checksumOf(rig.oldText).toText() + "\",\"newestCopy\":\"7\"}\n" + "\n{\"checked\":\"" +
                         checksumOf(rig.newText).toText() + "\"}\n");
        TestApp app(rig.disk);
        const auto copies = app.leftCopies();
        CHECK(rig.disk.filesIn(songs) == std::vector{song});
        CHECK(songIn(rig.disk, song) == (hasNewName ? "Night bus" : "Bus"));
        CHECK(copies.size() == (hasNewName ? 0 : 1));
        CHECK(app.troubles.empty());
    }
}
