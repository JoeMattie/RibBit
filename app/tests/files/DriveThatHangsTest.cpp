#include "DeskRig.h"
#include "files/FileThen.h"
#include "files/Paths.h"

namespace iconsequence::test {

// A drive stops answering while the app reads a song from it or deletes one there. Everything about the open song goes on.

namespace {
constexpr int moment = 50;        // Until the app says what it waits for.
constexpr int longMoment = 1'000; // So that a test on a busy computer is quicker.

bool isIn(const std::filesystem::path& folder, const std::filesystem::path& path)
{
    return std::ranges::mismatch(path, folder).in2 == folder.end();
}

// The open song Bus is on the computer, and it has changes. Night bus is on a stick.
struct WithStick : DeskRig {
    WithStick()
    {
        desk.millisecondsUntilSaying = moment;
        desk.open(addSong("Bus"));
        settle();
        edit(133);
        putOnDisk(nightBus, "night bus");
        keeper->files.insert_or_assign(pathTo(nightBus), ReadSong{songCalled("Night bus"), {}, {}});
        addSong("Tram");
        realRecycleBin = [this](const juce::File& file) {
            drive.waitFor(bin);
            recycled.push_back(file);
            return file.deleteFile();
        };
    }
    ~WithStick() override // Nothing may still use this then, also not after a test that has failed.
    {
        drive.letAnswer();
        keeper->letReadsGo();
        waitUntil([this] { return !desk.isLookingAtDisk(); });
    }

    juce::String line() const
    {
        const auto* waits = desk.waitsForDrive();
        return waits != nullptr ? waits->what + " " + waits->why : juce::String{};
    }
    juce::String openTitle() const { return toText(app.editor.song().name); }

    // Somebody says yes to the question, and from then on the drive does not answer.
    void deleteAndHang(const std::filesystem::path& whatHangs)
    {
        askToDelete(nightBus);
        REQUIRE(asked().contains("Move"));
        drive.stopAnswering(whatHangs);
        desk.answer(0);
        REQUIRE(waitUntil([this] { return drive.isAsked(); }));
    }
    void deleteAndHang() { deleteAndHang(stickPath); }
    void waitForLine() { REQUIRE(waitUntil([this] { return desk.waitsForDrive() != nullptr; })); }

    void openAndHang()
    {
        keeper->holdsReadsBack = true;
        desk.open(nightBus);
        REQUIRE(waitUntil([this] { return desk.question() != nullptr; }));
        REQUIRE(asked().contains("Save changes"));
        desk.answer(1); // Don't save.
        keeper->deliver();
    }

    void chooseInWindow(const juce::File& file, bool mayReplace = true)
    {
        REQUIRE(waitUntil([this] { return windows->isOpen(); }));
        windows->choose(file, mayReplace);
    }
    // Nothing is saved, and the question says this.
    void isRefused(const juce::String& title, const juce::String& text)
    {
        REQUIRE(waitUntil([this] { return desk.question() != nullptr; }));
        CHECK(asked() == title);
        CHECK(askedText() == text);
        CHECK(keeper->allSaves.empty());
        CHECK(desk.file() == song("Bus"));
    }

    const juce::File stick = disk.folder.getChildFile("Stick");
    const std::filesystem::path stickPath = pathTo(stick);
    const juce::File nightBus = stick.getChildFile("Night bus.rib");
    const std::filesystem::path bin = pathTo(disk.folder.getChildFile("Bin"));
};

const juce::String deletingIt = "Deleting Night bus. Waiting for the drive.";
const juce::String openingIt = "Opening Night bus. Waiting for the drive.";
} // namespace

TEST_CASE("a drive hangs while a song is deleted: after a moment the app says so, and Save, Save as and Export go on")
{
    WithStick rig;
    SUBCASE("before the song is moved")
    {
        rig.deleteAndHang();
    }
    SUBCASE("while the Recycle Bin takes it")
    {
        rig.deleteAndHang(rig.bin);
    }
    rig.waitForLine();
    CHECK(rig.line() == deletingIt);

    rig.desk.save();
    CHECK(rig.waitUntil([&] { return !rig.desk.hasUnsavedChanges(); }));
    CHECK(rig.keeper->allSaves.size() == 1);

    rig.edit(144);
    rig.desk.saveAs();
    rig.chooseInWindow(rig.song("Bus 2"));
    CHECK(rig.waitUntil([&] { return rig.desk.file() == rig.song("Bus 2"); }));
    CHECK_FALSE(rig.desk.hasUnsavedChanges());

    const auto exported = rig.folders.exports.getChildFile("Bus.rib");
    rig.desk.exportProjectFile();
    rig.chooseInWindow(exported);
    CHECK(rig.waitUntil([&] { return rig.keeper->files.contains(pathTo(exported)); }));

    CHECK(rig.desk.question() == nullptr);
    CHECK(rig.line() == deletingIt);
    CHECK(rig.nightBus.existsAsFile());

    rig.drive.letAnswer();
    CHECK(rig.waitUntil([&] { return rig.desk.waitsForDrive() == nullptr; }));
    rig.settle();
    CHECK(rig.recycled == std::vector{rig.nightBus});
    CHECK(rig.desk.question() == nullptr);
    CHECK(rig.desk.file() == rig.song("Bus 2"));
}

TEST_CASE("a drive that answers soon: no line shows for it")
{
    WithStick rig;
    rig.desk.millisecondsUntilSaying = 100'000;
    SUBCASE("Delete")
    {
        rig.deleteAndHang();
    }
    SUBCASE("Open")
    {
        rig.openAndHang();
    }
    rig.goOnFor(moment);
    CHECK(rig.line().isEmpty());
    rig.drive.letAnswer();
    rig.keeper->letReadsGo();
    rig.settle();
    rig.desk.millisecondsUntilSaying = moment;
    rig.goOnFor(2 * moment); // The time of the first one is over.
    CHECK(rig.line().isEmpty());
}

TEST_CASE("a drive hangs: what is pressed for another song does nothing, also not when the drive answers")
{
    WithStick rig;
    rig.saveOpenSongAs("Bus"); // So nothing would be asked before another song opens.
    DeskRig::putOnDisk(rig.song("Tram"), "tram");
    rig.deleteAndHang();
    rig.waitForLine();
    rig.desk.newSong();
    rig.desk.deleteSong(rig.song("Tram"));
    rig.goOnFor(moment);
    CHECK(rig.desk.question() == nullptr);
    CHECK(rig.openTitle() == "Bus");

    rig.drive.letAnswer();
    rig.settle();
    CHECK(rig.openTitle() == "Bus");
    CHECK(rig.desk.question() == nullptr);
    CHECK(rig.recycled == std::vector{rig.nightBus});

    rig.desk.newSong(); // And from then on, everything works again.
    rig.settle();
    CHECK(rig.openTitle() != "Bus");
}

TEST_CASE("a drive hangs: a song that is opened from outside says that it did not open")
{
    WithStick rig;
    rig.saveOpenSongAs("Bus");
    const auto isNotOpened = [&] {
        REQUIRE(rig.waitUntil([&] { return rig.desk.question() != nullptr; }));
        CHECK(rig.asked() == "Tram was not opened, because RibBit is still waiting for a drive.");
        CHECK(rig.askedText() == "Try again in a moment.");
        rig.desk.answer(0);
        rig.drive.letAnswer();
        rig.keeper->letReadsGo();
        rig.settle();
        CHECK(rig.desk.question() == nullptr);
        CHECK(std::ranges::count(rig.keeper->events, "read") <= 1); // Never Tram.
        CHECK(rig.openTitle() != "Tram");
    };
    SUBCASE("while a song is deleted")
    {
        rig.deleteAndHang();
        rig.waitForLine();
        rig.desk.open(rig.song("Tram"));
        isNotOpened();
    }
    SUBCASE("while a song is deleted, before the app has said that it waits")
    {
        rig.desk.millisecondsUntilSaying = longMoment;
        rig.deleteAndHang();
        rig.desk.open(rig.song("Tram"));
        CHECK(rig.desk.question() == nullptr);
        isNotOpened();
    }
    SUBCASE("while another one is read")
    {
        rig.keeper->holdsReadsBack = true;
        rig.desk.open(rig.nightBus);
        rig.waitForLine();
        rig.desk.open(rig.song("Tram"));
        isNotOpened();
        CHECK(rig.openTitle() == "Night bus");
    }
    SUBCASE("but not the one that is on its way")
    {
        rig.keeper->holdsReadsBack = true;
        rig.desk.open(rig.nightBus);
        rig.waitForLine();
        rig.desk.open(rig.nightBus);
        CHECK(rig.desk.question() == nullptr);
        rig.keeper->letReadsGo();
        rig.settle();
        CHECK(rig.openTitle() == "Night bus");
        CHECK(std::ranges::count(rig.keeper->events, "opened") == 1);
    }
}

TEST_CASE("a drive hangs before the app can ask about Delete: Cancel takes it back, and no question comes later")
{
    WithStick rig;
    rig.drive.stopAnswering(rig.stickPath);
    rig.desk.deleteSong(rig.nightBus);
    rig.waitForLine();
    CHECK(rig.line() == deletingIt);
    SUBCASE("Cancel")
    {
        rig.desk.stopWaiting();
        CHECK(rig.desk.waitsForDrive() == nullptr);
        rig.drive.letAnswer();
        rig.goOnFor(moment);
        CHECK(rig.desk.question() == nullptr);
        rig.askToDelete(rig.nightBus); // Now it can.
        CHECK(rig.asked().contains("Move"));
    }
    SUBCASE("without Cancel, the question comes when the drive answers")
    {
        rig.drive.letAnswer();
        CHECK(rig.waitUntil([&] { return rig.asked().contains("Move"); }));
        CHECK(rig.desk.waitsForDrive() == nullptr);
    }
    SUBCASE("somebody closes the app")
    {
        rig.quit();
        CHECK(rig.waitUntil([&] { return rig.asked().contains("Save changes"); }));
        rig.answer("Don't save");
        CHECK(rig.hasEnded);
    }
    CHECK(rig.nightBus.existsAsFile());
}

TEST_CASE("the drive of the open song goes out after the question about Delete: a song that could be the open one stays")
{
    WithStick rig;
    const auto other = rig.stick.getChildFile("Bus.rib");
    rig.putOnDisk(other, "bus");
    rig.askToDelete(other);
    REQUIRE(rig.asked().contains("Move"));
    rig.drive.disk().cannotCompare = [](const auto&) { return true; };
    rig.desk.answer(0);
    REQUIRE(rig.waitUntil([&] { return rig.desk.question() != nullptr; }));
    CHECK(rig.asked() == "Bus was not deleted.");
    CHECK(rig.askedText() == "It could be the open song, and the drive of the open song does not answer.");
    CHECK(other.existsAsFile());
    CHECK(rig.recycled.empty());
}

TEST_CASE("Cancel does not take back a Delete that somebody has agreed to")
{
    WithStick rig;
    rig.deleteAndHang();
    rig.waitForLine();
    rig.desk.stopWaiting();
    CHECK(rig.line() == deletingIt);
    rig.drive.letAnswer();
    rig.settle();
    CHECK(rig.recycled == std::vector{rig.nightBus});
}

TEST_CASE("the drive goes out between the question and Delete: the app says so, and not that the song has changed")
{
    WithStick rig;
    rig.askToDelete(rig.nightBus);
    REQUIRE(rig.asked().contains("Move"));
    auto says = juce::String{"Night bus was not deleted, because its drive is gone."};
    SUBCASE("the drive is out")
    {
        rig.drive.disk().isOut = [stick = rig.stickPath](const auto& path) { return isIn(stick, path); };
    }
    SUBCASE("another stick without the song's folder is in its place")
    {
        rig.drive.disk().driveNow = [](const auto&) { return std::string{"another"}; };
        REQUIRE(rig.stick.deleteRecursively());
    }
    SUBCASE("the drive is there, and another song took the place")
    {
        DeskRig::putOnDisk(rig.nightBus, "another one");
        says = questions::quoted("Night bus.rib") + " was not deleted.";
    }
    rig.answer("Delete");
    CHECK(rig.asked() == says);
    CHECK(rig.askedText().contains("It has changed since the app asked.") == !says.contains("drive"));
    CHECK(rig.recycled.empty());
    rig.answer("OK");
    CHECK(rig.desk.question() == nullptr);
}

TEST_CASE("a song with the name of the open one goes at once, although the drive of the open one is out or says nothing")
{
    WithStick rig;
    rig.drive.disk().driveNow = [stick = rig.stickPath](const auto& path) {
        return std::string{isIn(stick, path) ? "2" : "1"};
    };
    auto& onStick = rig.keeper->files.at(pathTo(rig.nightBus));
    onStick.origin.content = checksumOf("night bus");
    onStick.origin.drive = "2";
    rig.saveOpenSongAs("Bus"); // So nothing is asked before the other one opens.
    rig.desk.open(rig.nightBus);
    rig.settle();
    REQUIRE(rig.desk.file() == rig.nightBus);
    const auto sameName = rig.song("Night bus");
    DeskRig::putOnDisk(sameName, "something else");
    SUBCASE("it is out")
    {
        rig.drive.disk().isOut = [stick = rig.stickPath](const auto& path) { return isIn(stick, path); };
    }
    SUBCASE("it says nothing")
    {
        rig.drive.stopAnswering(rig.stickPath);
    }
    rig.askToDelete(sameName);
    REQUIRE(rig.asked().contains("Move"));
    const auto start = juce::Time::getMillisecondCounter();
    rig.answer("Delete");
    CHECK(juce::Time::getMillisecondCounter() - start < 1'000);
    CHECK(rig.recycled == std::vector{sameName});
    CHECK_FALSE(sameName.exists());
    CHECK(rig.asked().isEmpty());
    CHECK(rig.desk.file() == rig.nightBus);
}

TEST_CASE("nobody can save or export over a song that is being deleted")
{
    WithStick rig;
    auto wanted = rig.nightBus;
    SUBCASE("under its own name") {}
    SUBCASE("with other capitals, where the drive does not care about them")
    {
        wanted = rig.stick.getChildFile("night BUS.rib");
        if (!wanted.existsAsFile()) {
            MESSAGE("Not tested, because this drive tells the names apart");
            return;
        }
    }
    SUBCASE("through a link to its folder")
    {
        const auto link = rig.disk.folder.getChildFile("Way to the stick");
        if (!rig.stick.createSymbolicLink(link, false)) {
            MESSAGE("Not tested, because this computer does not let the test make a link");
            return;
        }
        wanted = link.getChildFile("Night bus.rib");
    }
    SUBCASE("through a link to the song")
    {
        wanted = rig.folders.songs.getChildFile("Shortcut.rib");
        if (!rig.nightBus.createSymbolicLink(wanted, false)) {
            MESSAGE("Not tested, because this computer does not let the test make a link");
            return;
        }
    }
    auto isExport = false;
    SUBCASE("Save as") {}
    SUBCASE("Export project file")
    {
        isExport = true;
    }
    rig.deleteAndHang(rig.bin); // The rest of the drive answers.
    const auto begin = [&] {
        isExport ? rig.desk.exportProjectFile() : rig.desk.saveAs();
        rig.chooseInWindow(wanted);
        rig.isRefused("Night bus is being deleted.", "Choose another name.");
    };
    begin();
    SUBCASE("another name works")
    {
        rig.desk.answer(0);
        const auto other = rig.stick.getChildFile("Night bus 2.rib");
        rig.chooseInWindow(other);
        CHECK(rig.waitUntil([&] { return rig.keeper->files.contains(pathTo(other)); }));
    }
    SUBCASE("Cancel")
    {
        rig.desk.answer(1);
        rig.goOnFor(moment);
        CHECK(rig.keeper->allSaves.empty());
        CHECK(rig.desk.question() == nullptr);
    }
    rig.drive.letAnswer();
    rig.settle();
    CHECK(rig.recycled == std::vector{rig.nightBus});
}

TEST_CASE("a song of the same name in another folder has nothing to do with the one that is being deleted")
{
    WithStick rig;
    SUBCASE("on the same drive")
    {
        rig.deleteAndHang(rig.bin);
    }
    SUBCASE("on another drive, although the one of the deleted song says nothing")
    {
        rig.drive.disk().driveNow = [stick = rig.stickPath](const auto& path) {
            return std::ranges::mismatch(path, stick).in2 == stick.end() ? "1" : "2";
        };
        rig.deleteAndHang();
    }
    rig.desk.saveAs();
    rig.chooseInWindow(rig.song("Night bus"));
    CHECK(rig.waitUntil([&] { return rig.desk.file() == rig.song("Night bus"); }));
    CHECK(rig.desk.question() == nullptr);
    rig.drive.letAnswer();
    rig.settle();
    CHECK(rig.recycled == std::vector{rig.nightBus});
    CHECK(rig.desk.file() == rig.song("Night bus"));
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
}

TEST_CASE("whether a name takes the place of a deleted song, only its own drive is asked about another drive")
{
    TemporaryFolder folder;
    DriveThatHangs drive;
    const auto stick = pathTo(folder.folder.getChildFile("Stick"));
    const auto computer = pathTo(folder.folder.getChildFile("Computer"));
    for (const auto& each : {stick, computer})
        DeskRig::putOnDisk(fileOf(each / "Night bus.rib"), "night bus");
    juce::String numberOfComputer = "2";
    drive.disk().driveNow = [&](const std::filesystem::path& path) {
        return std::ranges::mismatch(path, stick).in2 == stick.end() ? std::string("1") : numberOfComputer.toStdString();
    };
    const auto then = fileNow(drive.disk(), {}, stick / "Night bus.rib");
    REQUIRE(then.home.drive == "1");
    SUBCASE("two drives with numbers")
    {
        drive.stopAnswering(stick);
        CHECK(takesPlaceOf(drive.disk(), computer / "Night bus.rib", then) == false);
    }
    SUBCASE("one that has none")
    {
        numberOfComputer.clear();
        drive.stopAnswering(stick);
        CHECK(takesPlaceOf(drive.disk(), computer / "Night bus.rib", then) == false);
    }
    SUBCASE("another name on the same drive")
    {
        CHECK(takesPlaceOf(drive.disk(), stick / "Day bus.rib", then) == false);
    }
    SUBCASE("another folder on the same drive")
    {
        numberOfComputer = "1";
        CHECK(takesPlaceOf(drive.disk(), computer / "Night bus.rib", then) == false);
    }
    SUBCASE("the same one, when it has gone meanwhile")
    {
        REQUIRE(std::filesystem::remove(stick / "Night bus.rib"));
        CHECK(takesPlaceOf(drive.disk(), stick / "Night bus.rib", then) == true);
    }
    SUBCASE("nobody can say whether the folders are the same")
    {
        numberOfComputer = "1";
        drive.disk().insteadOfIsSameFile = nullptr;
        drive.disk().cannotCompare = [](const auto&) { return true; };
        CHECK(takesPlaceOf(drive.disk(), computer / "Night bus.rib", then) == std::nullopt);
    }
}

TEST_CASE("a place that does not answer is refused after a while, and nothing is saved there later")
{
    WithStick rig;
    rig.desk.millisecondsForPlace = 150;
    rig.drive.stopAnswering(rig.stickPath);
    auto isExport = false;
    auto mayReplace = true;
    SUBCASE("Save as, over a song") {}
    SUBCASE("Save as, under a new name")
    {
        mayReplace = false;
    }
    SUBCASE("Export project file")
    {
        isExport = true;
    }
    isExport ? rig.desk.exportProjectFile() : rig.desk.saveAs();
    rig.chooseInWindow(rig.nightBus, mayReplace);
    rig.isRefused("This drive does not answer.", "Choose another folder.");
    rig.drive.letAnswer();
    rig.goOnFor(moment);
    CHECK(rig.keeper->allSaves.empty());
    SUBCASE("another place works")
    {
        rig.desk.millisecondsForPlace = 5'000;
        rig.desk.answer(0);
        rig.chooseInWindow(rig.song("Bus 2"));
        CHECK(rig.waitUntil([&] { return rig.keeper->files.contains(pathTo(rig.song("Bus 2"))); }));
    }
    SUBCASE("Cancel")
    {
        rig.desk.answer(1);
        rig.settle();
        CHECK(rig.keeper->allSaves.empty());
        rig.desk.saveAs(); // And the next one works.
        CHECK(rig.waitUntil([&] { return rig.windows->isOpen(); }));
        rig.windows->cancel();
    }
}

TEST_CASE(
    "what is pressed while the app looks at the place for Save as comes right after the save, and the last one counts")
{
    WithStick rig;
    rig.desk.saveAs();
    REQUIRE(rig.waitUntil([&] { return rig.windows->isOpen(); }));
    rig.drive.stopAnswering(rig.stickPath);
    const auto wanted = rig.stick.getChildFile("Bus 2.rib");
    const auto busBefore = rig.keeper->files.at(pathTo(rig.song("Bus"))).song;
    rig.windows->choose(wanted, false);
    REQUIRE(rig.waitUntil([&] { return rig.drive.isAsked(); }));
    const auto saveGoesOn = [&] {
        rig.goOnFor(moment);
        CHECK(rig.keeper->allSaves.empty());
        rig.drive.letAnswer();
        rig.settle();
        CHECK(rig.keeper->files.contains(pathTo(wanted)));
    };
    SUBCASE("Quit")
    {
        rig.quit();
        saveGoesOn();
        CHECK(rig.hasEnded);
        CHECK(rig.keeper->allSaves.size() == 1);
    }
    SUBCASE("New")
    {
        rig.desk.newSong();
        saveGoesOn();
        CHECK(rig.app.editor.song() == makeNewSong());
    }
    SUBCASE("New, and then Quit")
    {
        rig.desk.newSong();
        rig.quit();
        saveGoesOn();
        CHECK(rig.hasEnded);
        CHECK(rig.openTitle() == "Bus");
    }
    SUBCASE("Quit, and then New")
    {
        rig.quit();
        rig.desk.newSong();
        saveGoesOn();
        CHECK_FALSE(rig.hasWindowGone);
        CHECK(rig.app.editor.song() == makeNewSong());
    }
    SUBCASE("Open, New and then Open")
    {
        rig.desk.open(rig.song("Tram"));
        rig.desk.newSong();
        rig.desk.open(rig.song("Tram"));
        saveGoesOn();
        CHECK(rig.openTitle() == "Tram");
    }
    SUBCASE("Open, and then New")
    {
        rig.desk.open(rig.song("Tram"));
        rig.desk.newSong();
        saveGoesOn();
        CHECK(rig.app.editor.song() == makeNewSong());
    }
    SUBCASE("Save: never into the old file")
    {
        rig.edit(144);
        rig.desk.save();
        saveGoesOn();
        CHECK(rig.desk.file() == wanted);
        CHECK(rig.keeper->files.at(pathTo(wanted)).song.tempo == Tempo{144});
        CHECK(rig.keeper->files.at(pathTo(rig.song("Bus"))).song == busBefore);
    }
    SUBCASE("Save as")
    {
        rig.desk.saveAs();
        saveGoesOn();
        REQUIRE(rig.windows->isOpen());
        rig.windows->cancel();
    }
    SUBCASE("Export project file")
    {
        rig.desk.exportProjectFile();
        saveGoesOn();
        REQUIRE(rig.windows->isOpen());
        CHECK(rig.windows->heading.contains("Export"));
        rig.windows->cancel();
    }
    SUBCASE("Delete")
    {
        rig.desk.deleteSong(rig.nightBus);
        saveGoesOn();
        CHECK(rig.asked().contains("Move"));
    }
    CHECK(rig.recycled.empty());
}

TEST_CASE("nothing comes after a look at the place for Save as that ends in a question, except Quit")
{
    WithStick rig;
    rig.desk.millisecondsForPlace = 150;
    rig.desk.saveAs();
    REQUIRE(rig.waitUntil([&] { return rig.windows->isOpen(); }));
    rig.drive.stopAnswering(rig.stickPath);
    rig.windows->choose(rig.stick.getChildFile("Bus 2.rib"), false);
    const auto cancel = [&] {
        REQUIRE(rig.waitUntil([&] { return rig.desk.question() != nullptr; }));
        CHECK(rig.asked() == "This drive does not answer.");
        CHECK_FALSE(rig.hasWindowGone);
        rig.desk.answer(1);
        rig.goOnFor(moment);
    };
    SUBCASE("Save")
    {
        rig.desk.save();
        cancel();
        CHECK(rig.desk.question() == nullptr);
        CHECK(rig.keeper->allSaves.empty()); // The person wanted another file than the old one.
    }
    SUBCASE("New")
    {
        rig.desk.newSong();
        cancel();
        CHECK(rig.desk.question() == nullptr);
        CHECK(rig.app.editor.song().tempo == Tempo{133});
    }
    SUBCASE("Quit")
    {
        rig.quit();
        cancel();
        CHECK(rig.asked().contains("Save changes"));
        rig.answer("Don't save");
        CHECK(rig.hasEnded);
    }
}

TEST_CASE(
    "while the app looks at the place for an export, everything else goes on at once, and Quit waits for the file")
{
    WithStick rig;
    rig.desk.exportProjectFile();
    REQUIRE(rig.waitUntil([&] { return rig.windows->isOpen(); }));
    rig.drive.stopAnswering(rig.stickPath);
    const auto wanted = rig.stick.getChildFile("For the band.rib");
    rig.windows->choose(wanted, false);
    REQUIRE(rig.waitUntil([&] { return rig.drive.isAsked(); }));
    const auto exportEnds = [&] {
        CHECK_FALSE(rig.keeper->files.contains(pathTo(wanted)));
        rig.drive.letAnswer();
        rig.settle();
        REQUIRE(rig.keeper->files.contains(pathTo(wanted)));
        CHECK(rig.keeper->files.at(pathTo(wanted)).song.tempo == Tempo{133});
    };
    rig.edit(144);
    SUBCASE("Save")
    {
        rig.desk.save();
        CHECK(rig.waitUntil([&] { return !rig.desk.hasUnsavedChanges(); }));
        CHECK(rig.desk.file() == rig.song("Bus"));
        exportEnds();
    }
    SUBCASE("Open")
    {
        rig.desk.open(rig.song("Tram"));
        REQUIRE(rig.waitUntil([&] { return rig.desk.question() != nullptr; }));
        rig.desk.answer(1); // Don't save.
        CHECK(rig.waitUntil([&] { return rig.openTitle() == "Tram"; }));
        exportEnds();
    }
    SUBCASE("Quit")
    {
        rig.quit();
        rig.goOnFor(moment);
        CHECK_FALSE(rig.hasWindowGone);
        exportEnds();
        rig.answer("Don't save");
        CHECK(rig.hasEnded);
    }
}

TEST_CASE("a drive that has answered may take longer to read what is there, but not for ever")
{
    WithStick rig;
    rig.desk.millisecondsForPlace = 400;
    auto isInTime = true;
    SUBCASE("in time") {}
    SUBCASE("too late")
    {
        isInTime = false;
        rig.desk.millisecondsForContents = 100;
    }
    rig.desk.saveAs();
    REQUIRE(rig.waitUntil([&] { return rig.windows->isOpen(); }));
    rig.drive.stopAnswering(rig.stickPath, 1); // It says that the song is there, and reads it slowly.
    rig.windows->choose(rig.nightBus);
    REQUIRE(rig.waitUntil([&] { return rig.drive.isAsked(); }));
    if (!isInTime)
        return rig.isRefused("This drive does not answer.", "Choose another folder.");
    rig.goOnFor(600);
    CHECK(rig.desk.question() == nullptr);
    rig.drive.letAnswer();
    CHECK(rig.waitUntil([&] { return rig.desk.file() == rig.nightBus; }));
}

TEST_CASE("Save as begins in the usual folder when the drive of the last time does not answer")
{
    WithStick rig;
    rig.desk.saveAs();
    rig.chooseInWindow(rig.nightBus);
    REQUIRE(rig.waitUntil([&] { return rig.desk.file() == rig.nightBus; }));
    rig.settle();
    rig.desk.saveAs();
    REQUIRE(rig.waitUntil([&] { return rig.windows->isOpen(); }));
    CHECK(rig.windows->startedAt.getParentDirectory() == rig.stick);
    rig.windows->cancel();

    rig.desk.millisecondsForPlace = 150;
    rig.drive.stopAnswering(rig.stickPath);
    rig.desk.saveAs();
    REQUIRE(rig.waitUntil([&] { return rig.windows->isOpen(); }));
    CHECK(rig.windows->startedAt == rig.song("Bus"));
    CHECK(rig.desk.question() == nullptr);
    rig.windows->cancel();
}

TEST_CASE("a drive hangs while a song is read: Save goes on, and Cancel keeps the open song for good")
{
    WithStick rig;
    rig.openAndHang();
    rig.waitForLine();
    CHECK(rig.line() == openingIt);
    CHECK(rig.desk.hasUnsavedChanges());

    SUBCASE("Cancel")
    {
        rig.desk.stopWaiting();
        CHECK(rig.desk.waitsForDrive() == nullptr);
        rig.keeper->letReadsGo();
        rig.settle();
        CHECK(rig.openTitle() != "Night bus");
        CHECK(rig.app.editor.song().tempo == Tempo{133});
        CHECK(rig.desk.hasUnsavedChanges());
        CHECK(rig.desk.file() == rig.song("Bus"));
        CHECK(std::ranges::count(rig.keeper->events, "drop") == 0); // Its recovery copies stay.
        rig.desk.open(rig.nightBus); // Later, it opens as always.
        rig.settle();
        rig.answer("Don't save");
        CHECK(rig.openTitle() == "Night bus");
    }
    SUBCASE("Cancel, and then another song, before the first one arrives")
    {
        rig.desk.stopWaiting();
        rig.keeper->holdsReadsBack = false;
        rig.desk.open(rig.song("Tram"));
        rig.settle();
        rig.answer("Don't save");
        REQUIRE(rig.openTitle() == "Tram");
        rig.keeper->letReadsGo();
        rig.settle();
        CHECK(rig.openTitle() == "Tram");
    }
    SUBCASE("nobody cancels, so it opens when the drive answers")
    {
        rig.keeper->letReadsGo();
        rig.settle();
        CHECK(rig.openTitle() == "Night bus");
        CHECK(rig.desk.waitsForDrive() == nullptr);
    }
    SUBCASE("Save")
    {
        rig.desk.save();
        CHECK(rig.waitUntil([&] { return !rig.desk.hasUnsavedChanges(); }));
        CHECK(rig.keeper->allSaves.size() == 1);
        CHECK(rig.desk.file() == rig.song("Bus"));
        rig.keeper->letReadsGo();
        rig.settle();
        CHECK(rig.desk.question() == nullptr);
        CHECK(rig.openTitle() == "Night bus");
    }
}

TEST_CASE("Cancel counts until the recovery copies of the open song go")
{
    WithStick rig;
    rig.desk.millisecondsUntilSaying = 100'000; // It does not have to take long for that.
    auto tempo = 133;
    const auto openIt = [&] {
        rig.desk.open(rig.nightBus);
        REQUIRE(rig.waitUntil([&] { return rig.desk.question() != nullptr; }));
    };
    SUBCASE("while a save has to end first")
    {
        rig.keeper->holdsSavesBack = true;
        rig.desk.save();
        rig.edit(144);
        tempo = 144;
        rig.desk.open(rig.nightBus);
        rig.goOnFor(moment);
        rig.desk.stopWaiting();
        rig.keeper->endSaveWell();
    }
    SUBCASE("while the open song is saved for it")
    {
        openIt();
        rig.keeper->holdsSavesBack = true;
        rig.desk.answer(0); // Save.
        rig.goOnFor(moment);
        rig.desk.stopWaiting();
        rig.keeper->endSaveWell();
    }
    SUBCASE("while it is read")
    {
        openIt();
        rig.keeper->holdsReadsBack = true;
        rig.desk.answer(1); // Don't save.
        rig.goOnFor(moment);
        rig.desk.stopWaiting();
        rig.keeper->letReadsGo();
    }
    rig.settle();
    CHECK(rig.desk.question() == nullptr);
    CHECK(rig.desk.file() == rig.song("Bus"));
    CHECK(rig.app.editor.song().tempo == Tempo{tempo});
    CHECK(rig.keeper->writesCopies);

    // Nothing of it is left behind.
    rig.keeper->holdsSavesBack = false;
    rig.edit(155);
    rig.desk.save();
    rig.settle();
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
    rig.desk.open(rig.nightBus);
    rig.settle();
    CHECK(rig.openTitle() == "Night bus");
}

TEST_CASE("Cancel comes too late while the recovery copies of the open song go: it would have none, and the new one opens")
{
    WithStick rig;
    rig.keeper->holdsDropsBack = true;
    rig.desk.open(rig.nightBus);
    REQUIRE(rig.waitUntil([&] { return rig.desk.question() != nullptr; }));
    rig.desk.answer(1); // Don't save.
    REQUIRE(rig.waitUntil([&] { return rig.keeper->isDropping(); }));
    rig.desk.stopWaiting();
    rig.keeper->holdsDropsBack = false;
    rig.keeper->letDropGo();
    rig.settle();
    CHECK(rig.openTitle() == "Night bus");
    CHECK_FALSE(rig.desk.hasUnsavedChanges());
}

TEST_CASE("a song that arrives while the open one is being saved waits until that has ended")
{
    WithStick rig;
    rig.openAndHang();
    rig.waitForLine();
    SUBCASE("Save fails, although they had said Don't save before")
    {
        rig.keeper->nextTroubles = {SaveTrouble::driveIsFull};
        rig.desk.save();
        CHECK(rig.waitUntil([&] { return rig.asked().contains("was not saved"); })); // It does not stay quiet.
        rig.keeper->letReadsGo();
        rig.goOnFor(moment);
        CHECK(rig.app.editor.song().tempo == Tempo{133});
        rig.answer("Cancel");
        CHECK(rig.app.editor.song().tempo == Tempo{133});
        CHECK(rig.asked().contains("Save changes")); // They wanted to keep it, so it asks again.
        rig.answer("Cancel");
        CHECK(rig.desk.hasUnsavedChanges());
        CHECK(rig.desk.file() == rig.song("Bus"));
    }
    SUBCASE("the window of Save as is open")
    {
        rig.desk.saveAs();
        REQUIRE(rig.waitUntil([&] { return rig.windows->isOpen(); }));
        rig.keeper->letReadsGo();
        rig.goOnFor(moment);
        CHECK(rig.app.editor.song().tempo == Tempo{133});
        SUBCASE("they save it")
        {
            rig.windows->choose(rig.song("Bus 2"));
            rig.settle();
            REQUIRE(rig.keeper->files.contains(pathTo(rig.song("Bus 2"))));
            CHECK(rig.keeper->files.at(pathTo(rig.song("Bus 2"))).song.tempo == Tempo{133});
            CHECK(rig.openTitle() == "Night bus");
        }
        SUBCASE("they close the window")
        {
            rig.windows->cancel();
            rig.settle();
            CHECK(rig.asked().contains("Save changes"));
            CHECK(rig.app.editor.song().tempo == Tempo{133});
        }
    }
    SUBCASE("the save takes longer than the drive")
    {
        rig.keeper->holdsSavesBack = true;
        rig.desk.save();
        rig.keeper->letReadsGo();
        rig.goOnFor(moment);
        CHECK(rig.app.editor.song().tempo == Tempo{133});
        rig.keeper->endSaveWell();
        rig.settle();
        CHECK(rig.openTitle() == "Night bus");
        CHECK(rig.keeper->files.at(pathTo(rig.song("Bus"))).song.tempo == Tempo{133});
    }
}

TEST_CASE("the app is closed while a drive hangs: the window goes, and nobody is asked about the other song")
{
    WithStick rig;
    rig.saveOpenSongAs("Bus");
    SUBCASE("a song is being deleted, and the drive answers in the last seconds")
    {
        rig.deleteAndHang();
        rig.waitForLine();
        rig.quit();
        CHECK(rig.waitUntil([&] { return rig.hasWindowGone; }));
        CHECK(rig.desk.question() == nullptr);
        CHECK_FALSE(rig.hasEnded); // What is well is finished.
        rig.drive.letAnswer();
        rig.settle();
        CHECK(rig.hasEnded);
        CHECK(rig.recycled == std::vector{rig.nightBus});
        CHECK_FALSE(rig.nightBus.existsAsFile());
    }
    SUBCASE("a song is being read")
    {
        rig.keeper->holdsReadsBack = true;
        rig.desk.open(rig.nightBus);
        rig.waitForLine();
        rig.quit();
        CHECK(rig.waitUntil([&] { return rig.hasEnded; }));
        CHECK(rig.openTitle() != "Night bus");
    }
    SUBCASE("they save the open song first")
    {
        rig.edit(140);
        rig.deleteAndHang();
        rig.quit();
        REQUIRE(rig.waitUntil([&] { return rig.asked().contains("Save changes"); }));
        rig.desk.answer(0);
        CHECK(rig.waitUntil([&] { return rig.hasWindowGone; }));
        CHECK(rig.keeper->files.at(pathTo(rig.song("Bus"))).song.tempo == Tempo{140});
    }
    SUBCASE("they stay after all: the app still waits, and everything can be done again later")
    {
        rig.edit(140);
        rig.deleteAndHang();
        rig.waitForLine();
        rig.quit();
        REQUIRE(rig.waitUntil([&] { return rig.asked().contains("Save changes"); }));
        rig.desk.answer(2);
        CHECK(rig.line() == deletingIt);
        rig.drive.letAnswer();
        rig.settle();
        CHECK_FALSE(rig.hasWindowGone);
        CHECK(rig.recycled == std::vector{rig.nightBus});
        CHECK(rig.desk.waitsForDrive() == nullptr);
    }
}

} // namespace iconsequence::test
