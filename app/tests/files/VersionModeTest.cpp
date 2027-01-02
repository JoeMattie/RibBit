// Version mode of the SONG window: all versions of a song are one entry. The files are real.

#include "../DoubleClickTime.h"
#include "OtherSongRig.h"
#include "files/MovedNote.h"
#include "shell/Picture.h"

using namespace iconsequence;
using test::contentOf;
using test::RealRig;

namespace {
constexpr int versions = 7;

juce::String nameOf(int version, const juce::String& title = "Night bus")
{
    return title + " v" + juce::String{version};
}

// Seven versions of Night bus, two of Tram, and Lake, which has only one. The oldest files of Night bus are those with
// the lowest numbers, but somebody has saved the third one again since.
struct SongsWithVersions {
    SongsWithVersions()
    {
        REQUIRE(drafts.createDirectory().wasOk());
        RealRig rig{folders};
        const auto make = [&](const juce::String& name, int tempo, int daysAgo) {
            rig.edit(tempo);
            rig.saveIn(song(name));
            test::TwoSongs::setDaysOld(song(name), daysAgo);
        };
        for (int version = 1; version <= versions; ++version)
            make(nameOf(version), 100 + version, version == 3 ? 1 : 20 - version);
        make("Tram v1", 121, 6);
        make("Tram v2", 122, 5);
        make("Lake", 130, 4);
    }

    juce::File song(const juce::String& name) const { return folders.songs.getChildFile(name + ".rib"); }
    juce::File draft(const juce::String& name) const { return drafts.getChildFile(name + ".rib"); }

    // Every song in the folder and below, by its place there.
    std::map<juce::String, juce::MemoryBlock> all() const
    {
        std::map<juce::String, juce::MemoryBlock> found;
        for (const auto& file : folders.songs.findChildFiles(juce::File::findFiles, true, "*.rib"))
            found[file.getRelativePathFrom(folders.songs).replaceCharacter('\\', '/').dropLastCharacters(4)] =
                contentOf(file);
        return found;
    }

    const test::TemporaryFolder disk;
    const AppFolders folders = disk.appFolders();
    const juce::File drafts = folders.songs.getChildFile("Drafts");
};

struct VersionPage : test::SongWindowRig {
    VersionPage(const SongsWithVersions& songs, const juce::String& toOpen)
        : SongWindowRig(songs.folders, songs.song(toOpen))
    {
        click(button("Version mode"));
    }

    // Such as "Tram, 2 versions", without the date.
    juce::StringArray entries()
    {
        juce::StringArray all;
        for (int row = 1; row < list().getListBoxModel()->getNumRows(); ++row) {
            const auto text = list().getListBoxModel()->getNameForRow(row);
            const auto afterDate = text.fromFirstOccurrenceOf(", saved ", false, false);
            const auto mark = afterDate.fromFirstOccurrenceOf(",", true, false);
            all.add(text.upToFirstOccurrenceOf(", saved ", false, false) + mark);
        }
        return all;
    }
    const SongBrowser::Row& entry(const juce::String& name)
    {
        const auto& rows = songWindow()->songBrowser().rows();
        const auto found = std::ranges::find(rows, name, &SongBrowser::Row::name);
        REQUIRE_MESSAGE(found != rows.end(), "There is no entry called ", name);
        return *found;
    }
    void chooseEntry(const juce::String& name)
    {
        songWindow()->songBrowser().choose(std::filesystem::path{entry(name).path});
        settle();
    }
    juce::String chosen()
    {
        const auto* row = songWindow()->songBrowser().chosen();
        return row != nullptr ? row->name : juce::String{};
    }

    juce::TextEditor& title() { return test::find<juce::TextEditor>(*songWindow(), "Title"); }
    void typeTitle(const juce::String& text)
    {
        title().selectAll();
        title().insertTextAtCaret(text);
        settle();
    }
    // Both buttons that save, such as "Rename, (Save new)". A grey one is in brackets.
    juce::String buttons()
    {
        juce::StringArray shown;
        for (auto* child : songWindow()->getChildren())
            if (auto* each = dynamic_cast<juce::TextButton*>(child))
                if (const auto text = each->getButtonText(); text == "Rename" || text == "Overwrite" ||
                                                             (text.startsWith("Save") && text != "Save picture"))
                    shown.add(each->isEnabled() ? text : "(" + text + ")");
        return shown.joinIntoString(", ");
    }
    void press(const juce::String& text)
    {
        auto& pressed = button(text);
        REQUIRE(pressed.isEnabled());
        pressed.onClick();
    }
    void finish()
    {
        settle();
        REQUIRE(waitUntil([this] { return !desk.isLookingAtDisk() && !desk.isSaving() && !desk.isChangingFiles(); }));
        settle();
    }
    juce::String asked() { return desk.question() != nullptr ? desk.question()->title : juce::String{}; }
    juce::String message()
    {
        juce::StringArray shown;
        for (auto* child : songWindow()->getChildren())
            if (auto* label = dynamic_cast<juce::Label*>(child);
                label != nullptr && label->isVisible() && label->getName() != "Default template")
                shown.add(label->getText());
        return shown.joinIntoString("\n");
    }
    juce::String note()
    {
        const auto& shown = *test::partOf<MovedNote>(*songWindow());
        return shown.isVisible() ? shown.getTitle() : juce::String{};
    }
};
} // namespace

TEST_CASE("Version mode: a song with all its versions is one entry, and only the mode makes it so")
{
    const SongsWithVersions songs;
    VersionPage rig{songs, "Lake"};
    CHECK(rig.entries() == juce::StringArray{"Drafts, folder", "Lake, open now", "Tram, 2 versions",
                                             "Night bus, 7 versions"});
    SUBCASE("RibBit remembers it")
    {
        rig.click(rig.button("Close"));
        rig.openSongWindow();
        CHECK(rig.button("Version mode").getToggleState());
        CHECK(rig.entries().size() == 4);
    }
    SUBCASE("off, each file is a song as before")
    {
        rig.click(rig.button("Version mode"));
        CHECK(rig.entries() == juce::StringArray{"Drafts, folder", "Night bus v3", "Lake, open now", "Tram v2",
                                                 "Tram v1", "Night bus v7", "Night bus v6", "Night bus v5",
                                                 "Night bus v4", "Night bus v2", "Night bus v1"});
        CHECK(rig.buttons() == "(Save), (Save new)");
        rig.click(rig.button("Close"));
        rig.openSongWindow();
        CHECK_FALSE(rig.button("Version mode").getToggleState());
    }
}

TEST_CASE("Version mode: an entry says which of its versions is open in which place")
{
    const SongsWithVersions songs;
    VersionPage rig{songs, "Night bus v3"};
    const auto openInB = [&](const juce::String& name) {
        rig.desk.show(WhichSong::b);
        rig.open(songs.song(name));
        test::deliverMessages();
        rig.openSongWindow();
        CHECK(rig.desk.songInView() == WhichSong::b);
    };
    const auto showA = [&] {
        rig.desk.show(WhichSong::a);
        rig.settle();
        CHECK(rig.chosen() == "Night bus");
    };
    SUBCASE("one song in each")
    {
        openInB("Tram v2");
        CHECK(rig.entries()[2] == "Tram, 2 versions, open now");
        CHECK(rig.entries()[3] == "Night bus, 7 versions, v3 open in X, newest v7");
        rig.chooseEntry("Night bus"); // Overwrite writes into v7, and Delete leaves v3 out.
        CHECK(rig.buttons() == "(Save (Current)), Overwrite");
        CHECK(rig.button("Delete").isEnabled());
        showA();
        CHECK(rig.entries()[2] == "Tram, 2 versions, open in Y");
        CHECK(rig.entries()[3] == "Night bus, 7 versions, v3 open, newest v7");
        rig.chooseEntry("Tram"); // Its newest version is the one in Y.
        CHECK(rig.buttons() == "(Save (Current)), (Overwrite)");
        CHECK(rig.button("Delete").isEnabled());
    }
    SUBCASE("two versions of one song")
    {
        openInB("Night bus v7");
        CHECK(rig.entries()[3] == "Night bus, 7 versions, open now, v3 in X");
        showA();
        CHECK(rig.entries()[3] == "Night bus, 7 versions, v3 open, v7 in Y");
    }
}

TEST_CASE("Version mode: Rename is grey while it would also rename the version in the other place, and says so")
{
    const SongsWithVersions songs;
    VersionPage rig{songs, "Night bus v3"};
    rig.desk.show(WhichSong::b);
    rig.open(songs.song("Night bus v7"));
    test::deliverMessages();
    rig.desk.show(WhichSong::a);
    rig.openSongWindow();
    rig.typeTitle("Late bus v3");
    CHECK(rig.buttons() == "(Rename), Save new");
    CHECK(rig.message() == "Another version is open in Y.");
    rig.typeTitle("Night bus v12"); // Only for the one in view.
    CHECK(rig.buttons() == "Rename, Save new");
    CHECK(rig.message().isEmpty());
    rig.typeTitle("Late bus v3");
    rig.desk.show(WhichSong::b);
    rig.open(songs.song("Tram v2"));
    test::deliverMessages();
    rig.desk.show(WhichSong::a);
    rig.openSongWindow();
    rig.typeTitle("Late bus v3");
    CHECK(rig.buttons() == "Rename, Save new");
    CHECK(rig.message() == "Rename changes all 7 versions.");
}

TEST_CASE("Version mode: with an older version open, its entry is the open song, and the next version is a new file")
{
    const SongsWithVersions songs;
    const auto before = songs.all();
    VersionPage rig{songs, "Night bus v3"};
    CHECK(rig.entries()[3] == "Night bus, 7 versions, v3 open, newest v7");
    CHECK(rig.chosen() == "Night bus");
    CHECK(rig.title().getText() == "Night bus v3");
    CHECK_FALSE(rig.title().isReadOnly());
    CHECK(rig.button("Open").isEnabled()); // For the newest one.
    CHECK_FALSE(rig.button("Delete").isEnabled());
    CHECK(rig.buttons() == "(Save), Save New Version");

    SUBCASE("with a change")
    {
        rig.edit(150);
        rig.settle();
        CHECK(rig.buttons() == "Save, Save New Version");
    }
    SUBCASE("with nothing to save") {}
    SUBCASE("while another program has saved one more")
    {
        REQUIRE(songs.song("Lake").copyFileTo(songs.song("Night bus v8")));
        rig.press("Save New Version");
        REQUIRE(rig.waitUntil([&] { return rig.desk.file() == songs.song("Night bus v9"); }));
        CHECK(contentOf(songs.song("Night bus v8")) == before.at("Lake"));
        return;
    }
    SUBCASE("while somebody chooses another folder")
    {
        rig.songWindow()->songBrowser().goTo(pathTo(songs.drafts));
        rig.settle();
        CHECK(rig.buttons() == "(Save), Save new"); // A copy there, as without the mode.
        rig.songWindow()->songBrowser().goHome();
        rig.settle();
    }
    const auto tempo = rig.tempo();
    rig.press("Save New Version");
    rig.press("Save New Version"); // A double click makes one.
    REQUIRE(rig.waitUntil([&] { return rig.desk.file() == songs.song("Night bus v8"); }));
    rig.finish();
    CHECK(rig.tempo() == tempo);
    CHECK(rig.waitUntil([&] { return !rig.desk.hasUnsavedChanges(); })); // Its recovery copies go first.
    CHECK(rig.desk.question() == nullptr);
    CHECK(rig.title().getText() == "Night bus v8");
    CHECK(rig.entries()[1] == "Night bus, 8 versions, open now");
    CHECK_FALSE(rig.button("Open").isEnabled());
    auto after = songs.all();
    CHECK(after.erase("Night bus v8") == 1);
    CHECK((after == before)); // Night bus v3 as well, as it was last saved.
}

TEST_CASE("Version mode: a double click on Save New Version or Save new makes one file, also when it is quickly saved")
{
    for (const bool isNewSong : {false, true}) { // Its button is Save new, and Save New Version after the first click.
        CAPTURE(isNewSong);
        const SongsWithVersions songs;
        VersionPage rig{songs, "Night bus v3"};
        constexpr int longest = 1000; // That RibBit takes for a double click.
        const test::DoubleClickTime time{longest};
        bool wasQuick = false;
        for (int tries = 0; tries < 5 && !wasQuick; ++tries) { // This computer can be too busy for the second click.
            rig.waitUntil([] { return false; }, tries == 0 ? 0 : longest);
            if (isNewSong)
                rig.typeTitle("Ferry " + juce::String::repeatedString("o", tries + 1));
            const auto before = rig.desk.file();
            const auto pressedAt = juce::Time::getMillisecondCounter();
            rig.press(isNewSong ? "Save new" : "Save New Version");
            REQUIRE(rig.waitUntil([&] {
                return rig.desk.file() != before && !rig.desk.isSaving() &&
                       rig.buttons().endsWith(", Save New Version");
            }));
            const auto newest = rig.desk.file();
            rig.press("Save New Version");
            wasQuick = juce::Time::getMillisecondCounter() - pressedAt < static_cast<juce::uint32>(longest);
            rig.finish();
            if (wasQuick)
                CHECK(rig.desk.file() == newest);
        }
        REQUIRE(wasQuick);
        const auto newest = rig.desk.file();
        juce::MouseEvent::setDoubleClickTimeout(0); // As if that time had gone by.
        rig.press("Save New Version");
        CHECK(rig.waitUntil([&] { return rig.desk.file() != newest; }));
        rig.finish();
    }
}

TEST_CASE("Version mode: when somebody takes the next name at the last moment, the one after it is saved")
{
    const SongsWithVersions songs;
    const auto next = songs.song("Night bus v8");
    RealRig rig{songs.folders, {}, [next](test::DiskWithOthers& disk) {
                    disk.beforeRename = [next](const auto&, const auto& to) -> std::optional<DiskResult> {
                        if (to.filename() == pathTo(next).filename() && !next.exists())
                            juce::ignoreUnused(next.replaceWithText("theirs"));
                        return std::nullopt;
                    };
                }};
    rig.open(songs.song("Night bus v3"));
    rig.desk.saveNewVersion();
    CHECK(rig.waitUntil([&] { return rig.desk.file() == songs.song("Night bus v9"); }));
    CHECK(rig.desk.question() == nullptr);
    CHECK(next.loadFileAsString() == "theirs");
    CHECK(rig.waitUntil([&] { return !rig.desk.isSaving() && !rig.desk.hasUnsavedChanges(); }));
}

TEST_CASE("Version mode: a song that was never saved has no next version")
{
    const SongsWithVersions songs;
    test::SongWindowRig rig{songs.folders};
    rig.click(rig.button("Version mode"));
    CHECK_FALSE(rig.button("Save New Version").isEnabled());
}

TEST_CASE("Version mode: Open goes from an older version to the newest, and the question has both names")
{
    const SongsWithVersions songs;
    VersionPage rig{songs, "Night bus v3"};
    rig.edit(150);
    rig.settle();
    rig.press("Open");
    rig.waitForQuestion();
    CHECK(rig.asked().contains(questions::quoted("Night bus v3")));
    CHECK(rig.desk.question()->text.contains(questions::quoted("Night bus v7")));
    rig.answer("Lose changes");
    REQUIRE(rig.waitUntil([&] { return rig.desk.file() == songs.song("Night bus v7"); }));
    CHECK(rig.tempo() == Tempo{107});
}

TEST_CASE("Version mode: Overwrite puts the song into the newest version of another one, and into no other file")
{
    const SongsWithVersions songs;
    auto before = songs.all();
    VersionPage rig{songs, "Night bus v3"};
    rig.chooseEntry("Tram");
    CHECK(rig.title().getText() == "Tram v2");
    CHECK(rig.buttons() == "(Save (Current)), Overwrite");
    rig.press("Overwrite");
    rig.waitForQuestion();
    CHECK(rig.asked() ==
          "Replace " + questions::quoted("Tram v2") + " with your song " + questions::quoted("Night bus v3") + "?");
    CHECK((songs.all() == before));
    rig.answer("Overwrite");
    REQUIRE(rig.waitUntil([&] { return rig.desk.file() == songs.song("Tram v2"); }));
    rig.finish();
    auto after = songs.all();
    CHECK((after.at("Tram v2") != before.at("Tram v2")));
    after.erase("Tram v2");
    before.erase("Tram v2");
    CHECK((after == before));
}

TEST_CASE("Version mode: Delete names every version, and one that comes later stays")
{
    const SongsWithVersions songs;
    auto expected = songs.all();
    std::vector<juce::File> recycled;
    VersionPage rig{songs, "Night bus v3"};
    rig.recycleBin = [&](const juce::File& file) {
        recycled.push_back(file);
        return file.deleteFile();
    };
    rig.chooseEntry("Tram");
    rig.press("Delete");
    rig.waitForQuestion();
    CHECK(rig.desk.question()->lines == juce::StringArray{"Tram v1.rib", "Tram v2.rib"});
    REQUIRE(songs.song("Lake").copyFileTo(songs.song("Tram v3")));
    rig.answer("Delete");
    rig.finish();
    CHECK(recycled == std::vector{songs.song("Tram v1"), songs.song("Tram v2")});
    expected.erase("Tram v1");
    expected.erase("Tram v2");
    expected["Tram v3"] = expected.at("Lake");
    CHECK((songs.all() == expected));
    CHECK(rig.entries().contains("Tram")); // The one that came, which is a song with one version.
}

TEST_CASE("Version mode: all versions are moved, also with the open one, and can be renamed from where they were")
{
    const SongsWithVersions songs;
    const auto before = songs.all();
    VersionPage rig{songs, "Night bus v3"};
    auto& browser = rig.songWindow()->songBrowser();
    const auto move = [&] {
        browser.moveSong(rig.entry("Night bus"), rig.entry("Drafts"));
        rig.finish();
    };
    SUBCASE("one of the names is taken there")
    {
        REQUIRE(songs.song("Lake").copyFileTo(songs.draft("Night bus v5")));
        move();
        CHECK(rig.note() == "Drafts already has a song named Night bus v5. Nothing was moved.");
        REQUIRE(songs.draft("Night bus v5").deleteFile());
        CHECK((songs.all() == before));
        return;
    }
    move();
    CHECK(rig.note() == "Night bus (7 versions) is in Drafts now.");
    CHECK(rig.entries() == juce::StringArray{"Drafts, folder", "Lake", "Tram, 2 versions"});
    CHECK(rig.chosen().isEmpty());
    CHECK(rig.desk.file() == songs.draft("Night bus v3"));
    std::map<juce::String, juce::MemoryBlock> expected;
    for (const auto& [name, content] : before)
        expected[name.startsWith("Night bus") ? "Drafts/" + name : name] = content;
    CHECK((songs.all() == expected));

    // The list still shows the old folder. The versions are those beside the song.
    rig.typeTitle("Late bus v3");
    rig.press("Rename");
    REQUIRE(rig.waitUntil([&] { return rig.desk.file() == songs.draft("Late bus v3"); }));
    rig.finish();
    const auto after = songs.all();
    for (int version = 1; version <= versions; ++version) {
        CAPTURE(version);
        CHECK_FALSE(after.contains("Drafts/" + nameOf(version)));
        CHECK(after.contains("Drafts/" + nameOf(version, "Late bus")));
    }
    CHECK(after.size() == before.size());
}

TEST_CASE("Version mode: new words in the title are for all versions, and a new number is for one")
{
    const SongsWithVersions songs;
    const auto before = songs.all();
    VersionPage rig{songs, "Night bus v3"};
    const auto rename = [&](const juce::String& title) {
        rig.typeTitle(title);
        CHECK(rig.buttons().startsWith("Rename, "));
        rig.press("Rename");
        REQUIRE(rig.waitUntil([&] { return rig.desk.file() == songs.song(title); }));
        rig.finish();
        CHECK(rig.desk.question() == nullptr);
    };
    // What each file is called afterwards. The open one is written again, so its content can be another one.
    std::map<juce::String, juce::String> newNames;
    SUBCASE("new words")
    {
        rename("Late bus v3");
        for (int version = 1; version <= versions; ++version)
            newNames[nameOf(version)] = nameOf(version, "Late bus");
        CHECK(rig.entries().contains("Late bus, 7 versions, v3 open, newest v7"));
    }
    SUBCASE("a new number")
    {
        rename("Night bus v12");
        newNames[nameOf(3)] = nameOf(12);
        CHECK(rig.entries().contains("Night bus, 7 versions, open now"));
    }
    SUBCASE("both")
    {
        rename("Late bus v12");
        newNames[nameOf(3)] = nameOf(12, "Late bus");
        CHECK(rig.entries().contains("Night bus, 6 versions"));
        CHECK(rig.entries().contains("Late bus, open now"));
    }
    const auto after = songs.all();
    CHECK(after.size() == before.size());
    for (const auto& [name, content] : before) {
        CAPTURE(name);
        const auto newName = newNames.contains(name) ? newNames.at(name) : name;
        REQUIRE(after.contains(newName));
        CHECK((name == nameOf(3) || after.at(newName) == content));
    }
}

TEST_CASE("Version mode: no new title makes one song of two")
{
    const SongsWithVersions songs;
    VersionPage rig{songs, "Night bus v3"};
    rig.typeTitle("Tram v3"); // No file has this name.
    CHECK(rig.buttons() == "(Rename), Save new");
    rig.typeTitle("Lake v3");
    CHECK(rig.buttons() == "(Rename), Save new");
    rig.typeTitle("Night bus v3");
    CHECK(rig.buttons() == "(Save), Save New Version");
    rig.click(rig.button("Version mode"));
    rig.typeTitle("Tram v3"); // Without the mode, only the name of this one file counts.
    CHECK(rig.buttons() == "Rename, Save new");
}

TEST_CASE("Version mode: when the newest version is damaged, a sentence says how to open an older one")
{
    const SongsWithVersions songs;
    REQUIRE(songs.song("Tram v2").replaceWithText("no song"));
    REQUIRE(songs.song("Lake").replaceWithText("no song"));
    const juce::String hint = "Turn off Version mode to open an older version.";
    VersionPage rig{songs, "Night bus v3"};
    rig.chooseEntry("Tram");
    CHECK(rig.message().endsWith(hint));
    rig.click(rig.button("Version mode"));
    CHECK(rig.chosen() == "Tram v2"); // The file that the entry stood for.
    CHECK(rig.message().isNotEmpty());
    CHECK_FALSE(rig.message().contains(hint));
    rig.click(rig.button("Version mode"));
    CHECK(rig.chosen() == "Tram");
    rig.chooseEntry("Lake");
    CHECK_FALSE(rig.message().contains(hint)); // There is no older one.
}

// Draws the window when this names a folder:
//   ICONSEQUENCE_PICTURES=/tmp/pictures app_files_tests -tc="pictures of Version mode"
TEST_CASE("pictures of Version mode")
{
    const auto folder = juce::SystemStats::getEnvironmentVariable("ICONSEQUENCE_PICTURES", {});
    if (folder.isEmpty())
        return;
    look::AppLookAndFeel style;
    juce::LookAndFeel::setDefaultLookAndFeel(&style);
    {
        const SongsWithVersions songs;
        VersionPage rig{songs, "Night bus v3"};
        const auto save = [&](const juce::String& name) {
            for (const juce::Point size : {juce::Point{960, 600}, juce::Point{1280, 800}}) {
                rig.window.setSize(size.x, size.y); // Or a click could land beside it.
                rig.page.setSize(size.x, size.y);
                for (int time = 0; time < 2; ++time) { // The first one asks for the icons.
                    rig.settle();
                    REQUIRE(rig.waitUntil([&] { return !rig.songWindow()->songGallery().isWorking(); }));
                    const auto file = juce::File{folder}.getChildFile(name + "-" + juce::String{size.x} + ".png");
                    CHECK(savePicture(rig.page, file).wasOk());
                }
            }
        };
        rig.edit(150);
        rig.settle();
        save("versions-list-older-open");
        rig.typeTitle("Late bus v3");
        save("versions-list-rename-all");
        rig.typeTitle("Tram v3");
        save("versions-list-rename-grey");
        rig.typeTitle("Night bus v3");
        rig.chooseEntry("Tram");
        save("versions-list-other");
        rig.click(rig.button("Gallery"));
        REQUIRE(rig.songWindow()->songGallery().isShowing());
        save("versions-gallery");
        rig.click(rig.button("Version mode"));
        save("versions-gallery-off");
        rig.click(rig.button("Version mode"));
        rig.click(rig.button("List"));
        rig.press("Delete"); // At the end, because the page takes no clicks for a moment after a question.
        rig.waitForQuestion();
        save("versions-delete");
    }
    juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
}
