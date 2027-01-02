#include "DeskRig.h"
#include "QuickPage.h"
#include "files/Paths.h"
#include "files/NewProject.h"

#include <chrono>

using namespace iconsequence;
using test::DeskRig;

namespace {
// The three ways to leave the open song. Each ends with something that can be checked.
enum class Way { newSong, open, close };

struct LeavingRig : DeskRig {
    explicit LeavingRig(Way wayToLeave) : way(wayToLeave) { addSong("Tram"); }

    void leave()
    {
        switch (way) {
        case Way::newSong:
            desk.newSong();
            break;
        case Way::open:
            desk.open(song("Tram"));
            break;
        case Way::close:
            desk.close([this] { hasClosed = true; });
            break;
        }
        settle();
    }

    bool hasLeft() const
    {
        switch (way) {
        case Way::newSong:
            return app.editor.song() == makeNewProject();
        case Way::open:
            return app.editor.song().name == "Tram";
        case Way::close:
            return hasClosed;
        }
        return false;
    }

    // Open has words of its own.
    bool isAskingToSave() const
    {
        return asked().startsWith(way == Way::open ? "You are about to lose changes in " : "Save changes to ");
    }
    void saveFirst() { answer(way == Way::open ? "Save and open" : "Save"); }
    void loseChanges() { answer(way == Way::open ? "Lose changes" : "Don't save"); }

    void holdKeyInRecording(std::chrono::milliseconds later = {})
    {
        auto& workspace = app.workspace;
        workspace.setWriting(true);
        workspace.setRecordOn(true);
        hear(0.01); // Now there is sound.
        workspace.togglePlay();
        hear(0.01);
        workspace.hearSteps();
        workspace.pressKey(Pitch{60}, Press::none, {.velocity = {}, .when = LiveEngine::Clock::now() + later});
        REQUIRE(workspace.isRecording());
    }

    const Way way;
    bool hasClosed = false;
};

// Subcases of the test go inside, because doctest does not combine those that stand side by side.
template <typename Test>
void inEachWay(Test test)
{
    SUBCASE("New")
    {
        test(Way::newSong);
    }
    SUBCASE("Open")
    {
        test(Way::open);
    }
    SUBCASE("closing the app")
    {
        test(Way::close);
    }
}

// On a slow computer, the key can count for the second step.
bool hasShortNote(const Song& song)
{
    const auto at = [&song](int step) { return slotAt(song, song.order.front(), {0, step}); };
    const int step = std::holds_alternative<Note>(at(0)) ? 0 : 1;
    return std::holds_alternative<Note>(at(step)) && std::holds_alternative<Stop>(at(step + 1));
}

// As it is in a file with this name.
Song named(Song song, const std::string& title)
{
    song.name = title;
    return song;
}
} // namespace

TEST_CASE("New starts an empty song")
{
    DeskRig rig;
    rig.saveOpenSongAs("Bus");
    REQUIRE(rig.app.workspace.change(renameSong("Bus")));
    rig.saveOpenSongAs("Bus");
    rig.app.workspace.selectInOrder(0, std::nullopt);
    rig.app.workspace.togglePlay();
    rig.desk.newSong();
    rig.settle();
    const auto& song = rig.app.editor.song();
    CHECK(song.order.size() == 1);
    CHECK(song.patterns.size() == 1);
    CHECK(rig.app.workspace.selectedSlot() == OrderSlot{0, 0}); // So NEW puts the next pattern to its right.
    CHECK(song.instruments == makeNewProject().instruments);
    CHECK(song.tempo == Tempo{120});
    CHECK(song.shuffle == Shuffle{0});
    CHECK(rig.desk.file() == juce::File{});
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
    CHECK_FALSE(rig.app.workspace.isPlaying());
    CHECK_FALSE(rig.app.editor.canUndo());
}

TEST_CASE("a tempo that is half typed goes with its song, whichever way the next one comes")
{
    using Step = void (*)(test::QuickPage&);
    struct Coming {
        const char* how;
        Step begin, end; // The field is open in between.
    };
    const Step nothing = [](test::QuickPage&) {};
    const Step askToRecover = [](test::QuickPage& rig) {
        LeftCopy copy;
        copy.title = "Tram";
        copy.original = pathTo(rig.song("Tram"));
        rig.keeper->leftCopies.push_back(copy);
        ReadSong read{test::songCalled("Tram"), {}, {}};
        read.origin.file = copy.original;
        rig.keeper->recoverable.insert_or_assign(copy.title, read);
        rig.desk.start();
        rig.settle();
        REQUIRE(rig.asked().startsWith("Recover"));
    };
    for (const auto& [how, begin, end] :
         {Coming{"New", nothing, [](test::QuickPage& rig) { rig.desk.newSong(); }},
          Coming{"Open", nothing, [](test::QuickPage& rig) { rig.desk.open(rig.addSong("Tram")); }},
          Coming{"Recover", askToRecover, [](test::QuickPage& rig) { rig.answer("Recover"); }},
          Coming{"the other of two songs", nothing, [](test::QuickPage& rig) { rig.desk.show(WhichSong::b); }}}) {
        CAPTURE(how);
        test::QuickPage rig;
        rig.edit(101);
        rig.saveOpenSongAs("Bus");
        begin(rig);
        test::click(rig.page, "Tempo");
        auto& number = test::find<juce::Label>(rig.page, "Tempo number");
        number.showEditor();
        REQUIRE(number.isBeingEdited());
        number.getCurrentTextEditor()->setText("77");

        end(rig);
        rig.settle();
        REQUIRE(rig.asked().isEmpty());
        CHECK_FALSE(number.isBeingEdited());
        number.hideEditor(false); // As a click elsewhere does with a field that is still open.
        rig.settle();
        CHECK(rig.app.editor.song().tempo == Tempo{120});
        CHECK(number.getText() == "120");
        CHECK_FALSE(rig.app.editor.canUndo());
    }
}

TEST_CASE("Open stops the song that plays and puts the other one in its place")
{
    DeskRig rig;
    const auto song = rig.addSong("Tram");
    rig.app.workspace.togglePlay();
    rig.desk.open(song);
    rig.settle();
    CHECK(rig.app.editor.song().name == "Tram");
    CHECK(rig.desk.file() == song);
    CHECK(rig.desk.title() == "Tram");
    CHECK_FALSE(rig.app.workspace.selectedSlot()); // The whole first column is.
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
    CHECK_FALSE(rig.app.workspace.isPlaying());
    CHECK(rig.desk.question() == nullptr);
}

TEST_CASE("without unsaved changes nothing is asked")
{
    inEachWay([](Way way) {
        LeavingRig rig{way};
        rig.leave();
        CHECK(rig.desk.question() == nullptr);
        CHECK(rig.hasLeft());
    });
}

TEST_CASE("with unsaved changes, New, Open and closing the app ask first")
{
    inEachWay([](Way way) {
        LeavingRig rig{way};
        rig.saveOpenSongAs("Bus");
        rig.edit(97);
        const auto before = rig.app.editor.song();
        rig.leave();
        CHECK_FALSE(rig.hasLeft());
        const auto name = questions::quoted("Bus");
        if (way == Way::open) {
            CHECK(rig.asked() == "You are about to lose changes in " + name + ".");
            CHECK(rig.askedText() == "Save them before opening " + questions::quoted("Tram") + "?");
        } else {
            CHECK(rig.asked() == "Save changes to " + name + "?");
        }

        SUBCASE("Save")
        {
            rig.saveFirst();
            CHECK(rig.hasLeft());
            CHECK(rig.keeper->files.at(pathTo(rig.song("Bus"))).song == named(before, "Bus"));
            CHECK(std::ranges::count(rig.keeper->events, "drop") == 0);
        }
        SUBCASE("Save, which fails")
        {
            rig.keeper->nextTroubles = {SaveTrouble::other};
            rig.saveFirst();
            CHECK_FALSE(rig.hasLeft());
            rig.answer("Cancel");
            CHECK_FALSE(rig.hasLeft());
            CHECK(rig.app.editor.song() == before);
            CHECK(rig.desk.hasUnsavedChanges());
            rig.leave(); // It can be tried again.
            CHECK(rig.isAskingToSave());
        }
        SUBCASE("Save, which works the second time")
        {
            rig.keeper->nextTroubles = {SaveTrouble::other};
            rig.saveFirst();
            rig.answer("Try again");
            CHECK(rig.hasLeft());
        }
        SUBCASE("no save")
        {
            rig.loseChanges();
            CHECK(rig.hasLeft());
            CHECK(rig.keeper->allSaves.empty());
            CHECK(std::ranges::count(rig.keeper->events, "drop") == 1);
        }
        SUBCASE("Cancel")
        {
            rig.answer("Cancel");
            CHECK_FALSE(rig.hasLeft());
            CHECK(rig.app.editor.song() == before);
            CHECK(rig.desk.hasUnsavedChanges());
            CHECK(rig.desk.question() == nullptr);
            CHECK(rig.keeper->events.empty());
            CHECK(rig.app.workspace.isWriting());
        }
    });
}

TEST_CASE("leaving a song ends its recording first, so that the last note and its stop are saved too")
{
    inEachWay([](Way way) {
        LeavingRig rig{way};
        rig.saveOpenSongAs("Bus");
        rig.holdKeyInRecording();
        rig.leave();
        CHECK(rig.isAskingToSave());
        CHECK_FALSE(rig.app.workspace.isRecording());

        SUBCASE("Save")
        {
            rig.saveFirst();
            CHECK(rig.hasLeft());
            CHECK(hasShortNote(rig.keeper->files.at(pathTo(rig.song("Bus"))).song));
        }
        SUBCASE("Cancel")
        {
            rig.answer("Cancel");
            CHECK_FALSE(rig.hasLeft());
            CHECK(hasShortNote(rig.app.editor.song()));
            CHECK(rig.app.workspace.isPlaying() == (way != Way::close));
        }
    });
}

TEST_CASE("leaving song B ends its recording first too")
{
    inEachWay([](Way way) {
        LeavingRig rig{way};
        rig.desk.show(WhichSong::b);
        rig.settle();
        rig.saveOpenSongAs("Bus");
        rig.edit(133); // So it asks at once, and has to end the recording before that.
        rig.holdKeyInRecording();
        rig.leave();
        CHECK(rig.isAskingToSave());
        CHECK(rig.asked().contains(questions::quoted("Bus (Y)")));
        CHECK_FALSE(rig.app.workspace.isRecording());
        rig.saveFirst();
        CHECK(rig.hasLeft());
        CHECK(hasShortNote(rig.keeper->files.at(pathTo(rig.song("Bus"))).song));
    });
}

TEST_CASE("opening a file in the other song turns shared Write off but keeps playback and Follow")
{
    LeavingRig rig{Way::open};
    rig.desk.show(WhichSong::b);
    rig.settle();
    rig.holdKeyInRecording();
    rig.desk.open(rig.song("Tram"), WhichSong::a);
    rig.settle();
    CHECK(rig.desk.question() == nullptr);
    CHECK_FALSE(rig.app.workspace.isWriting());
    CHECK_FALSE(rig.app.workspace.isRecording());
    CHECK(rig.app.workspace.isPlaying());
    CHECK(rig.app.workspace.isRecordOn());
    CHECK(rig.desk.songInView() == WhichSong::b);
    rig.desk.show(WhichSong::a);
    rig.settle();
    CHECK(rig.hasLeft());
}

TEST_CASE("a song that was never saved asks for a name before the next one opens")
{
    inEachWay([](Way way) {
        LeavingRig rig{way};
        rig.edit();
        rig.leave();
        rig.saveFirst();
        REQUIRE(rig.windows->isOpen());
        CHECK_FALSE(rig.hasLeft());
        SUBCASE("a name")
        {
            rig.windows->choose(rig.song("Bus"));
            rig.settle();
            CHECK(rig.hasLeft());
            CHECK(rig.keeper->files.contains(pathTo(rig.song("Bus"))));
        }
        SUBCASE("cancel")
        {
            rig.windows->cancel();
            rig.settle();
            CHECK_FALSE(rig.hasLeft());
            CHECK(rig.desk.hasUnsavedChanges());
        }
    });
}

TEST_CASE("an unchanged song whose Save as is taken while leaving asks about the name")
{
    inEachWay([](Way way) {
        LeavingRig rig{way};
        rig.edit(97);
        rig.saveOpenSongAs("Bus");
        const auto before = rig.app.editor.song();
        const auto wanted = rig.song("B");
        DeskRig::putOnDisk(wanted, "An older song");
        rig.keeper->nextTroubles = {SaveTrouble::nameIsTaken};
        rig.desk.saveAs();
        rig.settle();
        rig.windows->choose(wanted, false);
        rig.leave();
        CHECK_FALSE(rig.hasLeft());
        CHECK(rig.asked().contains("There already is a file called"));

        SUBCASE("Replace")
        {
            rig.answer("Replace");
            CHECK(rig.hasLeft());
            REQUIRE(rig.keeper->files.contains(pathTo(wanted)));
            CHECK(rig.keeper->files.at(pathTo(wanted)).song == named(before, "B"));
        }
        SUBCASE("Other name")
        {
            rig.answer("Other name");
            REQUIRE(rig.windows->isOpen());
            CHECK_FALSE(rig.hasLeft());
            const auto other = rig.song("C");
            rig.windows->choose(other, false);
            rig.settle();
            CHECK(rig.hasLeft());
            REQUIRE(rig.keeper->files.contains(pathTo(other)));
            CHECK(rig.keeper->files.at(pathTo(other)).song == named(before, "C"));
        }
        SUBCASE("Cancel")
        {
            rig.answer("Cancel");
            CHECK(rig.hasLeft());
            CHECK_FALSE(rig.keeper->files.contains(pathTo(wanted)));
            CHECK_FALSE(rig.keeper->files.contains(pathTo(rig.song("C"))));
            CHECK(rig.keeper->allSaves.size() == 1);
        }
    });
}

TEST_CASE("an unchanged song whose Save as fails on a full drive while leaving asks first")
{
    inEachWay([](Way way) {
        LeavingRig rig{way};
        rig.edit(97);
        rig.saveOpenSongAs("Bus");
        const auto before = rig.app.editor.song();
        const auto wanted = rig.song("B");
        rig.keeper->nextTroubles = {SaveTrouble::other};
        rig.desk.saveAs();
        rig.settle();
        rig.windows->choose(wanted, false);
        rig.leave();
        CHECK_FALSE(rig.hasLeft());
        CHECK(rig.asked().contains("was not saved"));

        SUBCASE("Try again")
        {
            rig.answer("Try again");
            CHECK(rig.hasLeft());
            REQUIRE(rig.keeper->files.contains(pathTo(wanted)));
            CHECK(rig.keeper->files.at(pathTo(wanted)).song == named(before, "B"));
        }
        SUBCASE("Other place")
        {
            rig.answer("Other place");
            REQUIRE(rig.windows->isOpen());
            CHECK_FALSE(rig.hasLeft());
            const auto other = rig.song("C");
            rig.windows->choose(other, false);
            rig.settle();
            CHECK(rig.hasLeft());
            REQUIRE(rig.keeper->files.contains(pathTo(other)));
            CHECK(rig.keeper->files.at(pathTo(other)).song == named(before, "C"));
        }
        SUBCASE("Cancel")
        {
            rig.answer("Cancel");
            CHECK(rig.hasLeft());
            CHECK_FALSE(rig.keeper->files.contains(pathTo(wanted)));
            CHECK_FALSE(rig.keeper->files.contains(pathTo(rig.song("C"))));
            CHECK(rig.keeper->allSaves.size() == 1);
        }
    });
}

TEST_CASE("leaving goes on after each way out of a failed Save as, and nothing waits for that later")
{
    inEachWay([](Way way) {
        LeavingRig rig{way};
        ReadReport report;
        report.newer = true;
        report.losesParts = true; // So Save as has one question more.
        rig.desk.open(rig.addSong("Bus", report));
        rig.settle();
        rig.answer("OK");
        rig.desk.saveAs();
        rig.answer("Save as");
        rig.keeper->nextTroubles = {SaveTrouble::nameIsTaken};
        rig.windows->choose(rig.song("B"), false);
        rig.leave();
        CHECK(rig.asked().contains("There already is a file called"));

        SUBCASE("cancel at once")
        {
            rig.answer("Cancel");
        }
        SUBCASE("cancel in the question about lost parts")
        {
            rig.answer("Other name");
            CHECK(rig.asked() == "Part of this song cannot be saved.");
            CHECK_FALSE(rig.hasLeft());
            rig.answer("Cancel");
        }
        SUBCASE("cancel in the system's window")
        {
            rig.answer("Other name");
            rig.answer("Save as");
            REQUIRE(rig.windows->isOpen());
            CHECK_FALSE(rig.hasLeft());
            rig.windows->cancel();
            rig.settle();
        }
        SUBCASE("cancel after the next name is taken too")
        {
            rig.keeper->nextTroubles = {SaveTrouble::nameIsTaken};
            rig.answer("Other name");
            rig.answer("Save as");
            rig.windows->choose(rig.song("C"), false);
            rig.settle();
            CHECK(rig.asked().contains("C.rib"));
            CHECK_FALSE(rig.hasLeft());
            rig.answer("Cancel");
        }
        CHECK(rig.hasLeft());
        CHECK(rig.desk.question() == nullptr);
        if (way == Way::close)
            return;
        rig.desk.open(rig.song("Bus"));
        rig.settle();
        CHECK(rig.app.editor.song().name == "Bus");
    });
}

TEST_CASE("Save of a changed song that fails while leaving asks only about saving the changes")
{
    inEachWay([](Way way) {
        LeavingRig rig{way};
        rig.saveOpenSongAs("Bus");
        rig.edit(133);
        rig.keeper->holdsSavesBack = true;
        rig.desk.save();
        rig.leave();
        CHECK_FALSE(rig.hasLeft());
        CHECK(rig.desk.question() == nullptr);
        rig.keeper->endSaveBadly(SaveTrouble::other);
        rig.settle();
        CHECK(rig.isAskingToSave());
        CHECK(rig.desk.questionNumber() == 1);
        rig.answer("Cancel");
        CHECK_FALSE(rig.hasLeft());
        CHECK(rig.desk.question() == nullptr);
        CHECK(rig.app.editor.song().tempo == Tempo{133});
    });
}

TEST_CASE("an edit while a failed Save as is answered before New keeps the new file")
{
    LeavingRig rig{Way::newSong};
    rig.edit(97);
    rig.saveOpenSongAs("Bus");
    const auto wanted = rig.song("B");
    DeskRig::putOnDisk(wanted, "An older song");
    rig.keeper->nextTroubles = {SaveTrouble::nameIsTaken};
    rig.desk.saveAs();
    rig.settle();
    rig.windows->choose(wanted, false);
    rig.leave();
    REQUIRE(rig.asked().contains("There already is a file called"));
    rig.keeper->holdsSavesBack = true;
    rig.answer("Replace");
    CHECK_FALSE(rig.hasLeft());
    rig.edit(150);
    rig.keeper->endSaveWell();
    rig.settle();
    CHECK(rig.isAskingToSave());
    rig.answer("Cancel");
    CHECK_FALSE(rig.hasLeft());
    CHECK(rig.desk.file() == wanted);
    CHECK(rig.app.editor.song().tempo == Tempo{150});
    CHECK(rig.desk.hasUnsavedChanges());
}

TEST_CASE("New, Open and closing the app wait for a save that runs")
{
    inEachWay([](Way way) {
        LeavingRig rig{way};
        rig.saveOpenSongAs("Bus");
        rig.edit();
        rig.keeper->holdsSavesBack = true;
        rig.desk.save();
        rig.leave();
        CHECK_FALSE(rig.hasLeft());
        CHECK(rig.desk.question() == nullptr);

        SUBCASE("it works, so there is nothing to ask")
        {
            rig.keeper->endSaveWell();
            rig.settle();
            CHECK(rig.hasLeft());
        }
        SUBCASE("it fails, so there is")
        {
            rig.keeper->endSaveBadly(SaveTrouble::other);
            rig.settle();
            CHECK(rig.isAskingToSave());
            rig.answer("Cancel");
            CHECK(rig.desk.question() == nullptr);
        }
    });
}

TEST_CASE("a recovery copy that cannot be deleted keeps the song open until "
          "the person decides")
{
    inEachWay([](Way way) {
        LeavingRig rig{way};
        rig.edit();
        rig.leave();
        rig.keeper->failingDrops = 1;
        rig.loseChanges();
        CHECK(rig.asked() == "The recovery copy could not be deleted.");
        CHECK_FALSE(rig.hasLeft());
        SUBCASE("Try again")
        {
            rig.answer("Try again");
            CHECK(rig.hasLeft());
        }
        SUBCASE("Cancel")
        {
            rig.answer("Cancel");
            CHECK_FALSE(rig.hasLeft());
            CHECK(rig.desk.hasUnsavedChanges());
        }
        SUBCASE("Close anyway")
        {
            rig.answer("Close anyway");
            CHECK(rig.hasLeft());
        }
    });
}

TEST_CASE("an edit while the recovery copies are being deleted is asked about before the song goes")
{
    inEachWay([](Way way) {
        LeavingRig rig{way};
        rig.edit(133);
        rig.leave();
        rig.keeper->holdsDropsBack = true;
        rig.loseChanges();
        rig.edit(150); // Nobody has agreed to lose this.
        rig.keeper->letDropGo();
        rig.settle();
        CHECK_FALSE(rig.hasLeft());
        CHECK(rig.isAskingToSave());
        CHECK(rig.app.editor.song().tempo == Tempo{150});
        CHECK(rig.keeper->writesCopies); // Also for as long as the question is open.

        SUBCASE("no save")
        {
            rig.keeper->holdsDropsBack = false;
            rig.loseChanges();
            CHECK(rig.hasLeft());
        }
        SUBCASE("Cancel")
        {
            rig.answer("Cancel");
            CHECK_FALSE(rig.hasLeft());
            CHECK(rig.desk.hasUnsavedChanges());
            CHECK(rig.desk.question() == nullptr);
        }
    });
}

TEST_CASE("an edit after the answer is never lost")
{
    DeskRig rig;
    rig.addSong("Tram");
    rig.edit(133);
    rig.desk.open(rig.song("Tram"));
    rig.settle();
    REQUIRE(rig.desk.question() != nullptr);

    SUBCASE("while the other song is read")
    {
        rig.desk.answer(1, rig.desk.questionNumber()); // Lose changes. The keeper has not read the file yet.
        rig.edit(150);
        rig.settle();
    }
    SUBCASE("while the save runs")
    {
        rig.keeper->holdsSavesBack = true;
        rig.answer("Save and open");
        rig.windows->choose(rig.song("Bus"));
        rig.settle();
        rig.edit(150);
        rig.keeper->endSaveWell();
        rig.settle();
    }
    CHECK(rig.app.editor.song().tempo == Tempo{150});
    CHECK(rig.asked().startsWith("You are about to lose changes"));
}

TEST_CASE("a note that is recorded after the answer is never lost, also when its step has not begun yet")
{
    for (const int later : {0, 80}) {
        CAPTURE(later);
        LeavingRig rig{Way::open};
        rig.edit(133);
        rig.leave();
        rig.desk.answer(1, rig.desk.questionNumber()); // Lose changes. The keeper has not read the other song yet.
        rig.holdKeyInRecording(std::chrono::milliseconds{later});
        rig.settle();
        CHECK_FALSE(rig.hasLeft());
        CHECK(hasShortNote(rig.app.editor.song()));
        CHECK(rig.isAskingToSave());
    }
}

TEST_CASE("a file that does not open changes nothing")
{
    DeskRig rig;
    rig.saveOpenSongAs("Bus");
    rig.edit();
    rig.app.workspace.togglePlay();
    const auto before = rig.app.editor.song();

    rig.desk.open(rig.song("Not there"));
    rig.settle();
    rig.answer("Lose changes");
    CHECK(rig.asked().contains("was not opened"));
    CHECK(rig.askedText().startsWith("The file is not there."));
    rig.answer("OK");

    CHECK(rig.app.editor.song() == before);
    CHECK(rig.app.workspace.isPlaying());
    CHECK(rig.desk.file() == rig.song("Bus"));
    CHECK(rig.desk.hasUnsavedChanges());
    CHECK(std::ranges::count(rig.keeper->events, "drop") == 0); // It costs nobody their recovery copy.
    CHECK(rig.app.editor.canUndo());
}

TEST_CASE("a song that the editor refuses leaves the open one alone, with its "
          "recovery copies")
{
    DeskRig rig;
    auto broken = test::songCalled("Broken");
    broken.order.clear();
    rig.keeper->files.insert_or_assign(pathTo(rig.song("Broken")), ReadSong{broken, {}, {}});
    rig.edit(133);
    rig.desk.open(rig.song("Broken"));
    rig.settle();
    rig.answer("Lose changes");
    CHECK(rig.asked().contains("was not opened"));
    rig.answer("OK");
    CHECK(rig.app.editor.song().tempo == Tempo{133});
    CHECK(rig.app.workspace.isWriting());
    CHECK(rig.desk.hasUnsavedChanges());
    REQUIRE(rig.keeper->current != nullptr);
    CHECK(rig.keeper->current->tempo == Tempo{133});
}

TEST_CASE("a newer or repaired file says so, and is never saved over")
{
    DeskRig rig;
    ReadReport report;
    SUBCASE("repaired")
    {
        report.repairs.add("Track 3: volume");
    }
    SUBCASE("newer")
    {
        report.newer = true;
        report.newerParts.add("Instrument 2: waveform");
    }
    const auto expected = report.newer ? "made with a newer version" : "has been repaired";
    const auto line = report.newer ? "Instrument 2: waveform" : "Track 3: volume";
    const auto file = rig.addSong("Tram", report);
    REQUIRE(rig.folders.songs.createDirectory().wasOk());
    REQUIRE(file.create().wasOk());
    rig.desk.open(file);
    rig.settle();
    CHECK(rig.app.editor.song().name == "Tram");
    CHECK(rig.askedText().contains(expected));
    CHECK(rig.desk.question()->lines == juce::StringArray{line});
    rig.answer("OK");

    rig.edit();
    rig.desk.save();
    rig.settle();
    REQUIRE(rig.windows->isOpen());
    CHECK(rig.windows->startedAt.getFileName() == "Tram 2.rib");
    rig.windows->choose(rig.windows->startedAt);
    rig.settle();
    CHECK(rig.desk.file().getFileName() == "Tram 2.rib");
}

TEST_CASE("a song with parts that cannot be saved says so before the first save")
{
    DeskRig rig;
    ReadReport report;
    report.newer = true;
    report.losesParts = true;
    rig.desk.open(rig.addSong("Tram", report));
    rig.settle();
    rig.answer("OK");
    rig.desk.save();
    rig.settle();
    CHECK(rig.asked() == "Part of this song cannot be saved.");
    CHECK_FALSE(rig.windows->isOpen());
    SUBCASE("Cancel")
    {
        rig.answer("Cancel");
        CHECK_FALSE(rig.windows->isOpen());
        rig.desk.exportProjectFile();
        CHECK(rig.asked() == "Part of this song cannot be saved."); // The same goes for a copy.
    }
    SUBCASE("Save as")
    {
        rig.answer("Save as");
        rig.windows->choose(rig.song("Tram 2"));
        rig.settle();
        rig.edit();
        rig.desk.save(); // The new file never had those parts.
        rig.settle();
        CHECK(rig.desk.question() == nullptr);
        CHECK_FALSE(rig.desk.hasUnsavedChanges());
    }
}

TEST_CASE("a file that arrives while a question is open waits for the answer")
{
    DeskRig rig;
    rig.addSong("Tram");
    rig.edit();
    rig.desk.newSong();
    rig.settle();
    rig.desk.open(rig.song("Tram"));
    rig.settle();
    CHECK(rig.asked().contains("Save changes"));
    rig.answer("Don't save");
    CHECK(rig.app.editor.song().name == "Tram");
}

TEST_CASE("of the files that arrive while a song is being read, the last one is open at the end")
{
    DeskRig rig;
    const auto tram = rig.addSong("Tram");
    const auto bus = rig.addSong("Bus");
    rig.desk.open(tram);
    rig.desk.open(bus);
    SUBCASE("another one")
    {
        rig.settle();
        CHECK(rig.app.editor.song().name == "Bus");
    }
    SUBCASE("the one that is being read")
    {
        rig.desk.open(tram);
        rig.settle();
        CHECK(rig.app.editor.song().name == "Tram");
        CHECK(std::ranges::count(rig.keeper->events, "opened") == 1);
    }
}

TEST_CASE("a file that has been repaired opens when it arrives again while the app says that it did not")
{
    DeskRig rig;
    const auto tram = rig.addSong("Tram");
    const auto whole = std::exchange(rig.keeper->files, {});
    rig.desk.open(tram);
    rig.settle();
    REQUIRE(rig.asked().contains("was not opened"));

    rig.keeper->files = whole;
    rig.desk.open(tram);
    rig.settle();
    rig.answer("OK");
    CHECK(rig.app.editor.song().name == "Tram");
    CHECK(rig.desk.question() == nullptr);
}

TEST_CASE("Delete asks first and then moves the file to the Recycle Bin")
{
    DeskRig rig;
    rig.saveOpenSongAs("Bus");
    const auto other = rig.addSong("Tram");
    for (const auto* name : {"Bus", "Tram"}) // The desk looks at the real files.
        DeskRig::putOnDisk(rig.song(name), name);

    SUBCASE("Delete")
    {
        rig.askToDelete(other);
        CHECK(rig.asked().contains("Move"));
        CHECK(rig.recycled.empty());
        rig.answer("Delete");
        CHECK(rig.recycled == std::vector{other});
        CHECK_FALSE(rig.desk.hasUnsavedChanges());
    }
    SUBCASE("Cancel")
    {
        rig.askToDelete(other);
        rig.answer("Cancel");
        CHECK(rig.recycled.empty());
    }
    SUBCASE("it does not work")
    {
        rig.recycleBinWorks = false;
        rig.askToDelete(other);
        rig.answer("Delete");
        CHECK(rig.asked().contains("was not deleted"));
        CHECK(rig.keeper->files.contains(pathTo(other)));
        rig.answer("OK");
    }
}

TEST_CASE("each starter slot plays its named patch with its own colour")
{
    struct Expected {
        Family family;
        std::string_view name;
        OwnColour colour;
    };
    constexpr Expected slots[]{
        {Family::kick, "Steel Toe", {0xc4, 0x78, 0x00}},
        {Family::snare, "Woody Backbeat", {0xff, 0x55, 0x00}},
        {Family::hat, "Crisp Closed", {0xff, 0xe6, 0x00}},
        {Family::bass, "Picked Saw", {0x80, 0x00, 0xff}},
        {Family::lead, "Game Square", {0x00, 0xd6, 0x40}},
        {Family::lead, "Square Song", {0xff, 0x00, 0xff}},
        {Family::arp, "Pixel Arp", {0x00, 0xbf, 0xff}},
    };
    int number = 0;
    for (const auto& slot : slots) {
        ++number;
        CAPTURE(number);
        DeskRig rig;
        const auto& instruments = rig.app.editor.song().instruments;
        REQUIRE(instruments.size() == std::size(slots));
        const auto& sound = instruments.at(static_cast<size_t>(number - 1));
        const auto& presets = factoryPresets(slot.family);
        const auto patch = std::ranges::find_if(presets, [&](const Preset& p) { return p.sound.name == slot.name; });
        REQUIRE(patch != presets.end());
        auto expected = patch->sound;
        expected.colour = slot.colour;
        CHECK(sound == expected);
        CHECK(sound.sound != expected.sound);
        CHECK(sound.origin != expected.origin);
        rig.hear(0.01);
        rig.app.workspace.setInstrument(InstrumentNumber{number});
        rig.app.workspace.pressKey(Pitch{60});
        CHECK(rig.hear(0.5) > 0.0001f);
    }
}

TEST_CASE("New leaves a saved song and its note assignments alone")
{
    DeskRig rig;
    const auto file = rig.addSong("Bus");
    auto saved = test::songCalled("Bus");
    saved.instruments.push_back({.name = "Flute", .controls = {}});
    saved.patterns.front().slots[0][0] = Note{Pitch{64}, InstrumentNumber{2}, Velocity{100}};
    rig.keeper->files.at(pathTo(file)).song = saved;
    rig.desk.open(file);
    rig.settle();
    REQUIRE(rig.app.editor.song() == saved);
    rig.desk.newSong();
    rig.settle();
    CHECK(rig.app.editor.song().instruments.size() == 7);
    rig.desk.open(file);
    rig.settle();
    CHECK(rig.app.editor.song() == saved);
}

TEST_CASE("after Open, Follow records played keys only once Write is enabled")
{
    LeavingRig rig{Way::open};
    auto& workspace = rig.app.workspace;
    workspace.setWriting(true);
    rig.leave();
    REQUIRE(rig.hasLeft());
    const auto before = rig.app.editor.snapshot();
    workspace.setRecordOn(true);
    rig.hear(0.01);
    workspace.togglePlay();
    rig.hear(0.01);
    workspace.hearSteps();
    workspace.letGo(workspace.pressKey(Pitch{67}));
    rig.hear(0.02);
    workspace.hearSteps();
    REQUIRE(rig.app.editor.song() == *before);
    workspace.setWriting(true);
    REQUIRE(workspace.isRecording());
    workspace.letGo(workspace.pressKey(Pitch{67}));
    rig.hear(0.02);
    workspace.hearSteps();
    workspace.togglePlay();
    CHECK(rig.app.editor.song() != *before);
}
