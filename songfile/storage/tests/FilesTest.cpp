#include "songfile/format/SongText.h"
#include "songfile/format/SoundText.h"
#include "songfile/format/tests/TestSongs.h"
#include "songfile/storage/FileNames.h"
#include "songfile/storage/FolderWork.h"
#include "songfile/storage/OwnSounds.h"
#include "songfile/storage/SongFile.h"
#include "songfile/storage/tests/FakeDisk.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <iterator>
#include <string>
#include <vector>

using namespace iconsequence;
using test::FakeDisk;
using test::synthRules;

namespace {

namespace fs = std::filesystem;

const fs::path folder = fs::path("/") / "documents" / "Sounds";

Instrument soundNamed(const std::string& name)
{
    Instrument sound = makeNewSong().instruments[0];
    sound.name = name;
    return finishedSound(sound, synthRules());
}

struct Rig {
    Rig() : saver(disk, fs::path("/") / "private")
    {
        disk.folders = {fs::path("/"), fs::path("/") / "documents", fs::path("/") / "private"};
    }

    std::vector<OwnSound> sounds() { return readOwnSounds(disk, folder, synthRules()).value().sounds; }
    std::vector<std::string> names()
    {
        std::vector<std::string> all;
        for (const OwnSound& each : sounds())
            all.push_back(each.sound.name);
        return all;
    }
    SavedSound save(const std::string& name, const OwnSound* inPlaceOf = nullptr)
    {
        return saveOwnSound(disk, saver, folder, soundNamed(name), synthRules(), inPlaceOf);
    }

    FakeDisk disk;
    FileSaver saver;
};

using Names = std::vector<std::string>;

} // namespace

TEST_CASE("file names: every title gives a name that Windows accepts")
{
    CHECK(fileNameFor("My song") == "My song");
    CHECK(fileNameFor("a/b") == "a-b");
    CHECK(fileNameFor("<>:\"/\\|?*\n\t\x7f") == "------------");
    CHECK(fileNameFor("") == "Untitled");
    CHECK(fileNameFor("...") == "Untitled");
    CHECK(fileNameFor(" . ", "Bass") == "Bass");
    CHECK(fileNameFor("End. . ") == "End");
    CHECK(fileNameFor("CON") == "CON_");
    CHECK(fileNameFor("nul") == "nul_");
    CHECK(fileNameFor("Com1") == "Com1_");
    CHECK(fileNameFor("LPT³") == "LPT³_");
    CHECK(fileNameFor("COM10") == "COM10");
    CHECK(fileNameFor("Console") == "Console");
    CHECK(fileNameFor("aux.old") == "aux_.old");
    CHECK(fileNameFor("con .x") == "con_ .x");
    CHECK(fileNameFor("Größe 😀 日本") == "Größe 😀 日本");
    CHECK(fileNameFor(std::string(300, 'x')) == std::string(100, 'x'));
    CHECK(fileNameFor(std::string(99, 'x') + " y") == std::string(99, 'x'));
    std::string faces;
    for (int count = 0; count < 300; ++count)
        faces += "😀";
    CHECK(fileNameFor(faces) == faces.substr(0, 400));
    CHECK(fileNameFor("half \xf0\x9f") == "half \xef\xbf\xbd\xef\xbf\xbd");
}

TEST_CASE("file names: a name that somebody types follows the rules of Windows on every system")
{
    using Problem = NameProblem;
    const auto all = [](Problem problem, std::initializer_list<std::string> names) {
        for (const std::string& name : names) {
            CAPTURE(name);
            CHECK(problemWithName(name) == problem);
        }
    };
    all(Problem::empty, {"", " ", "   "});
    all(Problem::forbiddenSign, {"Bus:2", "a/b", "a\\b", "..\\Bus", "<Bus", "Bus>", "\"Bus\"", "Bus|2", "Bus?", "Bus*"});
    all(Problem::forbiddenSign, {"Bus\t2", "Bus\n", std::string("Bus\0", 4), "Bus\x7f", "half \xf0\x9f"});
    all(Problem::badEnd, {"Bus.", "Bus ", "Bus. .", ".", ".."});
    all(Problem::reserved, {"CON", "nul", "Aux", "prn", "COM1", "lpt9", "COM³", "CONIN$", "NUL.old", "con .x"});
    all(Problem::hiddenOnMac, {"._Bus"});
    all(Problem::tooLong, {std::string(101, 'x')});

    std::string faces;
    for (int count = 0; count < 100; ++count)
        faces += "😀";
    const Names good{"Bus", " Bus", ".Bus", "Bus 2.1", "Console", "COM10", "Bus.rib", "Größe 😀 日本", faces,
                     std::string(100, 'x')};
    for (const std::string& name : good) {
        CAPTURE(name);
        CHECK(!problemWithName(name));
    }
    CHECK(problemWithName(faces + "😀") == Problem::tooLong);
}

TEST_CASE("file names: the app never suggests a name that nobody could type")
{
    const Names parts{"", ".", " ", "._", "con", "NUL", "com1", "³", ":", "/", "\\", "\n", "\x7f", "é", "\xf0", "Bus",
                      "12", "$", std::string(60, 'x')};
    for (const std::string& first : parts)
        for (const std::string& second : parts)
            for (const std::string& third : parts) {
                const std::string name = first + second + third;
                CAPTURE(name);
                CHECK(!problemWithName(fileNameFor(name)));
                CHECK(problemWithName(name).has_value() == (fileNameFor(name) != name));
            }
}

TEST_CASE("file names: a path is too long when other programs on this system cannot open it")
{
    const fs::path top = fs::path("/") / "Songs";
    const std::size_t left = longestPath - top.native().size() - 1;
    CHECK(!isPathTooLong(top / std::string(left, 'x')));
    CHECK(isPathTooLong(top / std::string(left + 1, 'x')));
    if constexpr (sizeof(fs::path::value_type) == 2) { // On Windows, an emoji counts as two letters.
        CHECK(!isPathTooLong(top / pathOf(std::string(left - 2, 'x') + "😀")));
        CHECK(isPathTooLong(top / pathOf(std::string(left - 1, 'x') + "😀")));
    }
}

TEST_CASE("file names: the order is that of Explorer and Finder")
{
    const Names inOrder{"2", "10", "010 b", "10 c", "bus", "Bus 1", "bus 1a", "Bus 2", "bus 02 b", "Bus 10", "Bus 10a",
                        "bus 99999999999999999999", "Tram", "tram 1", "Über"};
    for (std::size_t one = 0; one < inOrder.size(); ++one)
        for (std::size_t other = 0; other < inOrder.size(); ++other) {
            CAPTURE(inOrder[one]);
            CAPTURE(inOrder[other]);
            CHECK(isNameBefore(inOrder[one], inOrder[other]) == (one < other));
        }
    CHECK(isNameBefore("Bus", "bus") != isNameBefore("bus", "Bus")); // Always the same order of two that differ.
    CHECK(isNameBefore("Set 02", "Set 2") != isNameBefore("Set 2", "Set 02"));
}

TEST_CASE("file names: accents count as their letter in the order")
{
    CHECK(isNameBefore("Apfel", "Äpfel"));
    CHECK(isNameBefore("Äpfel", "Banane"));
    CHECK(isNameBefore("Emil", "Émile"));
    CHECK(isNameBefore("Émile", "Emma"));
    CHECK(isNameBefore("Über", "Unter"));
    CHECK(isNameBefore("Étage 2", "étage 10"));
    CHECK(isNameBefore("Set 2", "Set 10"));
    CHECK(isNameBefore("bus 2", "Bus 10"));
    CHECK(isNameBefore("ấm 2", "Ấm 10"));
    CHECK(isNameBefore("a\u0302\u0301m 2", "Ấm 10"));
    CHECK(isNameBefore("ấm 2", "A\u0302\u0301m 10"));
    CHECK(isNameBefore("a\u0302\u0301m 2", "A\u0302\u0301m 10"));
    CHECK(isNameBefore("ա 2", "Ա 10"));
    CHECK(isNameBefore("Ա 2", "ա 10"));
    CHECK(isNameBefore("Ёлка 2", "ёлка 10"));
    CHECK(isNameBefore("ёлка 10", "Ёлка 11"));
    CHECK(isNameBefore("ΩΜΕΓΑ 2", "ωμεγα 10"));
    CHECK(isNameBefore("ωμεγα 10", "ΩΜΕΓΑ 11"));
    CHECK(isNameBefore("Ångström", "Apelsin"));
    CHECK(isNameBefore("Ångström", "ångström") != isNameBefore("ångström", "Ångström"));
    CHECK(isNameBefore("Ǻ", "B"));
    CHECK(isNameBefore("ế", "F"));
    CHECK(isNameBefore("ữ", "W"));

    CHECK(isNameBefore("Étage 2", "E\u0301tage 10"));
    CHECK(isNameBefore("E\u0301tage 2", "Étage 10"));
    Names spellings{"F", "E", "Étage 2", "E\u0301tage 2", "Étage 10"};
    std::ranges::sort(spellings, isNameBefore);
    const auto composed = std::ranges::find(spellings, std::string("Étage 2"));
    const auto decomposed = std::ranges::find(spellings, std::string("E\u0301tage 2"));
    CHECK((composed > decomposed ? composed - decomposed : decomposed - composed) == 1);
    CHECK(spellings.back() == "F");

    Names greek{"β", "α", "Ά"};
    std::ranges::sort(greek, isNameBefore);
    CHECK(greek[2] == "β");
    CHECK(greek[0] == "Ά");
    CHECK(greek[1] == "α");

    Names cyrillic{"ж", "е", "Ё"};
    std::ranges::sort(cyrillic, isNameBefore);
    CHECK(cyrillic[2] == "ж");
    CHECK(cyrillic[0] == "Ё");
    CHECK(cyrillic[1] == "е");

    CHECK(isNameBefore("Ω", "\x80"));
    CHECK(isNameBefore("Z", "\xff"));
    CHECK(isNameBefore("\xfe", "\xff"));
    CHECK_FALSE(isNameBefore("\xff", "Z"));
    CHECK_FALSE(isNameBefore("\x80", "\x80"));
    CHECK(isNameBefore("Bus", "bus") != isNameBefore("bus", "Bus"));
    CHECK(isNameBefore("Set 02", "Set 2") != isNameBefore("Set 2", "Set 02"));
}

TEST_CASE("file names: the order is a strict weak order")
{
    const Names names{"", "2", "10", "Set 2", "Set 10", "bus", "Bus", "Bus 1", "Bus 02",
                      "Apfel", "Äpfel", "ärger", "Ärger", "Ångström", "ångström",
                      "Étage 2", "étage 10", "E\u0301tage 2", "E\u0301mile", "Émile",
                      "Emil", "Emma", "Über", "Unter", "Öl", "Zug",
                      "ЖУК 2", "жук 10", "Ёлка", "ёлка", "Я", "я",
                      "Ωμέγα", "ωμέγα", "Α", "α", "Β", "β",
                      "æon", "Æon", "œuf", "Œuf", "Straße", "STRASSE", "øre", "Øre", "Łódź", "łódź",
                      "Đorđe", "đorđe", "Ðorðe", "ðorðe", "\xff", "\xfe", "a\xff", "a\xfe",
                      "Ấm 10", "ấm 2", "A\u0302\u0301m 10", "a\u0302\u0301m 2", "Ǻ", "ǻ", "ế", "Ế",
                      "ữ", "Ữ", "Ά", "Ά 2", "α 2", "Ё", "е", "Ա 2", "ա 10"};
    REQUIRE(names.size() >= 54);
    const std::size_t count = names.size();
    std::vector<std::vector<bool>> before(count, std::vector<bool>(count));
    for (std::size_t one = 0; one < count; ++one)
        for (std::size_t other = 0; other < count; ++other)
            before[one][other] = isNameBefore(names[one], names[other]);
    for (std::size_t one = 0; one < count; ++one) {
        CHECK_FALSE(before[one][one]);
        for (std::size_t other = 0; other < count; ++other)
            if (one != other)
                CHECK(before[one][other] != before[other][one]);
    }
    for (std::size_t one = 0; one < count; ++one)
        for (std::size_t other = 0; other < count; ++other)
            for (std::size_t third = 0; third < count; ++third)
                if (before[one][other] && before[other][third])
                    CHECK(before[one][third]);
}

TEST_CASE("a name is another file only when the handles or the mark say so, and stays when neither can say")
{
    CHECK_FALSE(nameIsAnotherFile(true, false));
    CHECK_FALSE(nameIsAnotherFile(true, true));
    CHECK(nameIsAnotherFile(false, false));
    CHECK(nameIsAnotherFile(false, true));
    CHECK_FALSE(nameIsAnotherFile(std::nullopt, false));
    CHECK(nameIsAnotherFile(std::nullopt, true));
    CHECK(nameIsAnotherFile(std::nullopt, std::nullopt));
}

TEST_CASE("songs are listed with the newest first, and nothing else is")
{
    FakeDisk disk;
    disk.folders = {fs::path("/"), folder};
    CHECK(listSongs(disk, folder / "missing").value().empty());
    for (const char* name : {"First.rib", "Notes.txt", "Second.RIB", "._First.rib", "Third.rib"})
        disk.put(folder / name, "");
    const auto songs = listSongs(disk, folder).value();
    REQUIRE(songs.size() == 3);
    CHECK(songs[0].file == folder / "Third.rib");
    CHECK(songs[2].file == folder / "First.rib");
    disk.failEvery("list", "", DiskResult::notAllowed);
    CHECK(!listSongs(disk, folder));
    disk.repair();
    disk.removedDrives = {fs::path("/") / "documents"};
    CHECK(!listSongs(disk, folder)); // Nobody has deleted it.
}

TEST_CASE("opening says why a file cannot be read")
{
    FakeDisk disk;
    disk.folders = {fs::path("/"), folder};
    const fs::path file = folder / "Song.rib";
    CHECK(openSongFile(disk, file, synthRules()).error().kind == ErrorKind::fileMissing);
    disk.put(file, songToText(makeNewSong(), synthRules()).value());
    const auto opened = openSongFile(disk, file, synthRules());
    REQUIRE(opened);
    CHECK(opened.value().file == file);
    CHECK(opened.value().content == checksumOf(*disk.at(file)));
    for (const DiskResult failure : {DiskResult::inUse, DiskResult::notAllowed, DiskResult::failed}) {
        disk.failEvery("read", "", failure);
        CHECK(openSongFile(disk, file, synthRules()).error().kind == ErrorKind::cannotRead);
        disk.repair();
    }
}

TEST_CASE("own sounds are saved, listed, renamed and deleted")
{
    Rig rig;
    CHECK(rig.sounds().empty());
    const SavedSound bass = rig.save("Bass");
    REQUIRE(bass.sound);
    CHECK(bass.sound->sound == soundNamed("Bass"));
    CHECK(rig.save("a/b").sound->file == folder / "a-b.bit");
    CHECK(rig.names() == Names{"a/b", "Bass"});
    CHECK(rig.sounds()[1].sound == soundNamed("Bass"));
    CHECK(rig.sounds()[1].content == bass.sound->content);

    const SavedSound kick = renameOwnSound(rig.disk, rig.saver, folder, *bass.sound, "Kick", synthRules());
    REQUIRE(kick.sound);
    CHECK(!kick.oldOneStays);
    CHECK(rig.names() == Names{"a/b", "Kick"});
    CHECK(removeOwnSound(rig.disk, *kick.sound));
    CHECK(rig.names() == Names{"a/b"});
}

TEST_CASE("saving a sound again takes the place of the older one, whatever its file is called")
{
    Rig rig;
    rig.disk.folders.insert(folder);
    rig.disk.put(folder / "From a friend.bit", soundToText(soundNamed("Bass"), synthRules()).value());
    const auto before = rig.sounds();
    REQUIRE(before.size() == 1);
    CHECK(rig.save("Bass", &before[0]).sound->file == folder / "From a friend.bit");
    CHECK(rig.sounds().size() == 1);
}

TEST_CASE("a sound that is a link stays one after it was replaced")
{
    Rig rig;
    const fs::path elsewhere = fs::path("/") / "elsewhere";
    rig.disk.folders.insert(elsewhere);
    const fs::path outside = elsewhere / "Bass.bit";
    const std::string oldText = soundToText(soundNamed("Old"), synthRules()).value();
    rig.disk.put(outside, oldText);
    rig.disk.links[folder / "Bass.bit"] = outside;
    const OwnSound bass{soundNamed("Old"), {}, folder / "Bass.bit", checksumOf(oldText)};

    const SavedSound saved = rig.save("Bass", &bass);
    REQUIRE(saved.sound);
    CHECK(saved.sound->file == folder / "Bass.bit");
    CHECK(!removeOwnSound(rig.disk, *saved.sound));
    CHECK(!renameOwnSound(rig.disk, rig.saver, folder, *saved.sound, "Kick", synthRules()).sound);
    CHECK(rig.disk.at(outside) == soundToText(soundNamed("Bass"), synthRules()).value());
}

TEST_CASE("only the letters of a name change from small to capital")
{
    Rig rig;
    const SavedSound bass = rig.save("bass");
    const SavedSound renamed = renameOwnSound(rig.disk, rig.saver, folder, *bass.sound, "Bass", synthRules());
    CHECK(renamed.sound->sound.name == "Bass");
    CHECK(!renamed.oldOneStays);
    CHECK(rig.names() == Names{"Bass"});
}

TEST_CASE("sound files that we do not fully understand, or that something else changed, stay as they are")
{
    Rig rig;
    rig.disk.folders.insert(folder);
    const fs::path file = folder / "Bass.bit";
    const std::string text = soundToText(soundNamed("Bass"), synthRules()).value();
    const std::string newer = test::with(text, "\"formatVersion\": 1", "\"formatVersion\": 3");
    rig.disk.put(file, newer);
    auto sounds = rig.sounds();
    REQUIRE(sounds.size() == 1);
    REQUIRE(sounds[0].report.keepOriginal());
    CHECK(rig.save("Bass", &sounds[0]).sound->file == folder / "Bass 2.bit");
    CHECK(rig.disk.at(file) == newer);
    CHECK(renameOwnSound(rig.disk, rig.saver, folder, sounds[0], "Kick", synthRules()).oldOneStays);
    CHECK(rig.disk.at(file) == newer);

    // The second one with the same name gets a number in the list only.
    CHECK(rig.names() == Names{"Bass", "Bass 2", "Kick"});
    CHECK(rig.disk.at(folder / "Bass 2.bit")->find("\"Bass\"") != std::string::npos);

    const SavedSound pad = rig.save("Pad");
    rig.disk.put(pad.sound->file, "theirs");
    CHECK(!removeOwnSound(rig.disk, *pad.sound));
    CHECK(rig.save("Pad", &*pad.sound).sound->file == folder / "Pad 2.bit");
    CHECK(rig.disk.at(pad.sound->file) == "theirs");
}

TEST_CASE("another program takes the name of a sound while it is saved: the person hears where the old one is")
{
    Rig rig;
    const SavedSound bass = rig.save("Bass");
    const std::string old = rig.disk.at(bass.sound->file).value();
    rig.disk.beforeCall = [&](const std::string& kind, const fs::path& path) {
        if (kind == "rename" && path == bass.sound->file)
            rig.disk.put(path, "theirs");
    };
    CHECK(rig.save("Bass", &*bass.sound).sound->file == folder / "Bass 2.bit");
    rig.disk.beforeCall = {};
    const auto news = rig.saver.settle();
    REQUIRE(news.size() == 1);
    REQUIRE(news[0].leftThere.size() == 1);
    CHECK(rig.disk.at(news[0].leftThere[0]) == old);
    CHECK(rig.saver.settle().empty());
}

TEST_CASE("a sound whose name begins like a file that a Mac hides is in the list, too")
{
    CHECK(fileNameFor("._Bass") == "-_Bass");
    CHECK(fileNameFor(".Bass") == ".Bass");
    Rig rig;
    CHECK(rig.save("._Bass").sound);
    CHECK(rig.names() == Names{"._Bass"});
}

TEST_CASE("a sound can get the name that one in another folder has")
{
    const fs::path other = folder / "Other";
    Rig rig;
    const SavedSound bass = rig.save("Bass");
    const SavedSound moved = renameOwnSound(rig.disk, rig.saver, other, *bass.sound, "bass", synthRules());
    REQUIRE(moved.sound);
    CHECK(moved.sound->file == other / "bass.bit");
    CHECK(!moved.oldOneStays);
    CHECK(rig.names().empty());
}

TEST_CASE("a sound file that does not open is named, and the others are there")
{
    Rig rig;
    rig.save("Bass");
    rig.disk.put(folder / "Broken.bit", "{");
    const auto found = readOwnSounds(rig.disk, folder, synthRules()).value();
    CHECK(found.sounds.size() == 1);
    REQUIRE(found.notOpened.size() == 1);
    CHECK(found.notOpened[0].file == folder / "Broken.bit");
    CHECK(!found.notOpened[0].error.message.empty());
}

TEST_CASE("a sound behind a link to a drive that is out is named, and one that somebody has deleted is not")
{
    Rig rig;
    rig.save("Bass");
    rig.disk.links[folder / "Air.bit"] = fs::path("/") / "stick" / "Air.bit";
    rig.disk.links[folder / "Band"] = fs::path("/") / "stick" / "Band";
    rig.disk.links[folder / "Old.bit"] = fs::path("/") / "documents" / "Old.bit";
    rig.disk.removedDrives = {fs::path("/") / "stick"};
    const auto found = readOwnSounds(rig.disk, folder, synthRules()).value();
    CHECK(found.sounds.size() == 1);
    REQUIRE(found.notOpened.size() == 1);
    CHECK(found.notOpened[0].file == folder / "Air.bit");
    CHECK(found.notOpened[0].error.message == "This sound cannot be found. Its drive may have been taken out.");
}

TEST_CASE("saving or renaming a sound fails at any call: no sound is lost")
{
    for (const bool renames : {false, true})
        for (const DiskResult failure : {DiskResult::full, DiskResult::inUse, DiskResult::unreachable}) {
            for (int call = 1; call < 60; ++call) {
                Rig rig;
                const SavedSound bass = rig.save("Bass");
                rig.disk.restart();
                rig.disk.failFrom(call, failure);
                const SavedSound end = renames ? renameOwnSound(rig.disk, rig.saver, folder, *bass.sound, "Kick", synthRules())
                                               : rig.save("Bass", &*bass.sound);
                rig.disk.repair();
                static_cast<void>(rig.saver.settle());
                CAPTURE(call);
                const auto left = rig.sounds();
                REQUIRE(!left.empty());
                CHECK(end.end.saved == end.sound.has_value());
                if (end.sound)
                    CHECK(rig.disk.has(end.sound->file));
                if (!end.sound || end.oldOneStays)
                    CHECK(rig.disk.has(bass.sound->file));
            }
        }
}

TEST_CASE("renaming over the file of an earlier try fails at any call: that file stays until the new one is complete")
{
    const fs::path bass = folder / "Bass.bit";
    const fs::path kick = folder / "Kick.bit";
    const auto textFor = [](const Instrument& sound) { return soundToText(sound, synthRules()).value(); };
    int failed = 0;
    for (const bool oldFileIsGone : {true, false})
        for (const DiskResult failure : {DiskResult::full, DiskResult::inUse, DiskResult::unreachable}) {
            for (int call = 1; call < 60; ++call) {
                CAPTURE(call);
                CAPTURE(oldFileIsGone);
                Rig rig;
                OwnSound old = *rig.save("Bass").sound;
                const OwnSound earlierTry = *rig.save("Kick").sound;
                if (oldFileIsGone)
                    rig.disk.takeAway(bass);
                old.sound.isDrum = !old.sound.isDrum; // It has been changed since the earlier try.
                rig.disk.restart();
                rig.disk.failFrom(call, failure);
                const SavedSound end =
                    renameOwnSound(rig.disk, rig.saver, folder, old, "Kick", synthRules(), &earlierTry);
                rig.disk.repair();
                static_cast<void>(rig.saver.settle());

                Instrument wanted = old.sound;
                wanted.name = "Kick";
                const bool isNew = rig.disk.at(kick) == textFor(wanted);
                REQUIRE((isNew || rig.disk.at(kick) == textFor(earlierTry.sound)));
                CHECK(end.end.saved == end.sound.has_value());
                CHECK((isNew || !end.end.saved));
                if (!oldFileIsGone)
                    CHECK(rig.disk.has(bass) == (!end.end.saved || end.oldOneStays));
                failed += end.end.saved ? 0 : 1;
            }
        }
    CHECK(failed > 60);
}

TEST_CASE("when an earlier try has written the very sound after all, renaming writes nothing and removes the old file")
{
    Rig rig;
    const OwnSound old = *rig.save("Bass").sound;
    const OwnSound earlierTry = *rig.save("Kick").sound;
    const auto rename = [&] {
        return renameOwnSound(rig.disk, rig.saver, folder, old, "Kick", synthRules(), &earlierTry);
    };
    rig.disk.failEvery("make file", "", DiskResult::full);

    SUBCASE("it is on the disk")
    {
        const SavedSound end = rename();
        CHECK(end.end.saved);
        CHECK(end.end.note.empty());
        CHECK(end.end.content == earlierTry.content);
        CHECK(end.end.file == folder / "Kick.bit");
        CHECK_FALSE(end.oldOneStays);
        CHECK(rig.names() == Names{"Kick"});
    }
    SUBCASE("nobody knows whether it would be there after a power cut: the old file stays")
    {
        rig.disk.failEvery("flush", "Kick.bit", DiskResult::failed);
        CHECK_FALSE(rename().end.saved);
        CHECK(rig.names() == Names{"Bass", "Kick"});
    }
    SUBCASE("another program has changed it: both files stay")
    {
        rig.disk.put(folder / "Kick.bit", "something else");
        CHECK_FALSE(rename().end.saved);
        CHECK(rig.disk.at(folder / "Kick.bit") == "something else");
        CHECK(rig.disk.has(folder / "Bass.bit"));
    }
}

TEST_CASE("renaming removes no file when the app cannot tell whether the two names lead to one")
{
    Rig rig;
    const OwnSound old = *rig.save("Bass").sound;
    rig.disk.failComparisons();
    const SavedSound end = renameOwnSound(rig.disk, rig.saver, folder, old, "Kick", synthRules());
    CHECK(end.end.saved);
    CHECK(end.oldOneStays);
    CHECK(rig.names() == Names{"Bass", "Kick"});
}
