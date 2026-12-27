#include "DrivesInMemory.h"
#include "QuickPage.h"
#include "files/Paths.h"

using namespace iconsequence;
using juce::KeyPress;

namespace {
const KeyPress returnKey{KeyPress::returnKey};
const KeyPress deleteKey{KeyPress::deleteKey};

juce::Component* focused()
{
    return juce::Component::getCurrentlyFocusedComponent();
}

struct SongPage : test::QuickPage {
    using QuickPage::QuickPage;

    void openSongWindow()
    {
        click(placeOf(button("Song")));
        REQUIRE(songWindow() != nullptr);
    }
    SongWindow* songWindow() { return test::partOf<SongWindow>(page); }
    SongWindow& shownWindow()
    {
        REQUIRE(songWindow() != nullptr);
        return *songWindow();
    }
    juce::Button& windowButton(const juce::String& text) { return test::PageRig::button(shownWindow(), text); }
    juce::Button& up() { return test::find<juce::Button>(shownWindow(), "Folder above"); }
    juce::TextEditor& path() { return test::find<juce::TextEditor>(shownWindow(), "Path"); }
    juce::ListBox& list() { return *test::partOf<juce::ListBox>(shownWindow()); }
    juce::ListBoxModel& rows() { return *list().getListBoxModel(); }
    juce::Rectangle<int> areaOfRow(int row) { return page.getLocalArea(&list(), list().getRowPosition(row, true)); }
    juce::Point<int> placeOfRow(int row) { return areaOfRow(row).getCentre(); }
    juce::String chosen()
    {
        const auto* row = songBrowser()->chosen();
        return row != nullptr ? row->name : juce::String{};
    }
    juce::String openSong() const { return toText(app.editor.song().name); }
};

// The rows are "Demos", which is a folder, then "Bus", "Tram" and "Ferry". In Demos are the folder "Old" with the song
// "First" and the songs "Bus" and "Car".
struct SongsPage : SongPage {
    SongsPage()
    {
        add("Bus", 0);
        add("Tram", 1);
        add("Ferry", 2);
        add("Demos/Bus", 3);
        add("Demos/Car", 4);
        add("Demos/Old/First", 5);
        openSongWindow();
        REQUIRE(rows().getNumRows() == 4);
    }

    juce::File file(const juce::String& name) const { return folders.songs.getChildFile(name + ".rib"); }
    juce::String folder(const juce::String& name = {}) const
    {
        return name.isEmpty() ? folders.songs.getFullPathName() : folders.songs.getChildFile(name).getFullPathName();
    }

    // The song's own title is its path, so that a test can tell which one was opened.
    void add(const juce::String& name, int daysAgo)
    {
        putOnDisk(file(name), "A song");
        REQUIRE(file(name).setLastModificationTime(now - juce::RelativeTime::days(daysAgo)));
        keeper->files.insert_or_assign(pathTo(file(name)), ReadSong{test::songCalled(name.toStdString()), {}, {}});
    }
    void refresh()
    {
        songBrowser()->refresh();
        settle();
    }

    const juce::Time now = juce::Time::getCurrentTime();
};

using Act = std::function<void(SongsPage&, juce::Point<int> row)>;

// Subcases of a test.
Act eachWayToOpen()
{
    Act open;
    SUBCASE("Open")
    {
        open = [](SongsPage& rig, juce::Point<int> row) {
            rig.click(row);
            rig.click(rig.placeOf(rig.windowButton("Open")));
        };
    }
    SUBCASE("a double click")
    {
        open = [](SongsPage& rig, juce::Point<int> row) { rig.clickTimes(2, row); };
    }
    SUBCASE("Return")
    {
        open = [](SongsPage& rig, juce::Point<int> row) {
            rig.click(row);
            rig.type(returnKey);
        };
    }
    return open;
}

Act eachWayToDelete()
{
    Act askToDelete;
    SUBCASE("Delete")
    {
        askToDelete = [](SongsPage& rig, juce::Point<int> row) {
            rig.click(row);
            rig.click(rig.placeOf(rig.windowButton("Delete")));
        };
    }
    SUBCASE("the Delete key")
    {
        askToDelete = [](SongsPage& rig, juce::Point<int> row) {
            rig.click(row);
            rig.type(deleteKey);
        };
    }
    return askToDelete;
}
} // namespace

TEST_CASE("each way to open a row of the list opens the one that is chosen")
{
    const auto open = eachWayToOpen();
    const std::array songs{"Bus", "Tram", "Ferry"};
    for (int row = 1; row < 4; ++row) {
        CAPTURE(row);
        SongsPage rig;
        const juce::String song = songs[static_cast<size_t>(row - 1)];
        open(rig, rig.placeOfRow(row));
        CHECK(rig.openSong() == song);
        CHECK(rig.desk.file() == rig.file(song));
        CHECK(rig.songWindow() == nullptr);
    }

    SongsPage rig;
    const auto before = rig.app.editor.song();
    open(rig, rig.placeOfRow(0));
    REQUIRE(rig.songWindow() != nullptr);
    CHECK(rig.path().getText() == rig.folder("Demos"));
    CHECK(rig.rows().getNameForRow(0) == "Old, folder");
    CHECK(rig.app.editor.song() == before);
    open(rig, rig.placeOfRow(1));
    CHECK(rig.openSong() == "Demos/Bus"); // Not the one with the same name in the folder before.
}

TEST_CASE("only the chosen song is deleted, and never a folder")
{
    const auto askToDelete = eachWayToDelete();
    const std::array songs{"Bus", "Tram", "Ferry"};
    for (int row = 1; row < 4; ++row) {
        CAPTURE(row);
        SongsPage rig;
        const auto song = rig.file(songs[static_cast<size_t>(row - 1)]);
        rig.realRecycleBin = [&rig](const juce::File& file) {
            rig.recycled.push_back(file);
            return file.deleteFile();
        };
        askToDelete(rig, rig.placeOfRow(row));
        CHECK(rig.asked().contains(song.getFileName()));
        CHECK(song.exists());
        rig.answer("Delete");
        CHECK(rig.recycled == std::vector{song});
        CHECK(rig.rows().getNumRows() == 3);
        CHECK(rig.list().getSelectedRow() == -1); // Never the next one by accident.
        CHECK_FALSE(rig.windowButton("Delete").isEnabled());
    }

    SongsPage rig;
    rig.realRecycleBin = [&rig](const juce::File& file) {
        rig.recycled.push_back(file);
        return true;
    };
    askToDelete(rig, rig.placeOfRow(0));
    CHECK(rig.chosen() == "Demos");
    CHECK_FALSE(rig.windowButton("Delete").isEnabled());
    CHECK(rig.asked().isEmpty());
    CHECK(rig.recycled.empty());
}

TEST_CASE("Delete takes away a link to a song, and never the song that it leads to")
{
    SongsPage rig;
    const auto car = rig.file("Demos/Car");
    const auto link = rig.file("Another way to Car");
    if (!car.createSymbolicLink(link, false))
        return; // Windows allows it only to some people.
    rig.realRecycleBin = [&rig](const juce::File& file) {
        rig.recycled.push_back(file);
        return file.deleteFile();
    };
    rig.refresh();
    rig.songBrowser()->choose(pathTo(link));
    rig.settle();
    rig.click(rig.placeOf(rig.windowButton("Delete")));
    CHECK(rig.asked().contains(link.getFileName()));
    rig.answer("Delete");
    CHECK(rig.recycled == std::vector{link});
    CHECK_FALSE(link.exists());
    CHECK(car.existsAsFile());
}

TEST_CASE("the song of a link has gone since the list was read: Open says so at once, and the link itself can be deleted")
{
    SongsPage rig;
    const auto car = rig.file("Demos/Car");
    const auto link = rig.file("Another way to Car");
    if (!car.createSymbolicLink(link, false))
        return; // Windows allows it only to some people.
    rig.realRecycleBin = [&rig](const juce::File& file) {
        rig.recycled.push_back(file);
        return file.deleteFile();
    };
    rig.refresh();
    rig.edit(97); // To open another song would ask about this.
    rig.songBrowser()->choose(pathTo(link));
    rig.settle();
    REQUIRE(car.deleteFile());
    SUBCASE("Open")
    {
        rig.click(rig.placeOf(rig.windowButton("Open")));
        CHECK(rig.asked() == questions::quoted("Car.rib") + " is not there any more.");
        rig.answer("OK");
        CHECK(rig.asked().isEmpty());
        CHECK(rig.rows().getNumRows() == 4); // The list has been read again, and the link leads nowhere.
        CHECK(link.isSymbolicLink());
    }
    SUBCASE("Delete")
    {
        rig.click(rig.placeOf(rig.windowButton("Delete")));
        CHECK(rig.asked().contains("Move " + questions::quoted(link.getFileName())));
        rig.answer("Delete");
        CHECK(rig.asked().isEmpty());
        CHECK(rig.recycled == std::vector{link});
        CHECK_FALSE(link.isSymbolicLink());
    }
}

TEST_CASE("the open song can be neither opened nor deleted from the list, and every other one can")
{
    SongsPage rig;
    rig.click(rig.placeOfRow(2));
    rig.type(returnKey);
    REQUIRE(rig.openSong() == "Tram");
    rig.openSongWindow();
    rig.settle();
    REQUIRE(rig.chosen() == "Tram");
    const auto areButtonsOn = [&rig](bool isOn) {
        return rig.windowButton("Open").isEnabled() == isOn && rig.windowButton("Delete").isEnabled() == isOn;
    };
    CHECK(areButtonsOn(false));
    rig.edit(97); // To open a song would ask about this.
    rig.clickTimes(2, rig.placeOfRow(2));
    rig.type(returnKey);
    rig.type(deleteKey);
    CHECK(rig.asked().isEmpty());
    CHECK(rig.songWindow() != nullptr);
    CHECK(areButtonsOn(false));

    rig.click(rig.placeOfRow(3));
    CHECK(areButtonsOn(true));
    rig.click(rig.placeOfRow(2));
    CHECK(areButtonsOn(false));
}

TEST_CASE("while a drive takes long, the window says what it waits for, and only what works then can be pressed")
{
    SongsPage rig;
    rig.desk.millisecondsUntilSaying = 30;
    const auto& line = *test::partOf<SongWindow::WaitingText>(rig.shownWindow());
    const auto isOn = [&rig](const juce::String& name) { return rig.windowButton(name).isEnabled(); };
    const auto canOpenOrDelete = [&] { return isOn("Open") && isOn("Delete"); };
    CHECK_FALSE(line.isVisible());

    rig.keeper->holdsReadsBack = true;
    rig.isDriveSilent = true;
    rig.click(rig.placeOfRow(2));
    CHECK(canOpenOrDelete());
    rig.click(rig.placeOf(rig.windowButton("Open")));
    REQUIRE(rig.waitUntil([&] { return line.isVisible(); }));
    CHECK(line.getTitle() == "Opening Tram. Waiting for the drive."); // A screen reader says this.
    CHECK(line.getWidth() > juce::GlyphArrangement::getStringWidth(look::font::body(), "Opening Tram."));
    CHECK(line.getX() > rig.windowButton("Cancel").getRight());
    CHECK(line.getRight() < rig.windowButton("Delete").getX());

    for (const auto* name : {"New", "Open", "Delete"}) {
        CAPTURE(name);
        CHECK_FALSE(isOn(name));
    }
    for (const auto* name : {"Save", "Save as", "Export project file", "Export WAV or MP3", "Cancel", "Close"}) {
        CAPTURE(name);
        CHECK(isOn(name));
    }
    rig.click(rig.placeOfRow(3));
    CHECK_FALSE(canOpenOrDelete());
    rig.type(returnKey);
    rig.type(deleteKey);
    rig.clickTimes(2, rig.placeOfRow(1));
    CHECK(rig.asked().isEmpty());
    rig.click(rig.placeOfRow(0)); // A folder. Going there asks for no song.
    CHECK(isOn("Open"));
    CHECK_FALSE(isOn("Delete"));

    rig.click(rig.placeOf(rig.windowButton("Cancel")));
    CHECK_FALSE(line.isVisible());
    CHECK(isOn("New"));
    rig.click(rig.placeOfRow(3));
    CHECK(canOpenOrDelete());
    rig.keeper->letReadsGo();
    rig.isDriveSilent = false;
    rig.settle();
    CHECK(rig.songWindow() != nullptr); // The song from before Cancel comes for nobody.
    CHECK(rig.openSong() != "Tram");
    CHECK(rig.asked().isEmpty());
    rig.click(rig.placeOf(rig.windowButton("Open")));
    CHECK(rig.openSong() == "Ferry");
}

TEST_CASE("the clicks that follow a double click on a folder do nothing in the next one")
{
    SongsPage rig;
    const auto before = rig.app.editor.song();
    juce::String next = "Demos";
    SUBCASE("which has another folder there") {}
    SUBCASE("which has a song there")
    {
        rig.songBrowser()->goTo(pathTo(rig.folders.songs.getChildFile("Demos")));
        rig.settle();
        next = "Demos/Old";
    }
    const auto place = rig.placeOfRow(0);
    rig.clickTimes(2, place);
    for (int click = 3; click <= 6; ++click) {
        CAPTURE(click);
        REQUIRE(rig.path().getText() == rig.folder(next));
        CHECK(rig.list().getSelectedRow() == -1);
        CHECK(rig.chosen().isEmpty());
        CHECK(rig.app.editor.song() == before);
        rig.click(place, 150);
    }
    juce::MouseEvent::setDoubleClickTimeout(0); // As if that time had gone by.
    rig.click(place);
    CHECK(rig.list().getSelectedRow() == 0);
}

TEST_CASE("a click soon after a key has opened a folder does nothing in it, as its first click was in another one")
{
    SongsPage rig;
    rig.click(rig.placeOfRow(0));
    rig.type(returnKey);
    REQUIRE(rig.path().getText() == rig.folder("Demos"));
    rig.click(rig.placeOfRow(0), 150);
    CHECK(rig.path().getText() == rig.folder("Demos"));
    CHECK(rig.list().getSelectedRow() == -1);
    rig.clickTimes(2, rig.placeOfRow(0)); // Two new ones count.
    CHECK(rig.path().getText() == rig.folder("Demos/Old"));
}

TEST_CASE("Return that is held goes into one folder only")
{
    SongsPage rig;
    const auto before = rig.app.editor.song();
    rig.click(rig.placeOfRow(0));
    for (int repeat = 0; repeat < 5; ++repeat) {
        rig.window.getPeer()->handleKeyPress(returnKey);
        rig.settle();
    }
    rig.window.getPeer()->handleKeyUpOrDown(false);
    CHECK(rig.path().getText() == rig.folder("Demos"));
    CHECK(rig.app.editor.song() == before);
}

TEST_CASE("a double click opens only a song that was under the pointer in both clicks")
{
    SongsPage rig;
    const auto first = rig.areaOfRow(0);
    const auto last = rig.areaOfRow(3);
    rig.click(rig.placeOfRow(1)); // Long before, and on another song than most of what follows.

    juce::Point<int> firstClick;
    juce::Point<int> secondClick;
    auto opened = rig.openSong();
    SUBCASE("in a row, near its edge")
    {
        firstClick = last.getCentre().withY(last.getBottom() - 6);
        secondClick = firstClick.translated(0, 4);
        opened = "Ferry";
    }
    SUBCASE("below the last row, then on it")
    {
        firstClick = last.getCentre().withY(last.getBottom() + 3);
        secondClick = firstClick.translated(0, -6);
    }
    SUBCASE("above the list, then on the first row")
    {
        firstClick = first.getCentre().withY(first.getY() - 4);
        secondClick = firstClick.translated(0, 7);
    }
    SUBCASE("on two songs, where their rows meet")
    {
        firstClick = last.getCentre().withY(last.getY() - 3);
        secondClick = firstClick.translated(0, 6);
    }
    rig.click(firstClick);
    rig.click(secondClick, 150);
    CHECK(rig.openSong() == opened);
    if (rig.songWindow() != nullptr)
        CHECK(rig.path().getText() == rig.folder());
}

TEST_CASE("a double click opens nothing when another song comes under the pointer in between")
{
    SongsPage rig;
    const auto before = rig.openSong();
    rig.click(rig.placeOfRow(2));
    rig.add("New", -1);
    rig.refresh();
    REQUIRE(rig.rows().getNumRows() == 5);
    CHECK(rig.list().getSelectedRow() == 3);
    rig.click(rig.placeOfRow(2), 150);
    REQUIRE(rig.openSong() == before);
    CHECK(rig.list().getSelectedRow() == 2); // The second click chooses, like any other.
}

TEST_CASE("a folder that is read again does not move the list of somebody who has scrolled away")
{
    SongsPage rig;
    for (int song = 0; song < 40; ++song)
        rig.add("Song " + juce::String(song), 10 + song);
    rig.refresh();
    rig.click(rig.placeOfRow(2));
    rig.list().setVerticalPosition(1.0);
    REQUIRE(rig.list().getVerticalPosition() > 0.5);
    rig.add("New", -1);
    rig.refresh();
    CHECK(rig.list().getSelectedRow() == 3);
    CHECK(rig.list().getVerticalPosition() > 0.5);

    // Somebody who comes back to the folder of the open song sees that song.
    rig.saveOpenSongAs("Song 39");
    rig.songBrowser()->goTo(pathTo(rig.folders.songs.getChildFile("Demos")));
    rig.settle();
    rig.click(rig.placeOf(rig.windowButton("Cancel")));
    CHECK(rig.chosen() == "Song 39");
    CHECK(rig.list().getLocalBounds().contains(rig.list().getRowPosition(rig.list().getSelectedRow(), true)));
}

TEST_CASE("the path field leads to the folder that is typed, and always says where the list is")
{
    SongsPage rig;
    auto& path = rig.path();
    CHECK(path.getText() == rig.folder());
    rig.click(rig.placeOf(path));
    REQUIRE(focused() == &path);
    CHECK(path.getHighlightedText() == rig.folder()); // The first letter takes its place.
    rig.type("Demos");
    CHECK(path.getText() == "Demos");
    CHECK(rig.rows().getNumRows() == 4); // Nothing happens before Return.
    SUBCASE("Return")
    {
        rig.type(returnKey);
        CHECK(path.getText() == rig.folder("Demos"));
        CHECK(rig.rows().getNumRows() == 3);
    }
    SUBCASE("a path that is not there")
    {
        rig.type("X");
        rig.type(returnKey);
        CHECK(path.getText() == rig.folder("DemosX"));
        CHECK(rig.rows().getNumRows() == 0);
        CHECK(rig.list().getDescription() == rig.songBrowser()->message());
        CHECK(rig.list().getDescription().startsWith("This folder is not there."));
    }
    SUBCASE("a click elsewhere, which gives it up")
    {
        rig.click(rig.placeOfRow(1));
        CHECK(path.getText() == rig.folder());
        CHECK(rig.chosen() == "Bus");
    }
    SUBCASE("while a save makes the app read the folder again")
    {
        rig.refresh();
        CHECK(path.getText() == "Demos");
    }
    SUBCASE("Escape, which closes the window")
    {
        rig.type(KeyPress{KeyPress::escapeKey});
        CHECK(rig.songWindow() == nullptr);
    }
}

TEST_CASE("the arrow leads to the folder above, and Cancel back to the open song")
{
    SongsPage rig;
    rig.saveOpenSongAs("Demos/Car");
    rig.edit();
    CHECK(rig.path().getText() == rig.folder("Demos"));
    CHECK(rig.chosen() == "Car");
    const auto before = rig.app.editor.song();

    rig.click(rig.placeOf(rig.up()));
    CHECK(rig.path().getText() == rig.folder());
    CHECK(rig.chosen() == "Demos"); // Where it came from.
    rig.click(rig.placeOf(rig.up()));
    CHECK(rig.path().getText() == rig.disk.folder.getFullPathName());
    CHECK(rig.chosen() == "Songs");

    rig.click(rig.placeOf(rig.windowButton("Cancel")));
    CHECK(rig.path().getText() == rig.folder("Demos"));
    CHECK(rig.chosen() == "Car");
    CHECK(rig.rows().getNameForRow(rig.list().getSelectedRow()).endsWith("open now"));
    CHECK(rig.app.editor.song() == before);
    CHECK(rig.desk.hasUnsavedChanges());
    CHECK(rig.keeper->allSaves.empty());
    CHECK(rig.songWindow() != nullptr);
}

TEST_CASE("in the list of drives, there is no way up and nothing to delete")
{
    auto& disk = test::DrivesInMemory::make();
#if JUCE_WINDOWS
    const std::filesystem::path computer{"C:\\"}, stick{"S:\\"};
#else
    const std::filesystem::path computer{"/"}, stick{"/Volumes/Stick"};
#endif
    disk.addDrive(computer);
    disk.addDrive(stick);
    disk.addSong(stick / "Band/Car.rib");
    SongPage rig{{.disk = disk, .nameOfDrive = [=](const auto& drive) {
                      return drive == stick ? "Blue stick" : "Computer";
                  }}};
    rig.openSongWindow();
    rig.songBrowser()->goTo(stick);
    rig.settle();
    CHECK(rig.up().isEnabled());
    CHECK_FALSE(rig.windowButton("Open").isEnabled());

    rig.click(rig.placeOf(rig.up()));
    CHECK(rig.path().isEmpty());
    CHECK(rig.path().getTextToShowWhenEmpty() == "Drives");
    CHECK_FALSE(rig.up().isEnabled());
    REQUIRE(rig.rows().getNumRows() == 2);
    for (int tries = 0; tries < 1000 && rig.chosen() != "Blue stick"; ++tries) // Each drive says its name later.
        rig.wait(1);
    CHECK(rig.rows().getNameForRow(0) == "Computer, drive");
    CHECK(rig.rows().getNameForRow(1) == "Blue stick, drive");
    CHECK(rig.chosen() == "Blue stick");
    CHECK(rig.windowButton("Open").isEnabled());
    CHECK_FALSE(rig.windowButton("Delete").isEnabled());

    juce::MouseEvent::setDoubleClickTimeout(0); // The next click is a new one.
    rig.click(rig.placeOf(rig.windowButton("Open")));
    CHECK(rig.rows().getNumRows() == 1);
    CHECK(rig.rows().getNameForRow(0) == "Band, folder");
    CHECK(disk.timesAskedByScreen() == 0);
}

TEST_CASE("the shortcut for Open leads to the list, and the keyboard goes on from there")
{
    SongsPage rig;
    const KeyPress openKey{'o', test::command, 0};
    SUBCASE("from the page")
    {
        rig.type(KeyPress{KeyPress::escapeKey});
        REQUIRE(rig.songWindow() == nullptr);
    }
    SUBCASE("from a field in the window")
    {
        rig.click(rig.placeOf(test::find<juce::TextEditor>(*rig.songWindow(), "Author")));
    }
    rig.type(openKey);
    REQUIRE(rig.songWindow() != nullptr);
    REQUIRE(focused() != nullptr);
    CHECK((focused() == &rig.list() || rig.list().isParentOf(focused())));
    CHECK(rig.windows->heading.isEmpty()); // No window of the system.
    for (const auto* name : {"Demos", "Bus", "Tram"}) {
        rig.type(KeyPress{KeyPress::downKey});
        CHECK(rig.chosen() == name);
    }
    rig.type(returnKey);
    CHECK(rig.openSong() == "Tram");
}

TEST_CASE("Tab goes through the open song first, and then through the folder beside it")
{
    SongsPage rig;
    rig.click(rig.placeOfRow(1)); // Open and Delete have something to do then.
    juce::StringArray names;
    for (const auto* part : juce::KeyboardFocusTraverser{}.getAllComponents(rig.songWindow()))
        names.add(part->getTitle().isNotEmpty() ? part->getTitle() : part->getName());
    CHECK(names.joinIntoString(", ") == "Title, Author, New, Save, Save as, Export project file, Export WAV or MP3, "
                                        "Comment, Close, Path, Folder above, Folders and songs, Open, Cancel, Delete");
}

TEST_CASE("a screen reader hears what each row is, and the pointer shows a name that is cut off")
{
    SongsPage rig;
    const auto longName = "A name that goes on and on" + juce::String::repeatedString(" and on", 10);
    rig.add(longName, 9);
    rig.saveOpenSongAs("Tram");
    rig.refresh();
    REQUIRE(rig.rows().getNumRows() == 5);
    CHECK(rig.list().getTitle() == "Folders and songs");
    CHECK(rig.rows().getNameForRow(0) == "Demos, folder");
    CHECK(rig.rows().getNameForRow(1).startsWith("Bus, saved "));
    CHECK_FALSE(rig.rows().getNameForRow(1).contains("open now"));
    CHECK(rig.rows().getNameForRow(2).startsWith("Tram, saved "));
    CHECK(rig.rows().getNameForRow(2).endsWith(", open now"));
    for (int row = 0; row < 4; ++row)
        CHECK(rig.rows().getTooltipForRow(row).isEmpty());
    CHECK(rig.rows().getTooltipForRow(4) == longName);
    CHECK(rig.list().getDescription().isEmpty());
}

TEST_CASE("a list with 1,000 songs does not hold up the screen")
{
    SongsPage rig;
    const auto millisecondsToShow = [&rig] {
        SongList list{*rig.songBrowser()};
        list.setSize(748, 500);
        const auto start = juce::Time::getMillisecondCounterHiRes();
        list.refresh();
        list.createComponentSnapshot(list.getLocalBounds());
        return juce::Time::getMillisecondCounterHiRes() - start;
    };
    millisecondsToShow(); // The first text takes longer, because the system has to find its font.
    const auto withFew = millisecondsToShow();
    for (int song = 0; song < 1000; ++song)
        rig.add("Song " + juce::String(song), 3 + song % 100);
    rig.refresh();
    REQUIRE(rig.rows().getNumRows() == 1004);
    const auto withMany = millisecondsToShow();
    MESSAGE("to fill and draw the list took ", withMany, " ms, and with 4 rows ", withFew, " ms");
    CHECK(withMany < 500);
}

namespace {
struct LinkedPage : SongPage {
    explicit LinkedPage(test::DrivesInMemory& used)
        : SongPage(BrowsedDisk{.disk = used, .nameOfDrive = [](const auto&) { return std::string{"Disk"}; }}),
          disk(used)
    {
    }
    void openFake(const std::filesystem::path& path)
    {
        keeper->files.insert_or_assign(path, ReadSong{test::songCalled(textOf(path.stem())), {}, {}});
        desk.open(fileOf(path));
        settle();
        REQUIRE(pathTo(desk.file()) == path);
    }
    int rowOf(const std::filesystem::path& path)
    {
        const auto& all = songBrowser()->rows();
        for (int row = 0; row < static_cast<int>(all.size()); ++row)
            if (all[static_cast<size_t>(row)].path == path)
                return row;
        return -1;
    }
    test::DrivesInMemory& disk;
};

void checkEveryNameIsProtected(LinkedPage& rig, const std::filesystem::path& opened,
                               const std::vector<std::filesystem::path>& openPaths, const juce::String& chosenName)
{
    rig.openSongWindow();
    rig.settle();
    CHECK(rig.chosen() == chosenName);
    const auto openedFile = rig.desk.file();
    const auto openedCount = rig.desk.filesOpened();
    for (const auto& path : openPaths) {
        CAPTURE(path.string());
        const int row = rig.rowOf(path);
        REQUIRE(row >= 0);
        rig.click(rig.placeOfRow(row));
        CHECK(rig.chosen() == toText(textOf(path.stem())));
        CHECK_FALSE(rig.windowButton("Open").isEnabled());
        CHECK_FALSE(rig.windowButton("Delete").isEnabled());

        rig.type(deleteKey);
        CHECK(rig.asked().isEmpty());
        CHECK(rig.recycled.empty());

        rig.clickTimes(2, rig.placeOfRow(row));
        CHECK(rig.songWindow() != nullptr);
        CHECK(rig.asked().isEmpty());
        CHECK(rig.recycled.empty());
        CHECK(rig.desk.file() == openedFile);
        CHECK(rig.desk.filesOpened() == openedCount);
    }
    for (const auto& path : openPaths)
        CHECK(rig.disk.hasFile(path));
    CHECK(rig.disk.hasFile(opened));
}
} // namespace

TEST_CASE("the open song is protected under every name and link in the list")
{
    auto& disk = test::DrivesInMemory::make();
    LinkedPage rig{disk};
    const auto songs = pathTo(rig.folders.songs);
    const auto bus = songs / "Bus.rib";
    disk.addSong(bus, 2);
    SUBCASE("a link first and the song second")
    {
        const auto link = songs / "A link.rib";
        disk.addLink(link, bus);
        rig.openFake(bus);
        checkEveryNameIsProtected(rig, bus, {link, bus}, "Bus");
    }
    SUBCASE("the song first and a link second")
    {
        const auto link = songs / "Z link.rib";
        disk.addLink(link, bus);
        rig.openFake(bus);
        checkEveryNameIsProtected(rig, bus, {bus, link}, "Bus");
    }
    SUBCASE("two links and the song")
    {
        const auto first = songs / "A link.rib";
        const auto second = songs / "Z link.rib";
        disk.addLink(first, bus);
        disk.addLink(second, first);
        rig.openFake(bus);
        checkEveryNameIsProtected(rig, bus, {first, bus, second}, "Bus");
    }
    SUBCASE("only a link")
    {
        const auto link = songs / "Links/Only.rib";
        disk.addLink(link, bus);
        rig.openFake(link);
        checkEveryNameIsProtected(rig, link, {link}, "Only");
    }
}
