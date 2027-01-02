#include "../HiddenWindow.h"
#include "../TimeGoesBy.h"
#include "PageRig.h"
#include "QuickPage.h"
#include "files/Paths.h"

using namespace iconsequence;
using juce::KeyPress;
using test::command;
using test::PageRig;

namespace {
const KeyPress spaceBar{KeyPress::spaceKey, 0, ' '};
const KeyPress escapeKey{KeyPress::escapeKey};

// What typing on the computer's keyboard does to a text field, one letter at a time.
void typeInto(juce::TextEditor& field, const juce::String& text)
{
    field.moveCaretToEnd();
    for (const auto letter : text) {
        field.insertTextAtCaret(juce::String::charToString(letter));
        test::deliverMessages();
    }
}

juce::ListBox& listOf(SongWindow& window)
{
    return *test::partOf<juce::ListBox>(window);
}

void putSongsInFolder(test::DeskRig& rig)
{
    REQUIRE(rig.folders.songs.createDirectory().wasOk());
    for (const auto* name : {"Old", "New"}) {
        rig.addSong(name);
        REQUIRE(rig.song(name).create().wasOk());
    }
    REQUIRE(rig.song("Old").setLastModificationTime(juce::Time::getCurrentTime() - juce::RelativeTime::days(3)));
}

struct ListRig : PageRig {
    ListRig()
    {
        putSongsInFolder(*this);
        openSongWindow();
        REQUIRE(list().getListBoxModel()->getNumRows() == 3); // The way up, New and Old.
    }

    juce::ListBox& list() { return listOf(*songWindow()); }
    juce::String row(int index) { return list().getListBoxModel()->getNameForRow(index); }
};
} // namespace

TEST_CASE("the page shows the title, and the dot while something is not saved")
{
    PageRig rig;
    CHECK(rig.shownTitle() == "New song");
    REQUIRE(rig.app.workspace.change(renameSong("Night bus")));
    rig.settle();
    CHECK(rig.shownTitle() == "Night bus, not saved");
    rig.app.workspace.undo();
    rig.settle();
    CHECK(rig.shownTitle() == "New song");
    REQUIRE(rig.app.workspace.change(renameSong("  ")));
    rig.settle();
    CHECK(rig.shownTitle() == "Untitled song, not saved");
}

TEST_CASE("Save belongs inside the SONG window")
{
    test::QuickPage rig;
    for (auto* child : test::partOf<FilesArea>(rig.page)->getChildren())
        if (auto* button = dynamic_cast<juce::Button*>(child))
            CHECK(button->getButtonText() != "Save");

    rig.click(rig.placeOf(rig.button("Song")));
    auto& window = *test::partOf<SongWindow>(rig.page);
    CHECK(window.getWidth() == 1248);
    CHECK(window.getHeight() == 668);
    for (const auto* text : {"New", "Save", "Save new", "Export project file", "Export WAV, MP3 or MIDI",
                             "Save picture", "Open", "Cancel", "Delete", "Close"})
        CHECK(PageRig::button(window, text).getHeight() >= look::size::touchTarget);
}

TEST_CASE("each button in the SONG window does what it says")
{
    PageRig rig;
    rig.addSong("Tram");
    rig.saveOpenSongAs("Bus");
    rig.edit();
    auto& window = rig.openSongWindow();
    SUBCASE("New")
    {
        rig.press(window, "New");
        CHECK(rig.asked().contains("Save changes"));
    }
    SUBCASE("Save")
    {
        rig.press(window, "Save");
        CHECK_FALSE(rig.desk.hasUnsavedChanges());
    }
    SUBCASE("Save new")
    {
        auto& title = test::find<juce::TextEditor>(window, "Title");
        title.selectAll();
        title.insertTextAtCaret("Last bus");
        rig.settle();
        rig.press(window, "Save new");
        CHECK(rig.desk.file() == rig.song("Last bus"));
    }
    SUBCASE("Export project file")
    {
        rig.press(window, "Export project file");
        CHECK(rig.windows->heading.contains("Export"));
    }
    SUBCASE("Cancel")
    {
        rig.songBrowser()->goTo(pathTo(rig.disk.folder));
        rig.settle();
        rig.press(window, "Cancel");
        CHECK(rig.songBrowser()->pathText() == rig.folders.songs.getFullPathName());
        CHECK(rig.desk.hasUnsavedChanges());
        CHECK(rig.desk.question() == nullptr);
    }
}

TEST_CASE("title and author are typed into the song, each in one undo step")
{
    PageRig rig;
    auto& window = rig.openSongWindow();
    std::string Song::* text = nullptr;
    juce::String field;
    SUBCASE("title")
    {
        field = "Title";
        text = &Song::name;
    }
    SUBCASE("author")
    {
        field = "Author";
        text = &Song::author;
    }
    auto& editor = test::find<juce::TextEditor>(window, field);
    const auto before = rig.app.editor.song().*text;
    CHECK(editor.getText() == toText(before));

    typeInto(editor, juce::CharPointer_UTF8{" caf\xC3\xA9 7"});
    CHECK(rig.app.editor.song().*text == before + " caf\xC3\xA9 7");
    CHECK(rig.desk.hasUnsavedChanges());

    rig.app.workspace.undo();
    rig.settle();
    CHECK(rig.app.editor.song().*text == before);
    CHECK(editor.getText() == toText(before)); // The field follows undo.
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
}

TEST_CASE("news about one letter never takes the next one away")
{
    PageRig rig;
    auto& editor = test::find<juce::TextEditor>(rig.openSongWindow(), "Author");
    editor.insertTextAtCaret("N");
    editor.onTextChange(); // As when its message arrives.
    editor.insertTextAtCaret("i");
    rig.app.songChanges.dispatchPendingMessages(); // The first letter is in the song.
    CHECK(editor.getText() == "Ni");
    rig.settle();
    CHECK(rig.app.editor.song().author == "Ni");
}

TEST_CASE("the fields take no more than a song can hold")
{
    PageRig rig;
    auto& window = rig.openSongWindow();
    auto& title = test::find<juce::TextEditor>(window, "Title");
    title.selectAll();
    title.insertTextAtCaret(juce::String::repeatedString("x", longestSongName + 50));
    rig.settle();
    CHECK(rig.app.editor.song().name.size() == static_cast<size_t>(longestSongName));
    CHECK(title.getText().length() == longestSongName);
}

TEST_CASE("the list shows what is in the folder, and which song is open")
{
    ListRig rig;
    CHECK(rig.row(1).startsWith("New, saved "));
    CHECK(rig.row(2).startsWith("Old, saved "));
    CHECK_FALSE(rig.row(2).contains("open now"));
    rig.desk.open(rig.song("Old"));
    rig.settle();
    rig.openSongWindow();
    CHECK(rig.row(2).endsWith("open now"));
}

TEST_CASE("a tap in the list chooses a song, and only then can it be opened or "
          "deleted")
{
    ListRig rig;
    auto& window = *rig.songWindow();
    CHECK_FALSE(PageRig::button(window, "Open").isEnabled());
    CHECK_FALSE(PageRig::button(window, "Delete").isEnabled());
    rig.list().selectRow(2);
    rig.settle();
    CHECK(rig.app.editor.song().name == "New song"); // Nothing opens yet.

    SUBCASE("Open")
    {
        rig.press(window, "Open");
        CHECK(rig.app.editor.song().name == "Old");
    }
    SUBCASE("Return")
    {
        rig.list().getListBoxModel()->returnKeyPressed(2);
        rig.settle();
        CHECK(rig.app.editor.song().name == "Old");
    }
    SUBCASE("Delete")
    {
        rig.press(window, "Delete");
        CHECK(rig.asked().contains("Old"));
        rig.realRecycleBin = [](const juce::File& file) { return file.deleteFile(); };
        rig.answer("Delete");
        CHECK_FALSE(rig.song("Old").exists());
        CHECK(rig.list().getListBoxModel()->getNumRows() == 2);
        CHECK_FALSE(PageRig::button(window, "Delete").isEnabled()); // Never the next one by accident.
    }
    SUBCASE("the choice stays when a newer song moves it down")
    {
        REQUIRE(rig.song("Newest").create().wasOk());
        rig.songBrowser()->refresh();
        rig.settle();
        CHECK(rig.list().getSelectedRow() == 3);
    }
}

namespace {
// The SONG window on the page, with "Old" in its second row. Clicks go the whole way through JUCE, so each of them
// lands on whatever lies at that place by then.
struct ClickedPage : test::DeskRig {
    ClickedPage()
    {
        putSongsInFolder(*this);
        juce::MouseEvent::setDoubleClickTimeout(1000);
        openSongWindow();
        chooseOld();
    }
    ~ClickedPage() { juce::MouseEvent::setDoubleClickTimeout(timeBefore); }

    SongWindow* songWindow() { return test::partOf<SongWindow>(page); }
    SongBrowser* songBrowser() override { return songWindow() != nullptr ? &songWindow()->songBrowser() : nullptr; }
    QuestionBox* box() { return test::partOf<QuestionBox>(page); }
    juce::ListBox& list() { return listOf(*songWindow()); }

    juce::Point<int> placeOf(const juce::Component& part) const
    {
        return page.getLocalPoint(&part, part.getLocalBounds().getCentre());
    }
    juce::Point<int> placeOf(const juce::String& button) { return placeOf(PageRig::button(*songWindow(), button)); }
    juce::Point<int> placeOfOld()
    {
        int row = 0;
        while (row < list().getListBoxModel()->getNumRows() &&
               !list().getListBoxModel()->getNameForRow(row).startsWith("Old,"))
            ++row;
        return page.getLocalPoint(&list(), list().getRowPosition(row, true).getCentre());
    }

    void clickWithoutWaiting(juce::Point<int> place, int millisecondsLater = 5000)
    {
        time += millisecondsLater;
        window.click(page, time, place - page.getLocalBounds().getCentre());
    }
    void click(juce::Point<int> place, int millisecondsLater = 5000)
    {
        clickWithoutWaiting(place, millisecondsLater);
        settle();
    }
    void clickAgain(juce::Point<int> place) { click(place, 150); } // The next one of a double click.
    void type(const KeyPress& key)                                 // Goes to the part that has the focus.
    {
        window.getPeer()->handleKeyPress(key);
        window.getPeer()->handleKeyUpOrDown(false);
        settle();
    }

    void openSongWindow()
    {
        click(placeOf(PageRig::button(*test::partOf<FilesArea>(page), "Song")));
        REQUIRE(songWindow() != nullptr);
    }
    void chooseOld()
    {
        click(placeOfOld());
        REQUIRE(list().getListBoxModel()->getNameForRow(list().getSelectedRow()).startsWith("Old,"));
    }
    void leaveWithEscape()
    {
        for (int step = 0; step < 2 && songWindow() != nullptr; ++step)
            type(escapeKey); // The first one can lead back to the open song.
        REQUIRE(songWindow() == nullptr);
    }

    const int timeBefore = juce::MouseEvent::getDoubleClickTimeout();
    juce::int64 time = 1'000'000;
    PageView page{model};
    test::HiddenWindow window{page};
};

// Every way to open "Old" while the SONG window is there. Subcases of the test go inside.
template <typename Test>
void inEachWayToOpen(Test test)
{
    SUBCASE("Open")
    {
        test([](ClickedPage& rig) { rig.click(rig.placeOf("Open")); });
    }
    SUBCASE("a double click in the list")
    {
        test([](ClickedPage& rig) {
            const auto row = rig.placeOfOld();
            rig.click(row);
            rig.clickAgain(row);
        });
    }
    SUBCASE("Return in the list")
    {
        test([](ClickedPage& rig) { rig.type(KeyPress{KeyPress::returnKey}); });
    }
    SUBCASE("its path, typed or pasted, and then Open")
    {
        test([](ClickedPage& rig) {
            rig.songBrowser()->goToTyped(rig.song("Old").getFullPathName());
            rig.settle();
            rig.click(rig.placeOf("Open"));
        });
    }
    SUBCASE("a file that is dropped on the page")
    {
        test([](ClickedPage& rig) {
            rig.page.filesDropped({rig.song("Old").getFullPathName()}, 5, 5);
            rig.settle();
        });
    }
}
} // namespace

TEST_CASE("the SONG window closes once the song is open")
{
    inEachWayToOpen([](const auto& open) {
        ClickedPage rig;
        SUBCASE("without unsaved changes")
        {
            open(rig);
        }
        SUBCASE("after Lose changes")
        {
            rig.edit();
            open(rig);
            REQUIRE(rig.asked().startsWith("You are about to lose changes"));
            CHECK(rig.songWindow() != nullptr);
            rig.answer("Lose changes");
        }
        SUBCASE("after Save and open, which asks for a name")
        {
            rig.edit();
            open(rig);
            rig.answer("Save and open");
            CHECK(rig.songWindow() != nullptr);
            rig.windows->choose(rig.song("Bus"));
            rig.settle();
        }
        CHECK(rig.app.editor.song().name == "Old");
        CHECK(rig.songWindow() == nullptr);
        CHECK(rig.box() == nullptr);
    });
}

TEST_CASE("the SONG window stays as it was when no song is opened")
{
    inEachWayToOpen([](const auto& open) {
        ClickedPage rig;
        const auto* window = rig.songWindow();
        SUBCASE("the file cannot be read, and the app says why")
        {
            rig.keeper->files.erase(pathTo(rig.song("Old")));
            open(rig);
            REQUIRE(rig.box() != nullptr);
            CHECK(rig.box()->getTitle().contains("Old.rib"));
            CHECK(rig.askedText().contains("The file is not there."));
            CHECK(rig.songWindow() == window);
            rig.answer("OK");
        }
        SUBCASE("Cancel in the question about unsaved changes")
        {
            rig.edit();
            open(rig);
            rig.answer("Cancel");
            CHECK(rig.app.editor.song().tempo == Tempo{97});
        }
        SUBCASE("Cancel when that song needs a name")
        {
            rig.edit();
            open(rig);
            rig.answer("Save and open");
            rig.windows->cancel();
            rig.settle();
            CHECK(rig.app.editor.song().tempo == Tempo{97});
        }
        CHECK(rig.app.editor.song().name == "New song");
        CHECK(rig.box() == nullptr);
        REQUIRE(rig.songWindow() == window);
        CHECK(rig.list().getSelectedRow() == 2);
    });
}

TEST_CASE("Cancel in the system's window for files leaves the SONG window as it was")
{
    ClickedPage rig;
    const auto* window = rig.songWindow();
    rig.desk.saveAs(); // With its keys.
    rig.settle();
    rig.windows->cancel();
    rig.settle();
    REQUIRE(rig.songWindow() == window);
    CHECK(rig.list().getSelectedRow() == 2);
}

TEST_CASE("what there is to say about an opened song is shown over the grid, after the SONG window has closed")
{
    inEachWayToOpen([](const auto& open) {
        ClickedPage rig;
        ReadReport report;
        SUBCASE("made with a later version")
        {
            report.newer = true;
        }
        SUBCASE("repaired")
        {
            report.repairs.add("Track 3, volume: 140 is too high. It is 100 now.");
        }
        rig.addSong("Old", report);
        open(rig);
        CHECK(rig.app.editor.song().name == "Old");
        CHECK(rig.songWindow() == nullptr);
        REQUIRE(rig.box() != nullptr);
        CHECK(rig.box()->getTitle() == rig.asked());
        rig.answer("OK");
        CHECK(rig.box() == nullptr);
        CHECK(rig.songWindow() == nullptr);
    });
}

TEST_CASE("everything else in the SONG window leaves it open")
{
    ClickedPage rig;
    SUBCASE("New")
    {
        rig.click(rig.placeOf("New"));
        CHECK(rig.keeper->events.back() == "opened");
    }
    SUBCASE("Overwrite, for the song that is selected")
    {
        rig.click(rig.placeOf("Overwrite"));
        rig.answer("Cancel");
        CHECK(rig.keeper->allSaves.empty());
    }
    SUBCASE("Export project file")
    {
        rig.click(rig.placeOf("Cancel")); // Beside a song that is selected, it is grey.
        rig.click(rig.placeOf("Export project file"));
        rig.windows->choose(rig.folders.exports.getChildFile("Bus.rib"));
        rig.settle();
        CHECK(rig.keeper->allSaves.size() == 1);
    }
    SUBCASE("Export WAV, MP3 or MIDI, with nothing to export yet")
    {
        rig.click(rig.placeOf("Cancel")); // Beside a song that is selected, it is grey.
        rig.click(rig.placeOf("Export WAV, MP3 or MIDI"));
        rig.answer("OK");
    }
    SUBCASE("Delete")
    {
        rig.click(rig.placeOf("Delete"));
        rig.answer("Delete");
        CHECK(rig.recycled.size() == 1);
    }
    CHECK(rig.songWindow() != nullptr);
}

TEST_CASE("the next click of a double click does not reach what was behind the SONG window")
{
    ClickedPage rig;
    juce::Point<int> place;
    SUBCASE("Close, which lies over the grid")
    {
        place = rig.placeOf(PageRig::button(rig.page, "Close"));
        rig.click(place);
    }
    SUBCASE("Open, which lies over the piano")
    {
        place = rig.placeOf("Open").translated(0, -16);
        rig.click(place);
    }
    SUBCASE("a third click in the list, which lies over the grid")
    {
        place = rig.placeOfOld();
        rig.click(place);
        rig.clickAgain(place);
    }
    SUBCASE("Lose changes")
    {
        rig.edit();
        rig.click(rig.placeOf("Open"));
        place = rig.placeOf(PageRig::button(*rig.box(), "Lose changes")).translated(0, -16);
        rig.answer("Lose changes");
    }
    SUBCASE("OK, after the app has said something about the song")
    {
        ReadReport report;
        report.newer = true;
        rig.addSong("Old", report);
        rig.click(rig.placeOf("Open"));
        place = rig.placeOf(PageRig::button(*rig.box(), "OK")).translated(0, -16);
        rig.answer("OK");
    }
    SUBCASE("OK, when the window had been closed before")
    {
        rig.leaveWithEscape();
        rig.desk.ask({.title = "Done.", .text = "Text", .lines = {}, .answers = {{"OK"}}}, {});
        rig.settle();
        place = rig.placeOf(PageRig::button(*rig.box(), "OK")).translated(0, -16);
        rig.click(place);
    }
    REQUIRE(rig.songWindow() == nullptr);
    REQUIRE(rig.box() == nullptr);

    const auto song = rig.app.editor.song();
    const auto selection = rig.app.workspace.selection();
    rig.clickAgain(place);
    CHECK(rig.app.editor.song() == song);
    CHECK(rig.app.workspace.selection() == selection);

    juce::MouseEvent::setDoubleClickTimeout(0); // As if that time had gone by.
    rig.click({900, 300});
    CHECK(rig.app.workspace.selection() != selection);
}

namespace {
// Enough songs that the answers of a question lie over rows of the list. "Old" stays chosen.
struct LongListPage : ClickedPage {
    LongListPage()
    {
        for (const auto* name : {"Three", "Four", "Five", "Six", "Seven", "Eight"}) {
            addSong(name);
            REQUIRE(song(name).create().wasOk());
        }
        songBrowser()->refresh();
        settle();
        REQUIRE(list().getListBoxModel()->getNumRows() == 9);
    }

    juce::Point<int> placeOfAnswer(const juce::String& label)
    {
        REQUIRE(box() != nullptr);
        return placeOf(PageRig::button(*box(), label));
    }
};
} // namespace

TEST_CASE("the next click of a double click on an answer does not reach the SONG window behind the question")
{
    LongListPage rig;
    juce::String label = "Cancel";
    SUBCASE("OK, when a song was not opened")
    {
        rig.keeper->files.erase(pathTo(rig.song("Old")));
        rig.click(rig.placeOf("Open"));
        label = "OK";
    }
    SUBCASE("Cancel, when the open song is not saved")
    {
        rig.edit();
        rig.click(rig.placeOf("Open"));
    }
    SUBCASE("Cancel, before a song is deleted")
    {
        rig.click(rig.placeOf("Delete"));
    }
    SUBCASE("Delete")
    {
        rig.click(rig.placeOf("Delete"));
        test::letTimeGoBy(600); // The question has to have been there for half a second.
        label = "Delete";
    }
    const auto place = rig.placeOfAnswer(label);
    const auto song = rig.app.editor.song();
    const auto chosen = rig.list().getSelectedRow();
    rig.click(place);
    REQUIRE(rig.box() == nullptr);

    rig.clickAgain(place);
    CHECK(rig.box() == nullptr);
    CHECK(rig.app.editor.song() == song);
    REQUIRE(rig.songWindow() != nullptr);
    CHECK(rig.list().getSelectedRow() == chosen);

    juce::MouseEvent::setDoubleClickTimeout(0); // As if that time had gone by.
    rig.click(place);
    CHECK(rig.list().getSelectedRow() != chosen);
}

TEST_CASE("a click counts at once after a key has closed the SONG window")
{
    ClickedPage rig;
    SUBCASE("Escape, after a click in the list") {}
    SUBCASE("Return, which opens a song")
    {
        rig.type(KeyPress{KeyPress::returnKey});
        CHECK(rig.app.editor.song().name == "Old");
    }
    rig.leaveWithEscape();

    const auto selection = rig.app.workspace.selection();
    rig.click({900, 300});
    CHECK(rig.app.workspace.selection() != selection);
}

TEST_CASE("a click counts at once after a key has answered a question")
{
    LongListPage rig;
    rig.click(rig.placeOf("Delete"));
    const auto place = rig.placeOfAnswer("Cancel");
    SUBCASE("Escape")
    {
        rig.type(escapeKey);
    }
    SUBCASE("Return")
    {
        rig.type(KeyPress{KeyPress::returnKey});
    }
    REQUIRE(rig.box() == nullptr);
    const auto chosen = rig.list().getSelectedRow();
    rig.click(place);
    CHECK(rig.list().getSelectedRow() != chosen);
}

TEST_CASE("a click counts at once after a key has closed the SONG window, also right after a click on an answer")
{
    LongListPage rig;
    rig.click(rig.placeOf("Delete"));
    rig.click(rig.placeOfAnswer("Cancel"));
    REQUIRE(rig.box() == nullptr);
    rig.leaveWithEscape();

    const auto selection = rig.app.workspace.selection();
    rig.click({900, 300});
    CHECK(rig.app.workspace.selection() != selection);
}

TEST_CASE("only a second Return waits, and only when the first one has brought the question")
{
    LongListPage rig;
    rig.edit();
    SUBCASE("Escape counts at once")
    {
        rig.type(KeyPress{KeyPress::returnKey});
        REQUIRE(rig.box() != nullptr);
        rig.type(escapeKey);
        CHECK(rig.box() == nullptr);
        CHECK(rig.desk.hasUnsavedChanges());
    }
    SUBCASE("Return counts at once after a click")
    {
        rig.click(rig.placeOf("Delete"));
        REQUIRE(rig.box() != nullptr);
        rig.type(KeyPress{KeyPress::returnKey});
        CHECK(rig.box() == nullptr);
    }
    SUBCASE("Return counts at once after another key")
    {
        rig.type(KeyPress{KeyPress::returnKey});
        rig.type(escapeKey);
        REQUIRE(rig.box() == nullptr);
        rig.list().grabKeyboardFocus();
        rig.type(KeyPress{KeyPress::deleteKey});
        REQUIRE(rig.asked().contains("Move"));
        rig.type(KeyPress{KeyPress::returnKey});
        CHECK(rig.box() == nullptr);
    }
    SUBCASE("a held Escape answers nothing")
    {
        rig.type(KeyPress{KeyPress::returnKey});
        rig.window.getPeer()->handleKeyPress(escapeKey);
        rig.settle();
        REQUIRE(rig.box() == nullptr);
        rig.desk.ask({.title = "Next?", .text = "Text", .lines = {}, .answers = {{"OK"}}}, {});
        rig.settle();
        rig.window.getPeer()->handleKeyPress(escapeKey);
        rig.settle();
        CHECK(rig.box() != nullptr);
        rig.window.getPeer()->handleKeyUpOrDown(false);
        rig.type(escapeKey);
        CHECK(rig.box() == nullptr);
    }
}

namespace {
// The warning at Open comes more than a second after a double click in the list, because a save was still running.
struct LateQuestion : LongListPage {
    LateQuestion()
    {
        saveOpenSongAs("Bus");
        edit(97);
        keeper->holdsSavesBack = true;
        desk.save();
        edit(98);
        click(place);
        clickAgain(place);
        test::letTimeGoBy(1100);
        REQUIRE(box() == nullptr);
        REQUIRE(saves() == 1);
        keeper->endSaveWell();
        settle();
        REQUIRE(isAsking());
        const auto& loseChanges = PageRig::button(*box(), "Lose changes");
        REQUIRE(page.getLocalArea(&loseChanges, loseChanges.getLocalBounds()).contains(place));
    }

    bool isAsking() { return asked().startsWith("You are about to lose changes") && box() != nullptr; }
    size_t saves() const { return keeper->allSaves.size(); }

    const juce::Point<int> place = test::placeInListUnder("Lose changes", page, desk);
};
} // namespace

TEST_CASE("a question that comes late is not answered by presses that were made for what stood there before")
{
    LateQuestion rig;
    const auto clickOnLoseChanges = [&] { rig.click(rig.place, 1200); };
    const auto pressReturn = [&] { rig.type(KeyPress{KeyPress::returnKey}); };
    std::function<void()> press = clickOnLoseChanges;
    int presses = 1;
    size_t savesAtTheEnd = 1;
    SUBCASE("a click") {}
    SUBCASE("a click, and then more of them")
    {
        presses = 5;
    }
    SUBCASE("Return, which means Save")
    {
        press = pressReturn;
        savesAtTheEnd = 2;
    }
    SUBCASE("Return, and then again and again")
    {
        press = pressReturn;
        presses = 5;
        savesAtTheEnd = 2;
    }
    for (int number = 1; number <= presses; ++number) {
        CAPTURE(number);
        press();
        CHECK(rig.saves() == 1);
        REQUIRE(rig.isAsking());
        test::letTimeGoBy(number < presses ? 300 : 1100); // The first is far below the double-click time of a second.
    }
    press();
    CHECK_FALSE(rig.isAsking());
    CHECK(rig.saves() == savesAtTheEnd);
}

TEST_CASE("an uneven run of presses answers nothing, also when the double-click time is short")
{
    LongListPage rig;
    rig.saveOpenSongAs("Bus");
    rig.edit(97);
    const auto place = test::placeInListUnder("Lose changes", rig.page, rig.desk);
    rig.click(place);
    size_t savesAtTheEnd = 0;
    std::function<void(int)> press = [&](int pause) { rig.click(place, pause); };
    SUBCASE("clicks")
    {
        press(100); // The second click opens the song.
    }
    SUBCASE("Return")
    {
        press = [&](int) { rig.type(KeyPress{KeyPress::returnKey}); };
        press(0);
        savesAtTheEnd = 1;
    }
    REQUIRE(rig.asked().startsWith("You are about to lose changes"));
    REQUIRE(rig.box() != nullptr);
    const auto& loseChanges = PageRig::button(*rig.box(), "Lose changes");
    REQUIRE(rig.page.getLocalArea(&loseChanges, loseChanges.getLocalBounds()).contains(place));

    // The page refuses the first ones. The last one comes just later than a double click, and more than half a second
    // after the question.
    const auto pressInVain = [&](int pause) {
        CAPTURE(pause);
        test::letTimeGoBy(pause);
        press(pause);
        CHECK(rig.keeper->allSaves.empty());
        REQUIRE(rig.box() != nullptr);
    };
    pressInVain(300);
    pressInVain(300);
    juce::MouseEvent::setDoubleClickTimeout(0); // As if that time had gone by.
    pressInVain(50);
    test::letTimeGoBy(700);
    press(700);
    CHECK(rig.asked().isEmpty());
    CHECK(rig.keeper->allSaves.size() == savesAtTheEnd);
}

TEST_CASE("a question that comes late takes Return after a short rest, and Cancel and Escape at once")
{
    LateQuestion rig;
    SUBCASE("Return")
    {
        test::letTimeGoBy(700);
        rig.type(KeyPress{KeyPress::returnKey});
        CHECK(rig.saves() == 2);
    }
    SUBCASE("Cancel")
    {
        rig.click(rig.placeOfAnswer("Cancel"));
        CHECK(rig.box() == nullptr);
        CHECK(rig.saves() == 1);
    }
    SUBCASE("Escape")
    {
        rig.type(escapeKey);
        CHECK(rig.box() == nullptr);
        CHECK(rig.saves() == 1);
    }
}

TEST_CASE("a double click on Save opens only the chosen song, also when saving takes a while")
{
    LongListPage rig;
    rig.saveOpenSongAs("Bus");
    rig.chooseOld();
    rig.edit();
    rig.click(rig.placeOf("Open"));
    const auto place = rig.placeOfAnswer("Save and open");
    test::letTimeGoBy(600); // The question has to have been there for half a second.
    rig.keeper->events.clear();
    rig.keeper->holdsSavesBack = true;
    rig.click(place);
    rig.clickAgain(place);
    rig.keeper->endSaveWell();
    rig.settle();
    CHECK(rig.app.editor.song().name == "Old");
    CHECK(std::ranges::count(rig.keeper->events, "opened") == 1);
}

TEST_CASE("a double click on an answer does not answer the next question too")
{
    ClickedPage rig;
    const auto isNextOneThere = [&] { return rig.box() != nullptr && rig.box()->getTitle() == "Next?"; };
    const auto ask = [&](std::vector<Question::Answer> answers) {
        rig.desk.ask({.title = "First?", .text = "Text", .lines = {}, .answers = {{"OK"}}}, {});
        rig.desk.ask({.title = "Next?", .text = "Text", .lines = {}, .answers = std::move(answers)}, {});
        rig.settle();
        const auto place = rig.placeOf(PageRig::button(*rig.box(), "OK"));
        rig.click(place);
        REQUIRE(isNextOneThere());
        rig.clickAgain(place);
        CHECK(isNextOneThere());
        return place;
    };
    SUBCASE("a key counts at once")
    {
        ask({{"OK"}});
        rig.window.getPeer()->handleKeyPress(KeyPress{KeyPress::returnKey});
        rig.settle();
        CHECK(rig.box() == nullptr);
    }
    SUBCASE("a click counts later")
    {
        const auto place = ask({{"OK"}});
        juce::MouseEvent::setDoubleClickTimeout(0); // As if that time had gone by.
        rig.click(place);
        CHECK(rig.box() == nullptr);
    }
    SUBCASE("a click on an answer that loses something counts when that time and the half second are over")
    {
        const auto place = ask({{"Keep"}, {"Delete", true}});
        // The click that did not count began a wait of its own. This is the one test of it on a real clock.
        test::waitInRealTime(1100);
        juce::MouseEvent::setDoubleClickTimeout(500);
        rig.click(place);
        CHECK(rig.box() == nullptr);
    }
}

TEST_CASE("a click on an answer does not answer the next question when its own one goes away first")
{
    ClickedPage rig;
    auto isDeleted = false;
    rig.desk.ask({.title = "First?", .text = "Text", .lines = {}, .answers = {{"OK"}}}, {});
    rig.desk.ask({.title = "Next?", .text = "Text", .lines = {}, .answers = {{"Delete", true}, {"Keep"}}, .escape = 1},
                 {[&isDeleted] { isDeleted = true; }});
    rig.settle();
    PageRig::button(*rig.box(), "OK").onClick(); // It counts a moment later.
    rig.desk.answer(0, rig.desk.questionNumber());
    rig.settle();
    CHECK_FALSE(isDeleted);
    REQUIRE(rig.box() != nullptr);
    CHECK(rig.box()->getTitle() == "Next?");
}

TEST_CASE("a double click on Save does not try again when saving has failed")
{
    ClickedPage rig;
    rig.saveOpenSongAs("Bus");
    rig.chooseOld();
    rig.edit();
    rig.click(rig.placeOf("Open"));
    const auto place = rig.placeOf(PageRig::button(*rig.box(), "Save and open"));
    test::letTimeGoBy(600); // The question has to have been there for half a second.
    rig.keeper->nextTroubles = {SaveTrouble::other};
    rig.click(place);
    REQUIRE(rig.asked().contains("was not saved"));
    const auto& again = PageRig::button(*rig.box(), "Try again");
    REQUIRE(rig.page.getLocalArea(&again, again.getLocalBounds()).contains(place));
    rig.clickAgain(place);
    CHECK(rig.keeper->allSaves.size() == 1);
    CHECK(rig.asked().contains("was not saved"));
}

TEST_CASE("a double click on Open opens the song once, also when it takes a while to read")
{
    ClickedPage rig;
    const auto place = rig.placeOf("Open");
    rig.keeper->events.clear();
    rig.clickWithoutWaiting(place);
    rig.clickWithoutWaiting(place, 150);
    rig.settle();
    CHECK(rig.app.editor.song().name == "Old");
    CHECK(std::ranges::count(rig.keeper->events, "opened") == 1);
}

TEST_CASE("a question lies over the whole page until it is answered")
{
    PageRig rig;
    rig.edit();
    rig.openSongWindow();
    rig.desk.newSong();
    rig.settle();
    REQUIRE(rig.box() != nullptr);
    CHECK(rig.box()->getTitle() == rig.asked());

    // Nothing behind it can be touched.
    auto& page = *rig.box()->getParentComponent();
    for (const auto point : {juce::Point{20, 20}, juce::Point{640, 700}, juce::Point{1200, 300}}) {
        auto* touched = page.getComponentAt(point);
        CHECK((touched == rig.box() || rig.box()->isParentOf(touched)));
    }

    SUBCASE("an answer")
    {
        auto& cancel = PageRig::button(*rig.box(), "Cancel");
        cancel.onClick();
        cancel.onClick(); // A double click answers once.
        rig.settle();
        CHECK(rig.box() == nullptr);
        CHECK(rig.app.editor.song().tempo != Tempo{120});
        CHECK(rig.songWindow() != nullptr); // What was behind it is still there.
    }
    SUBCASE("Escape changes nothing")
    {
        rig.type(escapeKey);
        CHECK(rig.box() == nullptr);
        CHECK(rig.desk.hasUnsavedChanges());
        CHECK(rig.songWindow() != nullptr); // One Escape closes one thing.
        rig.type(escapeKey);
        CHECK(rig.songWindow() == nullptr);
    }
    SUBCASE("the next question takes its place")
    {
        rig.keeper->failingDrops = 1;
        test::letTimeGoBy(600); // The question has to have been there for half a second.
        rig.press(*rig.box(), "Don't save");
        REQUIRE(rig.box() != nullptr);
        CHECK(rig.box()->getTitle() == "The recovery copy could not be deleted.");
    }
}

TEST_CASE("closing the app takes a message off the page, and a question says that the closing waits")
{
    PageRig rig;
    rig.saveOpenSongAs("Bus");
    auto closed = 0;
    const auto close = [&] {
        rig.desk.close([&] { ++closed; });
        rig.settle();
    };
    const auto isSaid = [&rig] {
        for (const auto* part : rig.box()->getChildren())
            if (const auto* words = dynamic_cast<const juce::Label*>(part); words != nullptr && words->isVisible())
                return words->getText() == questions::closingWaits() && !words->getBounds().isEmpty();
        return false;
    };
    SUBCASE("a message")
    {
        rig.desk.ask(questions::exported(rig.song("Bus"), {}), {});
        rig.settle();
        REQUIRE(rig.box() != nullptr);
        close();
        CHECK(rig.box() == nullptr);
        CHECK(closed == 1);
    }
    SUBCASE("a question")
    {
        rig.edit();
        rig.desk.newSong();
        rig.settle();
        auto* box = rig.box();
        REQUIRE(box != nullptr);
        CHECK_FALSE(isSaid());
        close();
        CHECK(rig.box() == box); // The same one, and its answers are where they were.
        CHECK(isSaid());
        rig.press(*box, "Cancel");
        close();
        REQUIRE(rig.box() != nullptr);
        CHECK_FALSE(isSaid());
        CHECK(closed == 0);
    }
}

TEST_CASE("a page that opens while something is asked shows the question")
{
    test::DeskRig rig;
    rig.edit();
    rig.desk.newSong();
    rig.settle();
    REQUIRE(rig.desk.question() != nullptr);
    PageView page{rig.model};
    rig.settle();
    CHECK(test::partOf<QuestionBox>(page) != nullptr);
}

TEST_CASE("the shortcuts work wherever the focus is, also in the SONG window")
{
    for (const auto isWindowOpen : {false, true}) {
        CAPTURE(isWindowOpen);
        PageRig rig;
        rig.area().windowKeys().isKeyDown = [](int) { return false; };
        rig.saveOpenSongAs("Bus");
        if (isWindowOpen)
            rig.openSongWindow();

        rig.edit();
        rig.type(KeyPress{'s', command, 0});
        CHECK_FALSE(rig.desk.hasUnsavedChanges());
        CHECK_FALSE(rig.windows->isOpen());

        rig.type(KeyPress{'s', command | juce::ModifierKeys::shiftModifier, 0});
        CHECK(rig.windows->heading == "Save the song as");
        rig.windows->cancel();

        rig.edit(133);
        rig.type(KeyPress{'n', command, 0});
        CHECK(rig.asked().contains("Save changes"));
    }
}

TEST_CASE("the letters alone are no shortcuts")
{
    PageRig rig;
    rig.edit();
    for (const auto letter : {'n', 'o', 's'})
        CHECK_FALSE(
            rig.area().windowKeys().keyPressed(KeyPress{letter, 0, static_cast<juce::juce_wchar>(letter)}, nullptr));
    CHECK(rig.desk.question() == nullptr);
    CHECK(rig.songWindow() == nullptr);
    CHECK_FALSE(rig.windows->isOpen());
}

TEST_CASE("keys do not reach the page behind the SONG window or a question")
{
    PageRig rig;
    const auto isStillPlayed = [&] {
        const auto before = rig.app.workspace.isPlaying();
        rig.type(spaceBar);
        const auto reacts = rig.app.workspace.isPlaying() != before;
        if (reacts)
            rig.app.workspace.togglePlay();
        return reacts;
    };
    CHECK(isStillPlayed());

    rig.openSongWindow();
    CHECK_FALSE(isStillPlayed());
    rig.edit();
    rig.desk.newSong();
    rig.settle();
    CHECK_FALSE(isStillPlayed());
    rig.type(KeyPress{'s', command, 0}); // Not even Save while something is asked.
    CHECK(rig.keeper->allSaves.empty());
    CHECK_FALSE(rig.windows->isOpen());

    rig.answer("Cancel");
    CHECK_FALSE(isStillPlayed());
    rig.type(escapeKey);
    REQUIRE(rig.songWindow() == nullptr);
    CHECK(isStillPlayed());
}

TEST_CASE("behind the SONG window, no shortcut changes the song")
{
    PageRig rig;
    rig.app.workspace.enterNote(Pitch{60});
    rig.app.workspace.select(SlotRect::single({0, 0}));
    rig.app.workspace.copy();
    rig.app.workspace.select(SlotRect::single({1, 4}));
    rig.settle();
    rig.openSongWindow();
    const auto before = rig.app.editor.song();
    const auto cut = KeyPress{'x', command, 0};
    const auto paste = KeyPress{'v', command, 0};
    const auto undo = KeyPress{'z', command, 0};
    const auto all = KeyPress{'a', command, 0};
    for (const auto& key : {paste, all, cut, undo}) {
        CAPTURE(key.getTextDescription());
        rig.type(key);
        CHECK(rig.app.editor.song() == before);
    }
    CHECK(rig.app.workspace.selection() == SlotRect::single({1, 4}));

    rig.type(escapeKey);
    REQUIRE(rig.songWindow() == nullptr);
    rig.type(paste);
    CHECK(rig.app.editor.song() != before); // The key does work when the grid can be seen.
}

TEST_CASE("the keys that close the app get past the SONG window, a message and a question")
{
#if JUCE_MAC
    constexpr int keyOfWindow = 'w'; // macOS does nothing with Cmd+W here.
#elif JUCE_WINDOWS
    constexpr int keyOfWindow = 'q';
#else
    constexpr int keyOfWindow = 0;
#endif
    const auto message = questions::nothingToExport({ErrorKind::refused, "No notes."});
    const auto choice = questions::saveChanges("Bus");
    for (const auto& inFront : {std::optional<Question>{}, std::optional{message}, std::optional{choice}}) {
        for (const auto& key : {KeyPress{'q', command, 0}, KeyPress{'w', command, 0},
                                KeyPress{KeyPress::F4Key, juce::ModifierKeys::altModifier, 0}}) {
            CAPTURE(key.getTextDescription());
            CAPTURE(inFront.value_or(Question{}).title);
            PageRig rig;
            int closed = 0;
            rig.window.onClose = [&] { rig.desk.close([&closed] { ++closed; }); };
            rig.openSongWindow();
            if (inFront) {
                rig.desk.ask(*inFront, {});
                rig.settle();
                REQUIRE(rig.box() != nullptr);
            }

            const auto isUsed = rig.window.getPeer()->handleKeyPress(key);
            CHECK(isUsed == key.isKeyCode(keyOfWindow));
            if (!isUsed)
                rig.window.closeButtonPressed(); // When nothing in the window uses a key, the system does.
            rig.settle();
            const auto isChoice = inFront && !inFront->isMessage();
            CHECK(closed == (isChoice ? 0 : 1));
            CHECK(rig.desk.isClosingHeldUp() == isChoice);
            CHECK((rig.box() != nullptr) == isChoice);
        }
    }
}

TEST_CASE("a song file that is dropped on the page is opened")
{
    PageRig rig;
    const auto tram = rig.addSong("Tram").getFullPathName();
    CHECK(rig.page().isInterestedInFileDrag({tram}));
    CHECK(rig.page().isInterestedInFileDrag({"/x/A.RIB"}));
    CHECK_FALSE(rig.page().isInterestedInFileDrag({"/x/A.wav"}));

    rig.page().fileDragEnter({tram}, 5, 5);
    rig.page().filesDropped({"/x/A.wav", tram}, 5, 5);
    rig.settle();
    CHECK(rig.app.editor.song().name == "Tram");
}

TEST_CASE("the page can go away while a question and the SONG window are open")
{
    test::DeskRig rig;
    auto page = std::make_unique<PageView>(rig.model);
    PageRig::button(*test::partOf<FilesArea>(*page), "Song").onClick();
    rig.edit();
    rig.desk.newSong();
    rig.settle();
    PageRig::button(*test::partOf<QuestionBox>(*page), "Cancel").onClick();
    page.reset();
    rig.settle();
    CHECK(rig.desk.question() != nullptr); // Its box was gone before the click arrived.
}
