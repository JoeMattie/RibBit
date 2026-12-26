#include "songfile/storage/SpareCopies.h"
#include "songfile/storage/tests/FakeDisk.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace iconsequence;
using test::FakeDisk;
using test::Stopped;

namespace {

namespace fs = std::filesystem;
using Moment = FakeDisk::Moment;
using Names = std::vector<std::string>;

// The first folder stands for a drive.
const fs::path computer = fs::path("/") / "c";
const HomeOfSongs older{computer / "user" / "Downloads" / "App 1"};
const HomeOfSongs newer{computer / "user" / "Downloads" / "App 2"};
const HomeOfSongs moved{computer / "user" / "Music" / "App"};
const HomeOfSongs onStick{fs::path("/") / "e" / "App"};
const UserFolders user{computer / "user", computer / "user" / "Documents", computer / "private" / "Places"};
const fs::path spare = computer / "private" / "Spare";

struct Rig {
    Rig()
    {
        for (const HomeOfSongs& home : {older, newer, onStick})
            makeFolder(home.at("Songs"));
        makeFolder(user.places.parent_path());
        disk.restart();
    }

    void makeFolder(const fs::path& folder)
    {
        for (fs::path path = folder; path != path.root_path(); path = path.parent_path())
            disk.folders.insert(path);
        disk.folders.insert(folder.root_path());
    }

    SpareCopies app(const HomeOfSongs& home) { return SpareCopies(disk, spare, home, user, limit); }

    void put(const HomeOfSongs& home, const std::string& name, const std::string& contents)
    {
        makeFolder(home.at(name).parent_path());
        disk.put(home.at(name), contents);
    }
    bool save(const HomeOfSongs& home, const std::string& name, const std::string& contents)
    {
        put(home, name, contents);
        return app(home).keep(home.at(name));
    }
    /// As in the list of songs in the app.
    bool deleteInApp(const HomeOfSongs& home, const std::string& name)
    {
        const Checksum content = checksumOf(*disk.at(home.at(name)));
        disk.takeAway(home.at(name));
        return app(home).forget(home.at(name), content);
    }
    void deleteFolder(const fs::path& folder)
    {
        std::erase_if(disk.files, [&](const auto& file) { return isIn(file.first, folder); });
        std::erase_if(disk.folders, [&](const fs::path& each) { return isIn(each, folder); });
    }
    void moveFolder(const HomeOfSongs& from, const HomeOfSongs& to)
    {
        makeFolder(to.at("Songs"));
        for (const fs::path& file : disk.filesIn(from.folder)) {
            const auto old = disk.files.at(file);
            put(to, nameIn(file, from.folder), old.contents);
            disk.files.at(to.folder / file.lexically_relative(from.folder)).changed = old.changed;
        }
        deleteFolder(from.folder);
    }

    /// The first part of a start. Says which songs the app would ask about.
    std::optional<SongsToBringBack> start(const HomeOfSongs& home)
    {
        app(home).start();
        return app(home).nextToBringBack();
    }
    Names askedAt(const HomeOfSongs& home)
    {
        const auto asked = start(home);
        return asked ? namesOf(asked->songs) : Names{};
    }
    /// Somebody answers "Bring back" to every question.
    std::vector<NewName> bringAllBack(const HomeOfSongs& home)
    {
        std::vector<NewName> names;
        app(home).start();
        while (const auto asked = app(home).nextToBringBack()) {
            const BroughtOver end = app(home).bringBack(asked->lost);
            REQUIRE(end.isComplete);
            names.insert(names.end(), end.newNames.begin(), end.newNames.end());
        }
        app(home).tidy();
        return names;
    }

    static bool isIn(const fs::path& path, const fs::path& folder)
    {
        return std::mismatch(folder.begin(), folder.end(), path.begin(), path.end()).first == folder.end();
    }
    static std::string nameIn(const fs::path& file, const fs::path& folder)
    {
        std::string name = textOf(file.lexically_relative(folder));
        std::ranges::replace(name, '\\', '/');
        return name;
    }
    static Names namesOf(const std::vector<FileInFolder>& songs)
    {
        Names names;
        for (const FileInFolder& song : songs)
            names.push_back(song.name);
        return names;
    }
    /// Every song and sound in this folder, with its content.
    std::map<std::string, std::string> songsIn(const fs::path& folder) const
    {
        std::map<std::string, std::string> songs;
        for (const fs::path& file : disk.filesIn(folder))
            if (file.extension() == ".rib" || file.extension() == ".bit")
                songs[nameIn(file, folder)] = *disk.at(file);
        return songs;
    }
    /// The content of all copies.
    Names copies() const
    {
        Names all;
        for (const auto& [name, contents] : songsIn(spare))
            all.push_back(contents);
        std::ranges::sort(all);
        return all;
    }

    FakeDisk disk;
    std::uint64_t limit = SpareCopies::usualLimit;
};

using Songs = std::map<std::string, std::string>;

auto countOf(const Songs& songs, const std::string& contents)
{
    return std::ranges::count(songs, contents, &Songs::value_type::second);
}

} // namespace

TEST_CASE("spare copies: the newest state of each song is kept")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    CHECK(rig.save(older, "Songs/Band/Tour.rib", "tour"));
    CHECK(rig.save(older, "Songs/Bus.rib", "bus with a roof"));
    CHECK(rig.copies() == Names{"bus with a roof", "tour"});
    CHECK(rig.save(newer, "Songs/Bus.rib", "another bus")); // One more home folder has the same name in it.
    CHECK(rig.copies() == Names{"another bus", "bus with a roof", "tour"});

    // What is not a song in this home folder has no copy.
    CHECK(rig.save(older, "Exports/Bus.wav", "a sound file"));
    rig.disk.put(computer / "user" / "Bus.rib", "elsewhere");
    CHECK(rig.app(older).keep(computer / "user" / "Bus.rib"));
    CHECK(rig.app(older).keep(older.at("Songs/Not there.rib")));
    CHECK(rig.copies() == Names{"another bus", "bus with a roof", "tour"});
    // While the folders are there, nobody is asked.
    CHECK(rig.askedAt(older).empty());
    CHECK(rig.askedAt(newer).empty());
}

TEST_CASE("spare copies: a home folder is gone, and its songs come back into another one")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    CHECK(rig.save(older, "Songs/Band/Tour.rib", "tour"));
    CHECK(rig.save(older, "Beside the app.rib", "beside"));
    CHECK(rig.save(newer, "Songs/Bus.rib", "another bus"));
    const int date = rig.disk.files.at(older.at("Songs/Band/Tour.rib")).changed;
    rig.deleteFolder(older.folder);

    const auto asked = rig.start(newer);
    REQUIRE(asked);
    CHECK(Rig::namesOf(asked->songs) == Names{"Beside the app.rib", "Songs/Band/Tour.rib", "Songs/Bus.rib"});
    CHECK(asked->lost.home.folder == older.folder);
    CHECK(!asked->lost.isHomeThere);
    CHECK(!asked->isAgreed);
    const BroughtOver end = rig.app(newer).bringBack(asked->lost);
    CHECK(end.isComplete);
    CHECK(end.files == 3);
    CHECK(end.newNames == std::vector<NewName>{{"Songs/Bus.rib", "Songs/Bus 2.rib"}});
    const Songs all{{"Beside the app.rib", "beside"},
                    {"Songs/Band/Tour.rib", "tour"},
                    {"Songs/Bus 2.rib", "bus"},
                    {"Songs/Bus.rib", "another bus"}};
    CHECK(rig.songsIn(newer.folder) == all);
    CHECK(rig.disk.files.at(newer.at("Songs/Band/Tour.rib")).changed == date);

    CHECK(!rig.app(newer).nextToBringBack());
    rig.app(newer).tidy();
    CHECK(rig.copies() == Names{"another bus", "beside", "bus", "tour"}); // Those of the new folder now.
    CHECK(rig.disk.filesIn(spare / "lost").empty());
    CHECK(rig.askedAt(newer).empty());
    // And that one can go as well.
    rig.deleteFolder(newer.folder);
    rig.makeFolder(moved.folder);
    CHECK(rig.bringAllBack(moved).empty());
    CHECK(rig.songsIn(moved.folder) == all);
}

TEST_CASE("spare copies: a new copy of the app in the place of the old one")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    rig.deleteFolder(older.folder);
    rig.makeFolder(older.folder);
    SUBCASE("without any song") {}
    SUBCASE("with a song already") { CHECK(rig.save(older, "Songs/Car.rib", "car")); }
    CHECK(rig.askedAt(older) == Names{"Songs/Bus.rib"});
    CHECK(rig.bringAllBack(older).empty());
    CHECK(rig.songsIn(older.folder).at("Songs/Bus.rib") == "bus");
}

TEST_CASE("spare copies: songs come back into a home folder that is not there yet, and neither is the one around it")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    rig.deleteFolder(older.folder);
    const HomeOfSongs later{computer / "user" / "Later" / "App"};
    CHECK(rig.askedAt(later) == Names{"Songs/Bus.rib"});
    CHECK(rig.bringAllBack(later).empty());
    CHECK(rig.songsIn(later.folder) == Songs{{"Songs/Bus.rib", "bus"}});
}

TEST_CASE("spare copies: only the Songs folder is gone")
{
    Rig rig;
    // One has come from an older release, so the note says that it is known here.
    CHECK(rig.save(older, "Songs/Tram.rib", "tram"));
    CHECK(BringOver(rig.disk, newer, user).bringAll(older).isComplete);
    CHECK(rig.save(newer, "Songs/Bus.rib", "bus"));
    CHECK(rig.save(newer, "Beside the app.rib", "beside"));
    rig.app(newer).tidy();
    rig.deleteFolder(newer.at("Songs"));
    const Songs all{{"Beside the app.rib", "beside"}, {"Songs/Bus.rib", "bus"}, {"Songs/Tram.rib", "tram"}};

    const auto asked = rig.start(newer);
    REQUIRE(asked);
    CHECK(Rig::namesOf(asked->songs) == Names{"Songs/Bus.rib", "Songs/Tram.rib"});
    CHECK(asked->lost.isHomeThere);
    SUBCASE("they come back at once")
    {
        CHECK(rig.bringAllBack(newer).empty());
        CHECK(rig.songsIn(newer.folder) == all);
        CHECK(rig.askedAt(newer).empty());
    }
    SUBCASE("somebody saves a new song with an old name before that")
    {
        rig.app(newer).tidy(); // After "Later".
        CHECK(rig.save(newer, "Songs/Bus.rib", "a new bus"));
        CHECK(rig.askedAt(newer) == Names{"Songs/Bus.rib", "Songs/Tram.rib"});
        CHECK(rig.bringAllBack(newer) == std::vector<NewName>{{"Songs/Bus.rib", "Songs/Bus 2.rib"}});
        CHECK(rig.songsIn(newer.folder).at("Songs/Bus.rib") == "a new bus");
        CHECK(rig.songsIn(newer.folder).at("Songs/Bus 2.rib") == "bus");
    }
    SUBCASE("it is deleted a second time before that")
    {
        rig.app(newer).tidy();
        CHECK(rig.save(newer, "Songs/Bus.rib", "a new bus"));
        rig.deleteFolder(newer.at("Songs"));
        rig.bringAllBack(newer);
        const Songs now = rig.songsIn(newer.folder);
        CHECK(now.size() == 4);
        CHECK(countOf(now, "bus") == 1);
        CHECK(countOf(now, "a new bus") == 1);
    }
    SUBCASE("somebody takes it out of the Recycle Bin")
    {
        rig.put(newer, "Songs/Bus.rib", "bus");
        CHECK(rig.askedAt(newer) == Names{"Songs/Tram.rib"});
        rig.put(newer, "Songs/Tram.rib", "tram");
        CHECK(rig.askedAt(newer).empty());
        rig.app(newer).tidy();
        CHECK(rig.copies() == Names{"beside", "bus", "tram", "tram"}); // The older folder has one of them.
    }
}

TEST_CASE("spare copies: only the Songs folder is gone, and then somebody moves the rest or copies it")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Tram.rib", "tram"));
    CHECK(rig.save(older, "Songs/Car.rib", "car"));
    CHECK(BringOver(rig.disk, newer, user).bringAll(older).isComplete);
    CHECK(rig.save(newer, "Songs/Bus.rib", "bus"));
    rig.app(newer).tidy();
    CHECK(rig.deleteInApp(newer, "Songs/Car.rib"));
    rig.deleteFolder(older.folder);
    rig.deleteFolder(newer.at("Songs"));
    REQUIRE(rig.askedAt(newer) == Names{"Songs/Bus.rib", "Songs/Tram.rib"});
    SUBCASE("they are offered in the new place")
    {
        rig.moveFolder(newer, moved);
        rig.deleteFolder(moved.at("Songs"));
        CHECK(rig.askedAt(moved) == Names{"Songs/Bus.rib", "Songs/Tram.rib"});
        CHECK(rig.bringAllBack(moved).empty());
        CHECK(rig.songsIn(moved.folder) == Songs{{"Songs/Bus.rib", "bus"}, {"Songs/Tram.rib", "tram"}});
    }
    SUBCASE("they are offered in a copy of the folder, too, because both have the same spare copies")
    {
        rig.put(moved, "about-this-folder.txt", *rig.disk.at(noteIn(newer.folder)));
        CHECK(rig.askedAt(moved) == Names{"Songs/Bus.rib", "Songs/Tram.rib"});
        CHECK(rig.askedAt(newer) == Names{"Songs/Bus.rib", "Songs/Tram.rib"});
    }
}

TEST_CASE("spare copies: nobody is asked when the folder was moved")
{
    Rig rig;
    CHECK(rig.save(newer, "Songs/Bus.rib", "bus"));
    rig.moveFolder(newer, moved);
    CHECK(rig.askedAt(moved).empty());
    rig.app(moved).tidy();
    CHECK(rig.copies() == Names{"bus"});
    // It is still known by its new place, and only the newest state counts.
    CHECK(rig.save(moved, "Songs/Bus.rib", "bus with a roof"));
    CHECK(rig.askedAt(older).empty());
    rig.deleteFolder(moved.folder);
    CHECK(rig.askedAt(older) == Names{"Songs/Bus.rib"});
    CHECK(rig.copies() == Names{"bus with a roof"});
}

TEST_CASE("spare copies: nobody is asked when the folder was moved, although an older app has noticed it first")
{
    Rig rig;
    CHECK(rig.save(newer, "Songs/Bus.rib", "bus"));
    rig.moveFolder(newer, moved);
    CHECK(rig.askedAt(older) == Names{"Songs/Bus.rib"}); // Nobody can know yet where it is.
    CHECK(rig.askedAt(moved).empty());
    CHECK(rig.askedAt(older).empty());
}

TEST_CASE("spare copies: nobody is asked when somebody deletes an old release after its songs have come over")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    CHECK(rig.save(older, "Songs/Tram.rib", "tram"));
    CHECK(rig.save(older, "Songs/Car.rib", "car"));
    CHECK(BringOver(rig.disk, newer, user).bringAll(older).isComplete);
    CHECK(rig.save(newer, "Songs/Bus.rib", "bus with a roof")); // The old state is still in the old copy.
    CHECK(rig.deleteInApp(newer, "Songs/Tram.rib"));
    rig.app(newer).tidy();
    rig.deleteFolder(older.folder);
    CHECK(rig.askedAt(newer).empty());
    CHECK(rig.copies() == Names{"bus with a roof", "car"}); // Also those that were brought here and never saved.

    // The next release does not find the deleted one either, when both folders are gone.
    rig.deleteFolder(newer.folder);
    rig.makeFolder(moved.folder);
    CHECK(rig.bringAllBack(moved).empty());
    CHECK(rig.songsIn(moved.folder) == Songs{{"Songs/Bus.rib", "bus with a roof"}, {"Songs/Car.rib", "car"}});
}

TEST_CASE("spare copies: a song that was deleted in the last release does not come back from an older one")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Tram.rib", "tram"));
    rig.put(moved, "Songs/Tram.rib", "tram");
    CHECK(rig.deleteInApp(moved, "Songs/Tram.rib"));
    CHECK(rig.save(moved, "Songs/Bus.rib", "bus"));
    rig.put(newer, "Songs/Bus.rib", "bus");
    rig.deleteFolder(older.folder);
    rig.deleteFolder(moved.folder);
    SUBCASE("")
    {
        CHECK(rig.askedAt(newer).empty());
    }
    SUBCASE("while the app cannot note that")
    {
        rig.disk.failEvery("append", "about", DiskResult::full);
        CHECK(rig.askedAt(newer).empty());
        rig.disk.repair();
        CHECK(rig.askedAt(newer).empty());
    }
    CHECK(rig.copies().empty());
}

TEST_CASE("spare copies: a song that was deleted in the app never comes back")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    CHECK(rig.save(older, "Songs/Tram.rib", "tram"));
    SUBCASE("when its folder goes later")
    {
        CHECK(rig.deleteInApp(older, "Songs/Bus.rib"));
        rig.deleteFolder(older.folder);
        CHECK(rig.askedAt(newer) == Names{"Songs/Tram.rib"});
    }
    SUBCASE("when the Songs folder goes later")
    {
        CHECK(rig.deleteInApp(older, "Songs/Bus.rib"));
        rig.deleteFolder(older.at("Songs"));
        CHECK(rig.askedAt(older) == Names{"Songs/Tram.rib"});
    }
    SUBCASE("when it was here and in the folder that is gone")
    {
        rig.put(newer, "Songs/Bus.rib", "bus");
        rig.deleteFolder(older.folder);
        CHECK(rig.askedAt(newer) == Names{"Songs/Tram.rib"});
        CHECK(rig.deleteInApp(newer, "Songs/Bus.rib"));
        CHECK(rig.askedAt(newer) == Names{"Songs/Tram.rib"});
        CHECK(rig.copies() == Names{"tram"});
    }
    SUBCASE("when both folders are gone, and the older one still had it")
    {
        CHECK(BringOver(rig.disk, newer, user).bringAll(older).isComplete);
        rig.app(newer).tidy();
        CHECK(rig.deleteInApp(newer, "Songs/Bus.rib"));
        CHECK(rig.save(newer, "Songs/Car.rib", "car"));
        rig.deleteFolder(older.folder);
        rig.deleteFolder(newer.folder);
        rig.makeFolder(moved.folder);
        CHECK(rig.bringAllBack(moved).empty());
        CHECK(rig.songsIn(moved.folder) == Songs{{"Songs/Car.rib", "car"}, {"Songs/Tram.rib", "tram"}});
    }
    SUBCASE("when it had come back a moment ago, and others are still on their way")
    {
        rig.deleteFolder(older.at("Songs"));
        const auto asked = rig.start(older);
        REQUIRE(asked);
        rig.disk.failEvery("make file", "Tram", DiskResult::full);
        CHECK(!rig.app(older).bringBack(asked->lost).isComplete);
        rig.disk.repair();
        REQUIRE(rig.songsIn(older.folder) == Songs{{"Songs/Bus.rib", "bus"}});
        CHECK(rig.deleteInApp(older, "Songs/Bus.rib"));
        rig.bringAllBack(older);
        CHECK(rig.songsIn(older.folder) == Songs{{"Songs/Tram.rib", "tram"}});
    }
    SUBCASE("when an older folder still has it and goes later")
    {
        rig.put(newer, "Songs/Bus.rib", "bus"); // Somebody has copied it by hand.
        CHECK(rig.deleteInApp(newer, "Songs/Bus.rib"));
        rig.deleteFolder(older.folder);
        CHECK(rig.askedAt(newer) == Names{"Songs/Tram.rib"});
    }
    SUBCASE("but another one that was saved there meanwhile keeps its copy")
    {
        const Checksum old = checksumOf("bus");
        CHECK(rig.save(older, "Songs/Bus.rib", "a new bus"));
        CHECK(rig.app(older).forget(older.at("Songs/Bus.rib"), old)); // It did not work before that.
        CHECK(rig.copies() == Names{"a new bus", "tram"});
    }
    SUBCASE("when nobody could read it before")
    {
        rig.disk.takeAway(older.at("Songs/Bus.rib"));
        CHECK(rig.app(older).forget(older.at("Songs/Bus.rib"), std::nullopt));
        rig.deleteFolder(older.folder);
        CHECK(rig.askedAt(newer) == Names{"Songs/Tram.rib"});
    }
}

TEST_CASE("spare copies: a song that somebody deletes in the app and takes out of the Recycle Bin is not deleted")
{
    const std::string bus = "Songs/Bus.rib";
    for (const HomeOfSongs& last : {older, newer, moved}) // Where the app runs at the end.
        for (const std::string& comesFromOlder : {bus, std::string("Songs/Car.rib")})
            for (const bool isStarted : {true, false}) // Before the folder goes.
                for (const fs::path& goes : {newer.folder, newer.at("Songs")})
                    for (const bool isOlderGone : {true, false}) {
                        CAPTURE(last.folder);
                        CAPTURE(comesFromOlder);
                        CAPTURE(isStarted);
                        CAPTURE(goes);
                        CAPTURE(isOlderGone);
                        Rig rig;
                        rig.makeFolder(moved.folder);
                        CHECK(rig.save(older, comesFromOlder, "bus"));
                        CHECK(BringOver(rig.disk, newer, user).bringAll(older).isComplete);
                        CHECK(rig.save(newer, bus, "bus"));
                        CHECK(rig.deleteInApp(newer, bus));
                        rig.put(newer, bus, "bus");
                        if (isStarted)
                            CHECK(rig.bringAllBack(newer).empty());
                        if (isOlderGone)
                            rig.deleteFolder(older.folder);
                        rig.deleteFolder(goes);
                        const Names copies = rig.copies();
                        REQUIRE(std::ranges::find(copies, "bus") != copies.end());
                        rig.bringAllBack(last);
                        // Without a start in between, the app only knows that somebody has deleted it there.
                        const bool isUnknown = !isStarted && goes != newer.folder && last.folder == newer.folder;
                        CHECK((countOf(rig.songsIn(last.folder), "bus") > 0 || !isOlderGone || isUnknown));
                        CHECK((countOf(rig.songsIn(computer / "user"), "bus") > 0 || isUnknown));
                    }
}

TEST_CASE("spare copies: what somebody does in Explorer counts from the next start on")
{
    Rig rig;
    for (const char* name : {"Bus", "Tram", "Car"})
        CHECK(rig.save(older, "Songs/" + std::string(name) + ".rib", name));
    rig.disk.takeAway(older.at("Songs/Bus.rib"));
    rig.disk.takeAway(older.at("Songs/Tram.rib"));
    rig.put(older, "Songs/Old tram.rib", "Tram");
    rig.put(older, "Songs/Band/New.rib", "from a friend");
    SUBCASE("in the folder of this app") { rig.app(older).tidy(); }
    SUBCASE("in another one")
    {
        rig.app(newer).tidy(); // It has no copy of the new one, but the deleted ones are gone.
        CHECK(rig.copies() == Names{"Car"});
        rig.app(older).tidy();
    }
    CHECK(rig.copies() == Names{"Car", "Tram", "from a friend"});
    rig.deleteFolder(older.folder);
    CHECK(rig.bringAllBack(newer).empty());
    CHECK(rig.songsIn(newer.folder) ==
          Songs{{"Songs/Band/New.rib", "from a friend"}, {"Songs/Car.rib", "Car"}, {"Songs/Old tram.rib", "Tram"}});
}

TEST_CASE("spare copies: the folder comes back while somebody still decides")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    CHECK(rig.save(older, "Songs/Tram.rib", "tram"));
    const auto files = rig.disk.files;
    const auto folders = rig.disk.folders;
    rig.deleteFolder(older.folder);
    CHECK(rig.askedAt(newer).size() == 2);
    rig.app(newer).tidy(); // After "Later".
    for (const auto& [path, file] : files)
        if (Rig::isIn(path, older.folder))
            rig.disk.files[path] = file;
    rig.disk.folders.insert(folders.begin(), folders.end());
    CHECK(rig.askedAt(newer).empty());
    CHECK(rig.askedAt(older).empty());
    rig.app(older).tidy();
    CHECK(rig.copies() == Names{"bus", "tram"});
}

TEST_CASE("spare copies: the Songs folder goes while the app runs")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    SpareCopies app = rig.app(older);
    CHECK(!app.nextToBringBack());
    rig.deleteFolder(older.at("Songs"));
    app.tidy();
    CHECK(rig.askedAt(older) == Names{"Songs/Bus.rib"});
}

TEST_CASE("spare copies: a computer gets only those songs from a stick that were saved on it")
{
    Rig rig;
    rig.put(onStick, "Songs/Tram.rib", "tram");
    SpareCopies app = rig.app(onStick);
    app.isOnRemovableDrive = [](const fs::path& folder) { return Rig::isIn(folder, fs::path("/") / "e"); };
    app.tidy();
    CHECK(rig.copies().empty());
    rig.put(onStick, "Songs/Bus.rib", "bus");
    REQUIRE(!giveMark(rig.disk, onStick.folder).empty());
    CHECK(rig.deleteInApp(onStick, "Songs/Tram.rib")); // It never had a copy.
    CHECK(app.keep(onStick.at("Songs/Bus.rib")));
    app.tidy();
    CHECK(rig.copies() == Names{"bus"});
    rig.put(onStick, "Songs/Band/Car.rib", "car");
    CHECK(rig.deleteInApp(onStick, "Songs/Band/Car.rib")); // And neither did its folder.
}

TEST_CASE("spare copies: no folder can be made for the lost ones, and the app does not try forever")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    rig.deleteFolder(older.folder);
    SUBCASE("a link to nothing has its name") { rig.disk.links[spare / "lost"] = computer / "nothing"; }
    SUBCASE("a file has its name") { rig.disk.put(spare / "lost", "a file"); }
    CHECK(rig.askedAt(newer).empty());
    rig.app(newer).tidy();
    CHECK(rig.copies() == Names{"bus"});
    rig.disk.links.clear();
    rig.disk.takeAway(spare / "lost");
    CHECK(rig.askedAt(newer) == Names{"Songs/Bus.rib"});
}

TEST_CASE("spare copies: two apps start at the same moment, and one of them saves a song with the name of a lost one")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    rig.deleteFolder(older.at("Songs"));
    std::unique_ptr<FolderLock> other;
    REQUIRE(rig.disk.lock(spare / "lock", other) == DiskResult::done);
    SpareCopies app = rig.app(older);
    app.start();
    CHECK(!app.nextToBringBack());
    rig.put(older, "Songs/Bus.rib", "a new bus");
    CHECK(!app.keep(older.at("Songs/Bus.rib")));
    CHECK(rig.copies() == Names{"bus"});
}

TEST_CASE("spare copies: a call fails while the lost ones get a place of their own")
{
    const auto prepare = [](Rig& rig) {
        REQUIRE(rig.save(older, "Songs/Bus.rib", "bus"));
        REQUIRE(rig.save(older, "Songs/Band/Tram.rib", "tram"));
        REQUIRE(rig.save(newer, "Songs/Boat.rib", "boat"));
        rig.deleteFolder(older.at("Songs"));
        rig.disk.restart();
    };
    const auto saveNewBus = [](Rig& rig, SpareCopies& app) {
        rig.put(older, "Songs/Bus.rib", "a new bus");
        app.tidy();
        return app.keep(older.at("Songs/Bus.rib"));
    };
    const auto checkAll = [](Rig& rig, SpareCopies& app) {
        CHECK(app.keep(older.at("Songs/Bus.rib"))); // The app tries again.
        app.tidy();
        CHECK(rig.copies() == Names{"a new bus", "boat", "bus", "tram"});
        Names asked = rig.askedAt(older);
        std::ranges::sort(asked);
        CHECK(asked == Names{"Songs/Band/Tram.rib", "Songs/Bus.rib"});
    };
    Rig whole;
    prepare(whole);
    SpareCopies first = whole.app(older);
    first.start();
    const int atTheStart = whole.disk.calls();
    CHECK(saveNewBus(whole, first));

    // The drive is full from some moment on, and has room again later.
    for (int call = 1; call <= whole.disk.calls(); ++call) {
        CAPTURE(whole.disk.call(call));
        Rig rig;
        prepare(rig);
        SpareCopies app = rig.app(older);
        rig.disk.failFrom(call, DiskResult::full);
        app.start();
        saveNewBus(rig, app);
        rig.disk.repair();
        checkAll(rig, app);
    }
    // Another program has something open, but not any more when the app looks for lost songs.
    for (int call = 1; call <= atTheStart; ++call)
        for (const DiskResult why : {DiskResult::inUse, DiskResult::failed}) {
            CAPTURE(whole.disk.call(call));
            Rig rig;
            prepare(rig);
            SpareCopies app = rig.app(older);
            rig.disk.failFrom(call, why);
            app.start();
            rig.disk.repair();
            CHECK(app.nextToBringBack());
            CHECK(saveNewBus(rig, app));
            checkAll(rig, app);
        }
}

TEST_CASE("spare copies: nobody is asked while only a drive is out")
{
    Rig rig;
    CHECK(rig.save(onStick, "Songs/Bus.rib", "bus"));
    rig.disk.removedDrives.insert(fs::path("/") / "e");
    CHECK(rig.askedAt(older).empty());
    rig.app(older).tidy();
    CHECK(rig.copies() == Names{"bus"});
    rig.disk.removedDrives.clear();
    CHECK(rig.askedAt(older).empty());

    // Another stick with the same letter. The app cannot see that.
    rig.deleteFolder(onStick.folder);
    const auto isStick = [](const fs::path& folder) { return Rig::isIn(folder, fs::path("/") / "e"); };
    {
        SpareCopies app = rig.app(older);
        app.isOnRemovableDrive = isStick;
        CHECK(!app.nextToBringBack());
        app.tidy();
        CHECK(rig.copies() == Names{"bus"});
    }

    // But with the folder still there, it is certain.
    rig.makeFolder(onStick.at("Songs"));
    CHECK(rig.save(onStick, "Songs/Bus.rib", "bus"));
    rig.deleteFolder(onStick.at("Songs"));
    SpareCopies app = rig.app(older);
    app.isOnRemovableDrive = isStick;
    const auto asked = app.nextToBringBack();
    REQUIRE(asked);
    CHECK(asked->lost.isHomeThere);
}

TEST_CASE("spare copies: songs that are still in their place are not lost, whatever happens to the note there")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    CHECK(rig.save(older, "Songs/Tram.rib", "tram"));
    rig.disk.takeAway(noteIn(older.folder));
    CHECK(rig.askedAt(newer).empty());
    CHECK(rig.askedAt(older).empty());
    rig.disk.takeAway(older.at("Songs/Bus.rib"));
    CHECK(rig.askedAt(newer).empty());
    CHECK(rig.songsIn(older.folder).size() == 1);
}

TEST_CASE("spare copies: when there is no room for all, the oldest go first")
{
    Rig rig;
    rig.limit = 10;
    CHECK(rig.save(older, "Songs/A.rib", "aaaa"));
    CHECK(rig.save(older, "Songs/B.rib", "bbbb"));
    CHECK(rig.save(newer, "Songs/C.rib", "cccc"));
    CHECK(rig.copies() == Names{"bbbb", "cccc"});
    CHECK(rig.save(older, "Songs/Big.rib", "more than there is room for"));
    CHECK(rig.copies() == Names{"bbbb", "cccc"});
    // A start copies nothing that would have to go again.
    rig.disk.restart();
    rig.app(older).tidy();
    CHECK(rig.copies() == Names{"bbbb", "cccc"});
    for (int number = 1; number <= rig.disk.calls(); ++number)
        CHECK(!rig.disk.call(number).starts_with("make file"));

    // Those of a folder that is gone stay as long as nobody has answered.
    rig.deleteFolder(older.folder);
    CHECK(rig.askedAt(newer) == Names{"Songs/B.rib"});
    CHECK(rig.save(newer, "Songs/D.rib", "dddd"));
    CHECK(rig.save(newer, "Songs/E.rib", "eeee"));
    rig.app(newer).tidy();
    CHECK(rig.copies() == Names{"bbbb", "eeee"});
    CHECK(rig.askedAt(newer) == Names{"Songs/B.rib"});
}

TEST_CASE("spare copies: songs come before sounds when there is no room for all")
{
    Rig rig;
    rig.limit = 10;
    CHECK(rig.save(older, "Songs/A.rib", "aaaa"));
    CHECK(rig.save(older, "Sounds/B.bit", "bbbb"));
    CHECK(rig.save(older, "Sounds/C.bit", "cccc"));
    CHECK(rig.copies() == Names{"aaaa", "cccc"});
    SUBCASE("also when the sounds are newer")
    {
        CHECK(rig.save(older, "Songs/D.rib", "dddd"));
        CHECK(rig.copies() == Names{"aaaa", "dddd"});
        CHECK(rig.save(older, "Sounds/B.bit", "bbbb"));
        CHECK(rig.copies() == Names{"aaaa", "dddd"});
    }
    SUBCASE("also when nobody else has the sounds any more")
    {
        rig.deleteFolder(older.folder);
        CHECK(rig.askedAt(newer) == Names{"Sounds/C.bit", "Songs/A.rib"});
        CHECK(rig.save(newer, "Songs/D.rib", "dddd"));
        CHECK(rig.copies() == Names{"aaaa", "dddd"});
    }
}

TEST_CASE("spare copies: own sounds are kept like songs")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    CHECK(rig.save(older, "Sounds/Bass.bit", "bass"));
    rig.put(older, "Sounds/Soft/Air.bit", "air"); // Such as one that was brought over.
    rig.app(older).tidy();
    CHECK(rig.copies() == Names{"air", "bass", "bus"});

    SUBCASE("they come back with the songs")
    {
        rig.deleteFolder(older.folder);
        CHECK(rig.askedAt(newer) == Names{"Sounds/Soft/Air.bit", "Sounds/Bass.bit", "Songs/Bus.rib"});
        CHECK(rig.bringAllBack(newer).empty());
        CHECK(rig.songsIn(newer.folder) ==
              Songs{{"Songs/Bus.rib", "bus"}, {"Sounds/Bass.bit", "bass"}, {"Sounds/Soft/Air.bit", "air"}});
        CHECK(rig.askedAt(newer).empty());
    }
    SUBCASE("another sound has the name")
    {
        rig.put(newer, "Sounds/Bass.bit", "another bass");
        rig.deleteFolder(older.folder);
        CHECK(rig.bringAllBack(newer) == std::vector<NewName>{{"Sounds/Bass.bit", "Sounds/Bass 2.bit"}});
        CHECK(rig.songsIn(newer.folder).at("Sounds/Bass.bit") == "another bass");
        CHECK(rig.songsIn(newer.folder).at("Sounds/Bass 2.bit") == "bass");
    }
    SUBCASE("one that was deleted in the app never comes back")
    {
        CHECK(rig.deleteInApp(older, "Sounds/Bass.bit"));
        CHECK(rig.copies() == Names{"air", "bus"});
        rig.app(older).tidy();
        rig.deleteFolder(older.folder);
        CHECK(rig.askedAt(newer) == Names{"Sounds/Soft/Air.bit", "Songs/Bus.rib"});
    }
    SUBCASE("one that was deleted in the app does not come from the lost ones either")
    {
        CHECK(rig.save(newer, "Sounds/Bass.bit", "bass"));
        rig.deleteFolder(older.folder);
        rig.app(newer).start();
        CHECK(rig.deleteInApp(newer, "Sounds/Bass.bit"));
        CHECK(rig.askedAt(newer) == Names{"Sounds/Soft/Air.bit", "Songs/Bus.rib"});
    }
    SUBCASE("only the folder Sounds is gone")
    {
        rig.deleteFolder(older.at("Sounds"));
        CHECK(rig.askedAt(older) == Names{"Sounds/Soft/Air.bit", "Sounds/Bass.bit"});
        rig.bringAllBack(older);
        CHECK(rig.songsIn(older.folder).size() == 3);
    }
    SUBCASE("only the folder Songs is gone")
    {
        rig.deleteFolder(older.at("Songs"));
        CHECK(rig.askedAt(older) == Names{"Songs/Bus.rib"});
        rig.app(older).tidy();
        CHECK(rig.copies() == Names{"air", "bass", "bus"});
    }
    SUBCASE("the folder Sounds goes after the folder Songs")
    {
        rig.deleteFolder(older.at("Songs"));
        CHECK(rig.askedAt(older) == Names{"Songs/Bus.rib"});
        rig.app(older).tidy(); // After "Later".
        rig.deleteFolder(older.at("Sounds"));
        CHECK(rig.askedAt(older) == Names{"Sounds/Soft/Air.bit", "Sounds/Bass.bit", "Songs/Bus.rib"});
    }
    SUBCASE("somebody has deleted one in Explorer")
    {
        rig.disk.takeAway(older.at("Sounds/Bass.bit"));
        CHECK(rig.askedAt(older).empty());
        rig.app(older).tidy();
        CHECK(rig.copies() == Names{"air", "bus"});
    }
    SUBCASE("somebody has deleted a sound in Explorer, and there is no folder for songs")
    {
        rig.deleteFolder(older.at("Songs"));
        CHECK(rig.askedAt(older) == Names{"Songs/Bus.rib"});
        rig.disk.takeAway(older.at("Sounds/Bass.bit"));
        rig.app(older).tidy();
        CHECK(rig.copies() == Names{"air", "bus"});
    }
}

TEST_CASE("spare copies: somebody drops them")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    CHECK(rig.save(onStick, "Songs/Bus.rib", "bus"));
    CHECK(rig.save(onStick, "Songs/Tram.rib", "tram"));
    rig.deleteFolder(older.folder);
    rig.deleteFolder(onStick.folder);
    const auto asked = rig.start(newer);
    REQUIRE(asked);
    REQUIRE(asked->lost.home.folder == onStick.folder); // The newest one comes first.
    SUBCASE("and they are gone")
    {
        CHECK(rig.app(newer).drop(asked->lost));
        CHECK(!rig.app(newer).nextToBringBack()); // The bus is the same one.
        CHECK(rig.copies().empty());
        CHECK(rig.songsIn(newer.folder).empty());
    }
    SUBCASE("but one of them stays")
    {
        rig.disk.failEvery("remove", "Tram", DiskResult::inUse);
        CHECK(!rig.app(newer).drop(asked->lost));
        rig.disk.repair();
        CHECK(rig.askedAt(newer).empty()); // Nobody is asked twice about what they did not want.
        CHECK(rig.copies().empty());
    }
    SUBCASE("but the app cannot note that")
    {
        rig.disk.failEvery("make file", "about", DiskResult::full);
        CHECK(!rig.app(newer).drop(asked->lost));
        rig.disk.repair();
        CHECK(rig.copies().size() == 3);
        CHECK(rig.askedAt(newer).size() == 2); // Nothing is gone, and so the app asks again.
    }
}

TEST_CASE("spare copies: when not all can come back, the next start goes on without asking")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    CHECK(rig.save(older, "Songs/Tram.rib", "tram"));
    CHECK(rig.save(onStick, "Songs/Car.rib", "car"));
    rig.deleteFolder(older.folder);
    auto asked = rig.start(newer);
    REQUIRE(asked);
    rig.disk.failEvery("make file", "Tram", DiskResult::full);
    const BroughtOver end = rig.app(newer).bringBack(asked->lost);
    CHECK(!end.isComplete);
    REQUIRE(end.missing.size() == 1);
    CHECK(end.missing[0].why == DiskResult::full);
    CHECK(rig.copies() == Names{"bus", "car", "tram"});
    rig.disk.repair();
    rig.app(newer).tidy();

    rig.deleteFolder(onStick.folder); // A newer one is gone as well. That does not change what comes first.
    asked = rig.start(newer);
    REQUIRE(asked);
    CHECK(asked->isAgreed);
    CHECK(Rig::namesOf(asked->songs) == Names{"Songs/Tram.rib"});
    CHECK(rig.app(newer).bringBack(asked->lost).isComplete);
    asked = rig.app(newer).nextToBringBack();
    REQUIRE(asked);
    CHECK(!asked->isAgreed);
    CHECK(Rig::namesOf(asked->songs) == Names{"Songs/Car.rib"});
}

TEST_CASE("spare copies: a song joins the lost ones after somebody has agreed, and stays until it was asked about")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    CHECK(rig.save(older, "Songs/Tram.rib", "tram"));
    rig.deleteFolder(older.folder);
    auto asked = rig.start(newer);
    REQUIRE(asked);
    rig.disk.failEvery("make file", "Tram", DiskResult::full);
    REQUIRE(!rig.app(newer).bringBack(asked->lost).isComplete);
    rig.disk.repair();
    rig.put(asked->lost.copies, "Songs/Car.rib", "car"); // It could not be moved there at first.

    asked = rig.start(newer);
    REQUIRE(asked);
    CHECK(asked->isAgreed);
    CHECK(Rig::namesOf(asked->songs) == Names{"Songs/Tram.rib"});
    const BroughtOver end = rig.app(newer).bringBack(asked->lost);
    CHECK(end.isComplete);
    CHECK(end.othersAreThere);
    CHECK(rig.songsIn(newer.folder) == Songs{{"Songs/Bus.rib", "bus"}, {"Songs/Tram.rib", "tram"}});

    asked = rig.start(newer);
    REQUIRE(asked);
    CHECK(!asked->isAgreed);
    CHECK(Rig::namesOf(asked->songs) == Names{"Songs/Car.rib"});
    CHECK(!rig.app(newer).bringBack(asked->lost).othersAreThere);
    CHECK(rig.songsIn(newer.folder).size() == 3);
    CHECK(!rig.start(newer));
}

TEST_CASE("spare copies: bringing over was not finished when the old folder went")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    CHECK(rig.save(older, "Songs/Tram.rib", "tram"));
    rig.disk.failEvery("make file", "Tram", DiskResult::full);
    CHECK(!BringOver(rig.disk, newer, user).bringAll(older).isComplete);
    rig.disk.repair();
    rig.deleteFolder(older.folder);
    const auto asked = rig.start(newer);
    REQUIRE(asked);
    CHECK(asked->isAgreed);
    CHECK(rig.app(newer).bringBack(asked->lost).isComplete);
    CHECK(rig.songsIn(newer.folder) == Songs{{"Songs/Bus.rib", "bus"}, {"Songs/Tram.rib", "tram"}});
}

TEST_CASE("spare copies: two copies of the app do not get in each other's way")
{
    Rig rig;
    CHECK(rig.save(older, "Songs/Bus.rib", "bus"));
    std::unique_ptr<FolderLock> other;
    REQUIRE(rig.disk.lock(spare / "lock", other) == DiskResult::done);
    CHECK(!rig.save(older, "Songs/Bus.rib", "bus with a roof"));
    CHECK(!rig.deleteInApp(older, "Songs/Bus.rib"));
    CHECK(rig.copies() == Names{"bus"});
    rig.deleteFolder(older.folder);
    CHECK(rig.askedAt(newer).empty());
    other.reset();
    CHECK(rig.askedAt(newer) == Names{"Songs/Bus.rib"});
}

TEST_CASE("spare copies: a mark that somebody has changed does not lead to another folder")
{
    for (const char* each : {"../../../user/Music", "a/b", "..", "a b", ""}) {
        const std::string mark = each;
        CAPTURE(mark);
        Rig rig;
        rig.disk.put(noteIn(older.folder), "\n{\"mark\":\"" + mark + "\"}\n");
        rig.save(older, "Songs/Bus.rib", "bus");
        rig.app(older).tidy();
        CHECK(rig.copies().size() == (mark.empty() ? 1U : 0U)); // An empty one is none, so the app gives it one.
        CHECK(rig.songsIn(computer / "user") == Songs{{"Downloads/App 1/Songs/Bus.rib", "bus"}});
    }
}

TEST_CASE("spare copies: the app is stopped or a call fails while it replaces a copy")
{
    const auto prepare = [](Rig& rig) {
        REQUIRE(rig.save(older, "Songs/Bus.rib", "bus"));
        rig.put(older, "Songs/Bus.rib", "bus with a roof");
        rig.disk.restart();
    };
    Rig whole;
    prepare(whole);
    CHECK(whole.app(older).keep(older.at("Songs/Bus.rib")));
    for (int call = 1; call <= whole.disk.calls(); ++call) {
        CAPTURE(whole.disk.call(call));
        for (const Moment moment : {Moment::before, Moment::during, Moment::after}) {
            Rig rig;
            prepare(rig);
            rig.disk.stopAt(call, moment);
            CHECK_THROWS_AS(rig.app(older).keep(older.at("Songs/Bus.rib")), Stopped);
            rig.disk.restart();
            rig.disk.killApp();
            // Even if the folder goes at the same moment, one of the two states is there and whole.
            rig.deleteFolder(older.folder);
            CHECK(rig.askedAt(newer) == Names{"Songs/Bus.rib"});
            REQUIRE(rig.copies().size() == 1);
            CHECK((rig.copies()[0] == "bus" || rig.copies()[0] == "bus with a roof"));
        }
        for (const DiskResult why : {DiskResult::full, DiskResult::inUse, DiskResult::failed}) {
            Rig rig;
            prepare(rig);
            rig.disk.failFrom(call, why);
            const bool isKept = rig.app(older).keep(older.at("Songs/Bus.rib"));
            rig.disk.repair();
            rig.disk.restart();
            if (isKept)
                CHECK(rig.copies() == Names{"bus with a roof"});
            CHECK(rig.app(older).keep(older.at("Songs/Bus.rib"))); // The app tries again.
            CHECK(rig.copies() == Names{"bus with a roof"});
            CHECK(rig.askedAt(older).empty());
        }
    }
}

TEST_CASE("spare copies: the app is stopped at every step while songs come back")
{
    // Once the whole folder is gone, and once only Songs.
    for (const bool isOnlySongs : {false, true}) {
        const HomeOfSongs& here = isOnlySongs ? older : newer;
        const auto prepare = [&](Rig& rig) {
            REQUIRE(rig.save(older, "Songs/Bus.rib", "bus"));
            REQUIRE(rig.save(older, "Songs/Band/Tram.rib", "tram"));
            REQUIRE(rig.save(newer, "Songs/Bus.rib", "another bus"));
            rig.deleteFolder(isOnlySongs ? older.at("Songs") : older.folder);
            rig.disk.restart();
        };
        const auto comeBack = [&](Rig& rig) {
            rig.bringAllBack(here);
            const Songs now = rig.songsIn(here.folder);
            CHECK(now.size() == (isOnlySongs ? 2 : 3));
            CHECK(countOf(now, "bus") == 1);
            CHECK(countOf(now, "tram") == 1);
            CHECK(rig.songsIn(newer.folder).at("Songs/Bus.rib") == "another bus");
            CHECK(rig.askedAt(here).empty());
        };
        Rig whole;
        prepare(whole);
        whole.bringAllBack(here);
        const int steps = whole.disk.calls();
        comeBack(whole);
        for (int call = 1; call <= steps; ++call)
            for (const Moment moment : {Moment::before, Moment::during, Moment::after}) {
                CAPTURE(isOnlySongs);
                CAPTURE(call);
                Rig rig;
                prepare(rig);
                rig.disk.stopAt(call, moment);
                try {
                    rig.bringAllBack(here);
                } catch (const Stopped&) {
                }
                rig.disk.restart();
                rig.disk.killApp();
                comeBack(rig);
            }
    }
}

TEST_CASE("spare copies: somebody closes the app while songs come back")
{
    Rig rig;
    for (const char* name : {"Bus", "Tram", "Car"})
        CHECK(rig.save(older, "Songs/" + std::string(name) + ".rib", name));
    rig.deleteFolder(older.folder);
    for (int most = 0; most < 40; ++most) {
        const auto goOn = [left = most]() mutable { return left-- > 0; };
        rig.app(newer).start();
        if (const auto asked = rig.app(newer).nextToBringBack(goOn))
            static_cast<void>(rig.app(newer).bringBack(asked->lost, goOn));
        const Songs here = rig.songsIn(newer.folder);
        const Names copies = rig.copies();
        for (const char* song : {"Bus", "Tram", "Car"})
            CHECK(countOf(here, song) + std::ranges::count(copies, std::string(song)) >= 1);
    }
    CHECK(rig.songsIn(newer.folder).size() == 3);
    CHECK(rig.copies().empty());
}
