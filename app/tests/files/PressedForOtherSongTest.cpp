#include "AAndBRig.h"
#include "songs/SongsArea.h"

using namespace iconsequence;
using test::a;
using test::AAndBRig;
using test::b;
using test::DeskRig;

// Two songs are open. A drive can answer after the other one has come into view, and an answer can have to wait. What
// was pressed is still done, for the song that it was pressed for, and each question says which song it means.

namespace {
juce::String isAlreadyOpen(const juce::String& name, const juce::String& letter)
{
    return questions::quoted(name + ".rib") + " is already open in " + letter + ".";
}

// Bus is open in A with the tempo 133, which is not saved. B is in view, a new song with 144. Tram is on the disk.
struct NewSongInView : AAndBRig {
    NewSongInView()
    {
        DeskRig::putOnDisk(addSong("Tram"), "tram");
        tempoOfTram = tempoIn("Tram");
        edit(133);
        show(b);
        edit(144);
    }

    // The Save of A runs, and it fails while B is in view.
    void failToSaveA()
    {
        show(a);
        beginSave();
        show(b);
        keeper->endSaveBadly(SaveTrouble::other);
        settle();
        REQUIRE(asked() == questions::quoted("Bus.rib") + " was not saved.");
    }
    // The other song is still the one that it was.
    void checkInView()
    {
        CHECK(desk.songInView() == b);
        CHECK(tempo() == 144);
        CHECK(desk.file() == juce::File{});
        CHECK(desk.hasUnsavedChanges());
    }

    int tempoOfTram = 0;
};
} // namespace

TEST_CASE("the file that A is being saved into does not open in B")
{
    NewSongInView rig;
    rig.failToSaveA();
    rig.answer("Other place");
    rig.keeper->holdsSavesBack = true;
    rig.windows->choose(rig.song("Tram"));
    rig.settle();
    REQUIRE(rig.keeper->isSaving());
    rig.open(rig.song("Tram"));
    CHECK(rig.asked() == isAlreadyOpen("Tram", "A"));
    rig.answer("OK");
    rig.checkInView();
    rig.keeper->endSaveWell();
    rig.settle();
    CHECK(rig.tempoIn("Tram") == 133);
    rig.open(rig.song("Tram"));
    CHECK(rig.asked() == isAlreadyOpen("Tram", "A"));
}

TEST_CASE("A is not saved into the file that is on its way into B")
{
    NewSongInView rig;
    rig.show(a);
    rig.beginSave();
    rig.show(b);
    rig.keeperB->holdsDropsBack = true; // So the file does not get there yet.
    rig.open(rig.song("Tram"));
    rig.answer("Lose changes");
    rig.checkInView();
    rig.keeper->endSaveBadly(SaveTrouble::other);
    rig.settle();
    rig.answer("Other place");
    rig.windows->choose(rig.song("Tram"));
    rig.settle();
    CHECK(rig.asked() == "Nothing was saved.");
    CHECK(rig.askedText().contains(questions::quoted("Tram.rib") + " is open in B."));
    rig.answer("Cancel");
    rig.keeperB->letDropGo();
    rig.settle();
    CHECK(rig.desk.file() == rig.song("Tram"));
    CHECK(rig.tempoIn("Tram") == rig.tempoOfTram);
    CHECK(rig.desk.hasUnsavedChanges(a));
}

TEST_CASE("a file opens in A while B is in view, and Paste there forgets the group from the song before")
{
    NewSongInView rig;
    rig.show(a);
    SongsArea songs{rig.app};
    rig.app.workspace.setGroup(PlaceRange{0, 0});
    test::find<juce::Button>(songs, "Copy group").onClick();
    rig.show(b);
    const auto& paste = test::find<juce::Button>(songs, "Paste group as repeats");
    CHECK(paste.getTooltip().contains("This group was copied in A. It can only be pasted there."));

    rig.desk.open(rig.song("Tram"), a);
    rig.settle();
    rig.answer("Lose changes");
    REQUIRE(rig.ear.message == "Opened Tram.rib in A.");
    rig.checkInView();
    CHECK_FALSE(paste.isEnabled());
    CHECK(paste.getTooltip().contains("Nothing is copied yet."));
}

TEST_CASE("Open for the song that is not in view")
{
    NewSongInView rig;
    const auto filesOpened = rig.desk.filesOpened(), songsOpened = rig.desk.songsOpened();
    rig.desk.open(rig.song("Tram"), a);
    rig.settle();
    CHECK(rig.asked() == "You are about to lose changes in " + questions::quoted("Bus (A)") + ".");
    SUBCASE("Save and open")
    {
        rig.answer("Save and open");
        CHECK(rig.tempoIn("Bus") == 133);
    }
    SUBCASE("Lose changes")
    {
        rig.answer("Lose changes");
        CHECK(rig.tempoIn("Bus") == 97);
    }
    SUBCASE("Cancel")
    {
        rig.answer("Cancel");
        rig.checkInView();
        rig.show(a);
        CHECK(rig.desk.file() == rig.song("Bus"));
        CHECK(rig.tempo() == 133);
        return;
    }
    CHECK(rig.desk.question() == nullptr);
    CHECK(rig.ear.message == "Opened Tram.rib in A.");
    rig.checkInView();
    CHECK(rig.desk.filesOpened() == filesOpened); // The SONG window stays, because it is about the song in view.
    CHECK(rig.desk.songsOpened() == songsOpened);
    rig.show(a);
    CHECK(rig.desk.file() == rig.song("Tram"));
    CHECK(rig.app.editor.song().name == "Tram");
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
    CHECK_FALSE(rig.app.editor.canUndo());
    rig.show(b);
    rig.checkInView();
}

TEST_CASE("a file that does not open leaves the song that is not in view alone, and the message says which one stays")
{
    NewSongInView rig;
    rig.desk.open(rig.song("Not there"), a);
    rig.settle();
    rig.answer("Lose changes");
    CHECK(rig.asked() == questions::quoted("Not there.rib") + " was not opened.");
    CHECK(rig.askedText().endsWith(questions::quoted("Bus (A)") + " is still open."));
    rig.answer("OK");
    rig.checkInView();
    rig.show(a);
    CHECK(rig.tempo() == 133);
    CHECK(rig.desk.hasUnsavedChanges());
}

TEST_CASE("Open for B when it has closed by itself since")
{
    AAndBRig rig;
    rig.addSong("Tram");
    rig.show(b);
    rig.show(a);
    REQUIRE_FALSE(rig.desk.isOpen(b));
    rig.desk.open(rig.song("Not there"), b);
    rig.settle();
    rig.answer("OK");
    CHECK_FALSE(rig.desk.isOpen(b));
    rig.desk.open(rig.song("Tram"), b);
    rig.settle();
    CHECK(rig.desk.songInView() == a);
    CHECK(rig.desk.file() == rig.song("Bus"));
    REQUIRE(rig.desk.isOpen(b));
    rig.show(b);
    CHECK(rig.desk.file() == rig.song("Tram"));
}

TEST_CASE("a Save of the song in view is not lost while a file is on its way into the other one")
{
    NewSongInView rig;
    rig.saveOpenSongAs("Ferry");
    rig.edit(150);
    rig.keeper->holdsDropsBack = true;
    rig.desk.open(rig.song("Tram"), a);
    rig.settle();
    rig.answer("Lose changes");
    rig.desk.save();
    rig.settle();
    rig.keeper->letDropGo();
    rig.settle();
    CHECK(rig.keeper->file() == pathTo(rig.song("Tram")));
    CHECK(rig.tempoIn("Ferry") == 150);
    CHECK_FALSE(rig.desk.hasUnsavedChanges(b));
}

TEST_CASE("Overwrite for the song that is not in view")
{
    NewSongInView rig;
    rig.desk.overwrite(rig.song("Tram"), {}, a);
    rig.settle();
    CHECK(rig.asked() ==
          "Replace " + questions::quoted("Tram") + " with your song " + questions::quoted("Bus (A)") + "?");
    rig.answer("Overwrite");
    CHECK(rig.tempoIn("Tram") == 133);
    CHECK(rig.keeper->file() == pathTo(rig.song("Tram")));
    rig.checkInView();
}

TEST_CASE("Delete and a move for the song that is not in view")
{
    AAndBRig rig;
    const auto drafts = rig.folders.songs.getChildFile("Drafts");
    REQUIRE(drafts.createDirectory().wasOk());
    DeskRig::putOnDisk(rig.addSong("Tram"), "tram");
    DeskRig::putOnDisk(rig.song("Bus"), "bus");
    rig.show(b);
    rig.edit(144);
    rig.saveOpenSongAs("Ferry");
    DeskRig::putOnDisk(rig.song("Ferry"), "ferry");
    SUBCASE("Delete leaves the song in view alone, and says so")
    {
        rig.desk.deleteVersions("Tram", {rig.song("Ferry"), rig.song("Tram")}, a);
        rig.settle();
        CHECK(rig.askedText().startsWith(questions::quoted("Ferry.rib") + " stays. It is open in B."));
        rig.answer("Delete");
        CHECK(rig.recycled == std::vector{rig.song("Tram")});
    }
    SUBCASE("a move takes the song along")
    {
        auto stayed = std::size_t{99};
        rig.desk.moveSongs(
            {rig.song("Bus"), rig.song("Tram")}, drafts,
            [&](const SeveralFilesEnd& end) { stayed = end.stayed.size(); }, a);
        rig.settle();
        CHECK(stayed == 0);
        CHECK(rig.keeper->file() == pathTo(drafts.getChildFile("Bus.rib")));
    }
    CHECK(rig.desk.file() == rig.song("Ferry"));
}

TEST_CASE("a file that comes while the app looks at another one does not take the place of the song that Show A shows")
{
    AAndBRig rig;
    rig.addSong("Tram");
    rig.show(b);
    rig.desk.open(rig.song("Bus"));
    rig.desk.open(rig.song("Tram")); // Such as a double click in Finder.
    rig.settle();
    REQUIRE(rig.asked() == isAlreadyOpen("Bus", "A"));
    rig.answer("Show A");
    CHECK(rig.desk.question() == nullptr);
    CHECK(rig.desk.songInView() == a);
    CHECK(rig.desk.file() == rig.song("Bus"));
    REQUIRE(rig.desk.isOpen(b));
    rig.show(b);
    CHECK(rig.desk.file() == rig.song("Tram"));
}

TEST_CASE("Show A comes after another question")
{
    NewSongInView rig;
    rig.show(a);
    rig.beginSave();
    rig.show(b);
    rig.open(rig.song("Bus"));
    REQUIRE(rig.asked() == isAlreadyOpen("Bus", "A"));
    rig.keeper->endSaveBadly(SaveTrouble::other);
    rig.settle();
    rig.answer("Show A");
    CHECK(rig.asked() == questions::quoted("Bus.rib") + " was not saved.");
    rig.answer("Cancel");
    CHECK(rig.desk.question() == nullptr);
    CHECK(rig.desk.songInView() == a);
}

TEST_CASE("Show A comes after a Save as of the song in view, and says so")
{
    NewSongInView rig;
    rig.keeperB->holdsSavesBack = true;
    rig.desk.saveAs();
    rig.settle();
    rig.windows->choose(rig.song("Ferry"));
    rig.settle();
    REQUIRE(rig.keeperB->isSaving());
    rig.open(rig.song("Bus"));
    rig.answer("Show A");
    CHECK(rig.desk.songInView() == b);
    CHECK(rig.ear.message.contains("A comes into view after that"));
    SUBCASE("it works")
    {
        rig.keeperB->endSaveWell();
        rig.settle();
        CHECK(rig.tempoIn("Ferry") == 144);
    }
    SUBCASE("it fails")
    {
        rig.keeperB->endSaveBadly(SaveTrouble::other);
        rig.settle();
        CHECK(rig.asked() == questions::quoted("Ferry.rib") + " was not saved.");
        CHECK(rig.desk.songInView() == b);
        rig.answer("Cancel");
    }
    CHECK(rig.desk.question() == nullptr);
    CHECK(rig.desk.songInView() == a);
}

TEST_CASE("Show A comes as soon as the song in view has got its other place, and not at some later time")
{
    NewSongInView rig;
    rig.saveOpenSongAs("Ferry");
    rig.edit(150);
    rig.keeperB->holdsSavesBack = true;
    rig.desk.save();
    rig.settle();
    rig.keeperB->holdsSavesBack = false;
    rig.open(rig.song("Bus"));
    REQUIRE(rig.asked() == isAlreadyOpen("Bus", "A"));
    rig.keeperB->endSaveBadly(SaveTrouble::other);
    rig.settle();
    rig.answer("Show A");
    REQUIRE(rig.asked() == questions::quoted("Ferry.rib") + " was not saved.");
    rig.answer("Other place");
    rig.windows->choose(rig.song("Van"));
    rig.settle();
    CHECK(rig.tempoIn("Van") == 150);
    CHECK(rig.desk.question() == nullptr);
    CHECK(rig.desk.songInView() == a);
}

TEST_CASE("whoever chooses a song by hand takes back a Show A that waits")
{
    NewSongInView rig;
    rig.keeperB->holdsSavesBack = true;
    rig.desk.saveAs();
    rig.settle();
    rig.windows->choose(rig.song("Ferry"));
    rig.settle();
    rig.open(rig.song("Bus"));
    rig.answer("Show A");
    REQUIRE(rig.desk.songInView() == b);
    rig.desk.show(b);
    rig.keeperB->endSaveWell();
    rig.settle();
    CHECK(rig.tempoIn("Ferry") == 144);
    CHECK(rig.desk.songInView() == b);
    rig.show(a);
    rig.show(b); // Nothing is left that would change it back.
}

TEST_CASE("a Save that waits for a new song ends when Show A closes that one again")
{
    AAndBRig rig;
    rig.show(b);
    rig.desk.open(rig.song("Bus"));
    rig.desk.save(); // Just now, RibBit looks where that file leads.
    rig.settle();
    rig.answer("Show A");
    rig.settle();
    CHECK(rig.desk.songInView() == a);
    CHECK_FALSE(rig.desk.isOpen(b));
    CHECK_FALSE(rig.windows->isOpen());
    CHECK(rig.desk.question() == nullptr);
}

TEST_CASE("nobody is offered to show the song that is in view")
{
    AAndBRig rig;
    rig.addSong("Tram");
    rig.show(b);
    rig.open(rig.song("Tram"));
    rig.desk.open(rig.song("Tram"), a);
    rig.settle();
    CHECK(rig.asked() == isAlreadyOpen("Tram", "B"));
    REQUIRE(rig.desk.question() != nullptr);
    CHECK(rig.desk.question()->answers.size() == 1);
}

TEST_CASE("each question says which of two songs it means")
{
    NewSongInView rig;
    SUBCASE("in the title")
    {
        rig.desk.newSong();
        rig.settle();
        CHECK(rig.asked() == "Save changes to " + questions::quoted("New song (B)") + "?");
        CHECK_FALSE(rig.askedText().contains("(B)"));
    }
    SUBCASE("in the text, when the title has only a file, or none")
    {
        rig.failToSaveA();
        const auto isAboutA = "This is about " + questions::quoted("Bus (A)") + ".\n";
        CHECK(rig.askedText().startsWith(isAboutA));
        rig.answer("Other place");
        CHECK(rig.windows->heading == "Save " + questions::quoted("Bus (A)") + " as");
        rig.keeper->nextTroubles.push_back(SaveTrouble::driveIsNotSafe);
        rig.windows->choose(rig.song("Tram"));
        rig.settle();
        CHECK(rig.asked() == "Nothing was saved.");
        CHECK(rig.askedText().startsWith(isAboutA));
    }
    SUBCASE("also in the text, when the title is too long for the box")
    {
        const auto longTitle = juce::String::repeatedString("Very long ", 8) + "song";
        rig.saveOpenSongAs(longTitle);
        rig.edit(150);
        rig.desk.newSong();
        rig.settle();
        CHECK(rig.askedText().startsWith("This is about " + questions::quoted(longTitle + " (B)") + ".\n"));
    }
}

TEST_CASE("with one song, no question has a letter")
{
    AAndBRig rig;
    rig.show(b);
    rig.show(a);
    rig.edit(133);
    rig.desk.newSong();
    rig.settle();
    CHECK(rig.asked() == "Save changes to " + questions::quoted("Bus") + "?");
    rig.answer("Cancel");
    rig.beginSave();
    rig.keeper->endSaveBadly(SaveTrouble::other, "The disk is gone.");
    rig.settle();
    CHECK(rig.askedText() == "The disk is gone.");
    rig.answer("Other place");
    CHECK(rig.windows->heading == "Save the song as");
}
