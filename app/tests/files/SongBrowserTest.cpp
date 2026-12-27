#include "DeskRig.h"
#include "DrivesInMemory.h"
#include "files/Paths.h"

using namespace iconsequence;
using Kind = SongBrowser::Row::Kind;
using Path = std::filesystem::path;

namespace {
const juce::String reading = juce::String::fromUTF8("Reading\xe2\x80\xa6");
const juce::String noAnswer = "This drive does not answer. You can go on with another folder.";
const juce::String notThere = "This folder is not there. It may have been moved, renamed or deleted.";
const juce::String nothingHere = "No folders or songs here.";

// A desk whose songs are on drives in memory, and the browser of the SONG window without the window.
struct Browsing {
    explicit Browsing(int untilReading = 30, int untilNoAnswer = 150)
        : rig(std::make_unique<juce::PropertySet>(), std::nullopt,
              {.disk = disk,
               .nameOfDrive = [this](const Path& drive) { return drive == stick ? "Blue stick" : "Computer"; },
               .millisecondsUntilReading = untilReading,
               .millisecondsUntilNoAnswer = untilNoAnswer})
    {
        rig.desk.millisecondsUntilSaying = untilReading;
        disk.addDrive(computer);
        disk.addDrive(stick);
        disk.addSong(songs / "Bus.rib", 2);
        disk.addSong(songs / "Tram.rib", 1);
        disk.addFolder(songs / "Old");
        disk.addSong(songs / "Demos/Ferry.rib");
        disk.addSong(stick / "Band/Car.rib");
    }
    ~Browsing()
    {
        CHECK(disk.timesAskedByScreen() == 0);
        CHECK(disk.unexpectedCalls() == 0);
    }

    template <typename Test>
    bool waitUntil(Test test, int milliseconds = 10'000)
    {
        const auto end = juce::Time::getMillisecondCounter() + static_cast<juce::uint32>(milliseconds);
        while (!test() && juce::Time::getMillisecondCounter() < end) {
            rig.keeper->deliver();
            test::deliverMessages();
            juce::Thread::sleep(1);
        }
        return test();
    }
    void settle()
    {
        REQUIRE(waitUntil([this] { return !browser.isWorking(); }));
        rig.settle();
        REQUIRE(waitUntil([this] { return !browser.isWorking(); }));
    }
    void goHome()
    {
        browser.goHome();
        settle();
    }
    void goTo(const Path& folder)
    {
        browser.goTo(folder);
        settle();
    }
    void type(const juce::String& path)
    {
        browser.goToTyped(path);
        settle();
    }
    void choose(const Path& path)
    {
        browser.choose(path);
        REQUIRE(browser.chosen() != nullptr);
    }
    void openChosen()
    {
        browser.openChosen();
        settle();
    }

    // Opens it from outside, as with a double click in Finder.
    void openSong(const Path& path)
    {
        addToKeeper(path);
        rig.desk.open(fileOf(path));
        rig.settle();
        REQUIRE(pathTo(rig.desk.file()) == path);
    }
    void addToKeeper(const Path& path)
    {
        const auto [file, content, drive] = disk.seen(path);
        rig.keeper->files.insert_or_assign(
            path, ReadSong{test::songCalled(textOf(path.stem())), {}, {.content = content, .drive = drive}});
    }
    void saveAs(const Path& path)
    {
        rig.edit(static_cast<int>(100 + rig.keeper->allSaves.size()));
        rig.desk.saveAs();
        rig.settle();
        disk.addSong(path);
        rig.windows->choose(fileOf(path));
        settle();
        REQUIRE(pathTo(rig.desk.file()) == path);
    }

    // Such as "Demos/, Old/, [Tram], Bus*": Demos and Old are folders, Tram is chosen, and Bus is open.
    juce::String shown() const
    {
        juce::StringArray names;
        for (const auto& row : browser.rows()) {
            const auto name = row.name + (row.kind == Kind::folder ? "/" : row.kind == Kind::drive ? ":" : "");
            names.add((&row == browser.chosen() ? "[" + name + "]" : name) + (browser.isOpenSong(row) ? "*" : ""));
        }
        return names.joinIntoString(", ");
    }
    juce::String shownFolder() const { return browser.pathText(); }
    juce::String waitsFor() const // As the line beside Cancel says it.
    {
        const auto* const waits = browser.waitsForDrive();
        return waits != nullptr ? waits->what + " " + waits->why : juce::String{};
    }
    static juce::String text(const Path& path) { return toText(textOf(path)); }

    test::DrivesInMemory& disk = test::DrivesInMemory::make();
#if JUCE_WINDOWS
    const Path stick{"S:\\"};
#else
    const Path stick{"/Volumes/Stick"};
#endif
    test::DeskRig rig;
    const Path songs = pathTo(rig.folders.songs);
    const Path computer = songs.root_path();
    SongBrowser browser{rig.desk};
};
} // namespace

TEST_CASE("browsing: it begins in the Songs folder, and with an open song in the folder of that one")
{
    Browsing rig;
    SUBCASE("a song that was never saved")
    {
        rig.goHome();
        CHECK(rig.shownFolder() == rig.text(rig.songs));
        CHECK(rig.shown() == "Demos/, Old/, Tram, Bus"); // Folders by name, then the newest song first.
        CHECK(rig.browser.message().isEmpty());
    }
    SUBCASE("a song in the Songs folder")
    {
        rig.openSong(rig.songs / "Bus.rib");
        rig.goHome();
        CHECK(rig.shown() == "Demos/, Old/, Tram, [Bus]*");
    }
    SUBCASE("a song in another folder")
    {
        rig.openSong(rig.stick / "Band/Car.rib");
        rig.goHome();
        CHECK(rig.shownFolder() == rig.text(rig.stick / "Band"));
        CHECK(rig.shown() == "[Car]*");
        rig.goTo(rig.songs);
        CHECK(rig.shown() == "Demos/, Old/, Tram, Bus");
        rig.goHome(); // As Cancel does.
        CHECK(rig.shown() == "[Car]*");
    }
}

TEST_CASE("browsing: before the first save there is no Songs folder, and that is no mistake")
{
    Browsing rig;
    rig.disk.takeAway(rig.songs);
    rig.goHome();
    CHECK(rig.browser.message() == nothingHere);
    rig.saveAs(rig.songs / "First.rib");
    CHECK(rig.shown() == "[First]*");
    CHECK(rig.browser.message().isEmpty());
}

TEST_CASE("browsing: a folder that is chosen opens, and the way up leads back to it")
{
    Browsing rig;
    rig.goHome();
    rig.choose(rig.songs / "Demos");
    rig.openChosen();
    CHECK(rig.shownFolder() == rig.text(rig.songs / "Demos"));
    CHECK(rig.shown() == "Ferry"); // A held Return must not go on with the first row.
    CHECK(rig.rig.desk.file() == juce::File{});

    rig.browser.goUp();
    rig.settle();
    CHECK(rig.shownFolder() == rig.text(rig.songs));
    CHECK(rig.shown() == "[Demos/], Old/, Tram, Bus");
}

TEST_CASE("browsing: above the top of a drive are the drives, with the names that people know")
{
    Browsing rig;
    rig.goTo(rig.stick / "Band");
    rig.browser.goUp();
    rig.settle();
    CHECK(rig.shown() == "[Band/]");
    CHECK(rig.browser.canGoUp());
    rig.browser.goUp();
    CHECK(rig.waitUntil([&] { return rig.shown() == "Computer:, [Blue stick:]"; }));
    CHECK(rig.shownFolder().isEmpty());
    CHECK_FALSE(rig.browser.canGoUp());
    rig.browser.goUp(); // There is nothing above.
    CHECK(rig.shown() == "Computer:, [Blue stick:]");

    rig.openChosen();
    CHECK(rig.shownFolder() == rig.text(rig.stick));
    CHECK(rig.shown() == "Band/");
    rig.goHome();
    CHECK(rig.shown() == "Demos/, Old/, Tram, Bus");
}

TEST_CASE("browsing: a link to a folder and one to a song work like what they lead to")
{
    Browsing rig;
    rig.disk.addLink(rig.songs / "Band on the stick", rig.stick / "Band");
    rig.disk.addLink(rig.songs / "Car too.rib", rig.stick / "Band/Car.rib");
    rig.openSong(rig.stick / "Band/Car.rib");

    rig.goTo(rig.songs);
    CHECK(rig.shown().contains("Car too*")); // It is the same song.
    rig.choose(rig.songs / "Band on the stick");
    rig.openChosen();
    CHECK(rig.shownFolder() == rig.text(rig.songs / "Band on the stick"));
    CHECK(rig.shown() == "Car*");
    rig.browser.goUp();
    rig.settle();
    CHECK(rig.shownFolder() == rig.text(rig.songs));
    CHECK(rig.shown().contains("[Band on the stick/]"));

    // Another name for the same file is another song: a save replaces only the one that is open.
    rig.disk.addHardLink(rig.songs / "Old/Car.rib", rig.stick / "Band/Car.rib");
    rig.goTo(rig.songs / "Old");
    CHECK(rig.shown() == "Car");
}

TEST_CASE("browsing: a slow drive says that it is still reading, but not at once")
{
    Browsing rig{150, 10'000};
    rig.goHome();
    rig.disk.stopAnswering(rig.stick);
    rig.browser.goTo(rig.stick / "Band");
    CHECK(rig.shown().isEmpty()); // Nobody can click a song of the last folder now.
    CHECK(rig.browser.message().isEmpty());
    CHECK(rig.shownFolder() == rig.text(rig.stick / "Band"));
    CHECK(rig.waitUntil([&] { return rig.browser.message() == reading; }));
    rig.disk.letAnswer(rig.stick);
    CHECK(rig.waitUntil([&] { return rig.shown() == "Car"; }));
    CHECK(rig.browser.message().isEmpty());
}

TEST_CASE("browsing: after a drive that does not answer, everything else goes on")
{
    Browsing rig;
    rig.disk.stopAnswering(rig.stick);
    rig.browser.goTo(rig.stick / "Band");
    CHECK(rig.waitUntil([&] { return rig.browser.message() == noAnswer; }));
    CHECK(rig.shown().isEmpty());
    SUBCASE("the way up, as far as the drives")
    {
        rig.browser.goUp();
        CHECK(rig.shownFolder() == rig.text(rig.stick));
        CHECK(rig.waitUntil([&] { return rig.browser.message() == noAnswer; }));
        rig.browser.goUp();
        CHECK(rig.waitUntil([&] { return rig.shown().contains("[Blue stick:]"); }));
    }
    SUBCASE("another folder")
    {
        rig.type(rig.text(rig.songs));
        CHECK(rig.shown() == "Demos/, Old/, Tram, Bus");
    }
    SUBCASE("Cancel")
    {
        rig.goHome();
        CHECK(rig.shown() == "Demos/, Old/, Tram, Bus");
        rig.disk.letAnswer(rig.stick); // Its songs come for nobody.
        CHECK_FALSE(rig.waitUntil([&] { return rig.shown().contains("Car"); }, 200));
        CHECK(rig.shownFolder() == rig.text(rig.songs));
    }
    SUBCASE("or its songs after all, if nobody has gone on")
    {
        rig.disk.letAnswer(rig.stick);
        CHECK(rig.waitUntil([&] { return rig.shown() == "Car"; }));
        CHECK(rig.browser.message().isEmpty());
    }
    SUBCASE("and the window can close")
    {
        const auto start = juce::Time::getMillisecondCounter();
        {
            SongBrowser other{rig.rig.desk};
            other.goTo(rig.stick / "Band/Old");
        }
        CHECK(juce::Time::getMillisecondCounter() - start < 1000);
    }
    rig.disk.letAnswer(rig.stick);
}

TEST_CASE("browsing: the list says why a folder does not show")
{
    Browsing rig;
    SUBCASE("it is gone")
    {
        rig.goTo(rig.songs / "Gone/Inside");
        CHECK(rig.browser.message() == notThere);
    }
    SUBCASE("its drive is out")
    {
        rig.disk.takeOut(rig.stick);
        rig.goTo(rig.stick / "Band");
        CHECK(rig.browser.message() == "This drive is not connected. Connect it, then open the folder again.");
    }
    SUBCASE("nobody may look into it")
    {
        rig.disk.refuse(rig.songs / "Old");
        rig.goTo(rig.songs / "Old");
#if JUCE_MAC
        CHECK(rig.browser.message() == "macOS does not let RibBit open this folder. You can allow it in System "
                                       "Settings, under Privacy & Security, Files & Folders.");
#else
        CHECK(rig.browser.message() == "Windows does not let RibBit open this folder.");
#endif
    }
    SUBCASE("something else is wrong with it")
    {
        rig.disk.fail(rig.songs / "Old");
        rig.goTo(rig.songs / "Old");
        CHECK(rig.browser.message() == "RibBit could not read this folder. Try again, or choose another one.");
    }
    SUBCASE("there is nothing in it")
    {
        rig.goTo(rig.songs / "Old");
        CHECK(rig.browser.message() == nothingHere);
    }
    CHECK(rig.shown().isEmpty());
    CHECK(rig.browser.canGoUp());
    rig.goHome();
    CHECK(rig.browser.message().isEmpty());
}

TEST_CASE("browsing: a typed path leads to a folder, or to the folder of a file")
{
    Browsing rig;
    rig.goHome();
    SUBCASE("of a folder")
    {
        rig.type(" " + rig.text(rig.stick / "Band") + " ");
        CHECK(rig.shownFolder() == rig.text(rig.stick / "Band"));
        CHECK(rig.shown() == "Car");
    }
    SUBCASE("of a song, which is chosen and does not open")
    {
        rig.addToKeeper(rig.songs / "Bus.rib");
        rig.type(rig.text(rig.songs / "Bus.rib"));
        CHECK(rig.shownFolder() == rig.text(rig.songs));
        CHECK(rig.shown() == "Demos/, Old/, Tram, [Bus]");
        CHECK(rig.rig.desk.file() == juce::File{});
    }
    SUBCASE("of any other file")
    {
        rig.disk.addSong(rig.stick / "Band/Lyrics.txt"); // Only its name says that it is no song.
        rig.type(rig.text(rig.stick / "Band/Lyrics.txt"));
        CHECK(rig.shownFolder() == rig.text(rig.stick / "Band"));
        CHECK(rig.shown() == "Car");
    }
    SUBCASE("from the folder that is shown")
    {
        rig.type("Demos");
        CHECK(rig.shown() == "Ferry");
        rig.type("..");
        CHECK(rig.shown() == "Demos/, Old/, Tram, Bus");
    }
    SUBCASE("that leads nowhere")
    {
        rig.type("Demoz");
        CHECK(rig.browser.message() == notThere);
        CHECK(rig.shownFolder() == rig.text(rig.songs / "Demoz")); // To put it right.
        rig.browser.goUp();
        rig.settle();
        CHECK(rig.shown() == "Demos/, Old/, Tram, Bus");
    }
    SUBCASE("without anything in it")
    {
        const auto visits = rig.browser.visits();
        rig.type(" ");
        CHECK(rig.shown() == "Demos/, Old/, Tram, Bus");
        CHECK(rig.browser.visits() > visits); // So the field shows the folder again.
    }
    SUBCASE("in the list of drives, which is no folder")
    {
        rig.goTo(rig.stick);
        rig.browser.goUp();
        const auto visits = rig.browser.visits();
        rig.type("Band");
        CHECK(rig.browser.message() == notThere);
        CHECK(rig.browser.visits() == visits); // What was typed stays in the field.
        rig.goHome();
        CHECK(rig.shown() == "Demos/, Old/, Tram, Bus");
    }
}

TEST_CASE("browsing: a chosen song opens, whatever way led to its folder")
{
    Browsing rig;
    const auto song = rig.stick / "Band/Car.rib";
    rig.addToKeeper(song);
    rig.disk.addLink(rig.songs / "Linked", rig.stick / "Band");
    SUBCASE("straight")
    {
        rig.goTo(rig.stick / "Band");
        rig.choose(song);
    }
    SUBCASE("through a link")
    {
        rig.goTo(rig.songs / "Linked");
        rig.choose(rig.songs / "Linked/Car.rib");
    }
    CHECK(rig.rig.desk.file() == juce::File{}); // To choose it opens nothing.
    rig.openChosen();
    CHECK(pathTo(rig.rig.desk.file()) == song);
}

TEST_CASE("browsing: a song on a drive that has stopped answering never opens later on")
{
    Browsing rig;
    const auto song = rig.stick / "Band/Car.rib";
    rig.addToKeeper(song);
    rig.goTo(rig.stick / "Band");
    rig.choose(song);
    rig.disk.stopAnswering(rig.stick);
    const auto isOpen = [&] { return rig.rig.desk.file() != juce::File{}; };
    const auto isAsked = [&] { return rig.rig.desk.question() != nullptr; };

    SUBCASE("after the app has said that there is no answer")
    {
        rig.browser.openChosen();
        CHECK(rig.browser.waitsForDrive() == nullptr); // Not in the first moment.
        CHECK(rig.waitUntil([&] { return rig.waitsFor() == "Opening Car. Waiting for the drive."; }));
        CHECK(rig.shown() == "[Car]"); // The list stays where it is.
        CHECK(rig.waitUntil(isAsked));
        CHECK(rig.rig.asked() == "This drive does not answer.");
        CHECK(rig.rig.askedText() == "Choose another folder.");
        CHECK(rig.browser.waitsForDrive() == nullptr);
        rig.rig.answer("OK");
        CHECK(rig.waitUntil([&] { return rig.browser.message() == noAnswer; })); // As in any folder on such a drive.
        rig.disk.letAnswer(rig.stick);
        CHECK(rig.waitUntil([&] { return rig.shown() == "[Car]"; }));
        CHECK_FALSE(rig.waitUntil(isOpen, 100));
        rig.openChosen();
        CHECK(isOpen());
    }
    SUBCASE("after Cancel")
    {
        rig.browser.openChosen();
        CHECK(rig.waitUntil([&] { return rig.browser.waitsForDrive() != nullptr; }));
        rig.goHome(); // The button does this, too.
        CHECK(rig.browser.waitsForDrive() == nullptr);
        rig.disk.letAnswer(rig.stick);
        CHECK_FALSE(rig.waitUntil([&] { return isOpen() || isAsked(); }, 200));
    }
    SUBCASE("and what is pressed while the app says that it waits is forgotten")
    {
        rig.browser.openChosen();
        CHECK(rig.waitUntil([&] { return rig.browser.waitsForDrive() != nullptr; }));
        rig.browser.deleteChosen();
        CHECK(rig.waitsFor() == "Opening Car. Waiting for the drive.");
        rig.disk.letAnswer(rig.stick);
        CHECK(rig.waitUntil(isOpen));
        CHECK_FALSE(isAsked());
    }
    SUBCASE("after somebody has gone to another folder")
    {
        rig.browser.openChosen();
        rig.goTo(rig.songs);
        rig.disk.letAnswer(rig.stick);
        CHECK_FALSE(rig.waitUntil(isOpen, 100));
        CHECK(rig.shown() == "Demos/, Old/, Tram, Bus");
    }
    SUBCASE("after another song was chosen")
    {
        rig.browser.openChosen();
        rig.browser.choose({});
        rig.disk.letAnswer(rig.stick);
        CHECK_FALSE(rig.waitUntil(isOpen, 100));
        CHECK(rig.shown() == "Car");
    }
    SUBCASE("and it is not deleted either")
    {
        rig.browser.deleteChosen();
        CHECK(rig.waitUntil([&] { return rig.waitsFor() == "Deleting Car. Waiting for the drive."; }));
        CHECK(rig.waitUntil(isAsked));
        CHECK(rig.rig.asked() == "This drive does not answer.");
        rig.rig.answer("OK");
        rig.disk.letAnswer(rig.stick);
        CHECK_FALSE(rig.waitUntil(isAsked, 100));
    }
    SUBCASE("but it opens when the drive was only slow")
    {
        rig.browser.openChosen();
        CHECK(rig.waitUntil([&] { return rig.browser.waitsForDrive() != nullptr; }));
        rig.disk.letAnswer(rig.stick);
        CHECK(rig.waitUntil(isOpen));
        CHECK(rig.browser.waitsForDrive() == nullptr);
    }
}

TEST_CASE("browsing: a song that another program has taken away is neither opened nor deleted")
{
    Browsing rig;
    rig.rig.edit(); // Nobody has to answer whether to save this for a song that is not there.
    rig.goHome();
    rig.choose(rig.songs / "Bus.rib");
    juce::String shownAfterwards = "Demos/, Old/, Tram";
    SUBCASE("deleted, before Open")
    {
        rig.disk.takeAway(rig.songs / "Bus.rib");
        rig.openChosen();
    }
    SUBCASE("renamed, before Open")
    {
        rig.disk.giveName(rig.songs / "Bus.rib", rig.songs / "Bus 2.rib");
        rig.openChosen();
        shownAfterwards = "Demos/, Old/, Tram, Bus 2";
    }
    SUBCASE("deleted, before Delete")
    {
        rig.disk.takeAway(rig.songs / "Bus.rib");
        rig.browser.deleteChosen();
        rig.settle();
    }
    SUBCASE("with its folder, before Open")
    {
        rig.disk.giveName(rig.songs, rig.songs.parent_path() / "Other");
        rig.openChosen();
        shownAfterwards = {};
    }
    SUBCASE("with its folder, before Delete")
    {
        rig.disk.giveName(rig.songs, rig.songs.parent_path() / "Other");
        rig.browser.deleteChosen();
        rig.settle();
        shownAfterwards = {};
    }
    SUBCASE("the song that a link leads to, before Open")
    {
        const auto link = rig.songs / "A link.rib";
        rig.disk.addLink(link, rig.stick / "Band/Car.rib");
        rig.goHome();
        rig.choose(link);
        rig.disk.takeAway(rig.stick / "Band/Car.rib");
        rig.openChosen();
        CHECK(rig.rig.asked() == questions::quoted("Car.rib") + " is not there any more.");
        rig.rig.answer("OK");
        CHECK(rig.rig.asked().isEmpty()); // And nothing about unsaved changes.
        CHECK(rig.shown() == "Demos/, Old/, Tram, Bus"); // The link goes from the list, because it leads nowhere.
        return;
    }
    SUBCASE("the song that a link leads to, before the link is deleted")
    {
        const auto link = rig.songs / "A link.rib";
        rig.disk.addLink(link, rig.stick / "Band/Car.rib");
        rig.goHome();
        rig.choose(link);
        rig.disk.takeAway(rig.stick / "Band/Car.rib");
        rig.browser.deleteChosen();
        rig.settle();
        CHECK(rig.rig.asked().contains("Move " + questions::quoted("A link.rib")));
        return;
    }
    SUBCASE("with its drive, before Delete")
    {
        rig.goTo(rig.stick / "Band");
        rig.choose(rig.stick / "Band/Car.rib");
        rig.disk.takeOut(rig.stick);
        rig.browser.deleteChosen();
        rig.settle();
        CHECK(rig.rig.asked() == questions::quoted("Car.rib") + " is not there any more.");
        rig.rig.answer("OK");
        CHECK(rig.browser.message() == "This drive is not connected. Connect it, then open the folder again.");
        return;
    }
    CHECK(rig.rig.asked() == questions::quoted("Bus.rib") + " is not there any more.");
    rig.rig.answer("OK");
    CHECK(rig.rig.asked().isEmpty());
    CHECK(rig.shown() == shownAfterwards);
    CHECK(rig.browser.chosen() == nullptr);
    CHECK(rig.rig.recycled.empty());
}

TEST_CASE("browsing: a folder cannot be deleted")
{
    Browsing rig;
    rig.goHome();
    rig.choose(rig.songs / "Old");
    rig.browser.deleteChosen();
    rig.settle();
    CHECK(rig.rig.asked().isEmpty());
    CHECK(rig.shown() == "Demos/, [Old/], Tram, Bus");
}

TEST_CASE("browsing: after Save as, the folder of the saved song shows, with that song chosen")
{
    Browsing rig;
    rig.openSong(rig.songs / "Bus.rib");
    rig.goTo(rig.songs / "Demos");
    rig.saveAs(rig.stick / "Band/Bus 2.rib");
    CHECK(rig.shownFolder() == rig.text(rig.stick / "Band"));
    CHECK(rig.shown() == "[Bus 2]*, Car");
}

TEST_CASE("browsing: a save gives the open song its new place, and another song stays chosen")
{
    Browsing rig;
    rig.openSong(rig.songs / "Bus.rib");
    rig.goHome();
    CHECK(rig.shown() == "Demos/, Old/, Tram, [Bus]*");
    rig.choose(rig.songs / "Tram.rib");
    rig.rig.edit();
    const auto visits = rig.browser.visits();
    rig.disk.addSong(rig.songs / "Bus.rib"); // What the save writes.
    rig.rig.desk.save();
    rig.settle();
    CHECK(rig.shown() == "Demos/, Old/, Bus*, [Tram]");
    CHECK(rig.browser.visits() == visits); // The list does not jump, and the path field keeps what is typed.

    rig.rig.desk.newSong();
    rig.settle();
    CHECK(rig.shown() == "Demos/, Old/, Bus, [Tram]"); // No song here is open now.
}

TEST_CASE("browsing: while the shown folder is read again, its songs stay in sight")
{
    Browsing rig;
    rig.openSong(rig.stick / "Band/Car.rib");
    rig.goHome();
    rig.disk.stopAnswering(rig.stick);
    rig.rig.edit();
    rig.rig.desk.save();
    rig.rig.settle();
    CHECK_FALSE(rig.waitUntil([&] { return rig.browser.message() == reading; }, 100));
    CHECK(rig.shown() == "[Car]*");
    CHECK(rig.waitUntil([&] { return rig.browser.message() == noAnswer; }));
    rig.disk.letAnswer(rig.stick);
    CHECK(rig.waitUntil([&] { return rig.shown() == "[Car]*"; }));
}

TEST_CASE("browsing: only the newest request shows, however the drives answer")
{
    Browsing rig;
    rig.disk.stopAnswering(rig.songs / "Demos");
    rig.disk.stopAnswering(rig.stick);
    rig.browser.goTo(rig.songs / "Demos");
    rig.browser.goTo(rig.stick / "Band");
    rig.browser.goTo(rig.songs / "Old");
    rig.settle();
    CHECK(rig.browser.message() == nothingHere);
    rig.disk.letAnswer(rig.stick);
    rig.disk.letAnswer(rig.songs / "Demos");
    CHECK_FALSE(rig.waitUntil([&] { return !rig.shown().isEmpty(); }, 100));
    CHECK(rig.shownFolder() == rig.text(rig.songs / "Old"));
}

TEST_CASE("browsing: 1,000 songs and 1,000 folders do not hold up the screen")
{
    Browsing rig{200, 10'000};
    for (int number = 0; number < 1000; ++number) {
        rig.disk.addSong(rig.songs / ("Song " + std::to_string(number) + ".rib"), number);
        rig.disk.addFolder(rig.songs / ("Folder " + std::to_string(number)));
    }
    rig.openSong(rig.songs / "Song 500.rib");
    rig.browser.goHome();
    auto longest = 0.0;
    CHECK(rig.waitUntil([&] {
        const auto start = juce::Time::getMillisecondCounterHiRes();
        test::deliverMessages();
        longest = std::max(longest, juce::Time::getMillisecondCounterHiRes() - start);
        return rig.browser.rows().size() == 2004;
    }));
    MESSAGE("the longest wait of the screen was ", longest, " ms");
    CHECK(longest < 200);
    REQUIRE(rig.browser.chosen() != nullptr);
    CHECK(rig.browser.isOpenSong(*rig.browser.chosen()));
}

TEST_CASE("browsing: every row of the open song is marked, whichever name or link leads to it")
{
    Browsing rig;
    const auto bus = rig.songs / "Bus.rib";
    const auto linkA = rig.songs / "A link.rib";
    const auto linkZ = rig.songs / "Z link.rib";
    const auto links = rig.songs / "Links";
    Path chosen;
    std::vector<Path> openPaths;
    juce::String expected;
    SUBCASE("a link first and the song second")
    {
        rig.disk.addLink(linkA, bus);
        rig.openSong(bus);
        rig.goHome();
        chosen = bus;
        openPaths = {linkA, bus};
        expected = "Demos/, Old/, Tram, A link*, [Bus]*";
    }
    SUBCASE("the song first and a link second")
    {
        rig.disk.addLink(linkZ, bus);
        rig.openSong(bus);
        rig.goHome();
        chosen = bus;
        openPaths = {bus, linkZ};
        expected = "Demos/, Old/, Tram, [Bus]*, Z link*";
    }
    SUBCASE("two links, one to the other, and the song")
    {
        rig.disk.addLink(linkA, bus);
        rig.disk.addLink(linkZ, linkA); // A link to a link.
        rig.openSong(bus);
        rig.goHome();
        chosen = bus;
        openPaths = {linkA, bus, linkZ};
        expected = "Demos/, Old/, Tram, A link*, [Bus]*, Z link*";
    }
    SUBCASE("only a link")
    {
        rig.disk.addLink(links / "Only.rib", bus);
        rig.openSong(links / "Only.rib");
        rig.goHome();
        chosen = links / "Only.rib";
        openPaths = {links / "Only.rib"};
        expected = "[Only]*";
    }
    SUBCASE("a song in a folder that is itself a link")
    {
        rig.disk.addSong(rig.songs / "Real/Bus.rib", 2);
        rig.disk.addLink(rig.songs / "Band link", rig.songs / "Real");
        rig.openSong(rig.songs / "Real/Bus.rib");
        rig.browser.goTo(rig.songs / "Band link", rig.songs / "Real/Bus.rib");
        rig.settle();
        chosen = rig.songs / "Band link/Bus.rib";
        openPaths = {chosen};
        expected = "[Bus]*";
    }
    CHECK(rig.shown() == expected);
    REQUIRE(rig.browser.chosen() != nullptr);
    CHECK(rig.browser.chosen()->path == chosen);
    for (const auto& row : rig.browser.rows()) {
        const auto isOfSong = std::ranges::find(openPaths, row.path) != openPaths.end();
        CHECK(rig.browser.isOpenSong(row) == isOfSong);
    }
    const auto openedFile = rig.rig.desk.file();
    const auto openedCount = rig.rig.desk.filesOpened();
    for (const Path& path : openPaths) {
        CAPTURE(path.string());
        rig.browser.choose(path);
        REQUIRE(rig.browser.chosen() != nullptr);
        rig.browser.openChosen();
        rig.settle();
        CHECK(rig.rig.desk.file() == openedFile);
        CHECK(rig.rig.desk.filesOpened() == openedCount);
        CHECK(rig.rig.asked().isEmpty());

        rig.browser.choose(path);
        rig.browser.deleteChosen();
        rig.settle();
        CHECK(rig.rig.asked().isEmpty());
        CHECK(rig.rig.recycled.empty());
    }
    CHECK(rig.disk.hasFile(bus));
    for (const Path& path : openPaths)
        CHECK(rig.disk.hasFile(path));
}

TEST_CASE("browsing: a row that turns out to be the open song neither opens nor goes, and from then on it is marked")
{
    auto press = &SongBrowser::openChosen;
    auto isLink = false;
    SUBCASE("Open, while the drive still compares it") {}
    SUBCASE("Delete, while the drive still compares it")
    {
        press = &SongBrowser::deleteChosen;
    }
    SUBCASE("Open, when a link leads to it only since the list was read")
    {
        isLink = true;
    }
    SUBCASE("Delete, when a link leads to it only since the list was read")
    {
        isLink = true;
        press = &SongBrowser::deleteChosen;
    }
    Browsing rig;
    const auto real = rig.songs / "Real/Bus.rib";
    const auto row = isLink ? rig.songs / "A link.rib" : rig.songs / "Band/Bus.rib";
    rig.disk.addSong(real);
    if (isLink) {
        rig.disk.addLink(row, rig.songs / "Tram.rib");
        rig.openSong(real);
        rig.goTo(rig.songs);
        rig.disk.addLink(row, real);
    } else {
        rig.disk.addLink(rig.songs / "Band", rig.songs / "Real");
        rig.openSong(real);
        rig.disk.stopAnswering(real);
        rig.browser.goTo(rig.songs / "Band");
        REQUIRE(rig.waitUntil([&] { return !rig.browser.rows().empty() && rig.disk.isAsked(); }));
        rig.disk.letNewOnesAnswer();
    }
    rig.rig.edit(); // To open another song would ask about this.
    rig.rig.keeper->events.clear();
    const auto filesOpened = rig.rig.desk.filesOpened();
    const auto isMarked = [&] {
        const auto* chosen = rig.browser.chosen();
        return chosen != nullptr && chosen->path == row && rig.browser.isOpenSong(*chosen);
    };
    rig.choose(row);
    CHECK_FALSE(isMarked());
    (rig.browser.*press)();
    CHECK(rig.waitUntil(isMarked));
    rig.disk.letAnswer(real);
    rig.settle();
    CHECK(isMarked());
    CHECK(rig.rig.asked().isEmpty());
    CHECK(rig.rig.keeper->events.empty()); // Nothing was read.
    CHECK(rig.rig.desk.filesOpened() == filesOpened);
    CHECK(rig.rig.recycled.empty());
}

TEST_CASE("browsing: a drive that cannot say whether a song is the open one does not delete it")
{
    Browsing rig;
    const auto other = rig.stick / "Band/Bus.rib";
    rig.disk.addSong(other, 2);
    rig.openSong(rig.songs / "Bus.rib");
    rig.disk.cannotTellSameFile();
    rig.goTo(rig.stick / "Band");
    rig.choose(other);
    CHECK_FALSE(rig.browser.isOpenSong(*rig.browser.chosen())); // The mark cannot tell either.
    rig.browser.deleteChosen();
    rig.settle();
    CHECK(rig.rig.recycled.empty());
    CHECK(rig.rig.asked() == "Bus was not deleted.");
    CHECK(rig.rig.askedText() == "It could be the open song, and the drive of the open song does not answer.");
    CHECK(rig.disk.hasFile(other));
}

TEST_CASE("browsing: the drive of the open song does not answer, and there is a song with the same name on another drive")
{
    auto isOut = false;
    SUBCASE("it hangs") {}
    SUBCASE("it is out")
    {
        isOut = true;
    }
    enum class Other { holdsSomethingElse, isCopy, hasNoNumber };
    for (const auto kind : {Other::holdsSomethingElse, Other::isCopy, Other::hasNoNumber}) {
        CAPTURE(static_cast<int>(kind));
        for (const auto isDelete : {false, true}) {
            CAPTURE(isDelete);
            Browsing rig{50, 1'000};
            const auto open = rig.stick / "Band/Bus.rib", other = rig.songs / "Bus.rib";
            rig.disk.addSong(open);
            rig.disk.setNumber(rig.stick, "2");
            if (kind != Other::hasNoNumber)
                rig.disk.setNumber(rig.computer, "1");
            if (kind != Other::holdsSomethingElse)
                rig.disk.copyContent(open, other);
            rig.openSong(open);
            rig.addToKeeper(other);
            isOut ? rig.disk.takeOut(rig.stick) : rig.disk.stopAnswering(rig.stick);
            rig.browser.goTo(rig.songs);
            REQUIRE(rig.waitUntil([&] { return rig.shown() == "Demos/, Old/, Tram, Bus"; }));
            rig.choose(other);
            const auto start = juce::Time::getMillisecondCounter();
            isDelete ? rig.browser.deleteChosen() : rig.browser.openChosen();
            if (!isDelete) {
                CHECK(rig.waitUntil([&] { return pathTo(rig.rig.desk.file()) == other; }));
                const auto took = juce::Time::getMillisecondCounter() - start;
                if (kind == Other::hasNoNumber && !isOut) // Then the app gives the other drive as long as any.
                    CHECK(took >= 950);
                else
                    CHECK(took < 900);
            } else {
                CHECK(rig.waitUntil([&] { return rig.rig.desk.question() != nullptr; }));
                CHECK(rig.rig.asked() ==
                      (kind == Other::holdsSomethingElse ? questions::deleteSong("Bus.rib", false).title
                                                         : juce::String{"Bus was not deleted."}));
            }
            CHECK(rig.rig.recycled.empty());
            rig.disk.letAnswer(rig.stick);
        }
    }
}

TEST_CASE("browsing: a second way to the drive of the open song marks it there too, even with another number")
{
    Browsing rig;
    const Path otherWay = rig.stick.parent_path() / "Same stick";
    rig.disk.setNumber(rig.stick, "2");
    rig.disk.addDrive(otherWay);
    rig.disk.addOtherWay(otherWay, rig.stick);
    rig.disk.setNumber(otherWay, "3");
    rig.openSong(rig.stick / "Band/Car.rib");
    rig.goTo(otherWay / "Band");
    CHECK(rig.shown() == "Car*");
}

TEST_CASE("browsing: while the drive of the open song does not answer, songs on other drives open and can be deleted")
{
    Browsing rig;
    rig.openSong(rig.stick / "Band/Car.rib");
    rig.addToKeeper(rig.songs / "Tram.rib");
    rig.disk.addLink(rig.songs / "A link.rib", rig.songs / "Tram.rib");
    rig.disk.stopAnswering(rig.stick);
    rig.goTo(rig.songs);
    CHECK(rig.shown() == "Demos/, Old/, A link, Tram, Bus");
    SUBCASE("Open")
    {
        rig.choose(rig.songs / "Tram.rib");
        rig.browser.openChosen();
        CHECK(rig.waitUntil([&] { return pathTo(rig.rig.desk.file()) == rig.songs / "Tram.rib"; }, 2000));
    }
    SUBCASE("Delete")
    {
        rig.choose(rig.songs / "A link.rib");
        rig.browser.deleteChosen();
        CHECK(rig.waitUntil([&] { return rig.rig.asked().contains("Move"); }, 2000));
    }
    rig.disk.letAnswer(rig.stick);
}
