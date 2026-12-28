// Version mode of the SONG window: all versions of a song are one entry. The files are real.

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
            if (auto* label = dynamic_cast<juce::Label*>(child); label != nullptr && label->isVisible())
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

TEST_CASE("Version mode: with an older version open, its entry is the open song")
{
    const SongsWithVersions songs;
    VersionPage rig{songs, "Night bus v3"};
    CHECK(rig.entries()[3] == "Night bus, 7 versions, v3 open, newest v7");
    CHECK(rig.chosen() == "Night bus");
    CHECK(rig.title().getText() == "Night bus v3");
    CHECK_FALSE(rig.title().isReadOnly());
    CHECK(rig.button("Open").isEnabled()); // For the newest one.
    CHECK_FALSE(rig.button("Delete").isEnabled());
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

TEST_CASE("Version mode: all versions are moved, also with the open one")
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
