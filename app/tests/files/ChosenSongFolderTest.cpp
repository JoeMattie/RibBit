// New songs go to a folder that somebody has chosen in Settings, and the SONG window leads there and back.

#include "ChosenFolderRig.h"
#include "OtherSongRig.h"
#include "TwoCopies.h"
#include "shell/Picture.h"

using namespace iconsequence;

namespace {
struct SongsRig : test::ChosenFolderRig {
    using ChosenFolderRig::ChosenFolderRig;

    void choose(const juce::File& chosen) { ChosenFolderRig::choose(songs(), chosen); }
    // Where Save as would put the open song.
    juce::File begins()
    {
        desk.saveAs();
        settle();
        REQUIRE(windows->isOpen());
        windows->cancel();
        settle();
        return windows->startedAt.getParentDirectory();
    }
    void saveAs(const juce::File& file)
    {
        desk.saveAs();
        settle();
        putOnDisk(file, "a song"); // The keeper has its files in memory only.
        windows->choose(file);
        settle();
        REQUIRE(asked().isEmpty());
        REQUIRE(desk.file() == file);
    }
    void startNewSong()
    {
        desk.newSong();
        settle();
        REQUIRE(desk.file() == juce::File{});
    }
    void openRow(const juce::String& name)
    {
        const auto& rows = songBrowser()->rows();
        const auto found = std::ranges::find(rows, name, &SongBrowser::Row::name);
        REQUIRE(found != rows.end());
        songBrowser()->choose(std::filesystem::path{found->path});
        songBrowser()->openChosen();
        settle();
    }
    void goTo(const juce::File& folder)
    {
        songBrowser()->goTo(pathTo(folder));
        settle();
    }
};

// The SONG window over real songs, of which one is open. It shows the usual folder, and the other one is empty.
struct ChosenInWindow {
    ChosenInWindow()
    {
        REQUIRE(band.createDirectory().wasOk());
        rig.desk.chooseFolder(folder);
        REQUIRE(rig.waitUntil([this] { return rig.windows->isOpen(); }));
        rig.windows->choose(band);
        REQUIRE(rig.waitUntil([this] { return folder.places().chosen == band; }));
        goTo(songs.folders.songs);
    }
    void goTo(const juce::File& shown)
    {
        rig.songWindow()->songBrowser().goTo(pathTo(shown));
        rig.settle();
    }

    const test::TwoSongs songs;
    const juce::File band = songs.disk.folder.getChildFile("Band/Songs of this year");
    test::SongWindowRig rig{songs.folders, songs.bus};
    ChosenFolder& folder = *rig.desk.chosenFolders().front();
};
} // namespace

TEST_CASE("chosen folder for songs: new ones go there at once and after a restart, and a saved one stays where it is")
{
    SongsRig rig;
    rig.saveAs(rig.song("Tram"));
    const auto band = rig.make("Band");
    rig.choose(band);
    CHECK(rig.asked().isEmpty());
    CHECK(rig.begins() == rig.folders.songs);
    rig.startNewSong();
    CHECK(rig.begins() == band);

    SongsRig next{rig.app.settings, rig.folders};
    next.start();
    CHECK(next.asked().isEmpty());
    CHECK(next.begins() == band);
    next.saveAs(band.getChildFile("Bus.rib"));
    next.songs().useUsual();
    CHECK(next.begins() == band); // Beside the file of the open song.
    next.startNewSong();
    CHECK(next.begins() == rig.folders.songs);
}

TEST_CASE("chosen folder for songs: one in the folder of an older copy of the app is as good as any other")
{
    const test::TwoCopies copies;
    copies.saveInOlder("Tram", "tram");
    const auto old = copies.in(copies.older).songs, usual = copies.in(copies.newer).songs;
    SongsRig rig{{}, copies.in(copies.newer)};
    auto isChosen = false;
    SUBCASE("it is chosen")
    {
        isChosen = true;
        rig.choose(old);
    }
    SUBCASE("it is not") {}
    rig.saveAs(old.getChildFile("Bus.rib"));
    CHECK(rig.ear.message.contains("but not in the Songs folder") == !isChosen);
    CHECK(rig.begins() == (isChosen ? old : usual));
}

TEST_CASE("chosen folder for songs: the SONG window begins there, and a row leads to the usual one and back")
{
    SongsRig rig;
    const auto band = rig.make("Band/Songs");
    test::DeskRig::putOnDisk(rig.song("Tram"), "tram");
    test::DeskRig::putOnDisk(band.getChildFile("Bus.rib"), "bus");
    rig.browse();
    CHECK(rig.shown() == "Tram");

    rig.choose(band);
    rig.browse();
    CHECK(rig.shown() == "Bus, Usual folder/");
    CHECK(rig.songBrowser()->rows()[1].name == "Usual folder"); // Right after the way up.
    rig.openRow("Usual folder");
    CHECK(rig.songBrowser()->pathText() == rig.folders.songs.getFullPathName());
    CHECK(rig.shown() == "Chosen folder/, Tram");
    rig.openRow("Chosen folder");
    CHECK(rig.songBrowser()->pathText() == band.getFullPathName());

    rig.goTo(band.getParentDirectory());
    CHECK(rig.shown() == "Songs/"); // Nowhere else.
    rig.songs().useUsual();
    rig.browse();
    CHECK(rig.shown() == "Tram");
}

TEST_CASE("chosen folder for songs: a folder that has a row of its own gets no second one")
{
    SongsRig rig;
    test::DeskRig::putOnDisk(rig.song("Tram"), "tram");
    SUBCASE("the chosen folder is in the usual one")
    {
        const auto band = rig.make("Songs/Band");
        rig.choose(band);
        rig.browse();
        rig.goTo(rig.folders.songs);
        CHECK(rig.shown() == "Band/, Tram");
    }
    SUBCASE("the usual folder is in the chosen one")
    {
        rig.choose(rig.disk.folder);
        rig.browse();
        CHECK(rig.shown().contains("Songs/"));
        CHECK_FALSE(rig.shown().contains("Usual folder"));
        rig.goTo(rig.folders.songs);
        CHECK(rig.shown() == "Chosen folder/, Tram");
    }
}

TEST_CASE("chosen folder for songs: when it goes while the app runs, the usual one is still in reach")
{
    SongsRig rig;
    test::DeskRig::putOnDisk(rig.song("Tram"), "tram");
    const auto band = rig.make("Band");
    rig.choose(band);
    REQUIRE(band.deleteRecursively());
    rig.browse();
    CHECK(rig.songBrowser()->message().startsWith("This folder is not there."));
    CHECK(rig.shown() == "Usual folder/");
    rig.openRow("Usual folder");
    CHECK(rig.shown().contains("Tram"));
    CHECK(rig.begins() == rig.folders.songs);
    CHECK_FALSE(band.exists());
}

TEST_CASE("chosen folder for songs: one that was away counts for the next new song after it is back")
{
    const test::TemporaryFolder stick;
    const auto band = stick.folder.getChildFile("Band");
    juce::PropertySet settings;
    settings.setValue("files.chosenSongFolder", band.getFullPathName());
    SongsRig rig{settings};
    rig.start();
    rig.answer("OK");
    CHECK(rig.begins() == rig.folders.songs);
    REQUIRE(band.createDirectory().wasOk());
    CHECK(rig.begins() == band);
}

TEST_CASE("chosen folder for songs: the SONG window begins there again after it was away, and Save new saves there")
{
    const test::TemporaryFolder stick;
    const auto band = stick.folder.getChildFile("Band");
    juce::PropertySet settings;
    settings.setValue("files.chosenSongFolder", band.getFullPathName());
    SongsRig rig{settings};
    test::DeskRig::putOnDisk(rig.song("Tram"), "tram");
    rig.start();
    rig.answer("OK");
    rig.browse();
    CHECK(rig.shown() == "Tram");
    REQUIRE(band.createDirectory().wasOk());

    SUBCASE("somebody has chosen a song by then")
    {
        rig.songBrowser()->choose(pathTo(rig.song("Tram")));
        rig.desk.lookForSongsFolder();
        rig.settle();
        CHECK(rig.songBrowser()->pathText() == rig.folders.songs.getFullPathName());
    }
    SUBCASE("a song from the usual folder is open by then")
    {
        rig.desk.open(rig.addSong("Tram"));
        rig.settle();
        rig.browse();
        CHECK(rig.songBrowser()->pathText() == rig.folders.songs.getFullPathName());
        CHECK(rig.shown() == "Chosen folder/, Tram");
        REQUIRE(band.deleteRecursively());
        rig.songs().look();
        rig.settle();
        CHECK(rig.shown() == "Tram");
    }
    SUBCASE("somebody opens the window again")
    {
        rig.browse();
        CHECK(rig.songBrowser()->pathText() == band.getFullPathName());
        CHECK(rig.shown() == "Usual folder/");
        rig.desk.saveNew(rig.songBrowser()->folderToSaveIn(), "Bus");
        rig.settle();
        CHECK(rig.desk.file() == band.getChildFile("Bus.rib"));
        CHECK_FALSE(rig.ear.message.contains("not in the Songs folder"));
    }
}

TEST_CASE("chosen folder for songs: Save while the app tries a slow folder says that it waits, and goes on after that")
{
    for (const auto hasFile : {true, false})
        for (const auto isRefused : {false, true}) {
            CAPTURE(hasFile);
            CAPTURE(isRefused);
            SongsRig rig;
            if (hasFile)
                rig.saveOpenSongAs("Tram");
            rig.edit();
            const auto band = rig.make("Band");
            test::SlowFolder slow{rig.chosenDisk, band};
            slow.stop();
            rig.openWindowFor(rig.songs());
            rig.windows->choose(band);
            rig.desk.save();
            CHECK(rig.ear.message == "Waiting for the chosen folder. Save goes on after that.");
            CHECK(rig.keeper->allSaves.empty());
            CHECK_FALSE(rig.windows->isOpen());

            if (isRefused) {
                rig.waitInVain();
                CHECK(rig.asked() == "This folder cannot be used.");
                CHECK(rig.keeper->allSaves.empty()); // Somebody reads that first.
                rig.answer("Cancel");
            } else {
                slow.answer();
                rig.settle();
            }
            CHECK(rig.songs().places().inUse() == (isRefused ? rig.folders.songs : band));
            CHECK(rig.desk.hasUnsavedChanges() != hasFile);
            CHECK(rig.windows->isOpen() != hasFile); // A song without a file needs a name first.
            if (!hasFile)
                CHECK(rig.windows->startedAt.getParentDirectory() == rig.songs().places().inUse());
        }
}

TEST_CASE("chosen folder for songs: while Save waits for a slow folder the app says so, and Save again changes nothing")
{
    SongsRig rig;
    const auto band = rig.make("Band");
    rig.choose(band);
    rig.edit();
    test::SlowFolder slow{rig.chosenDisk, band};
    slow.stop();
    rig.desk.save();
    CHECK_FALSE(rig.ear.message.contains("Waiting"));
    test::letTimeGoBy(300);
    CHECK(rig.ear.message == "Waiting for the chosen folder.");
    rig.desk.save();
    slow.answer();
    rig.settle();
    REQUIRE(rig.windows->isOpen());
    CHECK(rig.windows->startedAt.getParentDirectory() == band);
    rig.windows->cancel();
    rig.settle();
    CHECK_FALSE(rig.windows->isOpen()); // One window was for both.
    CHECK(rig.keeper->allSaves.empty());
}

TEST_CASE("chosen folders that are both gone: one message names both, and the usual ones are used")
{
    const test::TemporaryFolder stick;
    const auto songs = stick.folder.getChildFile("Songs"), mixes = stick.folder.getChildFile("Mixes");
    juce::PropertySet settings;
    settings.setValue("files.chosenSongFolder", songs.getFullPathName());
    settings.setValue("files.chosenExportFolder", mixes.getFullPathName());
    SongsRig rig{settings};
    test::DeskRig::putOnDisk(rig.song("Tram"), "tram");
    rig.start();
    CHECK(rig.asked() == "The folders for your songs and exports are not there.");
    for (const auto& folder : {songs, mixes, rig.folders.songs, rig.folders.exports})
        CHECK(rig.askedText().contains(folder.getFullPathName()));

    REQUIRE(mixes.createDirectory().wasOk());
    rig.answer("Try again");
    CHECK(rig.asked() == "The folder for your songs is not there.");
    CHECK_FALSE(rig.askedText().contains(mixes.getFullPathName()));
    rig.answer("OK");
    CHECK(rig.asked().isEmpty());
    CHECK(rig.begins() == rig.folders.songs);
    CHECK_FALSE(songs.exists());
    rig.browse();
    CHECK(rig.shown() == "Tram");
}

TEST_CASE("the rows for the usual and the chosen folder say where they lead")
{
    ChosenInWindow shown;
    auto& rows = *shown.rig.list().getListBoxModel();
    auto& gallery = *test::partOf<SongGallery>(*shown.rig.songWindow());
    CHECK(rows.getNameForRow(1) == "Chosen folder, " + shown.band.getFullPathName());
    CHECK(rows.getTooltipForRow(1) == shown.band.getFullPathName());
    CHECK(gallery.tooltipOf(1) == shown.band.getFullPathName());
    shown.goTo(shown.band);
    CHECK(rows.getNameForRow(1) == "Usual folder, " + shown.songs.folders.songs.getFullPathName());
}

// ICONSEQUENCE_PICTURES=/tmp/pictures app_files_tests -tc="pictures of the rows for the usual and the chosen folder"
TEST_CASE("pictures of the rows for the usual and the chosen folder")
{
    const auto folder = juce::SystemStats::getEnvironmentVariable("ICONSEQUENCE_PICTURES", {});
    if (folder.isEmpty())
        return;
    look::AppLookAndFeel style;
    juce::LookAndFeel::setDefaultLookAndFeel(&style);
    {
        ChosenInWindow shown;
        const auto save = [&](const juce::String& name) {
            for (const juce::Point size : {juce::Point{960, 600}, juce::Point{1280, 800}}) {
                shown.rig.page.setSize(size.x, size.y);
                shown.rig.settle();
                const auto file =
                    juce::File{folder}.getChildFile("songs-" + name + "-" + juce::String(size.x) + ".png");
                CHECK(savePicture(shown.rig.page, file).wasOk());
            }
        };
        save("list-usual");
        shown.goTo(shown.band);
        save("list-chosen");
        shown.rig.click(shown.rig.button("Gallery"));
        save("gallery-chosen");
        shown.goTo(shown.songs.folders.songs);
        save("gallery-usual");
    }
    juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
}
