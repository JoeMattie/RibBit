// A song is dragged onto a folder in the SONG window. The files are real, and presses go the whole way through JUCE.

#include "../DoubleClickTime.h"
#include "../TimeGoesBy.h"
#include "OtherSongRig.h"
#include "files/MovedNote.h"
#include "files/SynthRules.h"
#include "shell/Picture.h"
#include "songfile/format/SongText.h"
#include "tests/support/Songs.h"

using namespace iconsequence;
using test::contentOf;
using test::TwoSongs;

namespace {
const juce::String above = "..";
[[maybe_unused]] constexpr auto finger = juce::MouseInputSource::InputSourceType::touch;

struct SongsWithFolder : TwoSongs {
    SongsWithFolder() { REQUIRE(drafts.createDirectory().wasOk()); }

    // From "Song 10" to "Song 39", one day older each.
    void addMany() const
    {
        for (int number = 10; number < 40; ++number) {
            const auto copy = folders.songs.getChildFile("Song " + juce::String(number) + ".rib");
            REQUIRE(tram.copyFileTo(copy));
            setDaysOld(copy, number);
        }
    }

    // "Bus" and "Tram" up to v3, each file with other music.
    void addVersions() const
    {
        test::RealRig rig{folders};
        for (int tempo = 70; const auto* song : {"Bus v2", "Tram v2", "Bus v3", "Tram v3"}) {
            const auto file = folders.songs.getChildFile(juce::String{song} + ".rib");
            rig.edit(tempo++);
            rig.saveIn(file);
            setDaysOld(file, 3);
        }
    }
    // Every song in the folder and below, by its place there.
    std::map<juce::String, juce::MemoryBlock> all() const
    {
        std::map<juce::String, juce::MemoryBlock> found;
        for (const auto& file : folders.songs.findChildFiles(juce::File::findFiles, true, "*.rib"))
            found[file.getRelativePathFrom(folders.songs).replaceCharacter('\\', '/')] = contentOf(file);
        return found;
    }

    const juce::File drafts = folders.songs.getChildFile("Drafts");
};

// "Bus" is open and has a change that is not saved. The rows are the way up, "Drafts", "Tram" and "Bus".
struct DragPage : test::SongWindowRig {
    explicit DragPage(const SongsWithFolder& songs) : SongWindowRig(songs.folders, songs.bus)
    {
        REQUIRE(names().contains("Tram, "));
        edit(150);
        settle();
    }

    // Everything after this happens in the gallery, as long as the window is open.
    void showGallery()
    {
        click(button("Gallery"));
        REQUIRE(gallery().isShowing());
    }
    SongGallery& gallery() { return *test::partOf<SongGallery>(*songWindow()); }

    juce::Rectangle<int> areaOf(const juce::String& name)
    {
        const auto& rows = songWindow()->songBrowser().rows();
        const auto found = std::ranges::find(rows, name, &SongBrowser::Row::name);
        REQUIRE_MESSAGE(found != rows.end(), "There is no entry called ", name);
        const auto entry = static_cast<int>(found - rows.begin());
        return gallery().isShowing() ? page.getLocalArea(&gallery(), gallery().placeOf(entry))
                                     : page.getLocalArea(&list(), list().getRowPosition(entry, true));
    }
    juce::Point<int> placeOf(const juce::String& name) { return areaOf(name).getCentre(); }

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
        for (auto* all : page.getChildren())
            for (auto* part : all->getChildren())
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

    // For the open song.
    void typeTitle(const juce::String& text)
    {
        auto& title = test::find<juce::TextEditor>(*songWindow(), "Title");
        title.selectAll();
        title.insertTextAtCaret(text);
        settle();
    }
    juce::Image pictureOfNote()
    {
        return songWindow()->createComponentSnapshot(test::partOf<MovedNote>(*songWindow())->getBounds());
    }

    static constexpr auto mouse = juce::MouseInputSource::InputSourceType::mouse;

private:
    // Without it, the tests would ask for the real mouse, which somebody may be using.
    const juce::ScopedValueSetter<bool (*)()> notLost{SongDrag::isMouseLost, +[] { return false; }};
};

bool areEqual(const juce::Image& one, const juce::Image& other)
{
    if (one.getBounds() != other.getBounds())
        return false;
    for (int y = 0; y < one.getHeight(); ++y)
        for (int x = 0; x < one.getWidth(); ++x)
            if (one.getPixelAt(x, y) != other.getPixelAt(x, y))
                return false;
    return true;
}

Song songWithManyChips(int columns, int kind)
{
    auto song = songWithFourPatterns();
    song.patterns.assign(12, song.patterns.front());
    for (int number = 0; auto& pattern : song.patterns) {
        pattern.id = patternWithNumber(number++);
        pattern.identity = {};
    }
    song.order.clear();
    for (int column = 0; column < columns; ++column) {
        song.order.push_back(Column::with(patternWithNumber((column / 2 + kind) % 7)));
        if (column % (kind + 2) != 0)
            song.order.back().at(1) = patternWithNumber(7 + column / 4 % 5);
    }
    return song;
}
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
    CHECK(rig.names() == "Drafts, Bus*");
    CHECK(rig.note() == "Tram is in " + parent.getFileName() + " now.");
}

TEST_CASE("a song dragged onto the row for the chosen folder moves there, and the note names that row")
{
    const SongsWithFolder songs;
    const auto band = songs.disk.folder.getChildFile("Band/Songs");
    REQUIRE(band.createDirectory().wasOk());
    DragPage rig{songs};
    auto& chosen = *rig.desk.chosenFolders().front();
    rig.desk.chooseFolder(chosen);
    REQUIRE(rig.waitUntil([&] { return rig.windows->isOpen(); }));
    rig.windows->choose(band);
    REQUIRE(rig.waitUntil([&] { return chosen.places().chosen == band; }));
    rig.songWindow()->songBrowser().goTo(pathTo(songs.folders.songs));
    rig.settle();

    const auto before = contentOf(songs.tram);
    rig.drop("Tram", "Chosen folder");
    CHECK_FALSE(songs.tram.exists());
    CHECK(contentOf(band.getChildFile("Tram.rib")) == before);
    CHECK(rig.note() == "Tram is in Chosen folder now.");
    CHECK(rig.names() == "Chosen folder, Drafts, Bus*");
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
        rig.moveTo(tram.translated(6, -7));
        CHECK(rig.title() == nullptr);
        rig.release(tram.translated(6, -7));
    }
    SUBCASE("ten pixels are a drag, onto itself")
    {
        rig.press(tram);
        rig.moveTo(tram.translated(0, -10));
        CHECK(rig.title() != nullptr);
        rig.release(tram.translated(0, -10));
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
#if !JUCE_MAC // A Mac has no touch mouse source.
    SUBCASE("a finger, which scrolls")
    {
        rig.press(tram, finger);
        for (const int step : {5, 20, 46})
            rig.moveTo(tram.translated(0, -step), finger);
        CHECK(rig.title() == nullptr);
        rig.release(drafts, finger);
        shown = "Drafts, Tram, [Bus]*";
    }
#endif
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
    rig.moveTo({last.x, area.getY() + 5});
    REQUIRE(rig.title() != nullptr);
    CHECK(rig.waitUntil([&] { return rig.areaOf("Drafts").getY() >= area.getY(); }));
    CHECK(rig.list().getVerticalPosition() > 0); // The first folder that comes stays under the pointer.
    rig.moveTo({last.x, area.getY() - 5});
    CHECK(rig.waitUntil([&] { return rig.list().getVerticalPosition() == 0; }));
    CHECK(rig.title() != nullptr);
    SUBCASE("onto a folder that was out of sight")
    {
        rig.release(rig.placeOf("Drafts"));
        CHECK(songs.drafts.getChildFile("Song 39.rib").existsAsFile());
        CHECK_FALSE(rig.names().contains("["));
        CHECK(rig.list().getVerticalPosition() == 0); // Whoever moves several songs drops the next one there as well.
    }
    SUBCASE("onto nothing")
    {
        rig.release(rig.placeOf("Song 0"));
        CHECK(rig.names().contains("[Song 39]"));
        CHECK(rig.list().getSelectedRow() == rig.list().getListBoxModel()->getNumRows() - 1);
        CHECK(rig.list().getVerticalPosition() == 0);
    }
    SUBCASE("after Escape")
    {
        rig.type(juce::KeyPress{juce::KeyPress::escapeKey});
        rig.release(rig.placeOf("Drafts"));
        CHECK(rig.names().contains("[Song 39]"));
        CHECK(songs.folders.songs.getChildFile("Song 39.rib").existsAsFile());
    }
}

TEST_CASE("Version mode: an entry that is dragged takes all of its versions along, into a folder and back")
{
    for (const bool isInGallery : {false, true})
        for (const juce::String name : {"Bus", "Tram"}) {
            CAPTURE(isInGallery);
            CAPTURE(name);
            const SongsWithFolder songs;
            songs.addVersions();
            const auto before = songs.all();
            REQUIRE(before.size() == 6);
            auto inDrafts = std::map<juce::String, juce::MemoryBlock>{};
            for (const auto& [file, content] : before)
                inDrafts[file.startsWith(name) ? "Drafts/" + file : file] = content;
            const auto isOpen = name == "Bus"; // With a change that is not saved.

            DragPage rig{songs};
            rig.click(rig.button("Version mode"));
            if (isInGallery)
                rig.showGallery();
            rig.carry(name, rig.placeOf("Drafts"));
            REQUIRE(rig.title() != nullptr);
            rig.settle();
            CHECK((songs.all() == before)); // Not before the release.
            rig.release(rig.placeOf("Drafts"));
            CHECK((songs.all() == inDrafts));
            CHECK(rig.note() == name + " (3 versions) is in Drafts now.");
            CHECK(rig.desk.file() == (isOpen ? songs.drafts : songs.folders.songs).getChildFile("Bus.rib"));
            CHECK(rig.desk.hasUnsavedChanges());
            CHECK(rig.tempo() == Tempo{150});

            rig.songWindow()->songBrowser().goTo(pathTo(songs.drafts));
            rig.settle();
            rig.drop(name, above);
            CHECK((songs.all() == before));
            CHECK(rig.note() == name + " (3 versions) is in Songs now.");
            CHECK(rig.desk.file() == songs.bus);
            CHECK(rig.desk.hasUnsavedChanges());
            CHECK(rig.tempo() == Tempo{150});
            CHECK(rig.desk.question() == nullptr);
        }
}

TEST_CASE("the gallery drags songs as the list does")
{
    const SongsWithFolder songs;
    DragPage rig{songs};
    rig.showGallery();
    const auto drafts = rig.placeOf("Drafts");
    const auto tram = rig.placeOf("Tram");
    SUBCASE("onto a folder")
    {
        rig.carry("Tram", drafts);
        REQUIRE(rig.title() != nullptr);
        CHECK(songs.tram.existsAsFile());
        rig.release(drafts);
        CHECK_FALSE(songs.tram.exists());
        CHECK(songs.drafts.getChildFile("Tram.rib").existsAsFile());
        CHECK(rig.names() == "Drafts, Bus*");
        CHECK(rig.note() == "Tram is in Drafts now.");
    }
    SUBCASE("onto the folder above, also the open song")
    {
        const auto parent = songs.folders.songs.getParentDirectory();
        rig.drop("Bus", above);
        CHECK(rig.desk.file() == parent.getChildFile("Bus.rib"));
        CHECK(rig.desk.file().existsAsFile());
        CHECK_FALSE(songs.bus.exists());
        CHECK(rig.desk.hasUnsavedChanges());
        CHECK(rig.names() == "Drafts, Tram");
    }
    SUBCASE("onto a folder that has such a song")
    {
        REQUIRE(songs.bus.copyFileTo(songs.drafts.getChildFile("Tram.rib")));
        rig.drop("Tram", "Drafts");
        CHECK(songs.tram.existsAsFile());
        CHECK(contentOf(songs.drafts.getChildFile("Tram.rib")) == contentOf(songs.bus));
        CHECK(rig.note() == "Drafts already has a song named Tram. Nothing was moved.");
    }
    SUBCASE("onto no folder")
    {
        auto source = DragPage::mouse;
        auto end = drafts;
        SUBCASE("a click, also when the hand shakes")
        {
            end = tram.translated(6, -7);
            rig.press(tram);
            rig.moveTo(end);
            CHECK(rig.title() == nullptr);
        }
        SUBCASE("another song")
        {
            end = rig.placeOf("Bus");
            rig.carry("Tram", end);
            CHECK(rig.title() != nullptr);
        }
        SUBCASE("Escape")
        {
            rig.carry("Tram", drafts);
            rig.type(juce::KeyPress{juce::KeyPress::escapeKey});
            CHECK(rig.title() == nullptr);
            rig.moveTo(drafts);
        }
#if !JUCE_MAC
        SUBCASE("a finger")
        {
            source = finger;
            rig.press(tram, finger);
            rig.moveTo(tram.translated(-10, 0), finger);
            rig.moveTo(drafts, finger);
            CHECK(rig.title() == nullptr);
        }
#endif
        rig.release(end, source);
        CHECK(rig.songWindow() != nullptr);
        CHECK(rig.names() == "Drafts, [Tram], Bus*");
        CHECK(songs.tram.existsAsFile());
        CHECK(rig.note().isEmpty());
    }
    CHECK(rig.title() == nullptr);
    CHECK(rig.desk.question() == nullptr);
}

TEST_CASE("a press on a song that is cut off scrolls to it, which is no drag, and a drag scrolls on")
{
    const SongsWithFolder songs;
    songs.addMany();
    DragPage rig{songs};
    auto* view = rig.list().getViewport();
    int visiblePart = 10;
    SUBCASE("in the list") {}
    SUBCASE("in the gallery")
    {
        rig.showGallery();
        view = test::partOf<juce::Viewport>(rig.gallery());
        visiblePart = 60;
    }
    // Only its lower part is in view, below the upper edge.
    const juce::String song = "Song 20";
    const auto edge = [&] { return rig.page.getLocalArea(view, view->getLocalBounds()).getY(); };
    view->setViewPosition(0, view->getViewPositionY() + rig.areaOf(song).getBottom() - edge() - visiblePart);
    rig.settle();
    const auto before = view->getViewPositionY();
    const juce::Point place{rig.areaOf(song).getCentreX(), edge() + visiblePart / 2};
    REQUIRE(rig.areaOf(song).contains(place));
    rig.press(place);
    CHECK(view->getViewPositionY() < before);
    rig.moveTo(place.translated(1, 9));
    CHECK(rig.title() == nullptr);
    rig.moveTo(place.translated(1, 10));
    CHECK(rig.title() != nullptr);
    rig.moveTo({place.x, edge() - 3});
    CHECK(rig.waitUntil([&] { return view->getViewPositionY() == 0; }));
    rig.release(rig.placeOf("Drafts"));
    CHECK(songs.drafts.getChildFile(song + ".rib").existsAsFile());
    CHECK(songs.drafts.getNumberOfChildFiles(juce::File::findFiles) == 1);
}

TEST_CASE("a folder near the edge does not scroll away under a song, and the song goes into that one")
{
    const SongsWithFolder songs;
    for (int number = 10; number < 40; ++number)
        REQUIRE(songs.folders.songs.getChildFile("Folder " + juce::String(number)).createDirectory().wasOk());
    DragPage rig{songs};
    auto* view = rig.list().getViewport();
    SUBCASE("in the list") {}
    SUBCASE("in the gallery")
    {
        rig.showGallery();
        view = test::partOf<juce::Viewport>(rig.gallery());
    }
    const juce::String folder = "Folder 20";
    const auto edge = rig.page.getLocalArea(view, view->getLocalBounds()).getY();
    const auto scrollTo = [&](const juce::String& name) {
        view->setViewPosition(0, view->getViewPositionY() + rig.areaOf(name).getY() - edge);
        rig.settle();
    };
    scrollTo("Tram");
    const auto tram = rig.placeOf("Tram");
    rig.press(tram);
    rig.moveTo(tram.translated(10, -10));
    REQUIRE(rig.title() != nullptr);
    scrollTo(folder); // As the wheel does.
    const auto place = rig.areaOf(folder).getCentre().withY(edge + 10);
    const auto before = view->getViewPositionY();
    REQUIRE(rig.areaOf(folder).getY() == edge);
    rig.moveTo(place);
    test::letTimeGoBy(1000);
    CHECK(view->getViewPositionY() == before);
    rig.release(place);
    CHECK_FALSE(songs.tram.exists());
    CHECK(songs.folders.songs.getChildFile(folder).getChildFile("Tram.rib").existsAsFile());
}

TEST_CASE("the gallery stays at the folders after a drop, also when the song that has gone was partly in view")
{
    const SongsWithFolder songs;
    songs.addMany();
    DragPage rig{songs};
    rig.showGallery();
    auto& view = *test::partOf<juce::Viewport>(rig.gallery());
    view.setViewPosition(0, 0);
    const auto inView = [&] { return rig.page.getLocalArea(&view, view.getLocalBounds()); };
    const auto& rows = rig.songWindow()->songBrowser().rows();
    const auto cutOff = std::ranges::find_if(rows, [&](const SongBrowser::Row& row) {
        const auto lowest = inView().getBottom();
        return rig.areaOf(row.name).getY() < lowest && rig.areaOf(row.name).getBottom() > lowest;
    });
    REQUIRE(cutOff != rows.end());
    const auto song = cutOff->name;
    const auto place = rig.areaOf(song).getIntersection(inView()).getCentre();
    rig.press(place);
    rig.moveTo(place.translated(0, -10));
    rig.moveTo({place.x, inView().getY() - 3});
    REQUIRE(rig.waitUntil([&] { return view.getViewPositionY() == 0; }));
    rig.release(rig.placeOf("Drafts"));
    CHECK(songs.drafts.getChildFile(song + ".rib").existsAsFile());
    CHECK(view.getViewPositionY() == 0);
}

TEST_CASE("when Windows takes the mouse away, nobody has let go, and no song moves")
{
    const SongsWithFolder songs;
    DragPage rig{songs};
    SUBCASE("in the list") {}
    SUBCASE("in the gallery")
    {
        rig.showGallery();
    }
    rig.carry("Tram", rig.placeOf("Drafts"));
    REQUIRE(rig.title() != nullptr);
    {
        const juce::ScopedValueSetter<bool (*)()> lost{SongDrag::isMouseLost, +[] { return true; }};
        rig.release(rig.placeOf("Drafts")); // JUCE sends the same as for a release.
    }
    CHECK(rig.title() == nullptr);
    CHECK(rig.names() == "Drafts, [Tram], Bus*");
    CHECK(rig.note().isEmpty());
    CHECK(songs.tram.existsAsFile());

    rig.drop("Tram", "Drafts"); // The next one counts again.
    CHECK_FALSE(songs.tram.exists());
    CHECK(songs.drafts.getChildFile("Tram.rib").existsAsFile());
}

TEST_CASE("a finger or a pen that comes down during a drag leaves the song with the mouse")
{
    using Source = juce::MouseInputSource::InputSourceType;
    std::vector others{Source::pen};
#if !JUCE_MAC
    others.push_back(finger); // A Mac has no touch mouse source.
#endif
    for (const auto other : others)
        for (const bool isInGallery : {false, true}) {
            CAPTURE(static_cast<int>(other));
            CAPTURE(isInGallery);
            const SongsWithFolder songs;
            DragPage rig{songs};
            if (isInGallery)
                rig.showGallery();
            const auto bus = rig.placeOf("Bus");
            const auto drafts = rig.placeOf("Drafts");
            rig.release(bus, other); // JUCE drops the first event of a pen.
            rig.carry("Tram", bus.translated(0, 60));
            REQUIRE(rig.title() != nullptr);

            rig.press(bus, other);
            CHECK(rig.title() != nullptr);
            rig.songWindow()->songBrowser().refresh();
            rig.settle();
            CHECK(rig.title() != nullptr);
            rig.moveTo(drafts, other);
            rig.release(drafts, other);
            CHECK(rig.title() != nullptr);
            CHECK(songs.tram.existsAsFile());
            CHECK(songs.bus.existsAsFile());

            rig.moveTo(drafts);
            rig.release(drafts);
            CHECK(rig.title() == nullptr);
            CHECK(songs.drafts.getChildFile("Tram.rib").existsAsFile());
            CHECK(songs.bus.existsAsFile());
        }
}

TEST_CASE("a slip at the border between a folder and the first song moves nothing")
{
    const SongsWithFolder songs;
    DragPage rig{songs};
    const juce::Point border{rig.placeOf("Tram").x, rig.areaOf("Tram").getY() + 1};
    REQUIRE(rig.areaOf("Drafts").contains(border.translated(0, -4)));
    rig.press(border);
    for (const int slip : {4, 9}) {
        rig.moveTo(border.translated(0, -slip));
        CHECK(rig.title() == nullptr);
    }
    rig.release(border.translated(0, -9));
    CHECK(rig.names() == "Drafts, [Tram], Bus*");
    CHECK(rig.note().isEmpty());
    CHECK(songs.tram.existsAsFile());

    rig.press(border);
    rig.moveTo(border.translated(0, -10));
    CHECK(rig.title() != nullptr);
    rig.release(border.translated(0, -10));
    CHECK(songs.drafts.getChildFile("Tram.rib").existsAsFile());
}

TEST_CASE("where a song went shows before why Rename is grey, until somebody types again")
{
    const auto moveBeside = [](const juce::String& typed) {
        const SongsWithFolder songs;
        DragPage rig{songs};
        if (typed.isNotEmpty())
            rig.typeTitle(typed);
        rig.drop("Tram", "Drafts");
        CHECK(rig.note() == "Tram is in Drafts now.");
        const auto picture = rig.pictureOfNote();
        rig.typeTitle("Late bus.");
        CHECK(rig.note().isEmpty());
        CHECK_FALSE(rig.button("Rename").isEnabled());
        CHECK_FALSE(areEqual(rig.pictureOfNote(), picture));
        return picture;
    };
    CHECK(areEqual(moveBeside("Night bus."), moveBeside({}))); // One text at a time.
}

TEST_CASE("a title that was typed for the open song is still there after the song was moved")
{
    const SongsWithFolder songs;
    DragPage rig{songs};
    auto& title = test::find<juce::TextEditor>(*rig.songWindow(), "Title");
    rig.typeTitle("Late bus");
    rig.drop("Bus", "Drafts");
    REQUIRE(rig.desk.file() == songs.drafts.getChildFile("Bus.rib"));
    CHECK(title.getText() == "Late bus");
    REQUIRE(rig.button("Rename").isEnabled());
    rig.click(rig.button("Rename"));
    REQUIRE(rig.waitUntil([&] { return rig.desk.file() == songs.drafts.getChildFile("Late bus.rib"); }));
    rig.settle();
    CHECK(rig.desk.file().existsAsFile());
    CHECK_FALSE(songs.drafts.getChildFile("Bus.rib").exists());
    CHECK_FALSE(songs.bus.exists());
    CHECK(title.getText() == "Late bus");
    CHECK(rig.button("Save").isShowing()); // It is no longer Rename.
}

TEST_CASE("the words about a move fit beside Cancel, and only names are cut")
{
    Moved moved{.name = "Night bus", .folder = "Drafts"};
    juce::StringArray lines;
    const auto fails = [&](std::optional<DiskResult> reason, const char* why = "") {
        moved.whyNot = {SaveTrouble::other, {ErrorKind::refused, why}, reason};
    };
    SUBCASE("moved")
    {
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
    SUBCASE("locked")
    {
        fails(DiskResult::locked);
        lines = {"Night bus was not moved.", "The file is locked."};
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
        moved.whyNot->trouble = SaveTrouble::driveIsNotSafe;
        lines = {"Night bus was not moved.", "RibBit can't move files safely on this drive."};
    }
    SUBCASE("a drive that has kept two names for the song")
    {
        fails({}, "A longer text, which the desk shows.");
        moved.whyNot->trouble = SaveTrouble::dataHasTwoNames;
        lines = {"Night bus was not moved.", "The drive has two names for this song."};
    }
    SUBCASE("another file is being saved, read or deleted")
    {
        fails({}, "RibBit is busy with another file.");
        lines = {"Night bus was not moved.", "RibBit is busy with another file."};
    }
    SUBCASE("a reason that the disk did not give")
    {
        fails({}, "It is only a link to a song in another folder.");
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
    moved.name = "A long name that a person gave to a song because it was late";
    moved.folder = "Everything from the summer before last, sorted by mood";
    const auto cut = MovedNote::linesFor(moved, width);
    REQUIRE(cut.size() == lines.size());
    for (int line = 0; line < cut.size(); ++line) {
        CAPTURE(cut[line]);
        CHECK(widthOf(cut[line]) <= width);
        CHECK(cut[line].getLastCharacter() == lines[line].getLastCharacter()); // Only the names are cut.
    }
    CHECK(cut[0].contains(dots));
}

TEST_CASE("Version mode: a version that is open in the other place stays there, with its unsaved changes")
{
    for (const bool isInGallery : {false, true}) {
        CAPTURE(isInGallery);
        const SongsWithFolder songs;
        const auto content = contentOf(songs.bus);
        const auto versions = {"Bus v2.rib", "Bus v3.rib"};
        for (const auto* name : versions) {
            const auto version = songs.folders.songs.getChildFile(name);
            REQUIRE(songs.bus.copyFileTo(version));
            TwoSongs::setDaysOld(version, 3);
        }
        DragPage rig{songs}; // "Bus" is open in A.
        const auto show = [&rig](WhichSong song) {
            REQUIRE(rig.waitUntil([&rig] { return rig.desk.canChangeSongs(); }));
            rig.desk.show(song);
            REQUIRE(rig.desk.songInView() == song);
        };
        show(WhichSong::b);
        rig.open(songs.tram);
        rig.settle();
        REQUIRE(rig.songWindow() == nullptr); // It closes when a song opens.
        const test::DoubleClickTime time{0};  // Or the page would take no click for a moment after that.
        rig.openSongWindow();
        rig.click(rig.button("Version mode"));
        REQUIRE(rig.songWindow()->songBrowser().isVersionMode());
        if (isInGallery)
            rig.showGallery();

        const auto place = rig.placeOf("Drafts");
        rig.carry("Bus", place);
        rig.window.releaseAt(rig.page, place.toFloat(), rig.time += 20, DragPage::mouse);
        rig.waitForQuestion();
        CHECK(rig.desk.question()->title == "2 of 3 versions are in Drafts.");
        CHECK(rig.desk.question()->lines == juce::StringArray{"Bus.rib: It is open in A."});
        rig.answer("OK");
        rig.settle();
        CHECK(rig.note().isEmpty()); // The question has said it all.
        for (const auto* name : versions) {
            CHECK_FALSE(songs.folders.songs.getChildFile(name).exists());
            CHECK(contentOf(songs.drafts.getChildFile(name)) == content);
        }
        CHECK(contentOf(songs.bus) == content);
        CHECK(rig.desk.file() == songs.tram);

        show(WhichSong::a);
        CHECK(rig.desk.file() == songs.bus);
        CHECK(rig.desk.hasUnsavedChanges());
        CHECK(rig.tempo() == Tempo{150});
        rig.desk.save();
        REQUIRE(rig.waitUntil([&rig] { return !rig.desk.isSaving() && !rig.desk.hasUnsavedChanges(); }));
        CHECK(contentOf(songs.bus) != content);
        CHECK_FALSE(songs.drafts.getChildFile("Bus.rib").exists());
    }
}

// The drag and what is said after it, in both views and both sizes of the window, when this names a folder:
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
            const auto file = songs.folders.songs.getChildFile(juce::String{name} + ".rib");
            const auto text = songToText(songWithManyChips(5 * age, age), soundRulesOf(controlTable()));
            REQUIRE_MESSAGE(text, text.error().message);
            REQUIRE(file.replaceWithText(juce::String{text.value()}));
            TwoSongs::setDaysOld(file, age++);
        }
        REQUIRE(songs.tram.copyFileTo(songs.drafts.getChildFile("Night bus.rib")));
        DragPage rig{songs};
        const auto save = [&](const juce::String& name) {
            const auto view = juce::String{rig.gallery().isShowing() ? "gallery-" : "list-"};
            do {
                rig.settle();
                rig.page.createComponentSnapshot(rig.page.getLocalBounds()); // Asks for the pictures of the songs.
            } while (rig.songWindow()->songPicture().isDrawing() || rig.gallery().isWorking());
            const auto file = view + name + "-" + juce::String(rig.page.getWidth()) + ".png";
            CHECK(savePicture(rig.page, juce::File{folder}.getChildFile(file)).wasOk());
        };
        for (const juce::Point size : {juce::Point{960, 600}, {1280, 800}}) {
            rig.window.setSize(size.x, size.y);
            rig.page.setSize(size.x, size.y);
            for (const auto* view : {"Gallery", "List"}) {
                rig.click(rig.button(view));
                rig.click(rig.button("Cancel"));
                save("before");
                rig.carry("Night bus", rig.placeOf("Drafts"));
                save("over-folder");
                rig.release(rig.placeOf("Drafts"));
                save("name-taken");
                rig.drop("Tram", "Live set");
                save("moved");
                rig.songWindow()->songBrowser().goTo(pathTo(songs.folders.songs.getChildFile("Finished")));
                save("empty-folder");
                rig.click(rig.button("Cancel"));
                REQUIRE(songs.folders.songs.getChildFile("Live set/Tram.rib").moveFileTo(songs.tram));
            }
        }
    }
    juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
}
