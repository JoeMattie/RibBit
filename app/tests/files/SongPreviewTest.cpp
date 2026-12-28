#include "OtherSongRig.h"
#include "files/SongPreview.h"
#include "shell/Picture.h"

using namespace iconsequence;
using test::contentOf, test::OtherChosen, test::SongWindowRig, test::TwoSongs;
using Path = std::filesystem::path;

namespace {
const juce::String reading = juce::String::fromUTF8("Reading\xe2\x80\xa6");
const juce::String noAnswer = "This drive does not answer. You can go on with another folder.";
const juce::String unsaved = "Your open song has unsaved changes.";
const juce::KeyPress escape{juce::KeyPress::escapeKey};
const juce::KeyPress saveKey{'s', test::command, 0};

SeenSong lookAt(Disk& disk, const juce::File& file)
{
    return lookAtSong(disk, pathTo(file), soundRulesOf(controlTable()));
}

SongBrowser::Row rowOf(const juce::File& song)
{
    return {.kind = SongBrowser::Row::Kind::song, .path = pathTo(song), .name = song.getFileNameWithoutExtension()};
}

juce::File example(const juce::String& name)
{
    return juce::File{SONGFILE_FORMAT_TESTS}.getChildFile(name);
}

template <typename Test>
bool waitUntil(Test test, int milliseconds = 10'000)
{
    const auto end = juce::Time::getMillisecondCounter() + static_cast<juce::uint32>(milliseconds);
    while (!test() && juce::Time::getMillisecondCounter() < end) {
        test::deliverMessages();
        juce::Thread::sleep(1);
    }
    return test();
}

struct PreviewRig : SongWindowRig {
    using SongWindowRig::SongWindowRig;

    juce::TextEditor& field(const juce::String& title) { return test::find<juce::TextEditor>(*songWindow(), title); }
    // As they are shown, with a slash between them.
    juce::String info()
    {
        return field("Title").getText() + " / " + field("Author").getText();
    }
    bool canType()
    {
        return !field("Title").isReadOnly() && !field("Author").isReadOnly();
    }
    juce::String message()
    {
        for (auto* child : songWindow()->getChildren())
            if (auto* label = dynamic_cast<juce::Label*>(child); label != nullptr && label->isVisible())
                return label->getText();
        return {};
    }
    bool saysUnsaved()
    {
        return std::ranges::any_of(songWindow()->getChildren(), [](const juce::Component* child) {
            return child->getTitle() == unsaved && child->isVisible();
        });
    }
};
const juce::String busInfo = "Bus / Bo";
const juce::String tramInfo = "Tram / Ida";
} // namespace

TEST_CASE("a look at a song reads it and changes nothing")
{
    const TwoSongs songs;
    const auto before = contentOf(songs.tram);
    const auto saved = songs.tram.getLastModificationTime();
    const auto seen = lookAt(realDisk(), songs.tram);
    REQUIRE(seen.song != nullptr);
    CHECK(seen.song->name == "Tram");
    CHECK(seen.song->tempo == Tempo{120});
    CHECK(seen.message.isEmpty());
    CHECK(contentOf(songs.tram) == before);
    CHECK(songs.tram.getLastModificationTime() == saved);
}

TEST_CASE("a look at a song that cannot be shown says why, in the words of Open")
{
    const TwoSongs songs;
    test::DiskWithOthers disk;
    SUBCASE("a damaged one")
    {
        REQUIRE(songs.tram.replaceWithText("A song"));
        CHECK(lookAt(disk, songs.tram).message.isNotEmpty());
    }
    SUBCASE("one that is gone")
    {
        REQUIRE(songs.tram.deleteFile());
        CHECK(lookAt(disk, songs.tram).message == "This song is not there any more.");
    }
    SUBCASE("one that is only in the cloud, which nobody has asked to download")
    {
        std::atomic<int> timesRead = 0;
        disk.isInCloud = [](const Path&) { return true; };
        disk.beforeRead = [&timesRead](const Path&) {
            ++timesRead;
            return std::optional<DiskResult>{};
        };
        disk.beforeChecksum = disk.beforeRead;
        CHECK(lookAt(disk, songs.tram).message ==
              "This song is only in the cloud, not on this computer. Open downloads it.");
        CHECK(timesRead == 0);
    }
    CHECK(lookAt(disk, songs.tram).song == nullptr);
}

TEST_CASE("a look at a song of a newer version shows what this one knows, and says that some will be missing")
{
    const auto seen = lookAt(realDisk(), example("later/FourOscillators.rib"));
    CHECK(seen.song != nullptr);
    CHECK(seen.message == "This song was made with a newer version. Some of it will be missing or sound different.");
}

TEST_CASE("the newest song counts, and nothing old stands beside a new name")
{
    const TwoSongs songs;
    auto& disk = *new test::DiskWithOthers; // The thread that waits can need it for longer than this test.
    test::HeldFile held{disk, pathTo(songs.tram)};
    SongPreview preview{{.disk = disk, .millisecondsUntilReading = 30, .millisecondsUntilNoAnswer = 150}};
    int timesChanged = 0;
    preview.changed = [&timesChanged] { ++timesChanged; };

    preview.show(rowOf(songs.bus));
    REQUIRE(waitUntil([&] { return preview.song() != nullptr; }));
    CHECK(preview.title() == "Bus");
    juce::Thread::sleep(200);
    preview.show(rowOf(songs.tram));
    CHECK(preview.isOn());
    CHECK(preview.song() == nullptr);
    CHECK(preview.title().isEmpty());
    CHECK(preview.message().isEmpty()); // Most drives answer at once.
    CHECK(waitUntil([&] { return preview.message() == reading; }));
    CHECK(waitUntil([&] { return preview.message() == noAnswer; }));

    SUBCASE("it is still there when the drive answers at last")
    {
        held.letGo();
        CHECK(waitUntil([&] { return preview.title() == "Tram"; }));
        CHECK(preview.message().isEmpty());
    }
    SUBCASE("somebody has gone on to another one")
    {
        preview.show(rowOf(songs.bus));
        CHECK(waitUntil([&] { return preview.title() == "Bus"; }));
        timesChanged = 0;
        held.letGo();
        CHECK_FALSE(waitUntil([&] { return timesChanged > 0; }, 100));
        CHECK(preview.title() == "Bus");
    }
    SUBCASE("somebody has gone back to the open song")
    {
        preview.showNothing();
        CHECK_FALSE(preview.isOn());
        timesChanged = 0;
        held.letGo();
        CHECK_FALSE(waitUntil([&] { return timesChanged > 0; }, 100));
        CHECK(preview.song() == nullptr);
    }
}

TEST_CASE("somebody who hurries past many songs makes the app read only the first and the last")
{
    const TwoSongs songs;
    test::DiskWithOthers disk;
    std::atomic<int> timesRead = 0;
    disk.beforeRead = [&timesRead, tram = pathTo(songs.tram)](const Path& file) {
        timesRead += file == tram ? 1 : 0;
        return std::optional<DiskResult>{};
    };
    SongPreview preview{{.disk = disk}};
    for (int time = 0; time < 10; ++time) {
        preview.show(rowOf(songs.bus));
        preview.show(rowOf(songs.tram));
    }
    CHECK(waitUntil([&] { return preview.title() == "Tram"; }));
    CHECK(timesRead <= 2); // Of a long file, the beginning is read first.
}

TEST_CASE("the title of a song is the name of its file, whatever stands in it")
{
    const TwoSongs songs;
    {
        test::RealRig rig{songs.folders};
        rig.open(songs.tram);
        rig.saveIn(songs.folders.songs.getChildFile("First name.rib"));
    }
    const auto renamed = songs.folders.songs.getChildFile("Other name.rib");
    REQUIRE(songs.folders.songs.getChildFile("First name.rib").moveFileTo(renamed));
    SongPreview preview{BrowsedDisk{}};
    preview.show(rowOf(renamed));
    CHECK(waitUntil([&] { return preview.title() == "Other name"; }));
}

TEST_CASE("a click on another song shows what it is, and changes neither song")
{
    const TwoSongs songs;
    const auto busBefore = contentOf(songs.bus), tramBefore = contentOf(songs.tram);
    PreviewRig rig{songs.folders, songs.bus};
    CHECK(rig.info() == busInfo);
    CHECK(rig.canType());
    const auto before = rig.app.editor.snapshot();

    rig.choose(0);
    REQUIRE(rig.names() == "[Tram], Bus*");
    CHECK(rig.info() == tramInfo);
    CHECK_FALSE(rig.canType());
    CHECK(rig.desk.title() == "Bus");
    CHECK(rig.app.editor.snapshot() == before);
    CHECK_FALSE(rig.desk.hasUnsavedChanges());

    SUBCASE("letters that are typed there go nowhere")
    {
        rig.click(rig.field("Title"));
        rig.type(juce::KeyPress{'x', {}, 'x'});
        CHECK(rig.info() == tramInfo);
    }
    SUBCASE("a change of the open song does not get into what is shown")
    {
        REQUIRE(rig.app.workspace.change(setAuthor("Bo and Ida")));
        rig.settle();
        CHECK(rig.info() == tramInfo);
        rig.choose(1);
        CHECK(rig.info() == "Bus / Bo and Ida");
        return;
    }
    SUBCASE("Cancel")
    {
        rig.click(rig.button("Cancel"));
        CHECK(rig.info() == busInfo);
        CHECK(rig.canType());
    }
    SUBCASE("a click on the open song")
    {
        rig.choose(1);
        CHECK(rig.info() == busInfo);
        CHECK(rig.canType());
    }
    CHECK(rig.app.editor.snapshot() == before);
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
    CHECK(contentOf(songs.bus) == busBefore);
    CHECK(contentOf(songs.tram) == tramBefore);
}

TEST_CASE("a song that cannot be shown leaves a message in the place of its info")
{
    const TwoSongs songs;
    REQUIRE(songs.tram.replaceWithText("A song"));
    TwoSongs::setDaysOld(songs.tram, 1);
    PreviewRig rig{songs.folders, songs.bus};
    rig.choose(0);
    CHECK(rig.info() == " / ");
    CHECK(rig.message() == lookAt(realDisk(), songs.tram).message);
    rig.choose(1);
    CHECK(rig.info() == busInfo);
    CHECK(rig.message().isEmpty());
}

TEST_CASE("beside another song, Save is only there for unsaved changes of the open one")
{
    const TwoSongs songs;
    PreviewRig rig{songs.folders, songs.bus};
    const auto areExportsOn = [&rig] {
        return rig.button("Export project file").isEnabled() && rig.button("Export WAV, MP3 or MIDI").isEnabled();
    };
    CHECK_FALSE(rig.button("Save").isEnabled()); // There is nothing to save.
    CHECK(areExportsOn());

    rig.choose(0);
    CHECK_FALSE(rig.button("Save (Current)").isEnabled());
    CHECK_FALSE(rig.button("Export project file").isEnabled());
    CHECK_FALSE(rig.button("Export WAV, MP3 or MIDI").isEnabled());
    CHECK_FALSE(rig.saysUnsaved());
    for (const auto* name : {"New", "Overwrite", "Save picture", "Open", "Delete", "Cancel"})
        CHECK(rig.button(name).isEnabled());

    SUBCASE("without any, the shortcut and the button on the page write nothing")
    {
        const auto before = songs.bus.getLastModificationTime();
        rig.type(saveKey);
        test::PageRig::button(rig.filesArea(), "Save").onClick();
        CHECK_FALSE(rig.waitUntil([&rig] { return rig.desk.isSaving(); }, 100));
        CHECK(songs.bus.getLastModificationTime() == before);
    }
    SUBCASE("with some")
    {
        rig.edit(150);
        rig.settle();
        auto& save = rig.button("Save (Current)");
        CHECK(save.isEnabled());
        CHECK(rig.saysUnsaved());
        save.grabKeyboardFocus();
        REQUIRE(save.hasKeyboardFocus(false));
        rig.type(juce::KeyPress{juce::KeyPress::returnKey});
        CHECK(rig.waitUntil([&] { return !save.isEnabled(); }));
        CHECK_FALSE(rig.desk.hasUnsavedChanges());
        CHECK_FALSE(rig.saysUnsaved());
        CHECK(rig.list().hasKeyboardFocus(true)); // It does not get lost.
        rig.settle();
        CHECK(rig.names() == "Bus*, [Tram]");
        CHECK(rig.info() == tramInfo);
        CHECK(rig.desk.question() == nullptr);
    }
    rig.click(rig.button("Cancel"));
    CHECK_FALSE(rig.button("Save").isEnabled());
    CHECK(areExportsOn());
}

TEST_CASE("the words for the open song fit beside another song")
{
    const TwoSongs songs;
    OtherChosen rig{songs};
    constexpr int spaceInButton = 12, spaceForDot = 18;
    const auto widthOf = [](const juce::String& text) {
        return juce::GlyphArrangement::getStringWidthInt(look::font::body(), text) + 1;
    };
    CHECK(widthOf("Save (Current)") <= rig.button("Save (Current)").getWidth() - spaceInButton);
    for (auto* child : rig.songWindow()->getChildren())
        if (child->getTitle() == unsaved) {
            CHECK(widthOf(unsaved) <= child->getWidth() - spaceForDot);
            CHECK_FALSE(child->getBounds().intersects(rig.button("Delete").getBounds()));
        }
}

TEST_CASE("Overwrite of the song that is selected makes that one the open song")
{
    const TwoSongs songs;
    OtherChosen rig{songs};
    const auto busBefore = contentOf(songs.bus), tramBefore = contentOf(songs.tram);
    rig.click(rig.button("Overwrite"));
    rig.waitForQuestion();
    CHECK(rig.desk.question()->title.startsWith("Replace " + questions::quoted("Tram") + " with your song "));
    CHECK(contentOf(songs.tram) == tramBefore);
    rig.answer("Overwrite");
    CHECK(rig.waitUntil([&] { return rig.names() == "[Tram]*, Bus"; }));
    CHECK(rig.waitUntil([&] { return !rig.button("Save").isEnabled(); })); // The save has ended.
    CHECK(rig.tempo() == Tempo{150});
    CHECK(contentOf(songs.bus) == busBefore);
}

TEST_CASE("Escape goes back to the open song first, and closes the window the next time")
{
    const TwoSongs songs;
    REQUIRE(songs.folders.songs.getChildFile("Demos").createDirectory().wasOk());
    PreviewRig rig{songs.folders, songs.bus};
    REQUIRE(rig.names() == "Demos, Tram, [Bus]*");
    SUBCASE("from another song")
    {
        rig.choose(1);
        rig.type(escape);
    }
    SUBCASE("from another folder")
    {
        rig.songWindow()->songBrowser().goUp();
        rig.settle();
        REQUIRE(rig.names() != "Demos, Tram, [Bus]*");
        rig.type(escape);
    }
    SUBCASE("from a path that leads nowhere")
    {
        rig.songWindow()->songBrowser().goToTyped("https://example.com");
        rig.settle();
        rig.type(escape);
    }
    SUBCASE("from the open song itself, there is nothing to go back from") {}
    REQUIRE(rig.songWindow() != nullptr);
    CHECK(rig.names() == "Demos, Tram, [Bus]*");
    CHECK(rig.info() == busInfo);
    rig.type(escape);
    CHECK(rig.songWindow() == nullptr);
}

TEST_CASE("Escape closes the window when the folder of the open song cannot be shown any more")
{
    const TwoSongs songs;
    PreviewRig rig{songs.folders, songs.bus};
    rig.choose(0);
    REQUIRE(songs.folders.songs.deleteRecursively());
    rig.type(escape);
    REQUIRE(rig.songWindow() != nullptr);
    rig.type(escape);
    CHECK(rig.songWindow() == nullptr);
}

TEST_CASE("Close closes at once, also beside another song")
{
    const TwoSongs songs;
    OtherChosen rig{songs};
    rig.click(rig.button("Close"));
    CHECK(rig.songWindow() == nullptr);
    CHECK(rig.desk.hasUnsavedChanges());
}

TEST_CASE("after New, the window shows the new song, whatever was selected")
{
    const TwoSongs songs;
    PreviewRig rig{songs.folders, songs.bus};
    int row = 0;
    SUBCASE("the open one") { row = 1; }
    SUBCASE("another one") {}
    rig.choose(row);
    for (int time = 0; time < 2; ++time) { // The second one takes the place of a song without a file.
        rig.click(rig.button("New"));
        CHECK(rig.waitUntil([&] { return rig.info() == "New song / "; }));
        CHECK(rig.canType());
        CHECK(rig.names() == "Tram, Bus");
        rig.choose(row);
        CHECK(rig.info() == (row == 0 ? tramInfo : busInfo));
        CHECK_FALSE(rig.button("Save (Current)").isEnabled()); // Nobody has touched the new one.
    }
}

// Draws the SONG window beside a song that is only selected, when this names a folder:
//   ICONSEQUENCE_PICTURES=/tmp/pictures app_files_tests -tc="pictures*"
TEST_CASE("pictures of a song that is selected")
{
    const juce::File folder = juce::SystemStats::getEnvironmentVariable("ICONSEQUENCE_PICTURES", {});
    if (folder == juce::File{})
        return;
    const TwoSongs songs;
    const auto newer = songs.folders.songs.getChildFile("Newer.rib"), damaged = newer.getSiblingFile("Damaged.rib");
    REQUIRE(example("later/FourOscillators.rib").copyFileTo(newer));
    REQUIRE(damaged.replaceWithText("A song"));
    TwoSongs::setDaysOld(newer, 3);
    TwoSongs::setDaysOld(damaged, 4);
    look::AppLookAndFeel style;
    juce::LookAndFeel::setDefaultLookAndFeel(&style);
    {
        PreviewRig rig{songs.folders, songs.bus};
        REQUIRE(rig.names() == "Tram, [Bus]*, Newer, Damaged");
        const auto save = [&](const juce::String& name) {
            for (const juce::Point size : {juce::Point{960, 600}, juce::Point{1280, 800}}) {
                rig.page.setSize(size.x, size.y);
                const auto file = folder.getChildFile(name + "-" + juce::String(size.x) + ".png");
                CHECK(savePicture(rig.page, file).wasOk());
                CHECK(rig.waitUntil([&rig] { return !rig.songWindow()->songPicture().isDrawing(); }));
                CHECK(savePicture(rig.page, file).wasOk()); // Once more, with the picture of the song
            }
        };
        save("song-open");
        rig.choose(0);
        save("song-other");
        rig.edit(150);
        rig.settle();
        save("song-other-unsaved");
        rig.choose(2);
        save("song-newer");
        rig.choose(3);
        save("song-damaged");
    }
    juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
}
