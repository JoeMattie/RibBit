#include "RealRig.h"

using namespace iconsequence;
using test::DeskRig;
using test::RealRig;

// Some drives cannot rename safely, such as a drive in the network. Nothing can be saved there. A USB stick in ExFAT or
// FAT32 format on a Mac cannot do that either, but a save works there.

namespace {
// The song "There" lies on such a drive. The other folders are on a drive like any other.
struct Stick : test::TemporaryFolder {
    explicit Stick(const juce::File& realDrive = {})
        : drive(realDrive == juce::File{} ? folder.getChildFile("Stick") : realDrive),
          song(drive.getChildFile("There.rib"))
    {
        REQUIRE(drive.createDirectory().wasOk());
        const auto written = folder.getChildFile("There.rib");
        {
            RealRig rig{appFolders()};
            rig.edit(120);
            rig.saveIn(written);
        }
        REQUIRE(written.copyFileTo(song));
        content = checksumIn(song);
    }
    ~Stick() { song.deleteFile(); }

    std::function<void(test::DiskWithOthers&)> refuses() const
    {
        return [isOnIt = isHere()](test::DiskWithOthers& disk) { disk.cannotRename = isOnIt; };
    }
    std::function<void(test::DiskWithOthers&)> renamesInSteps() const
    {
        return [isOnIt = isHere()](test::DiskWithOthers& disk) { disk.renamesInSteps = isOnIt; };
    }
    std::function<bool(const std::filesystem::path&)> isHere() const
    {
        return [stick = realDisk().resolved(pathTo(drive))](const std::filesystem::path& other) {
            return realDisk().resolved(other) == stick;
        };
    }

    static std::optional<Checksum> checksumIn(const juce::File& file) { return contentNow(realDisk(), pathTo(file)); }
    bool isAsBefore() const
    {
        const auto files = drive.getNumberOfChildFiles(juce::File::findFiles, "There*");
        return content && checksumIn(song) == content && files == 1;
    }

    juce::File drive;
    juce::File song;
    std::optional<Checksum> content;
};

struct StickRig : RealRig {
    StickRig(const AppFolders& usedFolders, const std::function<void(test::DiskWithOthers&)>& prepare)
        : RealRig(usedFolders, prepare, prepare)
    {
    }

    void openAndRead(const juce::File& song)
    {
        open(song);
        waitForQuestion();
        CHECK(desk.question()->title ==
              questions::quoted("There.rib") + " is open, but it cannot be saved on this drive.");
        CHECK(desk.question()->text.contains("another drive"));
        CHECK(desk.question()->answers.size() == 1);
        answer("OK");
        CHECK(desk.question() == nullptr);
        CHECK_FALSE(desk.hasUnsavedChanges());
    }

    void chooseForSongs(const juce::File& folder)
    {
        std::optional<juce::String> whyNot;
        desk.chosenFolders()[0]->choose(folder, [&whyNot](const juce::String& why) { whyNot = why; });
        REQUIRE(waitUntil([&] { return whyNot.has_value(); }));
        CHECK(*whyNot == "");
    }

    juce::File whereTheWindowStarts()
    {
        REQUIRE(waitUntil([this] { return windows->isOpen(); }));
        return windows->startedAt;
    }

    void choose(const juce::File& file)
    {
        windows->choose(file);
        CHECK(waitUntil([&] { return desk.file() == file && !desk.hasUnsavedChanges(); }));
    }
};

void openChangeAndSave(StickRig& rig, const Stick& stick)
{
    const auto songs = rig.folders.songs;
    rig.openAndRead(stick.song);
    rig.edit(133);
    rig.desk.save();
    rig.waitForQuestion();
    CHECK(rig.desk.question()->title == "Nothing was saved.");
    rig.answer("Other place");
    CHECK(rig.whereTheWindowStarts() == songs.getChildFile("There.rib"));
    rig.choose(songs.getChildFile("There.rib"));
    CHECK(rig.tempo() == Tempo{133});

    rig.edit(134); // From here on, it is a song like any other.
    rig.desk.save();
    CHECK(rig.waitUntil([&] { return !rig.desk.hasUnsavedChanges(); }));
    CHECK(rig.desk.question() == nullptr);
    CHECK(stick.isAsBefore());
}

void openChangeAndSaveThere(StickRig& rig, const Stick& stick)
{
    rig.open(stick.song);
    CHECK(rig.desk.question() == nullptr);
    rig.edit(133);
    rig.desk.save();
    CHECK(rig.waitUntil([&] { return !rig.desk.hasUnsavedChanges(); }));
    CHECK(rig.desk.question() == nullptr);
    CHECK_FALSE(stick.isAsBefore());

    rig.desk.rename("Here");
    rig.waitForQuestion();
    CHECK(rig.desk.question()->title == questions::quoted("There") + " was not renamed.");
    CHECK(rig.desk.question()->text ==
          "Your song is saved under its old name. "
          "Files cannot be renamed or moved safely on this drive. Save a new one instead.");
    rig.answer("OK");
    CHECK(rig.desk.file() == stick.song);
    REQUIRE(rig.waitUntil([&] { return !rig.desk.isSaving(); }));

    rig.desk.saveNew(pathTo(stick.drive), "Here");
    const auto here = stick.drive.getChildFile("Here.rib");
    CHECK(rig.waitUntil([&] { return rig.desk.file() == here && !rig.desk.hasUnsavedChanges(); }));
    CHECK(rig.desk.question() == nullptr);
    juce::StringArray names;
    for (const auto& file : stick.drive.findChildFiles(juce::File::findFiles, false, "*.rib"))
        names.add(file.getFileName());
    names.sort(false);
    CHECK(names == juce::StringArray{"Here.rib", "There.rib"});
    CHECK(here.deleteFile());
}
} // namespace

TEST_CASE("a song on a stick is saved there like any other, and only a new name is refused")
{
    const Stick stick;
    StickRig rig{stick.appFolders(), stick.renamesInSteps()};
    openChangeAndSaveThere(rig, stick);
}

TEST_CASE("a song on a drive that cannot take it says so when it opens, and is saved somewhere else")
{
    const Stick stick;
    StickRig rig{stick.appFolders(), stick.refuses()};
    openChangeAndSave(rig, stick);
}

TEST_CASE("no window for a new file starts on a drive that cannot take it")
{
    const Stick stick;
    StickRig rig{stick.appFolders(), stick.refuses()};
    const auto songs = rig.folders.songs;
    rig.openAndRead(stick.song);
    SUBCASE("Save as")
    {
        rig.desk.saveAs();
        CHECK(rig.whereTheWindowStarts() == songs.getChildFile("There.rib"));
    }
    SUBCASE("Save as, when the folder Songs has a song with this name")
    {
        REQUIRE(songs.createDirectory().wasOk());
        REQUIRE(stick.song.copyFileTo(songs.getChildFile("There.rib")));
        rig.desk.saveAs();
        CHECK(rig.whereTheWindowStarts() == songs.getChildFile("There 2.rib"));
    }
    SUBCASE("Save as, with a folder for songs that somebody has chosen")
    {
        const auto chosen = stick.folder.getChildFile("Chosen");
        REQUIRE(chosen.createDirectory().wasOk());
        rig.chooseForSongs(chosen);
        rig.desk.saveAs();
        CHECK(rig.whereTheWindowStarts() == chosen.getChildFile("There.rib"));
    }
    SUBCASE("Save as, when the folder that somebody has chosen for songs is on that drive by now")
    {
        rig.chooseForSongs(stick.drive); // Settings asks another disk here, and that one takes files.
        rig.desk.saveAs();
        CHECK(rig.whereTheWindowStarts() == songs.getChildFile("There.rib"));
    }
    SUBCASE("Save as, after a song was saved in another folder")
    {
        const auto own = stick.folder.getChildFile("Own");
        REQUIRE(own.createDirectory().wasOk());
        rig.desk.saveAs();
        rig.whereTheWindowStarts();
        rig.choose(own.getChildFile("Bus.rib"));
        rig.openAndRead(stick.song);
        rig.desk.saveAs();
        CHECK(rig.whereTheWindowStarts() == own.getChildFile("There.rib"));
    }
    SUBCASE("Save new keeps the new title")
    {
        rig.desk.saveNew(pathTo(stick.drive), "Here");
        rig.answer("Other place");
        CHECK(rig.whereTheWindowStarts() == songs.getChildFile("Here.rib"));
    }
    SUBCASE("Save new keeps the title of a song that was never saved")
    {
        rig.desk.newSong();
        REQUIRE(rig.waitUntil([&] { return rig.desk.file() == juce::File{}; }));
        rig.desk.saveNew(pathTo(stick.drive), "Here");
        rig.answer("Other place");
        CHECK(rig.whereTheWindowStarts() == songs.getChildFile("Here.rib"));
    }
    SUBCASE("a new song, after one from that drive")
    {
        rig.desk.newSong();
        REQUIRE(rig.waitUntil([&] { return rig.desk.file() == juce::File{}; }));
        rig.desk.saveAs();
        CHECK(rig.whereTheWindowStarts().getParentDirectory() == songs);
    }
    SUBCASE("Rename keeps the new title")
    {
        rig.desk.rename("Here");
        rig.answer("Other place");
        CHECK(rig.whereTheWindowStarts() == songs.getChildFile("Here.rib"));
    }
    SUBCASE("Save picture")
    {
        rig.desk.savePicture(stick.song, [] { return juce::Image{juce::Image::RGB, 8, 8, true}; });
        rig.answer("Other place");
        CHECK(rig.whereTheWindowStarts() == rig.folders.exports.getChildFile("There.png"));
    }
    CHECK(stick.isAsBefore());
    CHECK_FALSE(stick.drive.getChildFile("Here.rib").exists());
}

TEST_CASE("a song that has to get another name anyway says nothing about its drive")
{
    DeskRig rig;
    ReadReport report;
    report.repairs.add("One note was left out.");
    const auto song = rig.addSong("Broken", report);
    rig.keeper->files.at(pathTo(song)).canBeSavedThere = false;
    rig.desk.open(song);
    rig.settle();
    CHECK(rig.asked().contains("not everything is as it was"));
    rig.answer("OK");
    CHECK(rig.desk.question() == nullptr);
}

TEST_CASE("real files: a song from a drive that cannot rename safely")
{
    // A folder on a small disk image in ExFAT or FAT32 format, as in songfile/README.md. It has to be empty.
    const auto where = juce::SystemStats::getEnvironmentVariable("ICONSEQUENCE_EXFAT_FOLDER", {});
    if (where.isEmpty())
        return;
    const Stick stick{juce::File{where}};
    StickRig rig{stick.appFolders(), {}};
    openChangeAndSaveThere(rig, stick);
}
