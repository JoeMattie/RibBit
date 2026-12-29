// Presets for effects go the same ways as own sounds, so FilesTest.cpp has the hard cases for both.

#include "songfile/format/SongText.h"
#include "songfile/format/tests/TestSongs.h"
#include "songfile/storage/FileNames.h"
#include "songfile/storage/OwnSounds.h"
#include "songfile/storage/SoundFolders.h"
#include "songfile/storage/tests/FakeDisk.h"

#include <doctest/doctest.h>

#include <string>
#include <vector>

using namespace iconsequence;
using test::FakeDisk;

namespace {

namespace fs = std::filesystem;
using Names = std::vector<std::string>;
using OwnEffect = OwnFileOf<NamedEffect>;

const fs::path folder = fs::path("/") / "documents" / "Effects" / "Pumper";

NamedEffect pumperCalled(const std::string& name, int depth = 50)
{
    return {name, Pumper{.depth = PumperDepth{depth}}};
}

struct Rig {
    Rig() : saver(disk, fs::path("/") / "private")
    {
        disk.folders = {fs::path("/"), fs::path("/") / "documents", fs::path("/") / "private"};
    }

    OwnFilesInFolder<NamedEffect> read(const fs::path& from = folder)
    {
        return readOwnSounds<NamedEffect>(disk, from, rules).value();
    }
    Names names(const fs::path& from = folder)
    {
        Names all;
        for (const OwnEffect& each : read(from).sounds)
            all.push_back(each.sound.name);
        return all;
    }
    OwnEffect save(const NamedEffect& preset, const OwnEffect* inPlaceOf = nullptr)
    {
        const auto saved = saveOwnSound(disk, saver, folder, preset, rules, inPlaceOf);
        REQUIRE(saved.sound);
        return *saved.sound;
    }
    OwnEffect rename(const OwnEffect& preset, const std::string& name)
    {
        const auto renamed = renameOwnSound(disk, saver, folder, preset, name, rules);
        REQUIRE(renamed.sound);
        CHECK_FALSE(renamed.oldOneStays);
        return *renamed.sound;
    }

    KindOfOwnFile<NamedEffect>::Rules rules{Effect{Pumper{}}.index(), "Pumper"};
    FakeDisk disk;
    FileSaver saver;
};

} // namespace

TEST_CASE("own presets for effects are saved, replaced, renamed, moved and deleted")
{
    Rig rig;
    CHECK(rig.read().sounds.empty());
    const OwnEffect deep = rig.save(pumperCalled("Deep", 90));
    CHECK(deep.file == folder / ("Deep" + std::string(effectFile.ending)));
    CHECK(rig.save(pumperCalled("a/b")).file.filename() == "a-b" + std::string(effectFile.ending));
    CHECK(rig.names() == Names{"a/b", "Deep"});
    CHECK(rig.read().sounds[1].sound == pumperCalled("Deep", 90));

    const OwnEffect deeper = rig.save(pumperCalled("Deep", 95), &deep);
    CHECK(deeper.file == deep.file);
    CHECK(rig.read().sounds[1].sound == pumperCalled("Deep", 95));

    const OwnEffect deepest = rig.rename(deeper, "Deepest");
    CHECK(rig.names() == Names{"a/b", "Deepest"});

    const fs::path mine = folder / "Mine";
    REQUIRE(makeSoundFolder<NamedEffect>(rig.disk, mine));
    const auto moved = moveOwnSound(rig.disk, rig.saver, mine, deepest);
    REQUIRE(moved.sound);
    CHECK(rig.names() == Names{"a/b"});
    CHECK(rig.names(mine) == Names{"Deepest"});
    CHECK(removeOwnSound(rig.disk, *moved.sound));
    CHECK(rig.names(mine).empty());
}

TEST_CASE("a preset file from a newer version is never written over")
{
    Rig rig;
    const OwnEffect deep = rig.save(pumperCalled("Deep"));
    const std::string newer =
        test::with(rig.disk.at(deep.file).value(), "\"settings\": {", "\"settings\": {\"wobble\": 3,");
    rig.disk.put(deep.file, newer);
    const auto read = rig.read().sounds;
    REQUIRE(read.size() == 1);
    CHECK(read[0].report.keepOriginal());
    CHECK(rig.save(pumperCalled("Deep", 90), &read[0]).file != deep.file);
    CHECK(rig.disk.at(deep.file) == newer);
}

TEST_CASE("a folder for one kind of effect shows no presets for another, and says why")
{
    Rig rig;
    rig.save(pumperCalled("Deep"));
    const fs::path strange = folder / ("Echo" + std::string(effectFile.ending));
    rig.disk.put(strange, effectToText({"Echo", Delay{}}).value());
    rig.disk.put(folder / "Bass.bit", "a sound");
    CHECK(rig.names() == Names{"Deep"});
    const auto notOpened = rig.read().notOpened;
    REQUIRE(notOpened.size() == 1);
    CHECK(notOpened[0].file == strange);
    CHECK(notOpened[0].error.message == "This preset is for another effect.");
    CHECK_FALSE(saveOwnSound(rig.disk, rig.saver, folder, NamedEffect{"Echo 2", Delay{}}, rig.rules).sound);
    CHECK(rig.names() == Names{"Deep"});
}

TEST_CASE("messages about presets speak of presets")
{
    Rig rig;
    const OwnEffect deep = rig.save(pumperCalled("Deep"));
    const fs::path outside = fs::path("/") / "documents" / "Deep";
    rig.disk.put(outside, rig.disk.at(deep.file).value());
    rig.disk.takeAway(deep.file);
    rig.disk.links[deep.file] = outside;
    const std::string start = "This preset is a link to a file in another place. It can be used, but not ";
    CHECK(removeOwnSound(rig.disk, deep).error().message == start + "deleted.");
    CHECK(renameOwnSound(rig.disk, rig.saver, folder, deep, "Low", rig.rules).end.error.message == start + "renamed.");
    CHECK(moveOwnSound(rig.disk, rig.saver, folder / "Mine", deep).end.error.message == start + "moved.");
}
