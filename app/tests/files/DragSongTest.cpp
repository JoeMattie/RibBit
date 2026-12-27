// A song is dragged onto a folder in the SONG window. The files are real, and presses go the whole way through JUCE.

#include "OtherSongRig.h"
#include "files/MovedNote.h"
#include "shell/Picture.h"

using namespace iconsequence;
using test::contentOf;
using test::TwoSongs;

namespace {
const juce::String above = "Folder above";
constexpr auto finger = juce::MouseInputSource::InputSourceType::touch;

struct SongsWithFolder : TwoSongs {
    SongsWithFolder() { REQUIRE(drafts.createDirectory().wasOk()); }

    const juce::File drafts = folders.songs.getChildFile("Drafts");
};

// "Bus" is open and has a change that is not saved. The rows are the way up, "Drafts", "Tram" and "Bus".
struct DragPage : test::SongWindowRig {
    explicit DragPage(const SongsWithFolder& songs) : SongWindowRig(songs.folders, songs.bus)
    {
        REQUIRE(names().startsWith("Drafts, Tram, "));
        edit(150);
        settle();
    }

    int rowOf(const juce::String& name)
    {
        for (int row = 0; row < list().getListBoxModel()->getNumRows(); ++row)
            if (list().getListBoxModel()->getNameForRow(row).upToFirstOccurrenceOf(",", false, false) == name)
                return row;
        FAIL("There is no row called ", name);
        return -1;
    }
    juce::Point<int> placeOf(const juce::String& name) { return placeOf(rowOf(name)); }
    juce::Point<int> placeOf(int row)
    {
        return page.getLocalPoint(&list(), list().getRowPosition(row, true).getCentre());
    }

    void press(juce::Point<int> place, juce::MouseInputSource::InputSourceType source = mouse)
    {
        window.pressAt(page, place.toFloat(), time += 5000, source);
        test::deliverMessages();
    }
    void moveTo(juce::Point<int> place, juce::MouseInputSource::InputSourceType source = mouse)
    {
        window.dragTo(page, place.toFloat(), time += 20, source);
        test::deliverMessages();
    }
    void release(juce::Point<int> place, juce::MouseInputSource::InputSourceType source = mouse)
    {
        window.releaseAt(page, place.toFloat(), time += 20, source);
        settle();
    }
    void carry(const juce::String& song, juce::Point<int> to)
    {
        press(placeOf(song));
        moveTo(placeOf(song).translated(10, -10));
        moveTo(to);
    }
    void drop(const juce::String& song, const juce::String& folder)
    {
        carry(song, placeOf(folder));
        release(placeOf(folder));
    }

    // Whether the title hangs on the pointer. It is the only part of the page that lies on top of everything.
    juce::Component* title()
    {
        for (auto* part : page.getChildren())
            if (part->isAlwaysOnTop() && part->isVisible() && part->getHeight() < 40)
                return part;
        for (auto* part : window.getChildren())
            if (part->isAlwaysOnTop() && part->isVisible() && part->getHeight() < 40)
                return part;
        return nullptr;
    }
    // What stands beside Cancel.
    juce::String note()
    {
        const auto& shown = *test::partOf<MovedNote>(*songWindow());
        return shown.isVisible() ? shown.getTitle() : juce::String{};
    }

    static constexpr auto mouse = juce::MouseInputSource::InputSourceType::mouse;
};
} // namespace

TEST_CASE("a song dragged onto a folder moves there, and the list stays where it is")
{
    const SongsWithFolder songs;
    const auto content = contentOf(songs.tram);
    DragPage rig{songs};
    rig.carry("Tram", rig.placeOf("Drafts"));
    REQUIRE(rig.title() != nullptr);
    CHECK(rig.title()->getBounds().contains(rig.placeOf("Drafts").translated(20, 20)));
    CHECK(songs.tram.existsAsFile()); // Not before the release.
    rig.release(rig.placeOf("Drafts"));
    CHECK(rig.title() == nullptr);
    CHECK_FALSE(songs.tram.exists());
    CHECK(contentOf(songs.drafts.getChildFile("Tram.rib")) == content);
    CHECK(rig.names() == "Drafts, Bus*");
    CHECK(rig.note() == "Tram is in Drafts now.");
    CHECK(rig.desk.file() == songs.bus);
    CHECK(rig.desk.hasUnsavedChanges());
    CHECK(rig.desk.question() == nullptr);

    rig.choose(0); // Somebody goes on to something else.
    CHECK(rig.note().isEmpty());
}

TEST_CASE("the open song can be dragged with its unsaved changes, and Save goes to its new place")
{
    const SongsWithFolder songs;
    const auto content = contentOf(songs.bus);
    const auto moved = songs.drafts.getChildFile("Bus.rib");
    DragPage rig{songs};
    rig.drop("Bus", "Drafts");
    CHECK(rig.names() == "Drafts, Tram"); // The list has not followed it.
    CHECK(rig.note() == "Bus is in Drafts now.");
    CHECK(rig.desk.file() == moved);
    CHECK(rig.desk.hasUnsavedChanges());
    CHECK(rig.tempo() == Tempo{150});
    CHECK_FALSE(songs.bus.exists());
    CHECK(contentOf(moved) == content);

    rig.desk.save();
    REQUIRE(rig.waitUntil([&] { return !rig.desk.isSaving() && !rig.desk.hasUnsavedChanges(); }));
    CHECK_FALSE(songs.bus.exists());
    CHECK(contentOf(moved) != content);
    rig.settle();
    CHECK(rig.names() == "Drafts, Tram");

    rig.click(rig.button("Cancel"));
    CHECK(rig.names() == "[Bus]*");
}

TEST_CASE("a song dragged onto the first row goes into the folder above")
{
    const SongsWithFolder songs;
    DragPage rig{songs};
    const auto parent = songs.folders.songs.getParentDirectory();
    rig.drop("Tram", above);
    CHECK_FALSE(songs.tram.exists());
    CHECK(parent.getChildFile("Tram.rib").existsAsFile());
    CHECK(rig.names() == "Drafts, [Bus]*");
    CHECK(rig.note() == "Tram is in " + parent.getFileName() + " now.");
}

TEST_CASE("a song that cannot be moved stays, and the window says why")
{
    const SongsWithFolder songs;
    const auto content = contentOf(songs.tram);
    auto name = juce::String{"Tram"};
    juce::String why;
    SUBCASE("the folder already has a song with that name")
    {
        REQUIRE(songs.bus.copyFileTo(songs.drafts.getChildFile("tram.rib"))); // Capitals make no other name.
        if (!songs.drafts.getChildFile("Tram.rib").exists())
            return; // On this drive they do.
        why = "Drafts already has a song named Tram. Nothing was moved.";
    }
    SUBCASE("it is only a link")
    {
        name = "Way";
        if (!songs.tram.createSymbolicLink(songs.folders.songs.getChildFile("Way.rib"), false))
            return; // Windows allows it only to some people.
        why = "Way was not moved. It is only a link to a song in another folder.";
    }
    DragPage rig{songs};
    rig.drop(name, "Drafts");
    CHECK(rig.note() == why);
    CHECK(rig.names().contains("[" + name + "]"));
    CHECK(contentOf(songs.tram) == content);
    CHECK(rig.desk.question() == nullptr);
    CHECK(rig.desk.file() == songs.bus);
}

TEST_CASE("a song that goes away during the drag moves nothing")
{
    const SongsWithFolder songs;
    DragPage rig{songs};
    rig.carry("Tram", rig.placeOf("Drafts"));
    REQUIRE(songs.tram.deleteFile());
    SUBCASE("and the list has not heard of it")
    {
        rig.release(rig.placeOf("Drafts"));
        CHECK(rig.note() == "Tram was not moved. The song is not there any more.");
    }
    SUBCASE("and the list has")
    {
        rig.songWindow()->songBrowser().refresh();
        rig.settle();
        CHECK(rig.title() == nullptr);
        rig.release(rig.placeOf("Drafts"));
        CHECK(rig.note().isEmpty());
    }
    CHECK(rig.names() == "Drafts, Bus*");
    CHECK(songs.drafts.getNumberOfChildFiles(juce::File::findFiles) == 0);
}

TEST_CASE("a drag that ends anywhere but on a folder moves nothing")
{
    const SongsWithFolder songs;
    DragPage rig{songs};
    const auto drafts = rig.placeOf("Drafts");
    const auto tram = rig.placeOf("Tram");
    auto shown = juce::String{"Drafts, [Tram], Bus*"};
    SUBCASE("a click, also when the hand shakes")
    {
        rig.press(tram);
        rig.moveTo(tram.translated(2, -2));
        CHECK(rig.title() == nullptr);
        rig.release(tram.translated(2, -2));
    }
    SUBCASE("four pixels are a drag, onto itself")
    {
        rig.press(tram);
        rig.moveTo(tram.translated(0, -4));
        CHECK(rig.title() != nullptr);
        rig.release(tram.translated(0, -4));
    }
    SUBCASE("onto another song")
    {
        rig.drop("Tram", "Bus");
    }
    SUBCASE("out of the list")
    {
        rig.carry("Tram", {40, 300});
        CHECK(rig.title() != nullptr);
        rig.release({40, 300});
    }
    SUBCASE("Escape, and then the release over the folder")
    {
        rig.carry("Tram", drafts);
        rig.type(juce::KeyPress{juce::KeyPress::escapeKey});
        CHECK(rig.title() == nullptr);
        rig.moveTo(drafts.translated(5, 5));
        CHECK(rig.title() == nullptr);
        rig.release(drafts);
        CHECK(rig.songWindow() != nullptr);
    }
    SUBCASE("a folder, which cannot be dragged")
    {
        REQUIRE(songs.folders.songs.getChildFile("Band").createDirectory().wasOk());
        rig.songWindow()->songBrowser().refresh();
        rig.settle();
        rig.carry("Band", rig.placeOf("Drafts"));
        CHECK(rig.title() == nullptr);
        rig.release(rig.placeOf("Drafts"));
        shown = "[Band], Drafts, Tram, Bus*";
    }
    SUBCASE("a finger, which scrolls")
    {
        rig.press(tram, finger);
        for (const int step : {5, 20, 46})
            rig.moveTo(tram.translated(0, -step), finger);
        CHECK(rig.title() == nullptr);
        rig.release(drafts, finger);
        shown = "Drafts, Tram, [Bus]*";
    }
    CHECK(rig.title() == nullptr);
    CHECK(rig.names() == shown);
    CHECK(rig.note().isEmpty());
    CHECK(songs.tram.existsAsFile());
    CHECK(songs.drafts.getNumberOfChildFiles(juce::File::findFiles) == 0);
}

TEST_CASE("near an edge the list scrolls during a drag, and the release chooses no other song")
{
    const SongsWithFolder songs;
    for (int number = 0; number < 40; ++number) {
        const auto copy = songs.folders.songs.getChildFile("Song " + juce::String(number) + ".rib");
        REQUIRE(songs.tram.copyFileTo(copy));
        TwoSongs::setDaysOld(copy, 3 + number);
    }
    DragPage rig{songs};
    const auto area = rig.page.getLocalArea(&rig.list(), rig.list().getLocalBounds());
    rig.list().setVerticalPosition(1.0);
    rig.settle();
    const auto last = rig.placeOf("Song 39");
    rig.click(last); // The next press is on a row that is selected already.
    REQUIRE(rig.names().contains("[Song 39]"));
    rig.press(last);
    rig.moveTo(last.translated(0, -10));
    const juce::Point nearTop{last.x, area.getY() + 5};
    rig.moveTo(nearTop);
    REQUIRE(rig.title() != nullptr);
    CHECK(rig.waitUntil([&] { return rig.list().getVerticalPosition() == 0; }));
    CHECK(rig.title() != nullptr);
    SUBCASE("onto a folder that was out of sight")
    {
        rig.release(rig.placeOf("Drafts"));
        CHECK(songs.drafts.getChildFile("Song 39.rib").existsAsFile());
        CHECK_FALSE(rig.names().contains("["));
    }
    SUBCASE("onto nothing")
    {
        rig.release(rig.placeOf("Song 0"));
        CHECK(rig.names().contains("[Song 39]"));
    }
    SUBCASE("after Escape")
    {
        rig.type(juce::KeyPress{juce::KeyPress::escapeKey});
        rig.release(rig.placeOf("Drafts"));
        CHECK(rig.names().contains("[Song 39]"));
        CHECK(songs.folders.songs.getChildFile("Song 39.rib").existsAsFile());
    }
}

TEST_CASE("the words about a move fit beside Cancel, and only names are cut")
{
    SongBrowser::Moved moved{.song = "Night bus", .folder = "Drafts", .end = {}};
    juce::StringArray lines;
    const auto fails = [&](DiskResult reason) { moved.end.reason = reason; };
    SUBCASE("moved")
    {
        moved.end.renamed = true;
        lines = {"Night bus is in Drafts now."};
    }
    SUBCASE("taken")
    {
        fails(DiskResult::taken);
        lines = {"Drafts already has a song named Night bus.", "Nothing was moved."};
    }
    SUBCASE("in use")
    {
        fails(DiskResult::inUse);
        lines = {"Night bus was not moved.", "Another program is using it."};
    }
    SUBCASE("not allowed")
    {
        fails(DiskResult::notAllowed);
        lines = {"Night bus was not moved.", "RibBit isn't allowed to change this folder."};
    }
    SUBCASE("on another drive")
    {
        fails(DiskResult::otherDrive);
        lines = {"Night bus was not moved.", "Drafts is on another drive."};
    }
    SUBCASE("gone")
    {
        fails(DiskResult::missing);
        lines = {"Night bus was not moved.", "The song is not there any more."};
    }
    SUBCASE("without its drive")
    {
        fails(DiskResult::unreachable);
        lines = {"Night bus was not moved.", "Its folder or drive is not there any more."};
    }
    SUBCASE("a mistake of the drive")
    {
        fails(DiskResult::failed);
        lines = {"Night bus was not moved.", "The drive reported an error."};
    }
    SUBCASE("a drive on which a move can lose something")
    {
        fails(DiskResult::failed);
        moved.end.trouble = SaveTrouble::driveIsNotSafe;
        lines = {"Night bus was not moved.", "RibBit can't move files safely on this drive."};
    }
    SUBCASE("a reason that the disk did not give")
    {
        moved.end.error = {ErrorKind::refused, "It is only a link to a song in another folder."};
        lines = {"Night bus was not moved.", "It is only a link to a song in another folder."};
    }
    const SongsWithFolder songs;
    DragPage rig{songs};
    const auto width = test::partOf<MovedNote>(*rig.songWindow())->getWidth();
    const auto widthOf = [](const juce::String& line) {
        return juce::GlyphArrangement::getStringWidthInt(look::font::body(), line);
    };
    CHECK(MovedNote::linesFor(moved, width) == lines);
    for (const auto& line : lines)
        CHECK_MESSAGE(widthOf(line) <= width, line);

    const auto dots = juce::String::fromUTF8("\xe2\x80\xa6");
    moved.song = "A long name that a person gave to a song because it was late";
    moved.folder = "Everything from the summer before last, sorted by mood";
    const auto cut = MovedNote::linesFor(moved, width);
    REQUIRE(cut.size() == lines.size());
    for (int line = 0; line < cut.size(); ++line) {
        CAPTURE(cut[line]);
        CHECK(widthOf(cut[line]) <= width);
        CHECK(cut[line].getLastCharacters(6) == lines[line].getLastCharacters(6));
    }
    CHECK(cut[0].contains(dots));
}

// The drag and what is said after it, in both sizes of the window, when this names a folder:
//   ICONSEQUENCE_PICTURES=/tmp/pictures app_files_tests -tc="pictures of a song*"
TEST_CASE("pictures of a song that is dragged into a folder")
{
    const auto folder = juce::SystemStats::getEnvironmentVariable("ICONSEQUENCE_PICTURES", {});
    if (folder.isEmpty())
        return;
    look::AppLookAndFeel style;
    juce::LookAndFeel::setDefaultLookAndFeel(&style);
    {
        const SongsWithFolder songs;
        for (const auto* name : {"Finished", "Live set"})
            REQUIRE(songs.folders.songs.getChildFile(name).createDirectory().wasOk());
        int age = 3;
        for (const auto* name :
             {"Night bus", "Rain on the tram", "Kitchen radio", "First try", "Slow one", "Old idea"}) {
            const auto copy = songs.folders.songs.getChildFile(juce::String{name} + ".rib");
            REQUIRE(songs.tram.copyFileTo(copy));
            TwoSongs::setDaysOld(copy, age++);
        }
        REQUIRE(songs.tram.copyFileTo(songs.drafts.getChildFile("Night bus.rib")));
        DragPage rig{songs};
        const auto save = [&](const juce::String& name) {
            rig.settle();
            while (rig.songWindow()->songPicture().isDrawing())
                rig.settle();
            const auto file = name + "-" + juce::String(rig.page.getWidth()) + ".png";
            CHECK(savePicture(rig.page, juce::File{folder}.getChildFile(file)).wasOk());
        };
        for (const juce::Point size : {juce::Point{960, 600}, {1280, 800}}) {
            rig.window.setSize(size.x, size.y);
            rig.page.setSize(size.x, size.y);
            rig.click(rig.button("Cancel"));
            save("drag-list");
            rig.carry("Night bus", rig.placeOf("Drafts"));
            save("drag-over-folder");
            rig.release(rig.placeOf("Drafts"));
            save("drag-name-taken");
        }
        rig.drop("Kitchen radio", "Drafts");
        save("drag-moved");
        rig.click(rig.button("Cancel"));
        rig.window.setSize(960, 600);
        rig.page.setSize(960, 600);
        rig.drop("Slow one", "Drafts");
        save("drag-moved");
        rig.songWindow()->songBrowser().goTo(pathTo(songs.folders.songs.getChildFile("Finished")));
        save("drag-empty-folder");
    }
    juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
}
