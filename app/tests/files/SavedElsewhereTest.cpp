#include "RealRig.h"
#include "TwoCopies.h"
#include "files/SpareSongs.h"

#include <algorithm>

namespace iconsequence::test {

namespace {
const juce::String askedForBus = juce::String{"Bring back "} + questions::quoted("Bus") + "?";

// The newer copy of the app runs, and somebody saves and deletes songs in the folder of the older one.
struct InOlder {
    explicit InOlder(const TwoCopies& itsCopies) : copies(itsCopies) { start(); }

    void start()
    {
        spare = std::make_unique<SpareSongs>(copies.in(copies.newer), disk);
        spare->ask = [this](const Question& question, const auto& answers) { asked.emplace_back(question, answers); };
        wait();
    }
    void wait() const
    {
        while (spare->isWorking())
            deliverMessages();
    }
    void tryAgain() const // As it does by itself after half a minute.
    {
        spare->tryAgain();
        wait();
    }

    juce::File song(const juce::String& name) const { return copies.older.getChildFile("Songs/" + name + ".rib"); }
    // The file, and what the app knows of this save.
    SaveEnd write(const juce::String& name, const juce::String& contents)
    {
        SaveEnd end;
        end.saved = true;
        end.file = pathTo(song(name));
        Checksum before;
        if (realDisk().checksum(end.file, before) == DiskResult::done)
            end.replaced = before;
        end.content = DeskRig::putOnDisk(song(name), contents);
        end.home = homeNow(disk, pathTo(copies.older), end.file);
        return end;
    }
    void save(const juce::String& name, const juce::String& contents)
    {
        spare->saved(write(name, contents));
        wait();
    }
    void deleteSong(const juce::String& name) { deleteIn(copies.older, name); }
    void deleteIn(const juce::File& home, const juce::String& name)
    {
        const auto itsSong = home.getChildFile("Songs/" + name + ".rib");
        DeletedFile file{pathTo(itsSong), {}, homeNow(disk, pathTo(home), pathTo(itsSong))};
        Checksum content;
        REQUIRE(realDisk().checksum(file.file, content) == DiskResult::done);
        file.content = content;
        REQUIRE(itsSong.deleteFile());
        spare->deleted(file);
        wait();
    }

    const TwoCopies& copies;
    DiskWithOthers disk;
    std::vector<std::pair<Question, std::vector<std::function<void()>>>> asked;
    std::unique_ptr<SpareSongs> spare;
};

// Nothing comes over by itself into a folder with a song, and Bus is the only one of the older copy.
struct BusInOlder : TwoCopies {
    BusInOlder()
    {
        saveInOlder("Bus", "bus");
        saveInNewer("Car", "car");
    }

    std::unique_ptr<FolderLock> lockedByAnotherApp() const
    {
        std::unique_ptr<FolderLock> lock;
        REQUIRE(realDisk().lock(pathTo(in(newer).spareSongs) / "lock", lock) == DiskResult::done);
        return lock;
    }
};
} // namespace

TEST_CASE("a song that was saved in the folder of another copy comes back in its newest state when that folder is gone")
{
    const TwoCopies copies;
    const auto bus = copies.older.getChildFile("Songs/Bus.rib");
    const auto isDone = [](RealRig& rig) {
        return rig.waitUntil(
            [&] { return !rig.desk.hasUnsavedChanges() && !rig.desk.isSaving() && !rig.desk.isLookingAtDisk(); });
    };
    {
        RealRig older{copies.in(copies.older)};
        older.saveIn(bus);
        REQUIRE(isDone(older));
    }
    const auto first = bus.loadFileAsString();
    auto saves = 1;
    SUBCASE("once") {}
    SUBCASE("three times")
    {
        saves = 3;
    }
    auto newest = first;
    const auto both = [&] { // Of the song in the newer folder, and of the one that was saved.
        juce::StringArray states{first, newest};
        states.sort(false);
        return states;
    };
    {
        RealRig rig{copies.in(copies.newer)};
        rig.answer("OK"); // Bus was brought over.
        // Both folders have a copy of it by then, and nothing more is noted.
        REQUIRE(rig.waitUntil([&] { return copies.kept().size() == 2; }));
        const auto row = copies.row(), rowOfCopies = copies.rowOfCopies();
        rig.open(bus);
        for (int save = 0; save < saves; ++save) {
            rig.edit(100 + save);
            rig.desk.save();
            REQUIRE(isDone(rig));
            newest = bus.loadFileAsString();
            REQUIRE(newest != first);
            CHECK(rig.waitUntil([&] { return copies.kept() == both(); }));
        }
        CHECK(copies.row() == row); // Nobody has gone back to that copy.
        CHECK(copies.rowOfCopies() == rowOfCopies);
        CHECK(copies.songsPutAside().isEmpty());
    }
    copies.deleteOlder();
    RealRig rig{copies.in(copies.newer)};
    rig.waitForQuestion();
    REQUIRE(rig.desk.question()->title == askedForBus);
    rig.answer("Bring back");
    CHECK(rig.waitUntil([&] { return copies.songInNewer("Bus 2") == newest; }));
    CHECK(TwoCopies::songsIn(copies.in(copies.newer).songs) == both());
}

TEST_CASE("a song that was saved and then deleted in the folder of another copy is in no later question")
{
    const BusInOlder copies;
    {
        InOlder app{copies};
        SUBCASE("at once")
        {
            app.save("Bus", "bus with a roof");
            CHECK(copies.kept() == juce::StringArray{"bus with a roof", "car"});
            app.deleteSong("Bus");
            CHECK(copies.songsPutAside() == juce::StringArray{"bus with a roof"});
        }
        SUBCASE("while another copy of the app is at work")
        {
            {
                const auto lock = copies.lockedByAnotherApp();
                app.save("Bus", "bus with a roof");
                app.deleteSong("Bus");
                CHECK(copies.kept() == juce::StringArray{"bus", "car"});
            }
            SUBCASE("which ends")
            {
                app.tryAgain();
            }
            SUBCASE("until somebody closes the app") {}
            app.spare.reset();
            CHECK(copies.kept() == juce::StringArray{"bus", "car"});
            CHECK(copies.songsPutAside() == juce::StringArray{"bus"});
        }
    }
    CHECK(Started{copies}.asked().isEmpty());
    copies.deleteOlder();
    CHECK(Started{copies}.asked().isEmpty());
}

TEST_CASE("to save in the folder of another copy gives up no song of the folder in which somebody works")
{
    const TwoCopies copies;
    copies.putIntoDocuments("Songs/Bus.rib", "bus");
    for (const auto& home : {copies.older, copies.newer}) { // It came over from one to the next, as after two updates.
        Started rig{copies, home};
        REQUIRE(rig.asked() == "Brought over 1 song.");
        rig.answer("OK");
    }
    {
        InOlder app{copies};
        SUBCASE("in its next state")
        {
            app.save("Bus", "bus with a roof");
        }
        SUBCASE("as another song, so this is the last one")
        {
            app.save("Bus", "car");
        }
    }
    REQUIRE(copies.newer.deleteRecursively());
    const auto third = copies.disk.folder.getChildFile("App 3");
    Started rig{copies, third};
    REQUIRE(rig.asked() == askedForBus);
    rig.answer("Bring back");
    CHECK(third.getChildFile("Songs/Bus.rib").loadFileAsString() == "bus");
}

TEST_CASE("a song that was deleted here is in no question after another one was saved in the folder of another copy")
{
    const TwoCopies copies;
    copies.saveInOlder("Bus", "bus");
    copies.saveInOlder("Car", "car");
    {
        Started rig{copies};
        REQUIRE(rig.asked() == "Brought over 2 songs.");
        rig.answer("OK");
    }
    {
        InOlder app{copies};
        app.deleteIn(copies.newer, "Bus");
        app.save("Car", "car with a roof");
    }
    copies.deleteOlder();
    const Started rig{copies};
    CHECK(rig.asked() == juce::String{"Bring back "} + questions::quoted("Car") + "?");
}

TEST_CASE("a save in the folder of another copy that cannot be followed at first gets its copy later")
{
    const BusInOlder copies;
    InOlder app{copies};
    const auto newest = [&] { return copies.kept() == juce::StringArray{"bus with a roof", "car"}; };
    const juce::StringArray before{"bus", "car"};
    SUBCASE("another copy of the app is at work")
    {
        auto lock = copies.lockedByAnotherApp();
        app.save("Bus", "bus with a door");
        app.save("Bus", "bus with a roof");
        CHECK(copies.kept() == before);
        lock.reset();
        SUBCASE("half a minute later")
        {
            app.tryAgain();
        }
        SUBCASE("when the app closes")
        {
            app.spare.reset();
        }
        CHECK(newest());
        CHECK(copies.songsPutAside().isEmpty());
    }
    SUBCASE("nobody can read the list of the home folders")
    {
        std::atomic<bool> isInUse = true;
        const auto list = pathTo(copies.in(copies.newer).usedHomes);
        app.disk.beforeRead = [&](const auto& path) {
            return isInUse && path == list ? std::optional{DiskResult::failed} : std::nullopt;
        };
        app.save("Bus", "bus with a roof");
        CHECK(copies.kept() == before);
        isInUse = false;
        app.tryAgain();
        CHECK(newest());
    }
    copies.deleteOlder();
    const Started rig{copies};
    CHECK(rig.asked() == askedForBus);
}

TEST_CASE("a save on the stick of another copy gets its copy when that stick is back")
{
    const TwoCopies copies;
    InOlder app{copies};
    enum class Stick { first, second, none };
    std::atomic<Stick> stick = Stick::first;
    const auto isOnStick = [older = copies.older](const std::filesystem::path& path) {
        return fileOf(path) == older || fileOf(path).isAChildOf(older);
    };
    app.disk.isOut = [&](const auto& path) { return stick == Stick::none && isOnStick(path); };
    app.disk.driveNow = [&](const auto& path) -> std::string {
        return !isOnStick(path) ? "of the computer" : stick == Stick::first ? "first" : "second";
    };
    copies.saveIn(copies.newer, "Car", "car", app.disk);
    copies.saveIn(copies.older, "Bus", "bus", app.disk);
    app.save("Bus", "bus with a door");
    CHECK(copies.kept() == juce::StringArray{"bus with a door", "car"});
    SUBCASE("which is out, or another one is in its place")
    {
        const auto end = app.write("Bus", "bus with a roof");
        const auto mark = markOf(realDisk(), pathTo(copies.older));
        SUBCASE("out")
        {
            stick = Stick::none;
        }
        SUBCASE("another one")
        {
            stick = Stick::second;
        }
        app.spare->saved(end);
        app.wait();
        app.tryAgain();
        CHECK(copies.kept() == juce::StringArray{"bus with a door", "car"});
        CHECK(markOf(realDisk(), pathTo(copies.older)) == mark);
        stick = Stick::first;
        app.tryAgain();
        CHECK(copies.kept() == juce::StringArray{"bus with a roof", "car"});
        CHECK(copies.songsPutAside().isEmpty());
    }
    SUBCASE("and one with a copy of everything has copies of its own, also after it got a mark of its own")
    {
        const auto mark = markOf(realDisk(), pathTo(copies.older));
        stick = Stick::second;
        app.save("Bus", "bus with a window");
        CHECK(markOf(realDisk(), pathTo(copies.older)) != mark);
        // The next copy of the app still finds it.
        const auto row = UsedFolders{app.disk, pathTo(copies.in(copies.newer).usedHomes)}.newestFirst();
        REQUIRE(row);
        const auto found = std::ranges::find_if(
            *row, [&](const UsedFolder& each) { return each.isThere && each.home.folder == pathTo(copies.older); });
        REQUIRE(found != row->end());
        CHECK(found->turn == 1); // Nobody has gone back to it.
        app.save("Bus", "bus with a roof");
        CHECK(copies.kept() == juce::StringArray{"bus with a door", "bus with a roof", "car"});
        CHECK(copies.songsPutAside().isEmpty());
    }
}

TEST_CASE("on a drive without a number, many saves in the folder of another copy put only the first state aside")
{
    const BusInOlder copies;
    InOlder app{copies};
    app.disk.driveNow = [older = copies.older](const auto& path) -> std::string {
        return fileOf(path) == older || fileOf(path).isAChildOf(older) ? "" : "of the computer";
    };
    for (const auto* state : {"bus with a door", "bus with a window", "bus with a roof"})
        app.save("Bus", state);
    CHECK(copies.songsPutAside() == juce::StringArray{"bus"});
    CHECK(copies.kept() == juce::StringArray{"bus", "bus with a roof", "car"});
}

TEST_CASE(
    "only the song that was saved in the folder of another copy gets a new copy, and only in a folder that is noted")
{
    const BusInOlder copies;
    InOlder app{copies};
    SUBCASE("the others there stay as they are")
    {
        DeskRig::putOnDisk(app.song("Tram"), "tram"); // Nobody has saved it in this release.
        const auto row = copies.row(), rowOfCopies = copies.rowOfCopies();
        app.save("Bus", "bus with a roof");
        CHECK(copies.kept() == juce::StringArray{"bus with a roof", "car"});
        CHECK(copies.row() == row); // Nobody has gone back to that copy.
        CHECK(copies.rowOfCopies() == rowOfCopies);
    }
    SUBCASE("the folder is not noted on this computer")
    {
        const auto row = copies.row(), rowOfCopies = copies.rowOfCopies();
        const auto unused = copies.disk.folder.getChildFile("App 3");
        SUBCASE("and is a place of its own")
        {
            REQUIRE(unused.createDirectory().wasOk());
            REQUIRE_FALSE(giveMark(realDisk(), pathTo(unused)).empty());
        }
        SUBCASE("and is a copy of one that is noted")
        {
            REQUIRE(copies.older.copyDirectoryTo(unused));
        }
        SaveEnd end;
        end.saved = true;
        end.file = pathTo(unused.getChildFile("Songs/Bus.rib"));
        end.content = DeskRig::putOnDisk(fileOf(end.file), "bus elsewhere");
        end.home = homeNow(app.disk, pathTo(unused), end.file);
        app.spare->saved(end);
        app.tryAgain();
        CHECK(copies.kept() == juce::StringArray{"bus", "car"});
        CHECK(copies.row() == row);
        CHECK(copies.rowOfCopies() == rowOfCopies);
    }
    SUBCASE("a folder that is noted is inside another one")
    {
        const auto inside = copies.older.getChildFile("Songs/New");
        copies.saveIn(inside, "Bus", "bus inside");
        SaveEnd end;
        end.saved = true;
        end.file = pathTo(inside.getChildFile("Songs/Bus.rib"));
        end.replaced = checksumOf("bus inside");
        end.content = DeskRig::putOnDisk(fileOf(end.file), "bus inside with a roof");
        SUBCASE("and its mark is known")
        {
            end.home = homeNow(app.disk, pathTo(inside), end.file);
        }
        SUBCASE("and nobody could read its mark") {}
        app.spare->saved(end);
        app.wait();
        CHECK(copies.kept() == juce::StringArray{"bus", "bus inside with a roof", "car"});
    }
}

TEST_CASE("when there is no room for the copy of a song in the folder of another copy, the app says so once")
{
    TwoCopies copies;
    copies.saveInOlder("Long", "long");
    const auto longCopy = copies.in(copies.older).spareSongs.findChildFiles(juce::File::findFiles, true, "Long.rib");
    REQUIRE(longCopy.size() == 1);
    std::filesystem::resize_file(pathTo(longCopy[0]), SpareCopies::usualLimit - 4); // Nobody reads it.
    InOlder app{copies};
    app.save("Bus", "bus with a roof");
    REQUIRE(app.asked.size() == 1);
    CHECK(app.asked[0].first.title == "No room for more spare copies");
    app.asked[0].second.at(0)();
    app.wait();
    app.start(); // The app, once more.
    app.save("Bus", "bus with a door");
    CHECK(app.asked.size() == 1);
}

} // namespace iconsequence::test
