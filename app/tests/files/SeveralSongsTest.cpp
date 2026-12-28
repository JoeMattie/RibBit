#include "RealRig.h"
#include "TwoCopies.h"

using namespace iconsequence;
using test::DeskRig;
using test::RealRig;
using test::TwoCopies;

namespace {
constexpr int versions = 7;

juce::String nameOf(int version, const juce::String& title = "Night bus")
{
    return title + " v" + juce::String{version} + ".rib";
}

// Seven versions of Night bus and the song Lake, with the folder Drafts beside them. The third version is open and has
// a change that is not saved.
struct VersionsRig {
    VersionsRig()
    {
        REQUIRE(drafts.createDirectory().wasOk());
        DeskRig::putOnDisk(songs.getChildFile("Lake.rib"), "lake");
        DeskRig::putOnDisk(drafts.getChildFile("Lake.rib"), "another lake");
        for (int version = 1; version <= versions; ++version)
            if (version != open)
                DeskRig::putOnDisk(songs.getChildFile(nameOf(version)), contentOf(version));
        app.saveIn(songs.getChildFile(nameOf(open)));
        openSong = songs.getChildFile(nameOf(open)).loadFileAsString();
        app.edit(133);
    }

    static juce::String contentOf(int version) { return "version " + juce::String{version}; }
    std::vector<juce::File> all() const
    {
        std::vector<juce::File> files;
        for (int version = 1; version <= versions; ++version)
            files.push_back(songs.getChildFile(nameOf(version)));
        return files;
    }
    std::vector<FileStep> othersCalled(const juce::String& title) const
    {
        std::vector<FileStep> steps;
        for (int version = 1; version <= versions; ++version)
            if (version != open)
                steps.push_back({pathTo(songs.getChildFile(nameOf(version))),
                                 pathTo(songs.getChildFile(nameOf(version, title)))});
        return steps;
    }

    void move()
    {
        app.desk.moveSongs(all(), drafts, [this](const SeveralFilesEnd& end) { ends.push_back(end); });
    }
    SeveralFilesEnd endOfMove()
    {
        REQUIRE(app.waitUntil([this] { return !ends.empty(); }));
        settle();
        REQUIRE(ends.size() == 1);
        return ends.front();
    }
    void settle()
    {
        REQUIRE(app.waitUntil([this] { return !app.desk.isLookingAtDisk() && !app.desk.isSaving(); }));
    }
    void save()
    {
        app.desk.save();
        REQUIRE(app.waitUntil([this] { return !app.desk.isSaving() && !app.desk.hasUnsavedChanges(); }));
    }

    // Each of these versions is in this folder under this title with the bytes that it had, and no other file is new.
    void checkFiles(const std::function<juce::File(int version)>& placeOf) const
    {
        std::map<juce::String, juce::String> expected{{songs.getChildFile("Lake.rib").getFullPathName(), "lake"},
                                                      {drafts.getChildFile("Lake.rib").getFullPathName(),
                                                       "another lake"}};
        for (int version = 1; version <= versions; ++version)
            expected[placeOf(version).getFullPathName()] = version == open ? openSong : contentOf(version);
        std::map<juce::String, juce::String> there;
        for (const auto& file : songs.findChildFiles(juce::File::findFiles, true))
            there[file.getFullPathName()] = file.loadFileAsString();
        for (const auto& [name, contents] : expected)
            CHECK_MESSAGE(there.contains(name), name);
        CHECK((there == expected)); // In brackets, so that a failure does not print whole songs.
    }

    static constexpr int open = 3;
    TwoCopies copies;
    const AppFolders folders = copies.in(copies.newer);
    const juce::File songs = folders.songs;
    const juce::File drafts = songs.getChildFile("Drafts");
    juce::String openSong;
    const std::shared_ptr<std::atomic<bool>> areInUse = std::make_shared<std::atomic<bool>>(false); // 1 and 4 are.
    std::vector<SeveralFilesEnd> ends;
    RealRig app{folders, {}, [areInUse = areInUse](test::DiskWithOthers& disk) {
                    disk.beforeRename = [areInUse](const auto& from, const auto&) -> std::optional<DiskResult> {
                        const auto name = toText(textOf(from.filename()));
                        const auto isOne = name == nameOf(1) || name == nameOf(4);
                        return *areInUse && isOne ? std::optional{DiskResult::inUse} : std::nullopt;
                    };
                }};
};
} // namespace

TEST_CASE("versions: all of them are moved, and the open one stays open with its changes")
{
    VersionsRig rig;
    rig.move();
    CHECK(rig.endOfMove().isWhole());
    rig.checkFiles([&](int version) { return rig.drafts.getChildFile(nameOf(version)); });
    CHECK(rig.app.desk.question() == nullptr);
    CHECK(rig.app.desk.file() == rig.drafts.getChildFile(nameOf(3)));
    CHECK(rig.app.desk.hasUnsavedChanges());
    rig.save();
    CHECK(rig.drafts.getChildFile(nameOf(3)).loadFileAsString().contains("133"));
    CHECK_FALSE(rig.songs.getChildFile(nameOf(3)).exists());
}

TEST_CASE("versions: none is moved when the folder has one of their names")
{
    VersionsRig rig;
    const auto theirs = rig.drafts.getChildFile(nameOf(5));
    DeskRig::putOnDisk(theirs, "theirs");
    rig.move();
    const auto end = rig.endOfMove();
    REQUIRE(end.inTheWay);
    CHECK(end.inTheWay->step.newFile == pathTo(theirs));
    CHECK(end.inTheWay->why.reason == DiskResult::taken);
    CHECK(end.done.empty());
    CHECK(rig.app.desk.question() == nullptr);
    CHECK(theirs.loadFileAsString() == "theirs");
    REQUIRE(theirs.deleteFile());
    rig.checkFiles([&](int version) { return rig.songs.getChildFile(nameOf(version)); });
}

TEST_CASE("versions: the app names those that could not be moved, and Try again takes only them")
{
    VersionsRig rig;
    *rig.areInUse = true;
    rig.move();
    rig.app.waitForQuestion();
    CHECK(rig.app.desk.question()->title == "5 of 7 versions are in Drafts.");
    REQUIRE(rig.app.desk.question()->lines.size() == 2);
    CHECK(rig.app.desk.question()->lines[0].startsWith(nameOf(1) + ": "));
    CHECK(rig.app.desk.question()->lines[1].startsWith(nameOf(4) + ": "));
    CHECK(rig.ends.empty()); // It is not over yet.
    const auto isHeld = [](int version) { return version == 1 || version == 4; };
    const auto half = [&](int version) {
        return (isHeld(version) ? rig.songs : rig.drafts).getChildFile(nameOf(version));
    };
    rig.checkFiles(half);

    SUBCASE("Try again, when the other program has let go")
    {
        *rig.areInUse = false;
        rig.app.answer("Try again");
        CHECK(rig.endOfMove().done.size() == 7);
        CHECK(rig.app.desk.question() == nullptr);
        rig.checkFiles([&](int version) { return rig.drafts.getChildFile(nameOf(version)); });
    }
    SUBCASE("Try again, when it has not")
    {
        rig.app.answer("Try again");
        rig.app.waitForQuestion();
        CHECK(rig.app.desk.question()->title == "5 of 7 versions are in Drafts.");
        rig.checkFiles(half);
    }
    SUBCASE("Try again, when one of the names is taken by now")
    {
        *rig.areInUse = false;
        const auto theirs = rig.drafts.getChildFile(nameOf(4));
        DeskRig::putOnDisk(theirs, "theirs");
        rig.app.answer("Try again");
        rig.app.waitForQuestion();
        CHECK(rig.app.desk.question()->title == "5 of 7 versions are in Drafts.");
        CHECK(rig.app.desk.question()->lines[0] == nameOf(1) + ": It waits for " + nameOf(4) + ".");
        CHECK(theirs.loadFileAsString() == "theirs");
        REQUIRE(theirs.deleteFile());
        rig.checkFiles(half);
    }
    SUBCASE("OK")
    {
        rig.app.answer("OK");
        CHECK(rig.endOfMove().stayed.size() == 2);
        rig.checkFiles(half);
        rig.save(); // Everything can go on.
    }
}

TEST_CASE("versions: Save during the move waits for the last one and goes to the new place")
{
    VersionsRig rig;
    rig.move();
    rig.app.desk.save();
    CHECK(rig.endOfMove().isWhole());
    REQUIRE(rig.app.waitUntil([&] { return !rig.app.desk.hasUnsavedChanges(); }));
    CHECK(rig.drafts.getChildFile(nameOf(3)).loadFileAsString().contains("133"));
    CHECK_FALSE(rig.songs.getChildFile(nameOf(3)).exists());
}

TEST_CASE("versions: a new title is for all of them, and only the open one is written")
{
    VersionsRig rig;
    const auto late = [&](int version) { return rig.songs.getChildFile(nameOf(version, "Late bus")); };
    const auto begin = [&] { rig.app.desk.renameAll("Late bus v3", rig.othersCalled("Late bus")); };
    SUBCASE("all get it")
    {
        begin();
        REQUIRE(rig.app.waitUntil([&] { return late(7).exists(); }));
        rig.settle();
        CHECK(rig.app.desk.question() == nullptr);
        CHECK(rig.app.desk.file() == late(3));
        CHECK_FALSE(rig.app.desk.hasUnsavedChanges());
        rig.openSong = late(3).loadFileAsString();
        CHECK(rig.openSong.contains("133"));
        rig.checkFiles(late);
    }
    SUBCASE("two are in use")
    {
        *rig.areInUse = true;
        begin();
        rig.app.waitForQuestion();
        CHECK(rig.app.desk.question()->title == "5 of 7 versions are renamed.");
        rig.openSong = late(3).loadFileAsString();
        rig.checkFiles([&](int version) {
            return version == 1 || version == 4 ? rig.songs.getChildFile(nameOf(version)) : late(version);
        });
        *rig.areInUse = false;
        rig.app.answer("Try again"); // Now there are versions of the new title. That does not stop it.
        REQUIRE(rig.app.waitUntil([&] { return late(4).exists(); }));
        rig.settle();
        CHECK(rig.app.desk.question() == nullptr);
        rig.checkFiles(late);
        rig.app.edit(144);
        rig.save();
    }
}

TEST_CASE("versions: none gets the new title, and nothing is saved, when something is in the way")
{
    VersionsRig rig;
    auto theirs = rig.songs.getChildFile(nameOf(5, "Late bus"));
    juce::String title;
    SUBCASE("the folder has a song with one of the names") { title = questions::quoted("Night bus v3"); }
    SUBCASE("the folder has another version of the new title")
    {
        theirs = rig.songs.getChildFile(nameOf(12, "Late bus"));
        title = questions::quoted("Night bus v3");
    }
    DeskRig::putOnDisk(theirs, "theirs");
    rig.app.desk.renameAll("Late bus v3", rig.othersCalled("Late bus"));
    rig.app.waitForQuestion();
    CHECK(rig.app.desk.question()->title == title + " was not renamed.");
    CHECK(rig.app.desk.hasUnsavedChanges());
    CHECK(rig.app.desk.title() == "Night bus v3");
    rig.app.answer("OK");
    rig.settle();
    CHECK(theirs.loadFileAsString() == "theirs");
    REQUIRE(theirs.deleteFile());
    rig.checkFiles([&](int version) { return rig.songs.getChildFile(nameOf(version)); });
    rig.save(); // Everything can go on.
}

namespace {
// Lake is open. Night bus has four versions, and the test is the Recycle Bin.
struct DeleteRig : DeskRig {
    DeleteRig()
    {
        for (const auto* name : {"Night bus", "Night bus v2", "Night bus v3", "Night bus v4"}) {
            files.push_back(song(name));
            putOnDisk(files.back(), name);
        }
        saveOpenSongAs("Lake");
        putOnDisk(song("Lake"), "lake");
        realRecycleBin = [this](const juce::File& file) {
            if (inUse == file)
                return false;
            recycled.push_back(file);
            return file.deleteFile();
        };
        desk.deleteVersions("Night bus", files);
        settle();
    }

    std::vector<juce::File> files;
    juce::File inUse;
};
} // namespace

TEST_CASE("versions: one question names all of them, and the newest one goes last")
{
    DeleteRig rig;
    REQUIRE(rig.asked().startsWith("Move 4 versions of " + questions::quoted("Night bus") + " to the "));
    CHECK(rig.desk.question()->lines ==
          juce::StringArray{"Night bus.rib", "Night bus v2.rib", "Night bus v3.rib", "Night bus v4.rib"});
    CHECK(rig.recycled.empty());
    SUBCASE("Cancel")
    {
        rig.answer("Cancel");
        CHECK(rig.recycled.empty());
    }
    SUBCASE("Delete")
    {
        const auto newer = rig.song("Night bus v5"); // It comes while the question is open.
        DeskRig::putOnDisk(newer, "newer");
        rig.answer("Delete");
        CHECK(rig.recycled == rig.files);
        CHECK(newer.loadFileAsString() == "newer");
        CHECK(rig.asked().isEmpty());
    }
    CHECK(rig.song("Lake").loadFileAsString() == "lake");
}

TEST_CASE("versions: those that could not be deleted are named, and one that has changed is not tried again")
{
    DeleteRig rig;
    rig.inUse = rig.files[2];
    DeskRig::putOnDisk(rig.files[1], "changed since the question");
    rig.answer("Delete");
    CHECK(rig.asked().startsWith("2 of 4 versions are in the "));
    CHECK(rig.desk.question()->lines == juce::StringArray{"Night bus v2.rib: It has changed since the app asked.",
                                                          "Night bus v3.rib: The system did not move it there."});
    rig.inUse = juce::File{};
    rig.answer("Try again");
    CHECK(rig.asked().isEmpty());
    CHECK(rig.recycled == std::vector{rig.files[0], rig.files[3], rig.files[2]});
    CHECK(rig.files[1].loadFileAsString() == "changed since the question");
    rig.edit();
    rig.desk.save(); // Everything can go on.
    rig.settle();
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
}
