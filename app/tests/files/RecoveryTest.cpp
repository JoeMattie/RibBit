#include "../HiddenWindow.h"
#include "../TimeGoesBy.h"
#include "PageRig.h"
#include "files/Paths.h"
#include "files/NewProject.h"

using namespace iconsequence;
using test::DeskRig;

namespace {
// The app starts, and an earlier run left these unsaved songs behind.
struct AfterCrash : DeskRig {
    explicit AfterCrash(const std::vector<std::string>& titles)
    {
        for (const auto& title : titles) {
            LeftCopy copy;
            copy.title = title;
            copy.secondsSince1970 = 1'782'000'000;
            copy.original = pathTo(song(title));
            keeper->leftCopies.push_back(copy);

            ReadSong read{test::songCalled(title), {}, {}};
            read.origin.file = copy.original;
            read.origin.recoveredIn = std::shared_ptr<SongFolder>{std::shared_ptr<void>{}, somewhere()};
            keeper->recoverable.insert_or_assign(title, read);
        }
        desk.start();
        settle();
    }

    // The desk only looks whether there is a folder, never into it.
    static SongFolder* somewhere()
    {
        static int place = 0;
        return reinterpret_cast<SongFolder*>(&place);
    }
};

// Two songs were left behind, and the page asks about the first one.
struct TwoSongsLeft : AfterCrash {
    TwoSongsLeft() : AfterCrash({"One", "Two"})
    {
        settle();
        REQUIRE(asked().contains("One"));
        // Without the pause after a click, so that only the half second of the answers is at work.
        juce::MouseEvent::setDoubleClickTimeout(0);
    }
    ~TwoSongsLeft() { juce::MouseEvent::setDoubleClickTimeout(timeBefore); }

    juce::Button& answerButton(const juce::String& label)
    {
        auto* box = test::partOf<QuestionBox>(page);
        REQUIRE(box != nullptr);
        return test::PageRig::button(*box, label);
    }

    std::string deleted() const
    {
        std::string all;
        for (const auto& event : keeper->events)
            if (event.starts_with("delete copy of "))
                all += event + ". ";
        return all;
    }

    // The question about the first song is gone, and the one about the second has just come.
    void deleteFirstSong()
    {
        test::letTimeGoBy(600);
        window.click(answerButton("Delete"), 1000);
        settle();
        REQUIRE(asked().contains("Two"));
    }

    const int timeBefore = juce::MouseEvent::getDoubleClickTimeout();
    PageView page{model};
    test::HiddenWindow window{page};
};
} // namespace

TEST_CASE("nothing is asked when nothing was left behind")
{
    AfterCrash rig{{}};
    CHECK(rig.desk.question() == nullptr);
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
}

TEST_CASE("Recover opens the song with the dot, and the first Save asks before "
          "it replaces the file")
{
    AfterCrash rig{{"Bus"}};
    CHECK(rig.asked().startsWith("Recover"));
    CHECK(rig.asked().contains("Bus"));
    rig.answer("Recover");
    CHECK_FALSE(rig.app.workspace.isWriting());
    CHECK(rig.app.editor.song().name == "Bus");
    CHECK(rig.desk.hasUnsavedChanges());
    CHECK(rig.desk.question() == nullptr);

    DeskRig::putOnDisk(rig.song("Bus"), "bus");
    rig.desk.save();
    rig.settle();
    REQUIRE(rig.desk.question() != nullptr);
    const auto& question = *rig.desk.question();
    CHECK(question.title == "Replace \u201cBus.rib\u201d with the recovered song?");
    CHECK(question.text.contains("newer work"));
    CHECK(question.text.contains("Save as keeps both"));
    CHECK(question.text.contains("Replace throws away what is in the file now"));
    REQUIRE(question.answers.size() == 3);
    CHECK(question.answers[0].label == "Save as");
    CHECK_FALSE(question.answers[0].losesSomething);
    CHECK(question.answers[1].label == "Replace");
    CHECK(question.answers[1].losesSomething);
    CHECK(question.escape == 2);
    CHECK(question.answers[static_cast<size_t>(question.escape)].label == "Cancel");
    CHECK(rig.keeper->allSaves.empty());
    SUBCASE("Replace")
    {
        rig.answer("Replace");
        CHECK(rig.desk.file() == rig.song("Bus"));
        CHECK_FALSE(rig.desk.hasUnsavedChanges());
        rig.edit();
        rig.desk.save(); // Only the first one asks.
        rig.settle();
        CHECK(rig.desk.question() == nullptr);
        CHECK_FALSE(rig.desk.hasUnsavedChanges());
    }
    SUBCASE("Save as")
    {
        rig.answer("Save as");
        rig.windows->choose(rig.song("Bus 2"));
        rig.settle();
        CHECK(rig.desk.file() == rig.song("Bus 2"));
        CHECK_FALSE(rig.keeper->files.contains(pathTo(rig.song("Bus"))));
    }
    SUBCASE("Cancel")
    {
        rig.answer("Cancel");
        CHECK(rig.desk.hasUnsavedChanges());
        CHECK(rig.keeper->allSaves.empty());
    }
}

TEST_CASE("an edit while a song is being recovered is asked about before that song goes")
{
    AfterCrash rig{{"Bus"}};
    rig.edit(133);
    rig.answer("Recover");
    rig.keeper->holdsDropsBack = true;
    rig.answer("Don't save");
    rig.edit(150);
    rig.keeper->letDropGo();
    rig.settle();
    CHECK(rig.asked().contains("Save changes"));
    CHECK(rig.app.editor.song().tempo == Tempo{150});
    rig.keeper->holdsDropsBack = false;
    rig.answer("Don't save");
    CHECK(rig.app.editor.song().name == "Bus");
}

TEST_CASE("Delete removes the copy, and Later keeps it for the next start")
{
    AfterCrash rig{{"Bus"}};
    SUBCASE("Delete")
    {
        rig.answer("Delete");
        CHECK(rig.keeper->events == std::vector<std::string>{"delete copy of Bus"});
    }
    SUBCASE("Delete, which works the second time")
    {
        rig.keeper->failingDeletes = 1;
        rig.answer("Delete");
        CHECK(rig.asked() == "The recovery copy could not be deleted.");
        rig.answer("Try again");
        CHECK(rig.keeper->events.back() == "delete copy of Bus");
    }
    SUBCASE("Delete, which fails")
    {
        rig.keeper->failingDeletes = 1;
        rig.answer("Delete");
        rig.answer("Later");
    }
    SUBCASE("Later")
    {
        rig.answer("Later");
        CHECK(rig.keeper->events.empty());
    }
    CHECK(rig.desk.question() == nullptr);
    CHECK(rig.app.editor.song() == makeNewProject());
    rig.desk.save(); // The desk is free again.
    rig.settle();
    CHECK(rig.windows->isOpen());
}

TEST_CASE("several songs are offered one after the other, until one is recovered")
{
    AfterCrash rig{{"One", "Two", "Three"}};
    CHECK(rig.asked().contains("One"));
    rig.answer("Later");
    CHECK(rig.asked().contains("Two"));
    rig.answer("Recover");
    CHECK(rig.app.editor.song().name == "Two");
    CHECK(rig.desk.question() == nullptr); // The rest comes at the next start. Two cannot be open at once.
}

TEST_CASE("a double click on Delete throws one recovered song away, and the next one stays")
{
    TwoSongsLeft rig;
    rig.deleteFirstSong();
    rig.window.click(rig.answerButton("Delete"), 1100);
    rig.settle();
    CHECK(rig.deleted() == "delete copy of One. ");
    CHECK(rig.asked().contains("Two"));

    test::letTimeGoBy(600);
    rig.window.click(rig.answerButton("Delete"), 2000);
    rig.settle();
    CHECK(rig.deleted() == "delete copy of One. delete copy of Two. ");
    CHECK(rig.desk.question() == nullptr);
}

TEST_CASE("a press on Delete that began too early throws no recovered song away, however long it is held")
{
    TwoSongsLeft rig;
    rig.deleteFirstSong();
    rig.window.press(rig.answerButton("Delete"), 1100);
    SUBCASE("alone") {}
    SUBCASE("with Return in between")
    {
        rig.answerButton("Delete").grabKeyboardFocus(); // The press has left it on Recover.
        rig.window.getPeer()->handleKeyPress(juce::KeyPress{juce::KeyPress::returnKey});
        rig.settle();
    }
    test::letTimeGoBy(600);
    rig.window.press(rig.answerButton("Delete"), 1700, {1, 0}); // A hand is never quite still.
    rig.window.release(rig.answerButton("Delete"), 1750, {1, 0});
    rig.settle();
    CHECK(rig.deleted() == "delete copy of One. ");
    CHECK(rig.asked().contains("Two"));
}

TEST_CASE("a key that goes on to the next question throws no recovered song away")
{
    TwoSongsLeft rig;
    rig.deleteFirstSong();
    const auto pressReturnOnDelete = [&] {
        rig.answerButton("Delete").grabKeyboardFocus();
        rig.settle();
        rig.window.getPeer()->handleKeyPress(juce::KeyPress{juce::KeyPress::returnKey});
        rig.settle();
    };
    pressReturnOnDelete();
    CHECK(rig.deleted() == "delete copy of One. ");
    CHECK(rig.asked().contains("Two"));

    test::letTimeGoBy(600);
    pressReturnOnDelete(); // Still held, so it repeats.
    CHECK(rig.deleted() == "delete copy of One. ");
    CHECK(rig.asked().contains("Two"));

    rig.window.getPeer()->handleKeyUpOrDown(false);
    test::letTimeGoBy(600); // The repeat that did not count has started the wait again.
    pressReturnOnDelete();
    CHECK(rig.deleted() == "delete copy of One. delete copy of Two. ");
}

TEST_CASE("Recover counts when the question has been there for half a second, and Later when a double click is over")
{
    TwoSongsLeft rig;
    juce::MouseEvent::setDoubleClickTimeout(1000);
    rig.window.click(rig.answerButton("Later"), 1000);
    rig.settle();
    REQUIRE(rig.asked().contains("Two"));
    rig.window.click(rig.answerButton("Later"), 1100);
    rig.settle();
    CHECK(rig.asked().contains("Two"));

    juce::MouseEvent::setDoubleClickTimeout(0); // As if that time had gone by.
    SUBCASE("Later")
    {
        rig.window.click(rig.answerButton("Later"), 1200);
        rig.settle();
        CHECK(rig.desk.question() == nullptr);
    }
    SUBCASE("Recover")
    {
        rig.window.click(rig.answerButton("Recover"), 1200);
        rig.settle();
        CHECK(rig.asked().contains("Two"));
        test::letTimeGoBy(600);
        rig.window.click(rig.answerButton("Recover"), 2000);
        rig.settle();
        CHECK(rig.app.editor.song().name == "Two");
    }
    CHECK(rig.deleted().empty());
}

TEST_CASE("a copy that cannot be read is kept, and the next one is offered")
{
    AfterCrash rig{{"One", "Two"}};
    rig.keeper->recoverable.insert_or_assign("One", Error{ErrorKind::damagedFile, "It is damaged."});
    rig.answer("Recover");
    CHECK(rig.asked().contains("could not be recovered"));
    CHECK(rig.askedText().startsWith("It is damaged."));
    rig.answer("OK");
    CHECK(rig.asked().contains("Two"));
    CHECK(rig.keeper->events.empty());
}

TEST_CASE("a song file that started the app opens after the questions about "
          "recovery")
{
    AfterCrash rig{{"Bus"}};
    rig.desk.open(rig.addSong("Tram"));
    rig.settle();
    CHECK(rig.asked().startsWith("Recover"));
    rig.answer("Later");
    CHECK(rig.app.editor.song().name == "Tram");
}

TEST_CASE("the question about a copy says when it was made, and what is known "
          "about the song's own file")
{
    LeftCopy copy;
    copy.title = "Bus";
    copy.secondsSince1970 = 1'782'000'000;
    SUBCASE("no file is known")
    {
        const auto text = questions::recoverSong(copy).text;
        CHECK(text.contains("The app does not know of a file with this song."));
        CHECK_FALSE(text.contains("never saved")); // This also comes when the app has lost track of the file.
    }
    SUBCASE("nobody knows where it was saved")
    {
        copy.originalUnknown = true;
        const auto text = questions::recoverSong(copy).text;
        CHECK(text.contains("It is not known where it was saved."));
        CHECK_FALSE(text.contains("does not know of a file"));
    }
    SUBCASE("nobody knows where it came from, but it has been saved since")
    {
        copy.originalUnknown = true;
        copy.original = pathOf("/Songs/Bus.rib");
        copy.originalSaved = std::filesystem::file_time_type::clock::now();
        CHECK(questions::recoverSong(copy).text.contains("Bus.rib"));
        CHECK_FALSE(questions::recoverSong(copy).text.contains("not known"));
    }
    SUBCASE("saved before")
    {
        copy.original = pathOf("/Songs/Bus.rib");
        copy.originalSaved = std::filesystem::file_time_type::clock::now() - std::chrono::hours{48};
        const auto twoDaysAgo = juce::Time::getCurrentTime() - juce::RelativeTime::days(2);
        const auto text = questions::recoverSong(copy).text;
        CHECK(text.contains("Bus.rib"));
        CHECK(text.contains(twoDaysAgo.toString(true, false)));
    }
    SUBCASE("the file is gone, or its time cannot be read")
    {
        copy.original = pathOf("/Songs/Bus.rib");
        CHECK(questions::recoverSong(copy).text.contains("It is not known when its file"));
        CHECK(questions::recoverSong(copy).text.contains("may be gone"));
    }
    CHECK(questions::recoverSong(copy).text.contains(juce::Time{1'782'000'000'000}.toString(true, true, false)));
}

TEST_CASE("a copy about which nothing can be read is offered without an empty title or a made-up time")
{
    LeftCopy copy;
    copy.originalUnknown = true;
    const auto question = questions::recoverSong(copy);
    CHECK(question.title == "Recover an unsaved song?");
    CHECK(question.text.contains("not known from when"));
    CHECK_FALSE(question.text.contains(juce::Time{0}.toString(true, false)));

    ReadReport repaired;
    repaired.repairs.add("Track 3, volume: 140 is too high. It is 100 now.");
    CHECK(questions::openedWithReport("", repaired).title.startsWith("The song is open"));
    CHECK(questions::couldNotRecover("", {ErrorKind::damagedFile, "Because."}).title ==
          "The song could not be recovered.");
}

TEST_CASE("the keeper gets its ticks, so that recovery copies are written")
{
    AfterCrash rig{{}};
    const auto end = juce::Time::getMillisecondCounter() + 3000;
    while (rig.keeper->ticks == 0 && juce::Time::getMillisecondCounter() < end) {
        juce::Thread::sleep(10);
        test::deliverMessages();
    }
    CHECK(rig.keeper->ticks > 0);
}
