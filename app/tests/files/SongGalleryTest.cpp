#include "QuickPage.h"
#include "RealRig.h"
#include "files/SynthRules.h"
#include "songfile/format/SongText.h"
#include "tests/support/Songs.h"

#include <mutex>

using namespace iconsequence;
using juce::KeyPress;

namespace {
constexpr int iconSize = 168, pictureSize = 156;

// Its threads can go on after a test, so it stays until the program ends. It counts what is read.
struct CountingDisk {
    CountingDisk()
    {
        disk.beforeRead = [this](const std::filesystem::path& path) -> std::optional<DiskResult> {
            const std::lock_guard guard(mutex);
            const auto name = toText(textOf(path.stem()));
            if (names.isEmpty() || names[names.size() - 1] != name) // A large file is read twice.
                names.add(name);
            return std::nullopt;
        };
        disk.isInCloud = [](const std::filesystem::path& path) { return path.stem() == "In the cloud"; };
    }
    juce::StringArray read()
    {
        const std::lock_guard guard(mutex);
        return std::exchange(names, {});
    }

    test::DiskWithOthers disk;

private:
    std::mutex mutex;
    juce::StringArray names;
};

CountingDisk& countingDisk()
{
    static CountingDisk disk;
    return disk;
}

Song songOf(int columns, int pitch)
{
    auto song = songWithFourPatterns();
    slotIn(song, 0, {0, 0}) = Note{.pitch = Pitch{pitch}};
    while (static_cast<int>(song.order.size()) < columns)
        song.order.push_back({.patterns = song.order.front().patterns});
    return song;
}

// Like the screen, it paints again when a picture has come.
juce::Image withAllIcons(SongGallery& gallery)
{
    for (;;) {
        const auto image = gallery.createComponentSnapshot(gallery.getLocalBounds());
        if (!gallery.isWorking())
            return image;
        const auto start = juce::Time::getMillisecondCounter();
        while (gallery.isWorking()) {
            juce::Thread::sleep(1);
            test::deliverMessages();
            REQUIRE(juce::Time::getMillisecondCounter() - start < 20'000);
        }
    }
}

bool hasPictureOf(const Song& song, const juce::Image& image, juce::Rectangle<int> entry)
{
    const auto layout = songs::songPictureLayout(static_cast<int>(song.order.size()), pictureSize, 1);
    const auto expected = songs::songPicture(song, layout, songs::digitShapes(), *look::palette());
    const auto corner = entry.getPosition() + juce::Point{6, 6};
    for (int y = 0; y < pictureSize; ++y)
        for (int x = 0; x < pictureSize; ++x)
            if (image.getPixelAt(corner.x + x, corner.y + y).withAlpha(1.0f) != expected.getPixelAt(x, y))
                return false;
    return true;
}

// The first entry is the way up. The numbers here count from the one after it: the folder "Demos", with the song "Car"
// in it, and then the songs that a test adds.
struct Gallery : test::QuickPage {
    Gallery() : QuickPage(BrowsedDisk{.disk = countingDisk().disk})
    {
        countingDisk().read();
        app.settings.setValue(SongWindow::asListSetting, false);
        add("Demos/Car", songOf(2, 48), 0);
    }
    ~Gallery()
    {
        if (songWindow() != nullptr)
            waitForIcons();
    }

    juce::File file(const juce::String& name) const { return folders.songs.getChildFile(name + ".rib"); }
    void add(const juce::String& name, const Song& song, int daysAgo)
    {
        const auto text = songToText(song, soundRulesOf(controlTable()));
        REQUIRE(text);
        addFile(name, juce::String{text.value()}, daysAgo);
    }
    void addFile(const juce::String& name, const juce::String& text, int daysAgo)
    {
        putOnDisk(file(name), text);
        REQUIRE(file(name).setLastModificationTime(now - juce::RelativeTime::days(daysAgo)));
        keeper->files.insert_or_assign(pathTo(file(name)), ReadSong{test::songCalled(name.toStdString()), {}, {}});
    }

    SongWindow* songWindow() { return test::partOf<SongWindow>(page); }
    SongGallery& gallery() { return *test::partOf<SongGallery>(*songWindow()); }
    // The gallery has the keyboard then.
    void open(int entries)
    {
        if (songWindow() == nullptr)
            type(KeyPress{KeyPress::escapeKey});
        REQUIRE(songWindow() != nullptr);
        REQUIRE(static_cast<int>(songBrowser()->rows().size()) == 1 + entries);
    }
    void refresh()
    {
        songBrowser()->refresh();
        settle();
    }
    juce::Image waitForIcons() { return withAllIcons(gallery()); }
    bool shows(const juce::Image& image, int entry, const Song& song)
    {
        return hasPictureOf(song, image, areaOf(entry));
    }

    juce::Rectangle<int> areaOf(int number) { return gallery().placeOf(1 + number); }
    juce::Point<int> entry(int number)
    {
        return page.getLocalPoint(&gallery(), areaOf(number).withHeight(iconSize).getCentre());
    }
    juce::String chosen()
    {
        const auto* row = songBrowser()->chosen();
        return row != nullptr ? row->name : juce::String{};
    }
    bool isInView(int number) { return gallery().getLocalBounds().contains(areaOf(number)); }
    juce::String openSong() const { return toText(app.editor.song().name); }

    const juce::Time now = juce::Time::getCurrentTime();
};
} // namespace

TEST_CASE("the songs are a gallery at first, and RibBit remembers when somebody wants the list")
{
    Gallery rig;
    rig.app.settings.removeValue(SongWindow::asListSetting);
    rig.open(1);
    const auto isList = [&rig] { return test::partOf<juce::ListBox>(*rig.songWindow())->isShowing(); };
    const auto press = [&rig](const juce::String& text) {
        rig.click(rig.placeOf(test::PageRig::button(*rig.songWindow(), text)));
    };
    CHECK(rig.gallery().isShowing());
    CHECK_FALSE(isList());
    press("List");
    CHECK_FALSE(rig.gallery().isShowing());
    CHECK(isList());
    rig.type(KeyPress{KeyPress::escapeKey});
    REQUIRE(rig.songWindow() == nullptr);
    rig.open(1);
    CHECK(isList());
    press("Gallery");
    CHECK(rig.gallery().isShowing());
    CHECK_FALSE(isList());
    rig.type(KeyPress{KeyPress::escapeKey});
    REQUIRE(rig.songWindow() == nullptr);
    rig.open(1);
    CHECK(rig.gallery().isShowing());
}

TEST_CASE("each song shows the picture of its chips, as its file was last saved")
{
    Gallery rig;
    const auto shortSong = songOf(3, 60), longSong = songOf(200, 45), changedSong = songOf(9, 72);
    rig.add("Bus", shortSong, 0);
    rig.add("Tram", longSong, 1);
    rig.open(3);
    auto image = rig.waitForIcons();
    CHECK(rig.shows(image, 1, shortSong));
    CHECK(rig.shows(image, 2, longSong));
    CHECK(countingDisk().read() == juce::StringArray{"Bus", "Tram"});

    rig.refresh(); // Nothing has changed, so nothing is read again.
    rig.waitForIcons();
    CHECK(countingDisk().read().isEmpty());

    rig.add("Bus", changedSong, -1);
    rig.refresh();
    image = rig.waitForIcons();
    CHECK(rig.shows(image, 1, changedSong));
    CHECK(rig.shows(image, 2, longSong));
    CHECK(countingDisk().read() == juce::StringArray{"Bus"});
}

TEST_CASE("a song that cannot be read gets a plain icon, and one in the cloud is not fetched for it")
{
    Gallery rig;
    rig.addFile("Damaged", "Not a song", 0);
    rig.add("In the cloud", songOf(3, 60), 1);
    rig.add("Bus", songOf(3, 60), 2);
    rig.open(4);
    const auto image = rig.waitForIcons();
    CHECK(countingDisk().read() == juce::StringArray{"Damaged", "Bus"});
    const auto iconOf = [&](int entry) {
        return image.getClippedImage(rig.areaOf(entry).withHeight(iconSize)).createCopy();
    };
    const auto areAlike = [](const juce::Image& one, const juce::Image& other) {
        for (int y = 0; y < iconSize; ++y)
            for (int x = 0; x < iconSize; ++x)
                if (one.getPixelAt(x, y) != other.getPixelAt(x, y))
                    return false;
        return true;
    };
    CHECK(areAlike(iconOf(1), iconOf(2)));
    CHECK_FALSE(areAlike(iconOf(1), iconOf(0))); // Not the sign of a folder.
    CHECK(rig.shows(image, 3, songOf(3, 60)));
}

TEST_CASE("clicks do the same in the gallery as in the list")
{
    Gallery rig;
    rig.add("Bus", songOf(3, 60), 0);
    rig.add("Tram", songOf(4, 60), 1);
    rig.open(3);
    SUBCASE("a click chooses")
    {
        rig.click(rig.entry(1));
        CHECK(rig.chosen() == "Bus");
        CHECK(rig.openSong() != "Bus");
        rig.click(rig.entry(2));
        CHECK(rig.chosen() == "Tram");
        rig.click(rig.placeOf(test::PageRig::button(*rig.songWindow(), "Open")));
        CHECK(rig.openSong() == "Tram");
    }
    SUBCASE("a click beside them changes nothing")
    {
        rig.click(rig.entry(1));
        rig.click(rig.entry(1) + juce::Point{0, 2 * iconSize});
        CHECK(rig.chosen() == "Bus");
    }
    SUBCASE("a double click opens")
    {
        rig.clickTimes(2, rig.entry(2));
        CHECK(rig.openSong() == "Tram");
        CHECK(rig.songWindow() == nullptr);
    }
    SUBCASE("two clicks on two songs open none")
    {
        rig.click(rig.entry(1));
        rig.click(rig.entry(2), 150);
        CHECK(rig.chosen() == "Tram");
        CHECK(rig.songWindow() != nullptr);
    }
    SUBCASE("the clicks after a double click on a folder do nothing in it")
    {
        rig.clickTimes(4, rig.entry(0));
        CHECK(rig.songBrowser()->rows().size() == 2);
        CHECK(rig.songBrowser()->rows().back().name == "Car");
        CHECK(rig.chosen().isEmpty());
        CHECK(rig.songWindow() != nullptr);
    }
}

TEST_CASE("the arrow keys walk through the gallery, and Return and Delete do the same as in the list")
{
    Gallery rig;
    for (int song = 1; song <= 5; ++song) // With the way up and the folder, a row of four and a row of three
        rig.add("Song " + juce::String(song), songOf(3, 60), song);
    rig.open(6);
    CHECK(rig.gallery().hasKeyboardFocus(true));
    const auto after = [&rig](int key) {
        rig.type(KeyPress{key});
        return rig.chosen();
    };
    CHECK(after(KeyPress::rightKey) == "..");
    CHECK(after(KeyPress::rightKey) == "Demos");
    CHECK(after(KeyPress::rightKey) == "Song 1");
    CHECK(after(KeyPress::downKey) == "Song 5");
    CHECK(after(KeyPress::rightKey) == "Song 5");
    CHECK(after(KeyPress::upKey) == "Song 1");
    CHECK(after(KeyPress::upKey) == "Song 1");
    CHECK(after(KeyPress::endKey) == "Song 5");
    CHECK(after(KeyPress::homeKey) == "..");
    CHECK(after(KeyPress::leftKey) == "..");
    CHECK(after(KeyPress::pageDownKey) == "Song 3");
    CHECK(after(KeyPress::pageUpKey) == "..");
    rig.type(KeyPress{KeyPress::endKey});
    rig.type(KeyPress{KeyPress::leftKey});
    SUBCASE("Delete")
    {
        rig.type(KeyPress{KeyPress::deleteKey});
        CHECK(rig.asked().contains("Song 4"));
    }
    SUBCASE("Return")
    {
        rig.type(KeyPress{KeyPress::returnKey});
        CHECK(rig.openSong() == "Song 4");
    }
}

TEST_CASE("after a click on Gallery or List, the arrow keys walk through the songs")
{
    Gallery rig;
    rig.add("Bus", songOf(3, 60), 0);
    rig.open(2);
    for (const juce::String view : {"List", "Gallery", "Gallery", "List", "List"}) {
        CAPTURE(view);
        rig.click(rig.placeOf(test::PageRig::button(*rig.songWindow(), view)));
        rig.type(KeyPress{KeyPress::homeKey});
        CHECK(rig.chosen() == "..");
        rig.type(KeyPress{view == "List" ? KeyPress::downKey : KeyPress::rightKey});
        CHECK(rig.chosen() == "Demos");
    }
}

TEST_CASE("a song that is renamed takes its picture along, and is still the one that is chosen")
{
    for (const bool isList : {false, true}) {
        CAPTURE(isList);
        const test::TemporaryFolder disk;
        const auto folder = disk.appFolders().songs;
        REQUIRE(folder.createDirectory().wasOk());
        test::RealRig rig{disk.appFolders()};
        REQUIRE(rig.app.workspace.openSong(songOf(3, 60)).ok());
        rig.saveIn(folder.getChildFile("Tram.rib"));
        REQUIRE(rig.app.workspace.openSong(songOf(7, 45)).ok());
        rig.saveIn(folder.getChildFile("Bus.rib"));

        rig.app.settings.setValue(SongWindow::asListSetting, isList);
        SongWindow window{rig.app, rig.desk};
        window.setSize(1200, 700);
        auto& gallery = *test::partOf<SongGallery>(window);
        const auto entryCalled = [&](const juce::String& name) {
            const auto& rows = window.songBrowser().rows();
            const auto found = std::ranges::find(rows, name, &SongBrowser::Row::name);
            return found != rows.end() ? static_cast<int>(found - rows.begin()) : -1;
        };
        REQUIRE(rig.waitUntil([&] { return !window.isWorking() && entryCalled("Bus") >= 0; }));
        if (!isList)
            withAllIcons(gallery);

        test::find<juce::TextEditor>(window, "Title").setText("Late bus");
        test::deliverMessages();
        auto& rename = test::PageRig::button(window, "Rename");
        CHECK(rename.isEnabled());
        rename.onClick();
        REQUIRE(rig.waitUntil([&] { return !window.isWorking() && entryCalled("Late bus") >= 0; }));
        CHECK(entryCalled("Bus") == -1);
        CHECK(window.songBrowser().rows().size() == 3); // With the way up
        REQUIRE(window.songBrowser().chosen() != nullptr);
        CHECK(window.songBrowser().chosen()->name == "Late bus");
        if (isList)
            continue; // It has no pictures.
        const auto image = withAllIcons(gallery);
        CHECK(hasPictureOf(songOf(7, 45), image, gallery.placeOf(entryCalled("Late bus"))));
        CHECK(hasPictureOf(songOf(3, 60), image, gallery.placeOf(entryCalled("Tram"))));
    }
}

TEST_CASE("the gallery scrolls to what is chosen, and stays where somebody has scrolled to")
{
    Gallery rig;
    for (int song = 1; song <= 30; ++song)
        rig.add("Song " + juce::String(song), songOf(1, 60), song);
    rig.open(31);
    CHECK(rig.isInView(0));
    CHECK_FALSE(rig.isInView(30));
    rig.type(KeyPress{KeyPress::endKey});
    CHECK(rig.isInView(30));
    CHECK_FALSE(rig.isInView(0));

    test::partOf<juce::Viewport>(rig.gallery())->setViewPosition(0, 0);
    rig.add("Song 31", songOf(1, 60), 31);
    rig.refresh();
    CHECK(rig.isInView(0));
    CHECK(rig.chosen() == "Song 30");
    rig.type(KeyPress{KeyPress::rightKey});
    CHECK(rig.chosen() == "Song 31");
    CHECK(rig.isInView(31));
}

TEST_CASE("the songs in view are drawn first, and 1,000 songs do not hold up the screen")
{
    Gallery rig;
    for (int song = 1; song <= 1000; ++song)
        rig.add("Song " + juce::String(song), songOf(1, 60), song);
    rig.open(1001);
    const auto start = juce::Time::getMillisecondCounterHiRes();
    rig.gallery().createComponentSnapshot(rig.gallery().getLocalBounds());
    const auto milliseconds = juce::Time::getMillisecondCounterHiRes() - start;
    MESSAGE("to draw the gallery took ", milliseconds, " ms");
    CHECK(milliseconds < 500);

    rig.waitForIcons();
    const auto read = countingDisk().read();
    CHECK(read.size() < 40); // Those in view, and a page on each side.
    CHECK(read[0] == "Song 1");
    CHECK(read[1] == "Song 2");
    test::partOf<juce::Viewport>(rig.gallery())->setViewPosition(0, 13 + 50 * 228);
    rig.waitForIcons();
    CHECK(countingDisk().read()[0] == "Song 199"); // The first one in view now, after the way up and the folder.
}

TEST_CASE("the gallery shows a name whole that is cut off, and a screen reader hears what each entry is")
{
    Gallery rig;
    const auto longName = "A name that goes on and on" + juce::String::repeatedString(" and on", 10);
    rig.add("Bus", songOf(1, 60), 0);
    rig.add(longName, songOf(1, 60), 1);
    rig.open(3);
    juce::StringArray titles;
    const std::function<void(juce::Component&)> collect = [&](juce::Component& part) {
        for (auto* child : part.getChildren()) {
            const auto handler = child->createAccessibilityHandler();
            if (handler != nullptr && handler->getRole() == juce::AccessibilityRole::listItem)
                titles.add(handler->getTitle());
            collect(*child);
        }
    };
    collect(rig.gallery());
    REQUIRE(titles.size() == 4);
    CHECK(titles[0] == "Folder above");
    CHECK(titles[1] == "Demos, folder");
    CHECK(titles[2].startsWith("Bus, saved "));
    CHECK(titles[3].startsWith(longName + ", saved "));
    CHECK(rig.gallery().getTitle() == "Folders and songs");
    CHECK(rig.gallery().tooltipOf(2).isEmpty());
    CHECK(rig.gallery().tooltipOf(3) == longName);
}
