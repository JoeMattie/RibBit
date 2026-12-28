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
               .isNoSong = [this](const Path& file) { return file == restOfSave; },
               .millisecondsUntilReading = untilReading,
               .millisecondsUntilNoAnswer = untilNoAnswer})
    {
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
            if (rig.keeperB != nullptr)
                rig.keeperB->deliver();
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
        rig.keeper->files.insert_or_assign(path, ReadSong{test::songCalled(textOf(path.stem())), {}, {}});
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

    void show(WhichSong song)
    {
        REQUIRE(rig.desk.canChangeSongs());
        rig.desk.show(song);
        test::deliverMessages();
        REQUIRE(rig.desk.songInView() == song);
    }

    // Such as "Demos/, Old/, [Tram], Bus*": Demos and Old are folders, Tram is chosen, and Bus is open. With a +, it is
    // open in the other place. The way up is left out.
    juce::String shown() const
    {
        juce::StringArray names;
        for (const auto& row : browser.rows()) {
            if (row.kind == Kind::above)
                continue;
            const auto name = row.name + (row.kind == Kind::folder ? "/" : row.kind == Kind::drive ? ":" : "");
            names.add((&row == browser.chosen() ? "[" + name + "]" : name) + (browser.isOpenSong(row) ? "*" : "") +
                      (browser.otherFileIn(row).empty() ? "" : "+"));
        }
        return names.joinIntoString(", ");
    }
    bool showsWayUp() const { return !browser.rows().empty() && browser.rows().front().kind == Kind::above; }
    juce::String shownFolder() const { return browser.pathText(); }
    static juce::String text(const Path& path) { return toText(textOf(path)); }

    test::DrivesInMemory& disk = test::DrivesInMemory::make();
#if JUCE_WINDOWS
    const Path stick{"S:\\"};
#else
    const Path stick{"/Volumes/Stick"};
#endif
    const Path restOfSave = stick / "Band/Car abcdefgh new.rib";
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

TEST_CASE("browsing: the new file of a save that was stopped does not show as a song")
{
    Browsing rig;
    rig.disk.addSong(rig.restOfSave);
    rig.disk.addSong(rig.stick / "Band/Something new.rib", 1);
    rig.goTo(rig.stick / "Band");
    CHECK(rig.shown() == "Car, Something new");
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
    CHECK(rig.showsWayUp());
    rig.browser.goUp();
    CHECK(rig.waitUntil([&] { return rig.shown() == "Computer:, [Blue stick:]"; }));
    CHECK(rig.shownFolder().isEmpty());
    CHECK_FALSE(rig.showsWayUp());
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
    CHECK(rig.showsWayUp());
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
    CHECK(rig.showsWayUp());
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
    CHECK(rig.showsWayUp());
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

    SUBCASE("after the app has said that there is no answer")
    {
        rig.browser.openChosen();
        CHECK(rig.waitUntil([&] { return rig.browser.message() == noAnswer; }));
        CHECK(rig.browser.chosen() == nullptr);
        rig.disk.letAnswer(rig.stick);
        CHECK(rig.waitUntil([&] { return rig.shown() == "[Car]"; }));
        CHECK_FALSE(rig.waitUntil(isOpen, 100));
        rig.openChosen();
        CHECK(isOpen());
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
        CHECK(rig.waitUntil([&] { return rig.browser.message() == noAnswer; }));
        rig.disk.letAnswer(rig.stick);
        CHECK_FALSE(rig.waitUntil([&] { return rig.rig.desk.question() != nullptr; }, 100));
    }
    SUBCASE("but it opens when the drive was only slow")
    {
        rig.browser.openChosen();
        CHECK(rig.waitUntil([&] { return rig.browser.message() == reading; }));
        rig.disk.letAnswer(rig.stick);
        CHECK(rig.waitUntil(isOpen));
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
    CHECK(rig.shown() == "Demos/, Old/, Bus, Tram"); // The new song is the open one, and it has no row.
}

TEST_CASE("browsing: what was pressed for one song is done for that one, also when the other one is in view by then")
{
    Browsing rig{30, 10'000};
    auto& desk = rig.rig.desk;
    const auto tram = rig.songs / "Tram.rib";
    test::DeskRig::putOnDisk(fileOf(tram), "tram");
    rig.openSong(rig.songs / "Bus.rib");
    rig.addToKeeper(tram);
    desk.show(WhichSong::b);
    juce::File fileInB;
    SUBCASE("a new song comes into view")
    {
        rig.rig.edit(144);
    }
    SUBCASE("a song in another folder comes into view")
    {
        fileInB = fileOf(rig.stick / "Band/Car.rib");
    }
    SUBCASE("a song in the same folder comes into view")
    {
        fileInB = fileOf(rig.songs / "Van.rib");
        rig.disk.addSong(pathTo(fileInB), 3);
    }
    if (fileInB != juce::File{})
        rig.openSong(pathTo(fileInB));
    CAPTURE(fileInB.getFileName());
    for (const juce::String button : {"Overwrite", "Delete", "Open"}) {
        CAPTURE(button);
        desk.show(WhichSong::a);
        rig.settle();
        rig.goTo(rig.songs);
        rig.choose(tram);
        rig.disk.stopAnswering(rig.songs);
        if (button == "Overwrite")
            rig.browser.overwrite(*rig.browser.chosen(), {});
        else
            button == "Delete" ? rig.browser.deleteChosen() : rig.browser.openChosen();
        desk.show(WhichSong::b);
        rig.rig.settle();
        REQUIRE(desk.question() == nullptr);
        rig.disk.letAnswer(rig.songs);
        if (button == "Open") {
            CHECK(rig.waitUntil([&] { return rig.rig.keeper->file() == tram; }));
        } else {
            REQUIRE(rig.waitUntil([&] { return desk.question() != nullptr; }));
            CHECK(rig.rig.asked().contains(questions::quoted(button == "Delete" ? "Tram.rib" : "Bus (A)")));
            rig.rig.answer("Cancel");
        }
        rig.settle();
        CHECK(desk.songInView() == WhichSong::b);
        CHECK(desk.file() == fileInB);
    }
}

TEST_CASE("browsing: Delete that was pressed for one song never means the file of the one that is in view by then")
{
    Browsing rig{30, 10'000};
    auto& desk = rig.rig.desk;
    const auto car = rig.stick / "Band/Car.rib";
    rig.openSong(rig.songs / "Bus.rib");
    rig.addToKeeper(car);
    desk.show(WhichSong::b);
    rig.openSong(car);
    desk.show(WhichSong::a);
    rig.settle();
    rig.goTo(rig.stick / "Band");
    rig.choose(car);
    rig.disk.stopAnswering(rig.stick);
    rig.browser.deleteChosen();
    desk.show(WhichSong::b);
    rig.rig.settle();
    REQUIRE(desk.question() == nullptr);
    rig.disk.letAnswer(rig.stick);
    REQUIRE(rig.waitUntil([&] { return desk.question() != nullptr; }));
    CHECK(rig.rig.asked() == questions::quoted("Car.rib") + " was not deleted.");
    CHECK(rig.rig.askedText() == "It is open in B.");
    rig.rig.answer("OK");
    CHECK(desk.file() == fileOf(car));
}

TEST_CASE("browsing: a move that was pressed for one song takes it along, also when the other one is in view by then")
{
    Browsing rig{30, 10'000};
    auto& desk = rig.rig.desk;
    const auto bus = rig.songs / "Bus.rib", demos = rig.songs / "Demos";
    test::DeskRig::putOnDisk(fileOf(bus), "bus");
    REQUIRE(fileOf(demos).createDirectory().wasOk());
    rig.openSong(bus);
    rig.goTo(rig.songs);
    const auto rowOf = [&rig](const Path& path) {
        const auto found = std::ranges::find(rig.browser.rows(), path, &SongBrowser::Row::path);
        REQUIRE(found != rig.browser.rows().end());
        return *found;
    };
    const auto song = rowOf(bus), folder = rowOf(demos);
    rig.disk.stopAnswering(rig.songs);
    rig.browser.moveSong(song, folder);
    desk.show(WhichSong::b);
    rig.rig.edit(144);
    rig.rig.settle();
    REQUIRE_FALSE(rig.browser.moved());
    rig.disk.letAnswer(rig.songs);
    REQUIRE(rig.waitUntil([&] { return rig.browser.moved().has_value(); }));
    CHECK_FALSE(rig.browser.moved()->whyNot);
    CHECK(rig.rig.keeper->file() == demos / "Bus.rib");
    CHECK(desk.songInView() == WhichSong::b);
    CHECK(desk.file() == juce::File{});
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
        return rig.browser.rows().size() == 2005;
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

TEST_CASE("browsing: both open songs are marked, and the one that comes into view is chosen in its folder")
{
    constexpr auto a = WhichSong::a, b = WhichSong::b;
    Browsing rig;
    rig.openSong(rig.songs / "Bus.rib");
    rig.goHome();
    SUBCASE("in the same folder")
    {
        rig.show(b);
        CHECK(rig.shown() == "Demos/, Old/, Tram, Bus+"); // B has no file yet, so nothing is chosen.
        rig.openSong(rig.songs / "Tram.rib");
        rig.settle();
        CHECK(rig.shown() == "Demos/, Old/, [Tram]*, Bus+");
        rig.show(a);
        CHECK(rig.shown() == "Demos/, Old/, Tram+, [Bus]*"); // At once, and not after the folder was read again.
        rig.settle();
        CHECK(rig.shown() == "Demos/, Old/, Tram+, [Bus]*");
        rig.choose(rig.songs / "Old");
        rig.show(b);
        rig.settle();
        CHECK(rig.shown() == "Demos/, Old/, [Tram]*, Bus+");
        CHECK(rig.browser.placeOfOther() == a);
    }
    SUBCASE("in another folder")
    {
        rig.show(b);
        rig.openSong(rig.stick / "Band/Car.rib");
        rig.settle();
        CHECK(rig.shown() == "[Car]*");
        rig.show(a);
        rig.settle();
        CHECK(rig.shownFolder() == rig.text(rig.songs));
        CHECK(rig.shown() == "Demos/, Old/, Tram, [Bus]*");
        rig.goTo(rig.stick / "Band");
        CHECK(rig.shown() == "Car+");
        rig.show(b);
        rig.settle();
        CHECK(rig.shown() == "[Car]*");
    }
    SUBCASE("without a file, it leaves the folder as it is, to be saved there")
    {
        rig.goTo(rig.songs / "Demos");
        rig.choose(rig.songs / "Demos/Ferry.rib");
        rig.show(b);
        rig.settle();
        CHECK(rig.shownFolder() == rig.text(rig.songs / "Demos"));
        CHECK(rig.shown() == "Ferry");
        CHECK(rig.browser.folderToSaveIn() == rig.songs / "Demos");
    }
}

TEST_CASE("browsing: a song on its way into the other place gets its mark once it is open there")
{
    Browsing rig;
    const auto tram = rig.songs / "Tram.rib";
    rig.openSong(rig.songs / "Bus.rib");
    rig.rig.edit(133);
    rig.addToKeeper(tram);
    rig.show(WhichSong::b);
    rig.goTo(rig.songs);
    rig.rig.desk.open(fileOf(tram), WhichSong::a);
    rig.settle();
    REQUIRE(rig.rig.asked() == "You are about to lose changes in " + questions::quoted("Bus (A)") + ".");
    CHECK(rig.shown() == "Demos/, Old/, Tram, Bus+");
    SUBCASE("it opens")
    {
        rig.rig.answer("Lose changes");
        rig.settle();
        CHECK(rig.shown() == "Demos/, Old/, Tram+, Bus");
    }
    SUBCASE("it does not")
    {
        rig.rig.answer("Cancel");
        rig.settle();
        CHECK(rig.shown() == "Demos/, Old/, Tram, Bus+");
    }
}

TEST_CASE("browsing: a link to the other open song is marked too, and opens nothing a second time")
{
    Browsing rig;
    const auto real = rig.songs / "Real/Bus.rib";
    rig.disk.addSong(real, 2);
    rig.disk.addLink(rig.songs / "Band link", rig.songs / "Real");
    rig.openSong(real);
    rig.show(WhichSong::b);
    rig.goTo(rig.songs / "Band link"); // The names of the files do not say that they are one. The drive does.
    CHECK(rig.shown() == "Bus+");
    const auto bus = rig.songs / "Band link/Bus.rib";
    rig.addToKeeper(bus);
    rig.choose(bus);
    rig.openChosen();
    CHECK(rig.rig.asked() == questions::quoted("Bus.rib") + " is already open in A.");
    rig.rig.answer("OK");
    CHECK(rig.rig.desk.songInView() == WhichSong::b);
    CHECK(rig.rig.desk.file() == juce::File{});
}

TEST_CASE("browsing: while a drive does not answer, its songs stay in sight when the other song comes into view")
{
    Browsing rig;
    rig.disk.addSong(rig.stick / "Band/Van.rib", 3);
    rig.openSong(rig.stick / "Band/Van.rib");
    rig.show(WhichSong::b);
    rig.openSong(rig.stick / "Band/Car.rib");
    rig.goHome();
    CHECK(rig.shown() == "[Car]*, Van+");
    rig.disk.stopAnswering(rig.stick);
    rig.show(WhichSong::a);
    CHECK(rig.shown() == "Car+, [Van]*");
    CHECK_FALSE(rig.waitUntil([&] { return rig.shown() != "Car+, [Van]*"; }, 100));
    rig.disk.letAnswer(rig.stick);
    rig.settle();
    CHECK(rig.shown() == "Car+, [Van]*");
}

TEST_CASE("browsing: a link to a song keeps its mark when the other one comes into view and the drive does not answer")
{
    Browsing rig;
    const auto real = rig.stick / "Real/Bus.rib";
    rig.disk.addSong(real, 2);
    rig.disk.addLink(rig.stick / "Band link", rig.stick / "Real");
    rig.openSong(real);
    rig.goTo(rig.stick / "Band link");
    REQUIRE(rig.shown() == "Bus*");
    rig.disk.stopAnswering(rig.stick);
    rig.show(WhichSong::b);
    CHECK(rig.shown() == "Bus+");
    rig.disk.letAnswer(rig.stick);
    rig.settle();
    CHECK(rig.shown() == "Bus+");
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
    CHECK(rig.rig.asked() == questions::couldNotDelete("Bus.rib").title);
    CHECK(rig.disk.hasFile(other));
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

TEST_CASE("browsing: a song can go into each folder in sight, and into the one above unless that is the list of drives")
{
    Browsing rig;
    const auto targets = [&] {
        juce::StringArray all;
        for (const auto& row : rig.browser.rows())
            if (const auto folder = rig.browser.folderBehind(row); !folder.empty())
                all.add(row.name + " " + rig.text(folder));
        return all;
    };
    rig.goHome();
    CHECK(targets() == juce::StringArray{".. " + rig.text(rig.songs.parent_path()),
                                         "Demos " + rig.text(rig.songs / "Demos"),
                                         "Old " + rig.text(rig.songs / "Old")});
    rig.goTo(rig.stick);
    CHECK(rig.showsWayUp());
    CHECK(targets() == juce::StringArray{"Band " + rig.text(rig.stick / "Band")});
    rig.goTo(rig.stick / "Band");
    CHECK(targets() == juce::StringArray{".. " + rig.text(rig.stick)});
    rig.browser.goUp();
    rig.browser.goUp();
    rig.settle();
    CHECK(targets().isEmpty());
}

TEST_CASE("browsing: a song that could not move during Save as is still named when the saved song shows")
{
    Browsing rig;
    rig.saveAs(rig.songs / "Bus.rib");
    const auto tram = rig.songs / "Tram.rib";
    rig.addToKeeper(tram);
    const auto demos = rig.browser.rows()[1];
    REQUIRE(demos.name == "Demos");
    const auto rowOfTram = std::ranges::find(rig.browser.rows(), tram, &SongBrowser::Row::path);
    REQUIRE(rowOfTram != rig.browser.rows().end());
    const auto song = *rowOfTram;
    rig.rig.edit(133);
    rig.rig.desk.saveAs();
    rig.rig.settle();
    rig.browser.moveSong(song, demos); // While somebody chooses the name.
    REQUIRE(rig.waitUntil([&] { return rig.browser.moved().has_value(); }));
    REQUIRE(rig.browser.moved()->whyNot);

    const auto ferry = rig.songs / "Demos/Ferry 2.rib";
    rig.disk.addSong(ferry, 1);
    rig.rig.windows->choose(fileOf(ferry));
    rig.settle();
    REQUIRE(rig.shown() == "Ferry, [Ferry 2]*");
    REQUIRE(rig.browser.moved());
    CHECK(rig.browser.moved()->name == "Tram");
    rig.browser.goUp();
    CHECK_FALSE(rig.browser.moved());
}

TEST_CASE("browsing: a move is given up when its drive does not answer, and nothing moves later on")
{
    Browsing rig;
    const auto song = rig.stick / "Band/Car.rib";
    rig.addToKeeper(song);
    rig.disk.addFolder(rig.stick / "Band/Old");
    rig.goTo(rig.stick / "Band");
    const auto old = rig.browser.rows()[1];
    const auto car = rig.browser.rows()[2];
    REQUIRE(old.name == "Old");
    REQUIRE(car.path == song);
    rig.disk.stopAnswering(rig.stick);
    rig.browser.moveSong(car, old);
    CHECK(rig.browser.folderBehind(old).empty()); // One after the other.
    CHECK_FALSE(rig.browser.moved());
    REQUIRE(rig.waitUntil([&] { return rig.browser.moved().has_value(); }));
    CHECK(rig.browser.moved()->name == "Car");
    CHECK(rig.browser.moved()->folder == "Old");
    REQUIRE(rig.browser.moved()->whyNot);
    CHECK(rig.browser.moved()->whyNot->reason == DiskResult::unreachable);
    CHECK_FALSE(rig.browser.folderBehind(old).empty());

    rig.disk.letAnswer(rig.stick);
    rig.settle();
    rig.waitUntil([] { return false; }, 50);
    CHECK(rig.rig.keeper->files.contains(song));
    CHECK(rig.browser.moved().has_value());
    rig.goHome();
    CHECK_FALSE(rig.browser.moved()); // It was about the folder before.
}

namespace {
// In the folder Trips are six versions of Bay and one of Cape. The newest files come first.
struct Versions : Browsing {
    Versions()
    {
        disk.addSong(file("Bay v3"), 1);
        disk.addSong(file("Cape"), 2);
        for (const auto& [name, days] : std::map<std::string, int>{
                 {"Bay v12", 3}, {"Bay v9", 4}, {"Bay v2", 5}, {"Bay", 6}, {"Bay v4", 7}})
            disk.addSong(file(name), days);
        disk.addFolder(trips / "Old");
        browser.setVersionMode(true);
    }

    Path file(const std::string& name) const { return trips / (name + ".rib"); }
    const SongBrowser::Row& bay()
    {
        const auto row = std::ranges::find(browser.rows(), juce::String{"Bay"}, &SongBrowser::Row::name);
        REQUIRE(row != browser.rows().end());
        return *row;
    }

    const Path trips = songs / "Trips";
};
} // namespace

TEST_CASE("browsing in Version mode: an entry stands where its newest version does, and has all files")
{
    Versions rig;
    rig.goTo(rig.trips);
    CHECK(rig.shown() == "Old/, Cape, Bay");
    CHECK(rig.bay().path == rig.file("Bay v12"));
    CHECK(rig.bay().files() == std::vector{rig.file("Bay"), rig.file("Bay v2"), rig.file("Bay v3"),
                                           rig.file("Bay v4"), rig.file("Bay v9"), rig.file("Bay v12")});
    rig.browser.setVersionMode(false);
    CHECK(rig.shown() == "Old/, Bay v3, Cape, Bay v12, Bay v9, Bay v2, Bay, Bay v4");
}

TEST_CASE("browsing in Version mode: an entry counts as the open song when any of its versions is that")
{
    Versions rig;
    const auto isOpen = [&](const std::string& name) {
        rig.openSong(rig.file(name));
        rig.goHome();
        CHECK(rig.shown() == "Old/, Cape, [Bay]*");
        CHECK(rig.browser.openFileIn(rig.bay()) == rig.file(name));
        return !rig.browser.canOpen(rig.bay());
    };
    CHECK(isOpen("Bay v12"));
    CHECK_FALSE(isOpen("Bay v3"));
    CHECK_FALSE(isOpen("Bay"));
    CHECK_FALSE(rig.browser.isAway());

    rig.browser.deleteChosen(); // It has the open song.
    rig.settle();
    CHECK(rig.rig.desk.question() == nullptr);
    rig.addToKeeper(rig.file("Bay v12"));
    rig.openChosen();
    CHECK(pathTo(rig.rig.desk.file()) == rig.file("Bay v12"));
}

TEST_CASE("browsing in Version mode: switching it keeps what is chosen")
{
    Versions rig;
    SUBCASE("a song that is not open: its newest version")
    {
        rig.goTo(rig.trips);
        rig.browser.setVersionMode(false);
        rig.choose(rig.file("Bay v4"));
        rig.browser.setVersionMode(true);
        CHECK(rig.shown() == "Old/, Cape, [Bay]");
        rig.browser.setVersionMode(false);
        CHECK(rig.browser.chosen()->path == rig.file("Bay v12"));
    }
    SUBCASE("the open song: the version that is open")
    {
        rig.openSong(rig.file("Bay v3"));
        rig.goHome();
        rig.choose(rig.file("Bay v12"));
        rig.browser.setVersionMode(false);
        CHECK(rig.shown() == "Old/, [Bay v3]*, Cape, Bay v12, Bay v9, Bay v2, Bay, Bay v4");
        rig.browser.setVersionMode(true);
        CHECK(rig.shown() == "Old/, Cape, [Bay]*");
    }
    SUBCASE("a folder, and the way up")
    {
        rig.goTo(rig.trips);
        rig.choose(rig.trips / "Old");
        rig.browser.setVersionMode(false);
        CHECK(rig.browser.chosen()->path == rig.trips / "Old");
    }
    SUBCASE("nothing")
    {
        rig.goTo(rig.trips);
        rig.browser.setVersionMode(false);
        CHECK(rig.browser.chosen() == nullptr);
    }
}

TEST_CASE("browsing in Version mode: the typed path of any version chooses the entry")
{
    Versions rig;
    rig.type(rig.text(rig.file("Bay v2")));
    CHECK(rig.shownFolder() == rig.text(rig.trips));
    CHECK(rig.shown() == "Old/, Cape, [Bay]");
}

TEST_CASE("browsing in Version mode: a new version keeps the entry chosen, and the entry goes on to it")
{
    Versions rig;
    rig.goTo(rig.trips);
    rig.choose(rig.bay().path);
    rig.disk.addSong(rig.file("Bay v13"), 0);
    rig.browser.refresh();
    rig.settle();
    CHECK(rig.shown() == "Old/, [Bay], Cape");
    CHECK(rig.browser.chosen()->path == rig.file("Bay v13"));
}

TEST_CASE("browsing in Version mode: the versions beside the open song are known in every folder")
{
    Versions rig;
    rig.openSong(rig.file("Bay v3"));
    rig.goHome();
    CHECK(rig.browser.songsBesideOpenOne().size() == 7);
    rig.goTo(rig.stick / "Band");
    CHECK(rig.browser.songsBesideOpenOne().size() == 7);
    rig.disk.addSong(rig.file("Bay v13"), 0);
    rig.goTo(rig.songs / "Demos");
    CHECK(rig.browser.songsBesideOpenOne().size() == 8);
    rig.browser.setVersionMode(false);
    CHECK(rig.browser.songsBesideOpenOne().empty());
}

TEST_CASE("browsing in Version mode: 1,000 versions do not hold up the screen")
{
    Versions rig;
    for (int number = 100; number < 1100; ++number)
        rig.disk.addSong(rig.file("Bay v" + std::to_string(number)), number);
    rig.openSong(rig.file("Bay v600"));
    rig.browser.goHome();
    auto longest = 0.0;
    CHECK(rig.waitUntil([&] {
        const auto start = juce::Time::getMillisecondCounterHiRes();
        test::deliverMessages();
        longest = std::max(longest, juce::Time::getMillisecondCounterHiRes() - start);
        return rig.browser.rows().size() == 4;
    }));
    MESSAGE("the longest wait of the screen was ", longest, " ms");
    CHECK(longest < 200);
    CHECK(rig.bay().files().size() == 1006);
    CHECK(rig.browser.isOpenSong(rig.bay()));
}
