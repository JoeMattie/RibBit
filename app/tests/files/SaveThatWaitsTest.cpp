#include "DeskRig.h"
#include "files/Paths.h"

// Somebody presses Save while RibBit looks at the disk for something else. The Save is done as soon as that is over,
// however it ends, and nobody is asked the same twice. During a Save as it is meant for the new file, and never goes
// into the old one.

using namespace iconsequence;
using test::DeskRig;

namespace {
// Bus is saved with a tempo of 97, and by now it is 133.
struct ChangedBus : DeskRig {
    explicit ChangedBus(const juce::String& name = "Bus") : oldName(name)
    {
        edit(97);
        saveOpenSongAs(oldName);
        edit(133);
        keeper->allSaves.clear();
    }
    int tempoIn(const juce::String& name) const { return keeper->files.at(pathTo(song(name))).song.tempo.value(); }
    void isSavedIn(const juce::String& name)
    {
        CHECK(desk.question() == nullptr);
        CHECK_FALSE(windows->isOpen());
        CHECK(desk.file() == song(name));
        CHECK_FALSE(desk.hasUnsavedChanges());
        CHECK(tempoIn(name) == 133);
    }
    void staysUnsaved()
    {
        CHECK(desk.question() == nullptr);
        CHECK_FALSE(windows->isOpen());
        CHECK(desk.file() == song(oldName));
        CHECK(desk.hasUnsavedChanges());
        CHECK(tempoIn(oldName) == 97);
    }

    juce::String oldName;
};
} // namespace

TEST_CASE("a Save that waits: right after the start, while RibBit still looks for songs that a crash left behind")
{
    for (const juce::String button : {"Save", "Save as", "Save new", "Save new, twice"}) {
        CAPTURE(button);
        DeskRig rig;
        const auto ferry = rig.song("Ferry");
        rig.desk.start(); // The answer comes no sooner than settle().
        rig.edit(133);
        if (button == "Save")
            rig.desk.save();
        if (button == "Save as")
            rig.desk.saveAs();
        for (int press = 0; press < (button == "Save new" ? 1 : button == "Save new, twice" ? 2 : 0); ++press)
            rig.desk.saveNew(pathTo(ferry.getParentDirectory()), "Ferry");
        CHECK(rig.ear.message == "RibBit is looking for unsaved songs. Save goes on after that.");
        CHECK(rig.keeper->allSaves.empty());
        rig.settle();
        if (!button.startsWith("Save new")) {
            REQUIRE(rig.windows->isOpen());
            rig.windows->choose(ferry);
            rig.settle();
        }
        CHECK(rig.desk.question() == nullptr);
        CHECK_FALSE(rig.windows->isOpen());
        CHECK(rig.desk.file() == ferry);
        CHECK_FALSE(rig.desk.hasUnsavedChanges());
        CHECK(rig.keeper->allSaves.size() == 1);
    }
}

TEST_CASE("a Save that waits: an export finds only at the end that its name is taken")
{
    ChangedBus rig;
    rig.desk.exportProjectFile();
    rig.settle();
    rig.keeper->holdsSavesBack = true;
    rig.windows->choose(rig.song("Ferry"), false);
    rig.settle();
    rig.keeper->holdsSavesBack = false;
    rig.keeper->endSaveBadly(SaveTrouble::nameIsTaken);
    rig.desk.save(); // Just now, RibBit looks at that file.
    rig.settle();
    REQUIRE(rig.asked() == questions::nameIsTaken("Ferry.rib").title);
    CHECK(rig.tempoIn("Bus") == 97);
    SUBCASE("Cancel")
    {
        rig.answer("Cancel");
        CHECK_FALSE(rig.keeper->files.contains(pathTo(rig.song("Ferry"))));
    }
    SUBCASE("Replace")
    {
        rig.answer("Replace");
        CHECK(rig.tempoIn("Ferry") == 133);
    }
    SUBCASE("Other name, and then no name after all")
    {
        rig.answer("Other name");
        rig.windows->cancel();
        rig.settle();
    }
    rig.isSavedIn("Bus");
}

TEST_CASE("a Save that waits: a new title for all versions is refused")
{
    ChangedBus rig;
    DeskRig::putOnDisk(rig.song("Bus"), "bus");
    const auto second = rig.song("Bus v2"), taken = rig.song("Ferry v2");
    DeskRig::putOnDisk(second, "second");
    DeskRig::putOnDisk(taken, "taken");
    rig.desk.renameAll("Ferry", {{pathTo(second), pathTo(taken)}});
    rig.desk.save();
    rig.settle();
    REQUIRE(rig.desk.question() != nullptr);
    CHECK(rig.tempoIn("Bus") == 97);
    rig.answer("OK");
    rig.isSavedIn("Bus");
}

TEST_CASE("a Save that waits: Overwrite goes ahead, and nothing is written into the old file")
{
    ChangedBus rig;
    DeskRig::putOnDisk(rig.addSong("Ferry"), "ferry");
    rig.desk.overwrite(rig.song("Ferry"), {});
    rig.desk.save();
    rig.settle();
    rig.answer("Overwrite");
    rig.isSavedIn("Ferry");
    CHECK(rig.keeper->allSaves.size() == 1);
    CHECK(rig.tempoIn("Bus") == 97);
}

TEST_CASE("a Save that waits: Cancel at Overwrite leaves the old file as it is")
{
    ChangedBus rig;
    DeskRig::putOnDisk(rig.addSong("Ferry"), "ferry");
    rig.desk.overwrite(rig.song("Ferry"), {});
    rig.desk.save();
    rig.settle();
    REQUIRE(rig.asked().startsWith("Replace " + questions::quoted("Ferry")));
    rig.answer("Cancel");
    rig.staysUnsaved();
    CHECK(rig.keeper->allSaves.empty());
}

TEST_CASE("a Save that waits: a new file whose name is taken at the last moment never sends it into the old one")
{
    for (const juce::String button : {"Save as", "Save new"}) {
        for (const juce::String answer : {"Cancel", "Other name", "Replace"}) {
            CAPTURE(button);
            CAPTURE(answer);
            ChangedBus rig;
            rig.keeper->holdsSavesBack = true;
            const auto ferry = rig.song("Ferry");
            if (button == "Save as") {
                rig.desk.saveAs();
                rig.settle();
                rig.windows->choose(ferry, false);
            } else {
                rig.desk.saveNew(pathTo(ferry.getParentDirectory()), "Ferry");
            }
            rig.settle();
            REQUIRE(rig.keeper->isSaving());
            rig.keeper->holdsSavesBack = false;
            rig.keeper->endSaveBadly(SaveTrouble::nameIsTaken);
            rig.desk.save(); // Just now, RibBit looks at that file.
            rig.settle();
            REQUIRE(rig.asked() == questions::nameIsTaken("Ferry.rib").title);
            rig.answer(answer);
            if (answer == "Other name") {
                rig.windows->cancel();
                rig.settle();
            }
            if (answer == "Replace")
                rig.isSavedIn("Ferry");
            else
                rig.staysUnsaved();
            CHECK(rig.tempoIn("Bus") == 97);
        }
    }
}

TEST_CASE("a Save that waits: when the name of the next version is too long, the old version stays as it is")
{
    ChangedBus rig{juce::String::repeatedString("a", 99)};
    rig.desk.saveNewVersion();
    rig.desk.save(); // Just now, RibBit looks for the next number.
    rig.settle();
    REQUIRE(rig.asked() == "No new version was saved.");
    rig.answer("OK");
    rig.staysUnsaved();
    CHECK(rig.keeper->allSaves.empty());
}

TEST_CASE("a Save that waits: whoever opens another song after it is not asked about the same changes")
{
    ChangedBus rig;
    const auto ferry = rig.addSong("Ferry");
    rig.keeper->holdsSavesBack = true;
    rig.desk.save();
    rig.settle();
    REQUIRE(rig.keeper->isSaving());
    rig.edit(144);
    rig.desk.open(ferry); // This waits for the first Save.
    rig.desk.save();
    rig.keeper->holdsSavesBack = false;
    rig.keeper->endSaveWell();
    rig.settle();
    CHECK(rig.desk.question() == nullptr);
    CHECK(rig.tempoIn("Bus") == 144);
    CHECK(rig.desk.file() == ferry);
}

TEST_CASE("a Save that waits: Don't save is the newer answer")
{
    ChangedBus rig;
    rig.desk.open(rig.song("Not there"));
    rig.settle();
    REQUIRE(rig.asked().contains(questions::quoted("Bus")));
    rig.desk.save();
    SUBCASE("Lose changes, and the other song cannot be opened")
    {
        rig.desk.saveNew(pathTo(rig.folders.songs), "Quay");
        rig.answer("Lose changes");
        rig.answer("OK");
        rig.staysUnsaved();
        CHECK(rig.keeper->allSaves.empty());
    }
    SUBCASE("Cancel")
    {
        rig.answer("Cancel");
        rig.isSavedIn("Bus");
    }
}

TEST_CASE("a Save that waits: after Lose changes, the song is saved before the other one takes its place")
{
    ChangedBus rig;
    const auto ferry = rig.addSong("Ferry");
    auto tempo = 133;
    rig.desk.open(ferry);
    rig.settle();
    SUBCASE("while the drive of the other song is slow")
    {
        rig.keeper->holdsReadsBack = true;
        rig.answer("Lose changes");
        REQUIRE(rig.keeper->isReadHeld());
        rig.keeper->holdsReadsBack = false;
        SUBCASE("without another edit") {}
        SUBCASE("after another edit")
        {
            rig.edit(tempo = 144);
        }
        rig.desk.save();
        CHECK(rig.ear.message == "Waiting for " + questions::quoted("Ferry.rib") + ". Save goes on after that.");
        rig.keeper->letReadGo();
    }
    SUBCASE("while its recovery copies go")
    {
        rig.keeper->holdsDropsBack = true;
        rig.answer("Lose changes");
        rig.desk.save();
        rig.keeper->holdsDropsBack = false;
        rig.keeper->letDropGo();
    }
    rig.settle();
    CHECK(rig.desk.question() == nullptr);
    CHECK(rig.tempoIn("Bus") == tempo);
    CHECK(rig.desk.file() == ferry);
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
}

TEST_CASE("a Save that waits: after Lose changes, a song without a file gets one before the other one takes its place")
{
    for (const juce::String button : {"Save", "Save as", "Save new"}) {
        CAPTURE(button);
        DeskRig rig;
        const auto ferry = rig.addSong("Ferry"), quay = rig.song("Quay");
        rig.edit(133);
        rig.desk.open(ferry);
        rig.settle();
        rig.keeper->holdsReadsBack = true;
        rig.answer("Lose changes");
        REQUIRE(rig.keeper->isReadHeld());
        rig.keeper->holdsReadsBack = false;
        if (button == "Save")
            rig.desk.save();
        if (button == "Save as")
            rig.desk.saveAs();
        if (button == "Save new")
            rig.desk.saveNew(pathTo(quay.getParentDirectory()), "Quay");
        CHECK(rig.ear.message.endsWith("Save goes on after that."));
        rig.keeper->letReadGo();
        rig.settle();
        REQUIRE(rig.windows->isOpen() == (button != "Save new"));
        if (rig.windows->isOpen())
            rig.windows->choose(quay);
        rig.settle();
        CHECK(rig.desk.question() == nullptr);
        REQUIRE(rig.keeper->files.contains(pathTo(quay)));
        CHECK(rig.keeper->files.at(pathTo(quay)).song.tempo == Tempo{133});
        CHECK(rig.desk.file() == ferry);
    }
}

TEST_CASE("a Save that waits: Save new while the song gets the same title asks nothing")
{
    ChangedBus rig;
    rig.desk.rename("Quay");
    rig.desk.saveNew(pathTo(rig.folders.songs), "Quay");
    rig.settle();
    rig.isSavedIn("Quay");
}

TEST_CASE("a Save that waits: after Don't save, the song is saved before the app closes")
{
    ChangedBus rig;
    auto hasClosed = false;
    rig.desk.close([&] { hasClosed = true; });
    rig.settle();
    rig.keeper->holdsDropsBack = true;
    rig.answer("Don't save");
    rig.desk.save();
    rig.keeper->holdsDropsBack = false;
    CHECK_FALSE(hasClosed);
    rig.keeper->letDropGo();
    rig.settle();
    CHECK(hasClosed);
    CHECK(rig.desk.question() == nullptr);
    CHECK(rig.tempoIn("Bus") == 133);
}
