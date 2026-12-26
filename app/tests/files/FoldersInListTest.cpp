#include "QuickPage.h"
#include "files/FolderText.h"
#include "files/Paths.h"
#include "files/SongList.h"

using namespace iconsequence;

namespace {
// The page with the SONG window. "Bus" is in the Songs folder and, with other notes, in two folders besides.
struct TwoBuses : test::QuickPage {
    TwoBuses()
    {
        add("Songs/Bus", 0);
        add("Band/Bus", 1);
        add("Band/Old/Bus", 2);
        app.songFinder.otherFolders = [this] {
            return std::vector{pathTo(file("Band/Bus").getParentDirectory()),
                               pathTo(file("Band/Old/Bus").getParentDirectory())};
        };
        openSongWindow();
        REQUIRE(rows().getNumRows() == 3);
        songList().home = disk.folder;
    }

    void openSongWindow()
    {
        click(placeOf(button("Song")));
        REQUIRE(test::partOf<SongWindow>(page) != nullptr);
    }

    juce::File file(const juce::String& path) const { return disk.folder.getChildFile(path + ".rib"); }

    // The song's own title is its path, so that a test can tell which one was opened.
    void add(const juce::String& path, int daysAgo)
    {
        const auto song = file(path);
        putOnDisk(song, "A song");
        REQUIRE(song.setLastModificationTime(now - juce::RelativeTime::days(daysAgo)));
        keeper->files.insert_or_assign(pathTo(song), ReadSong{test::songCalled(path.toStdString()), {}, {}});
    }

    SongList& songList() { return *test::partOf<SongList>(page); }
    juce::ListBox& list() { return *test::partOf<juce::ListBox>(songList()); }
    juce::ListBoxModel& rows() { return *list().getListBoxModel(); }
    juce::Point<int> placeOfRow(int row)
    {
        return page.getLocalPoint(&list(), list().getRowPosition(row, true).getCentre());
    }
    juce::Button& windowButton(const juce::String& text)
    {
        return test::PageRig::button(*test::partOf<SongWindow>(page), text);
    }
    std::string openSong() const { return app.editor.song().name; }

    const juce::Time now = juce::Time::getCurrentTime();
};

const std::array paths{"Songs/Bus", "Band/Bus", "Band/Old/Bus"};

bool isShort(const juce::String& text)
{
    return text.length() <= 24;
}

juce::String asOnThisSystem(const juce::String& path)
{
    return path.replaceCharacter('/', juce::File::getSeparatorChar());
}

juce::String shortText(const juce::String& path, juce::StringArray others = {})
{
    for (auto& other : others)
        other = asOnThisSystem(other);
    return shortFolderText(asOnThisSystem(path), others, isShort)
        .replaceCharacter(juce::File::getSeparatorChar(), '/')
        .replace(juce::String::fromUTF8("…"), "...");
}
} // namespace

TEST_CASE("of songs with the same name, each way to open one opens the one that is chosen")
{
    std::function<void(TwoBuses&, juce::Point<int> row)> open;
    SUBCASE("Open")
    {
        open = [](TwoBuses& rig, juce::Point<int> row) {
            rig.click(row);
            rig.click(rig.placeOf(rig.windowButton("Open")));
        };
    }
    SUBCASE("a double click")
    {
        open = [](TwoBuses& rig, juce::Point<int> row) { rig.clickTimes(2, row); };
    }
    SUBCASE("Return")
    {
        open = [](TwoBuses& rig, juce::Point<int> row) {
            rig.click(row);
            rig.type(juce::KeyPress{juce::KeyPress::returnKey});
        };
    }
    for (int row = 0; row < 3; ++row) {
        CAPTURE(row);
        TwoBuses rig;
        open(rig, rig.placeOfRow(row));
        CHECK(rig.openSong() == paths[static_cast<size_t>(row)]);
        CHECK(rig.desk.file() == rig.file(paths[static_cast<size_t>(row)]));
    }
}

TEST_CASE("of songs with the same name, only the one that is chosen is deleted")
{
    std::function<void(TwoBuses&)> pressDelete;
    SUBCASE("Delete")
    {
        pressDelete = [](TwoBuses& rig) { rig.click(rig.placeOf(rig.windowButton("Delete"))); };
    }
    SUBCASE("the Delete key")
    {
        pressDelete = [](TwoBuses& rig) { rig.type(juce::KeyPress{juce::KeyPress::deleteKey}); };
    }
    for (int row = 0; row < 3; ++row) {
        CAPTURE(row);
        TwoBuses rig;
        const auto chosen = rig.file(paths[static_cast<size_t>(row)]);
        rig.realRecycleBin = [&rig](const juce::File& file) {
            rig.recycled.push_back(file);
            return file.deleteFile();
        };
        rig.click(rig.placeOfRow(row));
        pressDelete(rig);
        rig.answer("Delete");
        CHECK(rig.recycled == std::vector{chosen});
        CHECK(rig.rows().getNumRows() == 2);
        CHECK(rig.list().getSelectedRow() == -1); // Never the other one by accident.
        CHECK_FALSE(rig.windowButton("Delete").isEnabled());
    }
}

TEST_CASE("only the open one of songs with the same name is marked, and a save moves it to the top")
{
    TwoBuses rig;
    rig.clickTimes(2, rig.placeOfRow(2));
    juce::MouseEvent::setDoubleClickTimeout(0); // As if that time had gone by.
    rig.openSongWindow();
    CHECK_FALSE(rig.rows().getNameForRow(0).contains("open now"));
    CHECK_FALSE(rig.rows().getNameForRow(1).contains("open now"));
    CHECK(rig.rows().getNameForRow(2).contains("open now"));

    rig.click(rig.placeOfRow(1));
    rig.edit();
    rig.keeper->holdsSavesBack = true;
    rig.click(rig.placeOf(rig.windowButton("Save")));
    rig.add("Band/Old/Bus", -1); // What the save writes.
    rig.keeper->endSaveWell();
    rig.settle();
    CHECK(rig.rows().getNameForRow(0).contains("open now"));
    CHECK(rig.list().getSelectedRow() == 2); // Still the same song.
    rig.click(rig.placeOf(rig.windowButton("Open")));
    CHECK(rig.openSong() == "Band/Bus");
}

TEST_CASE("the question before Delete names the folder when the list shows songs of more than one")
{
    const juce::StringArray folders{"Songs", "Band", "Band/Old"};
    for (int row = 0; row < 3; ++row) {
        CAPTURE(row);
        TwoBuses rig;
        rig.click(rig.placeOfRow(row));
        rig.click(rig.placeOf(rig.windowButton("Delete")));
        CHECK(rig.asked().contains("Bus.rib"));
        CHECK(rig.askedText().startsWith("Folder: " + asOnThisSystem(folders[row]) + "\n"));
    }

    TwoBuses rig;
    rig.app.songFinder.otherFolders = {};
    rig.desk.lookForSongs();
    rig.settle();
    REQUIRE(rig.rows().getNumRows() == 1);
    rig.click(rig.placeOfRow(0));
    rig.click(rig.placeOf(rig.windowButton("Delete")));
    CHECK(rig.askedText() == "You can get it back from there.");
}

TEST_CASE("a double click opens only a song that was under the pointer in both clicks")
{
    TwoBuses rig;
    const auto rowAt = [&rig](int row) {
        return rig.page.getLocalArea(&rig.list(), rig.list().getRowPosition(row, true));
    };
    const auto first = rowAt(0);
    const auto last = rowAt(2);
    rig.click(first.getCentre()); // Long before, and on another song than most of what follows.

    juce::Point<int> firstClick;
    juce::Point<int> secondClick;
    std::string opened = rig.openSong();
    SUBCASE("in a row, near its edge")
    {
        firstClick = last.getCentre().withY(last.getBottom() - 6);
        secondClick = firstClick.translated(0, 4);
        opened = "Band/Old/Bus";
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
}

TEST_CASE("a double click opens nothing when another song comes under the pointer in between")
{
    TwoBuses rig;
    const auto before = rig.openSong();
    rig.click(rig.placeOfRow(1));
    rig.add("Songs/New", -1);
    rig.desk.lookForSongs();
    rig.settle();
    REQUIRE(rig.rows().getNumRows() == 4);
    CHECK(rig.list().getSelectedRow() == 2);
    rig.click(rig.placeOfRow(1), 150);
    REQUIRE(rig.openSong() == before);
    CHECK(rig.list().getSelectedRow() == 1); // The second click chooses, like any other.
}

TEST_CASE("songs that arrive do not move the list of somebody who has scrolled away from the chosen song")
{
    TwoBuses rig;
    for (int song = 0; song < 40; ++song)
        rig.add("Songs/Song " + juce::String(song), 10 + song);
    rig.desk.lookForSongs();
    rig.settle();
    rig.click(rig.placeOfRow(1));
    rig.list().setVerticalPosition(1.0);
    const auto before = rig.list().getVerticalPosition();
    REQUIRE(before > 0.5);
    rig.add("Songs/New", -1);
    rig.desk.lookForSongs();
    rig.settle();
    CHECK(rig.list().getSelectedRow() == 2);
    CHECK(rig.list().getVerticalPosition() > 0.5);
}

TEST_CASE("a list with 1,000 songs does not hold up the screen")
{
    TwoBuses rig;
    const auto millisecondsToShow = [&rig] {
        SongList list{rig.desk, rig.app.songFinder};
        list.onChoose = [] {};
        list.setSize(rig.songList().getWidth(), rig.songList().getHeight());
        const auto start = juce::Time::getMillisecondCounterHiRes();
        list.refresh();
        list.createComponentSnapshot(list.getLocalBounds());
        return juce::Time::getMillisecondCounterHiRes() - start;
    };
    millisecondsToShow(); // The first text takes longer, because the system has to find its font.
    const auto withThree = millisecondsToShow();
    for (int song = 0; song < 1000; ++song)
        rig.add("Band/Song " + juce::String(song), 3 + song % 100);
    rig.desk.lookForSongs();
    rig.settle();
    REQUIRE(rig.app.songFinder.songs().size() == 1003);
    const auto withMany = millisecondsToShow();
    MESSAGE("to fill and draw the list took ", withMany, " ms, and with 3 songs ", withThree, " ms");
    CHECK(withMany < 500);
}

TEST_CASE("a screen reader and the pointer tell the folder of a song that is not in the Songs folder")
{
    TwoBuses rig;
    CHECK(rig.rows().getNameForRow(0).startsWith("Bus, saved "));
    CHECK(rig.rows().getNameForRow(1).startsWith("Bus, in Band, saved "));
    CHECK(rig.rows().getNameForRow(2).startsWith("Bus, in " + asOnThisSystem("Band/Old") + ", saved "));
    CHECK(rig.rows().getTooltipForRow(0).isEmpty());
    CHECK(rig.rows().getTooltipForRow(2) == rig.file("Band/Old/Bus").getFullPathName());
}

TEST_CASE("a folder is shown from the person's own folder on, or else with its whole path")
{
    const auto root = juce::File::getSpecialLocation(juce::File::tempDirectory);
    const auto home = root.getChildFile("Somebody");
    CHECK(folderText(home.getChildFile("Music/Band"), home) == asOnThisSystem("Music/Band"));
    CHECK(folderText(home, home) == "Somebody");
    const auto other = root.getChildFile("Somebody else/Music");
    CHECK(folderText(other, home) == other.getFullPathName());
}

TEST_CASE("a long folder keeps its own name, and as much of the way to it as fits")
{
    CHECK(shortText("Music/Band") == "Music/Band");
    CHECK(shortText("Music/Projects of this year/Band/Songs") == ".../Band/Songs");
    CHECK(shortText("/Volumes/Backup of the studio/Band/Songs") == ".../Band/Songs");
    CHECK(shortText("Music/A folder with a name that is long") == ".../A folder with a name...");
    CHECK(shortText("A folder with a name that is long") == "A folder with a name th...");
}

TEST_CASE("a long folder keeps what tells it from the others")
{
    // Another folder, another drive, the same names in another order, a longer way, and names that are nearly alike.
    const std::vector<juce::StringArray> alike{
        {"Music/Projects of 2025/Demos/Songs", "Music/Projects of 2026/Demos/Songs"},
        {"/Volumes/Stick/Music/Demos/For later/Songs", "/Volumes/Blue/Music/Demos/For later/Songs"},
        {"Music/Some demos/Old ones/Songs", "Music/Old ones/Some demos/Songs"},
        {"Some demos/Old ones/Band/Songs", "Music/Some demos/Old ones/Band/Songs"},
        {"Music/Recordings for the theatre in spring", "Music/Recordings for the theatre in autumn"},
        {"Recordings for the theatre, part 1, first day/Songs", "Recordings for the theatre, part 2, first day/Songs"},
        {"Music/Demos/One/Two/Three/Songs", "Music/Demos/One/2/Three/Songs", "Music/Demos/1/Two/Three/Songs"}};
    for (const auto& folders : alike) {
        juce::StringArray shown;
        for (const auto& folder : folders) {
            shown.add(shortText(folder, folders));
            CAPTURE(folder);
            CAPTURE(shown.strings.getLast());
            CHECK(isShort(shown.strings.getLast().replace("...", ".")));
        }
        const auto all = shown.joinIntoString("  ");
        CAPTURE(all);
        shown.removeDuplicates(false);
        CHECK(shown.size() == folders.size());
    }
}
