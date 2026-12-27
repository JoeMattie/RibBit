#include "PageRig.h"
#include "RealRig.h"

using namespace iconsequence;
using test::DeskRig;
using test::PageRig;
using test::RealRig;

namespace {
// The SONG window over the open song Bus, which is saved.
struct BusRig : PageRig {
    BusRig()
    {
        saveOpenSongAs("Bus");
        openSongWindow();
        settle();
    }

    juce::TextEditor& title() { return test::find<juce::TextEditor>(*songWindow(), "Title"); }
    void typeTitle(const juce::String& text)
    {
        title().selectAll();
        title().insertTextAtCaret(text);
        settle();
    }
    // The button that saves or renames, as it is now.
    juce::Button& first()
    {
        for (const auto* text : {"Save", "Rename"})
            for (auto* child : songWindow()->getChildren())
                if (auto* button = dynamic_cast<juce::Button*>(child))
                    if (button->getButtonText() == text)
                        return *button;
        FAIL("The button is not there.");
        return button(*songWindow(), "Save");
    }
    bool isInKeeper(const juce::String& name) const { return keeper->files.contains(pathTo(song(name))); }
    const Song& savedAs(const juce::String& name) const { return keeper->files.at(pathTo(song(name))).song; }
};

struct RealFolders : test::TemporaryFolder {
    RealFolders() { REQUIRE(appFolders().songs.createDirectory().wasOk()); }

    juce::File song(const juce::String& name) const { return appFolders().songs.getChildFile(name + ".rib"); }
    juce::StringArray names() const
    {
        juce::StringArray found;
        for (const auto& file : appFolders().songs.findChildFiles(juce::File::findFiles, false))
            found.add(file.getFileName());
        found.sort(false);
        return found;
    }
};
} // namespace

TEST_CASE("another title turns Save into Rename, which saves the song and renames its file")
{
    BusRig rig;
    rig.edit(133);
    CHECK(rig.first().getButtonText() == "Save");
    rig.typeTitle("Late bus");
    CHECK(rig.first().getButtonText() == "Rename");
    CHECK(rig.shownTitle() == "Bus, not saved"); // Nothing has happened yet.

    rig.press(*rig.songWindow(), "Rename");
    CHECK(rig.desk.file() == rig.song("Late bus"));
    CHECK_FALSE(rig.isInKeeper("Bus"));
    CHECK(rig.savedAs("Late bus").name == "Late bus");
    CHECK(rig.savedAs("Late bus").tempo == Tempo{133});
    CHECK(rig.shownTitle() == "Late bus");
    CHECK(rig.title().getText() == "Late bus");
    CHECK(rig.first().getButtonText() == "Save");
    CHECK(rig.desk.question() == nullptr);
    CHECK(rig.ear.message == "Renamed to Late bus.rib.");
    REQUIRE(rig.songWindow() != nullptr); // It stays open.
}

TEST_CASE("a title that is only typed changes nothing")
{
    BusRig rig;
    rig.typeTitle("Late bus");
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
    SUBCASE("typed back")
    {
        rig.typeTitle("Bus");
        CHECK(rig.first().getButtonText() == "Save");
    }
    SUBCASE("saved with the keys, it stays in the field")
    {
        rig.edit(133);
        rig.desk.save();
        rig.settle();
        CHECK(rig.savedAs("Bus").tempo == Tempo{133});
        CHECK(rig.savedAs("Bus").name == "Bus");
        CHECK(rig.title().getText() == "Late bus");
        CHECK(rig.first().getButtonText() == "Rename");
    }
    SUBCASE("Return does not rename")
    {
        rig.title().keyPressed(juce::KeyPress{juce::KeyPress::returnKey});
        rig.settle();
        CHECK(rig.title().getText() == "Late bus");
    }
    SUBCASE("closed, the window forgets it")
    {
        rig.press(*rig.songWindow(), "Close");
        rig.openSongWindow();
        CHECK(rig.title().getText() == "Bus");
    }
    SUBCASE("a new song has its own")
    {
        rig.press(*rig.songWindow(), "New");
        CHECK(rig.title().getText() == "New song");
        CHECK(rig.first().getButtonText() == "Save");
        return;
    }
    CHECK(rig.desk.file() == rig.song("Bus"));
    CHECK(rig.desk.title() == "Bus");
}

TEST_CASE("Rename is grey for a title that no file can have, or that another song has")
{
    BusRig rig;
    for (const auto* name : {"Bus", "Tram"})
        DeskRig::putOnDisk(rig.song(name), "a song");
    rig.songBrowser()->goHome();
    rig.settle();
    for (const auto* title : {"", "   ", "a/b", "Bus?", "Bus.", "con", "Tram", "tram"}) {
        CAPTURE(title);
        rig.typeTitle(title);
        CHECK(rig.first().getButtonText() == "Rename");
        CHECK_FALSE(rig.first().isEnabled());
    }
    rig.desk.rename("a/b"); // Nor in another way.
    rig.settle();
    CHECK(rig.desk.title() == "Bus");
    rig.typeTitle("Late bus");
    CHECK(rig.first().isEnabled());
}

TEST_CASE("only the capitals of a title change")
{
    BusRig rig;
    DeskRig::putOnDisk(rig.song("Bus"), "a song");
    rig.songBrowser()->goHome();
    rig.settle();
    rig.typeTitle("BUS");
    CHECK(rig.first().isEnabled());
    rig.press(*rig.songWindow(), "Rename");
    CHECK(rig.desk.title() == "BUS");
}

TEST_CASE("Save as suggests the title that was typed")
{
    BusRig rig;
    rig.typeTitle("Late bus");
    rig.press(*rig.songWindow(), "Save as");
    CHECK(rig.windows->startedAt == rig.song("Late bus"));
    rig.windows->choose(rig.song("Last bus"));
    rig.settle();
    CHECK(rig.desk.title() == "Last bus");
    CHECK(rig.title().getText() == "Last bus");
    CHECK(rig.savedAs("Last bus").name == "Last bus");
    CHECK(rig.isInKeeper("Bus")); // The old file stays.
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
}

TEST_CASE("Undo after Rename keeps the new title")
{
    BusRig rig;
    rig.edit(133);
    rig.typeTitle("Late bus");
    rig.press(*rig.songWindow(), "Rename");
    rig.app.workspace.undo();
    CHECK(rig.desk.title() == "Late bus");
    CHECK(rig.desk.hasUnsavedChanges());
    rig.app.workspace.redo();
    rig.settle();
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
}

TEST_CASE("the save before a Rename does not work, and the song keeps its name")
{
    BusRig rig;
    rig.edit(133);
    rig.typeTitle("Late bus");
    rig.keeper->nextTroubles = {SaveTrouble::other};
    rig.press(*rig.songWindow(), "Rename");
    REQUIRE(rig.asked().contains("was not saved"));
    CHECK(rig.desk.title() == "Bus");
    SUBCASE("Try again")
    {
        rig.answer("Try again");
        CHECK(rig.desk.title() == "Late bus");
        CHECK(rig.savedAs("Late bus").tempo == Tempo{133});
    }
    SUBCASE("Cancel")
    {
        rig.answer("Cancel");
        CHECK(rig.desk.title() == "Bus");
        CHECK(rig.desk.hasUnsavedChanges());
        CHECK(rig.title().getText() == "Late bus");
        rig.desk.newSong(); // The desk is free again.
        rig.settle();
        CHECK(rig.asked().contains("Save changes"));
    }
}

TEST_CASE("a Save that fails while a Rename waits behind it asks nothing, and nothing gets the old name")
{
    BusRig rig;
    SUBCASE("with a change") { rig.edit(133); }
    SUBCASE("without one") {}
    rig.typeTitle("Late bus");
    rig.keeper->holdsSavesBack = true;
    rig.desk.save();
    rig.first().onClick();
    test::deliverMessages();
    rig.keeper->holdsSavesBack = false;
    rig.keeper->endSaveBadly(SaveTrouble::driveIsFull);
    CHECK(rig.desk.question() == nullptr);
    rig.keeper->endSaveWell();
    rig.settle();
    CHECK(rig.desk.question() == nullptr);
    CHECK(rig.desk.file() == rig.song("Late bus"));
    CHECK_FALSE(rig.isInKeeper("Bus"));
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
}

TEST_CASE("the title of a song is the name of its file, whatever stands in it")
{
    DeskRig rig;
    rig.keeper->files.insert_or_assign(pathTo(rig.song("Bus 3")), ReadSong{test::songCalled("Late bus"), {}, {}});
    rig.desk.open(rig.song("Bus 3"));
    rig.settle();
    CHECK(rig.desk.title() == "Bus 3");
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
    rig.edit(133);
    rig.desk.save();
    rig.settle();
    CHECK(rig.keeper->files.at(pathTo(rig.song("Bus 3"))).song.name == "Bus 3");
}

TEST_CASE("nothing is renamed while nobody knows how a Save as ended")
{
    BusRig rig;
    rig.keeper->holdsSavesBack = true;
    rig.press(*rig.songWindow(), "Save as");
    rig.windows->choose(rig.song("Late bus"));
    rig.settle();
    CHECK_FALSE(rig.desk.canRename());
    rig.keeper->holdsSavesBack = false;
    rig.keeper->endSaveUnfinished();
    rig.settle();
    rig.answer("Keep trying");
    CHECK_FALSE(rig.desk.canRename());
    CHECK(rig.desk.title() == "Bus");
    rig.keeper->endUnfinished(true);
    rig.settle();
    CHECK(rig.desk.title() == "Late bus");
    CHECK(rig.keeper->current->name == "Late bus");
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
    CHECK(rig.desk.canRename());
}

TEST_CASE("a real file gets the new name, and the others stay as they are")
{
    const RealFolders disk;
    DeskRig::putOnDisk(disk.song("Tram"), "another song");
    RealRig rig{disk.appFolders()};
    rig.saveIn(disk.song("Bus"));
    rig.edit(133);
    const auto isDone = [&] { return !rig.desk.isSaving() && !rig.desk.hasUnsavedChanges(); };

    SUBCASE("a free name")
    {
        const juce::String newTitle = juce::CharPointer_UTF8{"Sp\xC3\xA4ter Bus 1.5"};
        rig.desk.rename(newTitle);
        REQUIRE(rig.waitUntil([&] { return rig.desk.title() == newTitle && isDone(); }));
        CHECK(disk.names() == juce::StringArray{newTitle + ".rib", "Tram.rib"});
        rig.edit(140);
        rig.desk.save();
        REQUIRE(rig.waitUntil(isDone));
        rig.desk.newSong();
        REQUIRE(rig.waitUntil([&] { return rig.desk.file() == juce::File{}; }));
        rig.open(disk.song(newTitle));
        CHECK(rig.tempo() == Tempo{140});
        CHECK(rig.app.editor.song().name == newTitle.toStdString());
    }
    SUBCASE("a name that is taken")
    {
        rig.desk.rename("Tram");
        rig.waitForQuestion();
        CHECK(rig.desk.question()->title.contains("was not renamed"));
        rig.answer("OK");
        REQUIRE(rig.waitUntil(isDone));
        CHECK(rig.desk.title() == "Bus");
        CHECK(disk.names() == juce::StringArray{"Bus.rib", "Tram.rib"});
        const auto saved = disk.song("Bus").loadFileAsString();
        CHECK(saved.contains("\"Bus\"")); // Its own title again.
        CHECK_FALSE(saved.contains("\"Tram\""));
        rig.desk.newSong();
        REQUIRE(rig.waitUntil([&] { return rig.desk.file() == juce::File{}; }));
        rig.open(disk.song("Bus"));
        CHECK(rig.tempo() == Tempo{133}); // It was saved.
    }
    CHECK(disk.song("Tram").loadFileAsString() == "another song");
}
