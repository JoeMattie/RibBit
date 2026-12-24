#include "../ButtonLook.h"
#include "../synth/HiddenWindow.h"
#include "PageRig.h"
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

struct ListRig : PageRig {
    ListRig()
    {
        REQUIRE(folders.songs.createDirectory().wasOk());
        for (const auto* name : {"Old", "New"}) {
            addSong(name);
            REQUIRE(song(name).create().wasOk());
        }
        REQUIRE(song("Old").setLastModificationTime(juce::Time::getCurrentTime() - juce::RelativeTime::days(3)));
        openSongWindow();
        REQUIRE(list().getListBoxModel()->getNumRows() == 2);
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

TEST_CASE("the page has buttons to save and to open the SONG window")
{
    PageRig rig;
    rig.press(rig.area(), "Save");
    CHECK(rig.windows->isOpen());
    rig.windows->cancel();

    const auto& window = rig.openSongWindow();
    CHECK(window.getWidth() == 1248);
    CHECK(window.getHeight() == 620);
    for (const auto* text :
         {"New", "Save", "Save as", "Export project file", "Export WAV", "Open", "Open other", "Delete"})
        CHECK(PageRig::button(*rig.songWindow(), text).getHeight() >= look::size::touchTarget);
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
    SUBCASE("Save as")
    {
        rig.press(window, "Save as");
        CHECK(rig.windows->heading.contains("Save"));
    }
    SUBCASE("Export project file")
    {
        rig.press(window, "Export project file");
        CHECK(rig.windows->heading.contains("Export"));
    }
    SUBCASE("Open other")
    {
        rig.press(window, "Open other");
        CHECK(rig.windows->heading == "Open");
    }
}

TEST_CASE("title, author and comment are typed into the song, each in one undo "
          "step")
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
    SUBCASE("comment")
    {
        field = "Comment";
        text = &Song::comment;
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
    CHECK(rig.row(0).startsWith("New, saved "));
    CHECK(rig.row(1).startsWith("Old, saved "));
    CHECK_FALSE(rig.row(1).contains("open now"));
    rig.desk.open(rig.song("Old"));
    rig.settle();
    CHECK(rig.row(1).endsWith("open now"));
}

TEST_CASE("a tap in the list chooses a song, and only then can it be opened or "
          "deleted")
{
    ListRig rig;
    auto& window = *rig.songWindow();
    CHECK_FALSE(PageRig::button(window, "Open").isEnabled());
    CHECK_FALSE(PageRig::button(window, "Delete").isEnabled());
    rig.list().selectRow(1);
    CHECK(rig.app.editor.song().name == "New song"); // Nothing opens yet.

    SUBCASE("Open")
    {
        rig.press(window, "Open");
        CHECK(rig.app.editor.song().name == "Old");
    }
    SUBCASE("Return")
    {
        rig.list().getListBoxModel()->returnKeyPressed(1);
        rig.settle();
        CHECK(rig.app.editor.song().name == "Old");
    }
    SUBCASE("Delete")
    {
        rig.press(window, "Delete");
        CHECK(rig.asked().contains("Old"));
        REQUIRE(rig.song("Old").deleteFile());
        rig.answer("Delete");
        CHECK(rig.recycled == std::vector{rig.song("Old")});
        CHECK(rig.list().getListBoxModel()->getNumRows() == 1);
        CHECK_FALSE(PageRig::button(window, "Delete").isEnabled()); // Never the next one by accident.
    }
    SUBCASE("the choice stays when a newer song moves it down")
    {
        REQUIRE(rig.song("Newest").create().wasOk());
        REQUIRE(
            rig.song("Newest").setLastModificationTime(juce::Time::getCurrentTime() + juce::RelativeTime::hours(1)));
        rig.desk.lookForSongs();
        rig.settle();
        CHECK(rig.list().getSelectedRow() == 2);
    }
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
        rig.press(*rig.box(), "Don't save");
        REQUIRE(rig.box() != nullptr);
        CHECK(rig.box()->getTitle() == "The recovery copy could not be deleted.");
    }
}

namespace {
// Every question that offers to replace a file.
std::vector<Question> questionsAboutReplacing()
{
    return {questions::fileChangedOnDisk("Bus"), questions::nameIsTaken("Bus"), questions::replaceWithRecovered("Bus")};
}
} // namespace

TEST_CASE("Return and Escape never replace a file")
{
    for (const auto& question : questionsAboutReplacing())
        for (const auto key : {KeyPress::returnKey, KeyPress::escapeKey}) {
            CAPTURE(question.title);
            CAPTURE(key);
            QuestionBox box{question};
            box.setSize(layout::pageWidth, layout::pageHeight);
            std::optional<size_t> given;
            box.onAnswer = [&](int answer) { given = static_cast<size_t>(answer); };
            test::HiddenWindow window{box};
            REQUIRE(box.hasKeyboardFocus(true));

            window.getPeer()->handleKeyPress(KeyPress{key});
            test::deliverMessages();
            REQUIRE(given);
            CHECK(question.answers[*given].label != "Replace");
            CHECK((question.answers[*given].label == "Cancel") == (key == KeyPress::escapeKey));
        }
}

TEST_CASE("Replace is the only answer with a warning, and nobody has to see its colour")
{
    for (const auto& question : questionsAboutReplacing()) {
        CAPTURE(question.title);
        QuestionBox box{question};
        box.setSize(layout::pageWidth, layout::pageHeight);
        for (const auto& answer : question.answers) {
            CAPTURE(answer.label);
            const auto points = test::pointsUnlikeUsual(PageRig::button(box, answer.label));
            if (answer.label == "Replace")
                CHECK(points > 100);
            else
                CHECK(points == 0);
        }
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

        rig.type(KeyPress{'o', command, 0});
        CHECK(rig.windows->heading == "Open");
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

TEST_CASE("the keys that close the app get past the SONG window")
{
    PageRig rig;
    rig.openSongWindow();
    for (const auto& key : {KeyPress{'q', command, 0}, KeyPress{'w', command, 0},
                            KeyPress{KeyPress::F4Key, juce::ModifierKeys::altModifier, 0}}) {
        CAPTURE(key.getTextDescription());
        // When nothing in the window uses a key, the system does.
        CHECK_FALSE(rig.window.getPeer()->handleKeyPress(key));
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
