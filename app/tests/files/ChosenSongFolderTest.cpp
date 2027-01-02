// New songs go to a folder that somebody has chosen in Settings, and the SONG window leads there and back.

#include "ChosenFolderRig.h"
#include "OtherSongRig.h"
#include "SoundsRig.h"
#include "TwoCopies.h"
#include "shell/Picture.h"

#include <future>

using namespace iconsequence;
using test::soundCalled;

namespace {
const juce::String saveGoesOn = "Waiting for the chosen folder. Save goes on after that.";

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
    // The files into which the app has saved since, in this order.
    juce::String saves() const
    {
        juce::StringArray names;
        for (const auto& save : keeper->allSaves)
            names.add(fileOf(save.file).getFileName());
        return names.joinIntoString(", ");
    }
    void saveInSongWindow(const juce::String& title)
    {
        desk.saveNew(pathTo(folders.songs), title);
        CHECK(ear.message == saveGoesOn);
    }
};

// The song has a change, and the drive of the folder for exports is slow.
struct WaitingExport : SongsRig {
    WaitingExport() { ChosenFolderRig::choose(exports(), mixes); }
    void begin()
    {
        edit();
        slow.stop();
        desk.exportProjectFile();
        ear.message.clear();
    }
    void cancel()
    {
        slow.answer();
        settle();
        REQUIRE(windows->isOpen());
        CHECK(windows->heading == "Export a project file");
        CHECK(keeper->allSaves.empty());
        windows->cancel();
        settle();
    }

    const juce::File mixes = make("Mixes");
    test::SlowFolder slow{chosenDisk, mixes};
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

TEST_CASE("Opening a song through a linked chosen folder keeps the way back to the usual folder")
{
    const test::TwoSongs songs;
    const auto band = songs.disk.folder.getChildFile("Band");
    const auto link = songs.disk.folder.getChildFile("Link");
    REQUIRE(band.createDirectory().wasOk());
    std::error_code error;
    std::filesystem::create_directory_symlink(pathTo(band), pathTo(link), error);
    if (error) // Windows may not allow links.
        return;
    const auto bus = band.getChildFile("Bus.rib");
    REQUIRE(songs.bus.copyFileTo(bus));
    test::SongWindowRig rig{songs.folders};
    auto& chosen = *rig.desk.chosenFolders().front();
    rig.desk.chooseFolder(chosen);
    REQUIRE(rig.waitUntil([&] { return rig.windows->isOpen(); }));
    rig.windows->choose(link);
    REQUIRE(rig.waitUntil([&] { return chosen.places().chosen == link; }));
    rig.settle();

    auto& browser = rig.songWindow()->songBrowser();
    browser.goHome();
    rig.settle();
    REQUIRE(rig.names().contains("Usual folder"));
    browser.choose(pathTo(link.getChildFile("Bus.rib")));
    browser.openChosen();
    REQUIRE(rig.waitUntil([&] { return rig.desk.file() == bus; }));
    rig.settle();
    if (rig.songWindow() == nullptr)
        rig.openSongWindow();
    auto& reopened = rig.songWindow()->songBrowser();
    REQUIRE(rig.names().contains("Usual folder"));
    reopened.choose(pathTo(songs.folders.songs));
    reopened.openChosen();
    rig.settle();
    CHECK(reopened.folderToSaveIn() == pathTo(songs.folders.songs));
    CHECK(rig.names().contains("Tram"));
    CHECK(rig.desk.file() == bus);
}

TEST_CASE("A first drop on Usual folder makes Songs only for a valid move")
{
    const test::TwoSongs source;
    const test::TemporaryFolder home;
    const auto folders = home.appFolders();
    const auto band = home.folder.getChildFile("Band");
    const auto bus = band.getChildFile("Bus.rib");
    const auto destination = folders.songs.getChildFile("Bus.rib");
    REQUIRE(band.createDirectory().wasOk());
    REQUIRE(source.bus.copyFileTo(bus));
    const auto before = test::contentOf(bus);
    test::SongWindowRig rig{folders};
    auto& chosen = *rig.desk.chosenFolders().front();
    rig.desk.chooseFolder(chosen);
    REQUIRE(rig.waitUntil([&] { return rig.windows->isOpen(); }));
    rig.windows->choose(band);
    REQUIRE(rig.waitUntil([&] { return chosen.places().chosen == band; }));
    auto& browser = rig.songWindow()->songBrowser();
    browser.goHome();
    rig.settle();
    REQUIRE_FALSE(folders.songs.exists());
    const auto row = [&](const juce::String& name) {
        const auto& rows = browser.rows();
        const auto found = std::ranges::find(rows, name, &SongBrowser::Row::name);
        REQUIRE(found != rows.end());
        return *found;
    };
    const auto drop = [&] {
        browser.moveSong(row("Bus"), row("Usual folder"));
        rig.settle();
        REQUIRE(browser.moved());
    };
    SUBCASE("a local folder that has never been used")
    {
        drop();
        CHECK_FALSE(browser.moved()->whyNot);
        CHECK_FALSE(bus.exists());
        REQUIRE(destination.existsAsFile());
        CHECK(test::contentOf(destination) == before);
    }
    SUBCASE("another song has taken the name")
    {
        REQUIRE(folders.songs.createDirectory().wasOk());
        REQUIRE(source.tram.copyFileTo(destination));
        drop();
        CHECK(browser.moved()->whyNot.has_value());
        CHECK(test::contentOf(bus) == before);
        CHECK(test::contentOf(destination) == test::contentOf(source.tram));
    }
    SUBCASE("the original has gone away")
    {
        REQUIRE(bus.deleteFile());
        drop();
        CHECK(browser.moved()->whyNot.has_value());
        CHECK_FALSE(folders.songs.exists());
    }
}

TEST_CASE("A first drop on Usual folder refuses an unavailable drive")
{
    SongsRig rig;
    const auto band = rig.make("Band");
    const auto bus = band.getChildFile("Bus.rib");
    test::DeskRig::putOnDisk(bus, "original");
    rig.choose(band);
    rig.chosenDisk.isOut = [usual = pathTo(rig.folders.songs)](const auto& path) { return path == usual; };
    rig.browse();
    auto& browser = *rig.songBrowser();
    const auto& rows = browser.rows();
    REQUIRE(rows.size() == 3);
    REQUIRE(rows[1].name == "Usual folder");
    REQUIRE(rows[2].name == "Bus");
    browser.moveSong(rows[2], rows[1]);
    rig.settle();
    REQUIRE(browser.moved());
    CHECK(browser.moved()->whyNot.has_value());
    CHECK_FALSE(rig.folders.songs.exists());
    CHECK(bus.loadFileAsString() == "original");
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

TEST_CASE("A returning chosen folder leaves a path being typed in the Songs window alone")
{
    const test::TemporaryFolder home;
    const auto folders = home.appFolders();
    const auto band = home.folder.getChildFile("Band");
    const auto typed = home.folder.getChildFile("Typed");
    REQUIRE(folders.songs.createDirectory().wasOk());
    REQUIRE(band.createDirectory().wasOk());
    REQUIRE(typed.createDirectory().wasOk());
    test::SongWindowRig rig{folders};
    auto& chosen = *rig.desk.chosenFolders().front();
    rig.desk.chooseFolder(chosen);
    REQUIRE(rig.waitUntil([&] { return rig.windows->isOpen(); }));
    rig.windows->choose(band);
    REQUIRE(rig.waitUntil([&] { return chosen.places().chosen == band; }));
    rig.settle();
    REQUIRE(band.deleteRecursively());
    chosen.look();
    REQUIRE(rig.waitUntil([&] { return chosen.places().isGone; }));
    auto& browser = rig.songWindow()->songBrowser();
    browser.goTo(pathTo(folders.songs));
    test::find<juce::TextEditor>(*rig.songWindow(), "Title").setText("Bus");
    rig.settle();
    auto& path = test::find<juce::TextEditor>(*rig.songWindow(), "Path");
    REQUIRE(path.getText() == folders.songs.getFullPathName());
    REQUIRE(browser.chosen() == nullptr);

    // Hold delivery of the lookup result until the path has been entered.
    REQUIRE(band.createDirectory().wasOk());
    rig.desk.lookForSongsFolder();
    REQUIRE(chosen.isWorking());
    path.setText(typed.getFullPathName());
    const auto reconnected = [&] {
        REQUIRE(rig.waitUntil([&] { return !chosen.places().isGone; }));
        rig.settle();
        CHECK(path.getText() == typed.getFullPathName());
    };
    auto destination = folders.songs;
    SUBCASE("Return before the folder comes back")
    {
        path.onReturnKey();
        reconnected();
        destination = typed;
    }
    SUBCASE("still typing")
    {
        reconnected();
        CHECK(browser.folderToSaveIn() == pathTo(folders.songs));
        const auto& rows = browser.rows();
        CHECK(std::ranges::find(rows, juce::String{"Chosen folder"}, &SongBrowser::Row::name) != rows.end());
        SUBCASE("Save before Return") {}
        SUBCASE("Return after the folder comes back")
        {
            path.onReturnKey();
            destination = typed;
        }
        SUBCASE("open the Chosen folder row")
        {
            browser.choose(pathTo(band));
            browser.openChosen();
            destination = band;
        }
        rig.settle();
    }
    CHECK(path.getText() == (destination == folders.songs ? typed : destination).getFullPathName());
    CHECK(browser.pathText() == destination.getFullPathName());
    CHECK(browser.folderToSaveIn() == pathTo(destination));
    auto& save = rig.button("Save");
    REQUIRE(save.isEnabled());
    save.onClick();
    REQUIRE(rig.waitUntil([&] { return rig.desk.file() != juce::File{} && !rig.desk.isSaving(); }));
    for (const auto& folder : {folders.songs, typed, band})
        CHECK(folder.getChildFile("Bus.rib").existsAsFile() == (folder == destination));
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
            CHECK(rig.ear.message == saveGoesOn);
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

TEST_CASE("Save as releases the song when its own drive stops answering before the name window")
{
    SongsRig rig;
    rig.saveOpenSongAs("Tram");
    rig.edit();
    std::promise<void> resume;
    const auto ready = resume.get_future().share();
    const auto entered = std::make_shared<std::atomic<bool>>(false);
    rig.spareDisk.insteadOfResolved = [file = pathTo(rig.song("Tram")), entered, ready](const auto& path) {
        if (path == file) {
            *entered = true;
            ready.wait();
        }
        return std::optional{path};
    };
    rig.desk.saveAs();
    rig.waitFor([&] { return entered->load(); });
    test::letTimeGoBy(5100);
    CHECK(rig.desk.canChangeSongs());
    CHECK(rig.desk.hasUnsavedChanges());
    CHECK(rig.ear.message.contains("drive did not answer"));
    CHECK_FALSE(rig.windows->isOpen());
    resume.set_value();
    rig.settle();
    test::waitInRealTime(50);
    CHECK_FALSE(rig.windows->isOpen());
}

TEST_CASE("chosen folder for songs: Save after Save as goes into the song's own file when somebody cancels Save as")
{
    SongsRig rig;
    rig.saveOpenSongAs("Tram");
    const auto band = rig.make("Band");
    rig.choose(band);
    rig.edit();
    test::SlowFolder slow{rig.chosenDisk, band};
    slow.stop();
    rig.desk.saveAs();
    rig.desk.save();
    CHECK(rig.ear.message == saveGoesOn);
    slow.answer();
    rig.settle();
    REQUIRE(rig.windows->isOpen());
    CHECK(rig.keeper->allSaves.empty());
    auto saved = rig.song("Tram");
    SUBCASE("Cancel")
    {
        rig.windows->cancel();
    }
    SUBCASE("another name, and then the changes are in the new file")
    {
        saved = band.getChildFile("Bus.rib");
        rig.windows->choose(saved);
    }
    rig.settle();
    CHECK(rig.saves() == saved.getFileName());
    CHECK(rig.desk.file() == saved);
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
    CHECK_FALSE(rig.windows->isOpen());
}

TEST_CASE("chosen folder for songs: Save in the SONG window goes on after an export that waits for a slow folder")
{
    WaitingExport rig;
    SUBCASE("a new song, also after a double click")
    {
        rig.begin();
        rig.saveInSongWindow("Bus");
        rig.saveInSongWindow("Bus");
        rig.cancel();
        CHECK(rig.saves() == "Bus.rib");
    }
    SUBCASE("a new song, after Save at the top, which would only ask for its name")
    {
        rig.begin();
        rig.desk.save();
        rig.saveInSongWindow("Bus");
        rig.cancel();
        CHECK(rig.saves() == "Bus.rib");
    }
    SUBCASE("a song with a file, after Save at the top, which is for that file")
    {
        rig.saveOpenSongAs("Tram");
        rig.begin();
        rig.desk.save();
        rig.saveInSongWindow("Bus");
        rig.cancel();
        CHECK(rig.saves() == "Tram.rib, Bus.rib");
    }
    SUBCASE("a song with a file, before Save at the top, which is for the new one")
    {
        rig.saveOpenSongAs("Tram");
        rig.begin();
        rig.saveInSongWindow("Bus");
        rig.desk.save();
        rig.cancel();
        CHECK(rig.saves() == "Bus.rib"); // Tram is what somebody wanted to keep.
    }
    CHECK(rig.desk.file() == rig.song("Bus"));
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
    CHECK_FALSE(rig.windows->isOpen());
}

TEST_CASE("chosen folder for songs: Save in the SONG window while the window for the name waits for a slow folder")
{
    SongsRig rig;
    const auto band = rig.make("Band");
    rig.choose(band);
    rig.edit();
    test::SlowFolder slow{rig.chosenDisk, band};
    slow.stop();
    rig.desk.save();
    rig.saveInSongWindow("Bus");
    slow.answer();
    rig.settle();
    REQUIRE(rig.windows->isOpen());
    SUBCASE("which somebody cancels")
    {
        rig.windows->cancel();
        rig.settle();
        CHECK(rig.saves() == "Bus.rib");
    }
    SUBCASE("in which somebody chooses a name, and one file is enough")
    {
        rig.windows->choose(band.getChildFile("Tram.rib"));
        rig.settle();
        CHECK(rig.saves() == "Tram.rib");
    }
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
    CHECK_FALSE(rig.windows->isOpen());
}

TEST_CASE("chosen folder for songs: Save in the SONG window waits for a slow folder and for an earlier one")
{
    WaitingExport rig;
    rig.saveOpenSongAs("Bus");
    rig.edit(150);
    rig.keeper->holdsSavesBack = true;
    rig.desk.saveNew(pathTo(rig.folders.songs), "Bus v2");
    rig.settle();
    REQUIRE(rig.keeper->isSaving());
    rig.begin();
    rig.saveInSongWindow("Bus v3");
    rig.keeper->holdsSavesBack = false;
    const auto endExport = [&rig] {
        rig.slow.answer();
        rig.settle();
        REQUIRE(rig.windows->isOpen());
        rig.windows->cancel();
        rig.settle();
    };
    SUBCASE("the folder answers first")
    {
        endExport();
        CHECK(rig.saves() == "Bus v2.rib");
        rig.keeper->endSaveWell();
        rig.settle();
    }
    SUBCASE("the earlier one ends first")
    {
        rig.keeper->endSaveWell();
        rig.waitFor([&rig] { return !rig.keeper->isWaiting(); });
        CHECK(rig.saves() == "Bus v2.rib");
        endExport();
    }
    CHECK(rig.saves() == "Bus v2.rib, Bus v3.rib");
    CHECK(rig.keeper->files.at(pathTo(rig.song("Bus v2"))).song.tempo == Tempo{150});
    CHECK(rig.keeper->files.at(pathTo(rig.song("Bus v3"))).song.tempo == Tempo{97});
    CHECK(rig.desk.file() == rig.song("Bus v3"));
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
    CHECK(rig.desk.question() == nullptr);
}

TEST_CASE("chosen folder for songs: a Save in the SONG window that waits saves its own song, and not the next one")
{
    WaitingExport rig;
    rig.begin();
    rig.saveInSongWindow("Bus");
    const auto before = rig.app.editor.song();
    rig.desk.open(rig.addSong("Ferry"));
    rig.cancel();
    CHECK(rig.asked().isEmpty());
    CHECK(rig.desk.file() == rig.song("Ferry"));
    REQUIRE(rig.saves() == "Bus.rib");
    CHECK(rig.keeper->allSaves.front().song->tempo == before.tempo);
}

TEST_CASE("chosen folder: whoever begins something while the app waits for a slow folder learns why nothing happens")
{
    WaitingExport rig;
    rig.saveOpenSongAs("Tram");
    rig.begin();
    auto isClosed = false;
    SUBCASE("New")
    {
        rig.desk.newSong();
    }
    SUBCASE("closing the app")
    {
        rig.desk.close([&isClosed] { isClosed = true; });
    }
    SUBCASE("Rename")
    {
        rig.desk.rename("Bus");
    }
    SUBCASE("Overwrite")
    {
        rig.desk.overwrite(rig.addSong("Ferry"), {});
    }
    CHECK(rig.ear.message == "Waiting for the chosen folder.");
    rig.cancel();
    CHECK(rig.desk.file() == rig.song("Tram"));
    CHECK(rig.desk.hasUnsavedChanges());
    CHECK(rig.asked().isEmpty());
    CHECK_FALSE(isClosed);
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


TEST_CASE("chosen folder for songs: one that cannot be listed still counts as there")
{
    auto& disk = test::newDisk();
    const test::TemporaryFolder stick;
    const auto band = stick.folder.getChildFile("Band");
    REQUIRE(band.createDirectory().wasOk());
    juce::PropertySet settings;
    settings.setValue("files.chosenSongFolder", band.getFullPathName());
    disk.insteadOfList = [&](const auto& folder) {
        return folder == pathTo(band) ? std::optional{DiskResult::notAllowed} : std::nullopt;
    };
    SongsRig rig{settings, std::nullopt, disk};
    rig.start();
    CHECK(rig.asked().isEmpty());
    CHECK(rig.begins() == band);
}

TEST_CASE("chosen folder for songs: saving a sound during a slow song folder does not drop Save new")
{
    SongsRig rig;
    const auto band = rig.make("Band");
    rig.choose(band);
    rig.edit();
    test::SlowFolder slow{rig.chosenDisk, band};
    slow.stop();
    rig.desk.save();
    REQUIRE(rig.app.ownPresets.save({.sound = soundCalled("Air")}).ok());
    rig.saveInSongWindow("Bus");
    slow.answer();
    rig.settle();
    REQUIRE(rig.windows->isOpen());
    rig.windows->cancel();
    rig.settle();
    CHECK(rig.saves() == "Bus.rib");
    CHECK(rig.desk.file() == rig.song("Bus"));
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
}
