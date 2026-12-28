#include "../DoubleClickTime.h"
#include "OtherSongRig.h"
#include "TitleRig.h"
#include "files/SaveButtons.h"
#include "files/SynthRules.h"
#include "songfile/format/SongText.h"

using namespace iconsequence;
using test::BusRig;
using test::DeskRig;
using test::PageRig;
using test::SongWindowRig;
using test::TwoSongs;
using Folder = SaveState::Folder;

namespace {
// Such as "Rename, (Save new)". A grey one is in brackets.
juce::String namesOf(const SaveButtons& buttons)
{
    const juce::String first = buttons.first == SaveButtons::First::rename ? "Rename" : "Save";
    using Second = SaveButtons::Second;
    const juce::String second = buttons.second == Second::overwrite        ? "Overwrite"
                                : buttons.second == Second::saveNewVersion ? "Save New Version"
                                                                           : "Save new";
    const auto shown = [](const juce::String& name, bool canUse) { return canUse ? name : "(" + name + ")"; };
    return shown(first, buttons.canUseFirst) + ", " + shown(second, buttons.canUseSecond);
}

const juce::String isTaken = "This folder already has a song with that name.";

Song songIn(const juce::File& file)
{
    const auto read = songFromText(file.loadFileAsString().toStdString(), soundRulesOf(controlTable()));
    REQUIRE(read);
    return read.value().song;
}

// The folder of the song has another one, Tram.
struct TwoInFolder : BusRig {
    TwoInFolder()
    {
        for (const auto* name : {"Bus", "Tram"})
            DeskRig::putOnDisk(song(name), "a song");
        keeper->files.insert_or_assign(pathTo(song("Tram")), ReadSong{test::songCalled("Tram"), {}, {}});
        songBrowser()->goHome();
        settle();
    }

    void chooseTram()
    {
        songBrowser()->choose(pathTo(song("Tram")));
        settle();
    }
};
} // namespace

TEST_CASE("the two buttons that save, in each case")
{
    struct Case {
        const char* what;
        SaveState state;
        const char* buttons;
        juce::String why = {};
    };
    const SaveState open{.hasFile = true, .canRename = true};
    const auto with = [&open](const auto& change) {
        auto state = open;
        change(state);
        return state;
    };
    using S = SaveState;
    const std::vector<Case> cases{
        {"nothing has changed", open, "(Save), (Save new)"},
        {"the song has changed", with([](S& s) { s.needsSaving = true; }), "Save, (Save new)"},
        {"a new title that is free", with([](S& s) { s.hasNewTitle = true; }), "Rename, Save new"},
        {"a new title that is taken", with([](S& s) { s.hasNewTitle = s.isTaken = true; }), "(Rename), Overwrite",
         isTaken},
        {"only the capitals of the title", with([](S& s) { s.hasNewTitle = s.isSameName = true; }),
         "Rename, (Save new)"},
        {"a title that no file can have",
         with([](S& s) {
             s.hasNewTitle = true;
             s.problem = NameProblem::badEnd;
         }),
         "(Rename), (Save new)", "A title cannot end with a dot."},
        {"a new title for a file that has to stay as it is",
         with([](S& s) {
             s.hasNewTitle = true;
             s.canRename = false;
         }),
         "(Rename), Save new", "This song cannot be renamed now. Use Save new."},
        {"another song is selected", with([](S& s) { s.isOtherChosen = true; }), "(Save), Overwrite"},
        {"another song is selected, and the open one has changed",
         with([](S& s) { s.isOtherChosen = s.needsSaving = true; }), "Save, Overwrite"},
        {"another song is selected that is open in the other place", with([](S& s) {
             s.isOtherChosen = s.needsSaving = true;
             s.openIn = WhichSong::b;
         }),
         "Save, (Overwrite)", "This song is open in B."},
        {"a new title that the song in the other place has", with([](S& s) {
             s.hasNewTitle = s.isTaken = true;
             s.openIn = WhichSong::a;
         }),
         "(Rename), (Overwrite)", "The song with this name is open in A."},
        {"a new title that it has in another folder, with versions to rename", with([](S& s) {
             s.folder = Folder::other;
             s.isVersionMode = s.hasNewTitle = s.isTaken = true;
             s.versionsToRename = 7;
             s.openIn = WhichSong::a;
         }),
         "Rename, (Overwrite)", "The song with this name is open in A."},
        {"a new title that it has in another folder, when Rename cannot work either", with([](S& s) {
             s.folder = Folder::other;
             s.hasNewTitle = s.isTaken = true;
             s.canRename = false;
             s.openIn = WhichSong::a;
         }),
         "(Rename), (Overwrite)", "The song with this name is open in A."},
        {"a new title for all versions, with one of them open in the other place", with([](S& s) {
             s.isVersionMode = s.hasNewTitle = true;
             s.versionsToRename = 7;
             s.versionOpenIn = WhichSong::b;
         }),
         "(Rename), Save new", "Another version is open in B."},
        {"a new song with the title of the song in the other place",
         {.folder = Folder::other, .isTaken = true, .openIn = WhichSong::a},
         "(Save), (Overwrite)", "The song with this name is open in A."},
        {"another folder", with([](S& s) { s.folder = Folder::other; }), "(Save), Save new"},
        {"another folder that has a song with this title",
         with([](S& s) {
             s.folder = Folder::other;
             s.isTaken = s.needsSaving = true;
         }),
         "Save, Overwrite"},
        {"another folder that has a song with the new title",
         with([](S& s) {
             s.folder = Folder::other;
             s.isTaken = s.hasNewTitle = true;
         }),
         "Rename, Overwrite"},
        {"other capitals, in another folder",
         with([](S& s) {
             s.folder = Folder::other;
             s.isSameName = s.hasNewTitle = true;
         }),
         "Rename, Save new"},
        {"the list of drives", with([](S& s) { s.folder = Folder::none; }), "(Save), (Save new)"},
        {"the list of drives, with a new title",
         with([](S& s) {
             s.folder = Folder::none;
             s.hasNewTitle = true;
         }),
         "Rename, (Save new)"},
        {"a new song", {.folder = Folder::other}, "Save, (Save new)"},
        {"a new song with a title that is taken", {.folder = Folder::other, .isTaken = true}, "(Save), Overwrite",
         isTaken},
        {"a new song without a title", {.problem = NameProblem::empty, .folder = Folder::other}, "(Save), (Save new)",
         "Type a title."},
        {"Version mode, and nothing has changed", with([](S& s) { s.isVersionMode = true; }),
         "(Save), Save New Version"},
        {"Version mode, and the song has changed", with([](S& s) { s.isVersionMode = s.needsSaving = true; }),
         "Save, Save New Version"},
        {"Version mode in the list of drives", with([](S& s) {
             s.isVersionMode = true;
             s.folder = Folder::none;
         }),
         "(Save), Save New Version"},
        {"Version mode in another folder", with([](S& s) {
             s.isVersionMode = true;
             s.folder = Folder::other;
         }),
         "(Save), Save new"},
        {"Version mode in another folder that has a song with this title", with([](S& s) {
             s.isVersionMode = s.isTaken = true;
             s.folder = Folder::other;
         }),
         "(Save), Overwrite"},
        {"Version mode, and another song is selected", with([](S& s) { s.isVersionMode = s.isOtherChosen = true; }),
         "(Save), Overwrite"},
        {"Version mode and a new song", {.folder = Folder::other, .isVersionMode = true}, "Save, (Save New Version)"},
        {"a new title for one version", with([](S& s) { s.isVersionMode = s.hasNewTitle = true; }),
         "Rename, Save new"},
        {"a new title for all versions", with([](S& s) {
             s.isVersionMode = s.hasNewTitle = true;
             s.versionsToRename = 7;
         }),
         "Rename, Save new", "Rename changes all 7 versions."},
        {"other capitals for all versions", with([](S& s) {
             s.isVersionMode = s.hasNewTitle = s.isSameName = true;
             s.versionsToRename = 7;
         }),
         "Rename, (Save new)", "Rename changes all 7 versions."},
        {"a new title that has versions", with([](S& s) {
             s.isVersionMode = s.hasNewTitle = true;
             s.versionsToRename = 7;
             s.sameSong = "Late bus";
         }),
         "(Rename), Save new", "There are already versions of Late bus here."},
        {"a new title that has versions, while another folder is shown", with([](S& s) {
             s.isVersionMode = s.hasNewTitle = true;
             s.folder = Folder::other;
             s.sameSong = "Late bus";
         }),
         "(Rename), Save new", "There are already versions of Late bus in the folder of your song."},
        {"a new title for versions whose files have to stay as they are", with([](S& s) {
             s.isVersionMode = s.hasNewTitle = true;
             s.versionsToRename = 7;
             s.canRename = false;
         }),
         "(Rename), Save new", "This song cannot be renamed now. Use Save new."},
    };
    for (const auto& each : cases) {
        CAPTURE(each.what);
        const auto buttons = saveButtonsFor(each.state);
        CHECK(namesOf(buttons) == each.buttons);
        CHECK(buttons.why == each.why);
    }
}

TEST_CASE("Save new keeps the old file and goes on with the new one")
{
    BusRig rig;
    CHECK(rig.buttons() == "(Save), (Save new)");
    rig.edit(133);
    rig.settle();
    CHECK(rig.buttons() == "Save, (Save new)");
    rig.typeTitle("Bus v2");
    CHECK(rig.buttons() == "Rename, Save new");

    rig.press(*rig.songWindow(), "Save new");
    CHECK(rig.desk.title() == "Bus v2");
    CHECK(rig.title().getText() == "Bus v2");
    CHECK(rig.savedAs("Bus v2").name == "Bus v2");
    CHECK(rig.savedAs("Bus v2").tempo == Tempo{133});
    CHECK(rig.savedAs("Bus").tempo != Tempo{133});
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
    CHECK(rig.desk.question() == nullptr);
    CHECK_FALSE(rig.windows->isOpen()); // Nobody has to look for the place in the system's window.
    CHECK(rig.buttons() == "(Save), (Save new)");
    REQUIRE(rig.songWindow() != nullptr);
}

TEST_CASE("a title that another song has turns Save new into Overwrite, which asks with both names")
{
    TwoInFolder rig;
    const auto savesBefore = rig.keeper->allSaves.size();
    rig.edit(133);
    rig.typeTitle("tram");
    CHECK(rig.buttons() == "(Rename), Overwrite");
    CHECK(rig.second().findColour(juce::TextButton::textColourOffId) == look::colour::ribbitRed);
    rig.press(*rig.songWindow(), "Overwrite");
    CHECK(rig.asked() ==
          "Replace " + questions::quoted("Tram") + " with your song " + questions::quoted("Bus") + "?");
    CHECK(rig.keeper->allSaves.size() == savesBefore);
    SUBCASE("Overwrite")
    {
        rig.answer("Overwrite");
        CHECK(rig.desk.title() == "Tram");
        CHECK(rig.savedAs("Tram").tempo == Tempo{133});
        CHECK(rig.savedAs("Tram").name == "Tram");
        CHECK(rig.savedAs("Bus").tempo != Tempo{133});
        CHECK_FALSE(rig.desk.hasUnsavedChanges());
        CHECK(rig.buttons() == "(Save), (Save new)");
        CHECK(rig.second().findColour(juce::TextButton::textColourOffId) == look::colour::text);
    }
    SUBCASE("Cancel")
    {
        rig.answer("Cancel");
        CHECK(rig.desk.title() == "Bus");
        CHECK(rig.keeper->allSaves.size() == savesBefore);
        CHECK(rig.desk.hasUnsavedChanges());
        CHECK(rig.title().getText() == "tram");
    }
}

TEST_CASE("beside another song that is selected, Save keeps the open one and Overwrite asks")
{
    TwoInFolder rig;
    rig.typeTitle("Bus v2");
    rig.chooseTram();
    CHECK(rig.buttons() == "(Save (Current)), Overwrite");
    rig.edit(133);
    rig.settle();
    CHECK(rig.buttons() == "Save (Current), Overwrite");
    rig.press(*rig.songWindow(), "Save (Current)");
    CHECK(rig.savedAs("Bus").tempo == Tempo{133});
    CHECK(rig.savedAs("Tram").tempo != Tempo{133});
    CHECK(rig.desk.title() == "Bus");

    rig.press(*rig.songWindow(), "Overwrite");
    const auto isLost = "The old " + questions::quoted("Tram") + " is lost then.\n";
    CHECK(rig.askedText().startsWith(isLost)); // And what the window says about a file that is no real song.
    CHECK(rig.askedText().length() > isLost.length());
    rig.answer("Cancel");
    CHECK(rig.savedAs("Tram").tempo != Tempo{133});

    rig.press(*rig.songWindow(), "Cancel");
    CHECK(rig.title().getText() == "Bus v2"); // What was typed is still there.
    CHECK(rig.buttons() == "Rename, Save new");
}

TEST_CASE("a song that was never saved goes into the folder that is shown, under its title")
{
    PageRig rig;
    rig.addSong("Tram");
    rig.openSongWindow();
    auto& title = test::find<juce::TextEditor>(*rig.songWindow(), "Title");
    const auto type = [&](const juce::String& text) {
        title.selectAll();
        title.insertTextAtCaret(text);
        rig.settle();
    };
    DeskRig::putOnDisk(rig.song("Tram"), "a song");
    rig.songBrowser()->refresh();
    rig.settle();
    type("Tram");
    CHECK_FALSE(PageRig::button(*rig.songWindow(), "Save").isEnabled());
    CHECK(PageRig::button(*rig.songWindow(), "Overwrite").isEnabled());
    type("Ferry");
    SUBCASE("with the button")
    {
        rig.press(*rig.songWindow(), "Save");
    }
    SUBCASE("with Return")
    {
        title.keyPressed(juce::KeyPress{juce::KeyPress::returnKey});
        rig.settle();
    }
    CHECK(rig.desk.file() == rig.song("Ferry"));
    CHECK_FALSE(rig.windows->isOpen());
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
}

TEST_CASE("a second press while the new file is being written saves into that file and asks nothing")
{
    PageRig rig;
    const auto isNew = [&] {
        SUBCASE("Save, for a song without a file")
        {
            return true;
        }
        SUBCASE("Save new")
        {
            rig.saveOpenSongAs("Bus");
        }
        return false;
    }();
    rig.openSongWindow();
    auto& title = test::find<juce::TextEditor>(*rig.songWindow(), "Title");
    title.selectAll();
    title.insertTextAtCaret("Ferry");
    rig.settle();
    const auto savesBefore = rig.keeper->allSaves.size();
    const auto press = [&] {
        PageRig::button(*rig.songWindow(), isNew ? "Save" : "Save new").onClick();
        rig.settle();
    };
    rig.keeper->holdsSavesBack = true;
    press();
    REQUIRE(rig.desk.isSaving());
    rig.edit(133);
    press();
    while (rig.desk.isSaving()) {
        rig.keeper->endSaveWell();
        rig.settle();
    }
    CHECK(rig.desk.question() == nullptr);
    CHECK_FALSE(rig.windows->isOpen());
    CHECK(rig.desk.file() == rig.song("Ferry"));
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
    CHECK(rig.keeper->files.at(pathTo(rig.song("Ferry"))).song.tempo == Tempo{133});
    for (auto save = savesBefore; save < rig.keeper->allSaves.size(); ++save)
        CHECK(rig.keeper->allSaves[save].file == pathTo(rig.song("Ferry")));
}

TEST_CASE("two presses ask only once when another program has just taken the name")
{
    BusRig rig;
    rig.typeTitle("Ferry");
    rig.keeper->holdsSavesBack = true;
    for (const int tempo : {77, 78}) {
        rig.edit(tempo);
        rig.second().onClick();
        rig.settle();
    }
    REQUIRE(rig.desk.isSaving());
    while (rig.desk.isSaving()) {
        rig.keeper->endSaveBadly(SaveTrouble::nameIsTaken);
        rig.settle();
    }
    CHECK(rig.asked().contains("There already is a file"));
    rig.answer("Cancel");
    CHECK(rig.desk.question() == nullptr);
    CHECK_FALSE(rig.windows->isOpen());
    CHECK_FALSE(rig.isInKeeper("Ferry"));
    CHECK(rig.desk.file() == rig.song("Bus"));
    CHECK(rig.desk.hasUnsavedChanges());
}

TEST_CASE("Save new puts the song into the folder that is shown, also with the same title")
{
    BusRig rig;
    const auto demos = rig.folders.songs.getChildFile("Demos");
    REQUIRE(demos.createDirectory().wasOk());
    rig.songBrowser()->goTo(pathTo(demos));
    rig.settle();
    CHECK(rig.buttons() == "(Save), Save new");
    rig.press(*rig.songWindow(), "Save new");
    CHECK(rig.desk.file() == demos.getChildFile("Bus.rib"));
    CHECK(rig.isInKeeper("Bus"));

    rig.songBrowser()->goTo({}); // Nobody can save there.
    rig.settle();
    rig.typeTitle("Bus v2");
    CHECK(rig.buttons().endsWith("(Save new)"));
}

TEST_CASE("Return in the title never renames or overwrites a song")
{
    TwoInFolder rig;
    const auto savesBefore = rig.keeper->allSaves.size();
    for (const auto* title : {"Bus v2", "Tram"}) {
        rig.typeTitle(title);
        rig.title().keyPressed(juce::KeyPress{juce::KeyPress::returnKey});
        rig.settle();
        CHECK(rig.desk.question() == nullptr);
        CHECK(rig.desk.title() == "Bus");
        CHECK(rig.title().getText() == title);
    }
    CHECK(rig.keeper->allSaves.size() == savesBefore);
}

TEST_CASE("a title is taken as the drive sees it, whatever its capitals are and however its accents are written")
{
    const auto text = [](const char* utf8) { return juce::String{juce::CharPointer_UTF8{utf8}}; };
    BusRig rig;
    DeskRig::putOnDisk(rig.song(text("Caf\xC3\xA9")), "a song");
    rig.songBrowser()->refresh();
    rig.settle();
    // The last one ends with an e and an accent of its own.
    for (const auto* title : {"CAF\xC3\x89", "caf\xC3\xA9", "Cafe\xCC\x81"}) {
        CAPTURE(title);
        rig.typeTitle(text(title));
        CHECK(rig.buttons() == "(Rename), Overwrite");
    }
    rig.typeTitle("Cafe"); // Without its accent, it is another name.
    CHECK(rig.buttons() == "Rename, Save new");

    rig.typeTitle(text("\xC3\x89t\xC3\xA9"));
    rig.press(*rig.songWindow(), "Rename");
    rig.typeTitle(text("\xC3\xA9T\xC3\x89"));
    CHECK(rig.buttons() == "Rename, (Save new)"); // Its own name, with other capitals.
}

TEST_CASE("signs that no file name can have do not get into a title")
{
    BusRig rig;
    rig.typeTitle("a/b\\c:d*e?f\"g<h>i|j");
    CHECK(rig.title().getText() == "abcdefghij");
}

TEST_CASE("real files: Save new and Overwrite change one file each, and Cancel none")
{
    const TwoSongs songs;
    const test::DoubleClickTime time{0}; // For that long, the page takes no click after a question.
    SongWindowRig rig{songs.folders, songs.bus};
    const auto busBefore = test::contentOf(songs.bus), tramBefore = test::contentOf(songs.tram);
    auto& title = test::find<juce::TextEditor>(*rig.songWindow(), "Title");
    const auto type = [&](const juce::String& text) {
        title.selectAll();
        title.insertTextAtCaret(text);
        rig.settle();
    };
    const auto isDone = [&] { return !rig.desk.isSaving() && !rig.desk.hasUnsavedChanges(); };
    rig.edit(150);

    type("Bus v2");
    rig.click(rig.button("Save new"));
    REQUIRE(rig.waitUntil([&] { return rig.desk.title() == "Bus v2" && isDone(); }));
    CHECK(test::contentOf(songs.bus) == busBefore);
    CHECK(test::contentOf(songs.tram) == tramBefore);
    rig.settle();
    const auto newSong = songs.bus.getSiblingFile("Bus v2.rib");
    const auto newBefore = test::contentOf(newSong);

    rig.edit(160);
    type("Tram");
    rig.click(rig.button("Overwrite"));
    rig.answer("Cancel");
    rig.settle(); // The question is gone.
    CHECK(test::contentOf(songs.tram) == tramBefore);
    rig.click(rig.button("Overwrite"));
    rig.answer("Overwrite");
    REQUIRE(rig.waitUntil([&] { return rig.desk.file() == songs.tram && isDone(); }));
    CHECK(test::contentOf(songs.tram) != tramBefore);
    CHECK(test::contentOf(songs.bus) == busBefore);
    CHECK(test::contentOf(newSong) == newBefore);
}

TEST_CASE("real files: the first song is saved although nobody has made the folder Songs yet")
{
    const test::TemporaryFolder disk;
    auto folders = disk.appFolders();
    folders.songs = disk.folder.getChildFile("RibBit/Songs");
    SongWindowRig rig{folders};
    rig.edit(150);
    rig.settle();
    REQUIRE_FALSE(folders.songs.getParentDirectory().exists()); // To look at it does not make it.

    rig.click(rig.button("Save"));
    const auto song = folders.songs.getChildFile("New song.rib");
    // The song has its file a moment before its recovery copies are gone, and until then it counts as unsaved.
    const auto isSaved = [&] { return rig.desk.file() == song && !rig.desk.hasUnsavedChanges(); };
    CHECK(rig.waitUntil([&] { return rig.desk.question() != nullptr || isSaved(); }));
    CHECK(isSaved());
    CHECK(rig.desk.question() == nullptr);
    CHECK_FALSE(rig.windows->isOpen());
    CHECK(song.existsAsFile());
}

TEST_CASE("real files: a second press while the first one still saves asks nothing, and the last change is saved")
{
    for (const bool isNew : {true, false}) {
        CAPTURE(isNew);
        const TwoSongs songs;
        SongWindowRig rig{songs.folders, isNew ? juce::File{} : songs.bus};
        auto& title = test::find<juce::TextEditor>(*rig.songWindow(), "Title");
        title.selectAll();
        title.insertTextAtCaret("Ferry");
        rig.settle();
        auto& button = rig.button(isNew ? "Save" : "Save new");
        button.onClick();
        REQUIRE(rig.waitUntil([&] { return rig.desk.isSaving(); })); // The window hears of the end only later.
        rig.edit(77);
        button.onClick();
        CHECK(rig.waitUntil([&] { return !rig.desk.isSaving() && !rig.desk.hasUnsavedChanges(); }));
        CHECK(rig.desk.question() == nullptr);
        const auto ferry = songs.bus.getSiblingFile("Ferry.rib");
        CHECK(rig.desk.file() == ferry);
        CHECK(songIn(ferry).tempo == Tempo{77});
    }
}

TEST_CASE("real files: Save new with another title while the first one still saves makes both files")
{
    const TwoSongs songs;
    const auto busBefore = test::contentOf(songs.bus);
    SongWindowRig rig{songs.folders, songs.bus};
    const auto folder = pathTo(songs.folders.songs);
    rig.edit(150);
    rig.desk.saveNew(folder, "Bus v2");
    REQUIRE(rig.waitUntil([&] { return rig.desk.isSaving(); }));
    rig.edit(77);
    rig.desk.saveNew(folder, "Bus v3");
    CHECK(rig.waitUntil([&] { return !rig.desk.isSaving() && !rig.desk.hasUnsavedChanges(); }));
    CHECK(rig.desk.question() == nullptr);
    CHECK(rig.desk.title() == "Bus v3");
    CHECK(songIn(songs.bus.getSiblingFile("Bus v2.rib")).tempo == Tempo{150});
    CHECK(songIn(songs.bus.getSiblingFile("Bus v3.rib")).tempo == Tempo{77});
    CHECK(test::contentOf(songs.bus) == busBefore);
}

TEST_CASE("real files: Save new makes no other folder than the app's own Songs")
{
    const TwoSongs songs;
    const auto band = songs.folders.songs.getChildFile("Band");
    REQUIRE(band.createDirectory().wasOk());
    SongWindowRig rig{songs.folders, songs.bus};
    rig.songWindow()->songBrowser().goTo(pathTo(band));
    rig.settle();
    REQUIRE(band.deleteRecursively()); // By another program.

    rig.click(rig.button("Save new"));
    rig.waitForQuestion();
    CHECK(rig.desk.question()->title.contains("was not saved"));
    CHECK_FALSE(band.exists());
    CHECK(rig.desk.file() == songs.bus);
}

#if JUCE_MAC
TEST_CASE("real files: Songs on a drive that was taken out is not made anew")
{
    const test::TemporaryFolder disk;
    const auto folders = disk.appFolders();
    REQUIRE(folders.songs.createDirectory().wasOk());
    SongWindowRig rig{folders};
    rig.edit(150);
    rig.settle();
    REQUIRE(folders.songs.deleteFile());
    const auto onStick = std::filesystem::path{"/Volumes/A stick that is not there/Songs"};
    std::filesystem::create_directory_symlink(onStick, pathTo(folders.songs));

    rig.click(rig.button("Save"));
    rig.waitForQuestion();
    CHECK(rig.desk.question()->title.contains("was not saved"));
    CHECK(folders.songs.isSymbolicLink());
    CHECK_FALSE(folders.songs.exists());
    CHECK(rig.desk.hasUnsavedChanges());
}
#endif

TEST_CASE("real files: after the open song was moved, Save goes along and Save new goes into the folder that is shown")
{
    const TwoSongs songs;
    const auto drafts = songs.folders.songs.getChildFile("Drafts");
    REQUIRE(drafts.createDirectory().wasOk());
    SongWindowRig rig{songs.folders, songs.bus};
    const auto isSavedIn = [&](const juce::File& file) {
        return rig.waitUntil(
            [&] { return rig.desk.file() == file && !rig.desk.isSaving() && !rig.desk.hasUnsavedChanges(); });
    };
    rig.edit(150);
    auto& browser = rig.songWindow()->songBrowser();
    const auto row = [&](const juce::String& name) {
        const auto found = std::ranges::find(browser.rows(), name, &SongBrowser::Row::name);
        REQUIRE(found != browser.rows().end());
        return *found;
    };
    browser.moveSong(row("Bus"), row("Drafts"));
    rig.settle();
    const auto moved = drafts.getChildFile("Bus.rib");
    REQUIRE(rig.desk.file() == moved);

    rig.click(rig.button("Save"));
    REQUIRE(isSavedIn(moved));
    CHECK_FALSE(songs.bus.exists());
    rig.settle();
    const auto saved = test::contentOf(moved);

    rig.edit(160);
    rig.settle();
    rig.click(rig.button("Save new"));
    CHECK(isSavedIn(songs.bus));
    CHECK(rig.desk.question() == nullptr);
    CHECK(test::contentOf(moved) == saved);
}
