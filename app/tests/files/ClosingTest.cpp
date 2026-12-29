#include "DeskRig.h"
#include "DiskWithOthers.h"
#include "files/OwnPresetsOnDisk.h"
#include "files/Paths.h"
#include "files/SynthRules.h"
#include "synth/OwnPresets.h"

using namespace iconsequence;
using test::DeskRig;

namespace {
// The app is asked to close while own sounds still have to become files.
struct ClosingRig : DeskRig {
    // From now on, no sound can be written: a file is where the folder should be.
    void blockSounds() { REQUIRE(folders.sounds.create().wasOk()); }
    void unblockSounds() { REQUIRE(folders.sounds.deleteFile()); }

    void saveSound(const char* name) { REQUIRE(app.ownPresets.save({{.name = name}}).ok()); }

    void close()
    {
        desk.close([this] {
            hasClosed = true;
            ++closeCount;
            soundFilesThen = folders.sounds.getNumberOfChildFiles(juce::File::findFiles);
        });
    }

    // A sound that fails before the closing gets to the sounds has a message of its own, and the question comes after
    // it. A busy computer decides which one is first.
    void readMessageOfEarlyFailure()
    {
        if (asked().contains("was not saved as a file"))
            answer("OK");
    }

    bool hasClosed = false;
    int closeCount = 0;
    int soundFilesThen = 0;
};
} // namespace

TEST_CASE("closing the app stops the song, and waits until every sound is a file")
{
    ClosingRig rig;
    rig.saveOpenSongAs("Bus");
    rig.app.workspace.togglePlay();
    REQUIRE(rig.app.workspace.isPlaying());
    for (const auto* name : {"Air", "Bass", "Clap"})
        rig.saveSound(name);
    rig.close();
    CHECK_FALSE(rig.app.workspace.isPlaying()); // Before the files, which can take long.
    rig.settle();
    CHECK(rig.hasClosed);
    CHECK(rig.soundFilesThen == 3);
}

TEST_CASE("a sound that could not become a file is not lost without a question when the app closes")
{
    ClosingRig rig;
    rig.blockSounds();
    rig.saveSound("Air");
    SUBCASE("while it is being written") {}
    SUBCASE("long after the person heard that it failed")
    {
        rig.settle();
        CHECK(rig.asked().contains("was not saved as a file"));
        rig.answer("OK");
    }
    rig.close();
    rig.settle();
    CHECK_FALSE(rig.hasClosed);
    CHECK(rig.asked().contains("Air"));
    CHECK(rig.asked().contains("not saved as a file"));
    REQUIRE(rig.desk.question() != nullptr);
    CHECK(rig.desk.question()->answers.size() == 3);
}

TEST_CASE("each answer about a sound that would be lost does what it says")
{
    ClosingRig rig;
    rig.blockSounds();
    rig.saveSound("Air");
    rig.saveSound("Bass");
    rig.close();
    rig.settle();
    REQUIRE(rig.desk.question() != nullptr);
    CHECK(rig.desk.question()->lines == juce::StringArray{"Air", "Bass"});

    SUBCASE("Try again, and it works")
    {
        rig.unblockSounds();
        rig.answer("Try again");
        CHECK(rig.hasClosed);
        CHECK(rig.soundFilesThen == 2);
    }
    SUBCASE("Try again, and it fails again")
    {
        rig.answer("Try again");
        CHECK_FALSE(rig.hasClosed);
        CHECK(rig.desk.question() != nullptr);
    }
    SUBCASE("Close anyway")
    {
        rig.answer("Close anyway");
        CHECK(rig.hasClosed);
    }
    SUBCASE("Cancel")
    {
        rig.answer("Cancel");
        CHECK_FALSE(rig.hasClosed);
        CHECK(rig.desk.question() == nullptr);
        CHECK(rig.app.ownPresets.all().size() == 2);
        rig.desk.saveAs(); // The app goes on as before.
        rig.settle();
        CHECK(rig.windows->isOpen());
        rig.windows->cancel();
        rig.close(); // And asks again the next time.
        rig.settle();
        CHECK_FALSE(rig.hasClosed);
        CHECK(rig.desk.question() != nullptr);
    }
}

TEST_CASE("a sound that is saved while the song's last save runs is not lost either")
{
    ClosingRig rig;
    rig.saveOpenSongAs("Bus");
    rig.edit(133);
    rig.close();
    rig.settle();
    rig.keeper->holdsSavesBack = true;
    rig.answer("Save");
    rig.blockSounds();
    rig.saveSound("Air");
    SUBCASE("at once") {}
    SUBCASE("long after the sound has failed") { rig.settle(); }
    rig.keeper->endSaveWell();
    rig.settle();
    rig.readMessageOfEarlyFailure();
    CHECK_FALSE(rig.hasClosed);
    REQUIRE(rig.asked().contains(juce::String::fromUTF8("“Air” is not saved as a file")));
    rig.answer("Close anyway");
    CHECK(rig.hasClosed);
}

TEST_CASE("a song that stays open after all, because of a sound, has its recovery copies again")
{
    ClosingRig rig;
    rig.edit(133);
    rig.close();
    rig.settle();
    rig.keeper->holdsDropsBack = true;
    rig.answer("Don't save");
    rig.blockSounds();
    rig.saveSound("Air");
    SUBCASE("at once") {}
    SUBCASE("long after the sound has failed") { rig.settle(); }
    rig.keeper->letDropGo();
    rig.settle();
    rig.readMessageOfEarlyFailure();
    CHECK_FALSE(rig.hasClosed);
    REQUIRE(rig.asked().contains(juce::String::fromUTF8("“Air” is not saved as a file")));
    CHECK(rig.keeper->writesCopies); // Also for as long as the question is open.
    SUBCASE("the person cancels")
    {
        rig.answer("Cancel");
    }
    SUBCASE("they close anyway, and then want to keep the song")
    {
        rig.answer("Close anyway");
        CHECK(rig.asked().contains("Save changes"));
        rig.answer("Cancel");
    }
    CHECK_FALSE(rig.hasClosed);
    CHECK(rig.keeper->writesCopies);
    CHECK(rig.desk.hasUnsavedChanges());
}

TEST_CASE("closing the app waits until an export that needs an answer has ended")
{
    ClosingRig rig;
    rig.saveOpenSongAs("Bus");
    rig.edit(133);
    rig.desk.save();
    rig.settle();
    const auto wanted = rig.folders.exports.getChildFile("Bus.rib");
    DeskRig::putOnDisk(wanted, "An older export");
    rig.keeper->nextTroubles = {SaveTrouble::nameIsTaken};

    rig.desk.exportProjectFile();
    rig.settle();
    REQUIRE(rig.windows->isOpen());
    rig.windows->choose(wanted, false);
    rig.close(); // At once, before the export has said that the name is taken.
    rig.settle();

    CHECK_FALSE(rig.hasClosed);
    REQUIRE(rig.asked().contains("There already is a file"));

    SUBCASE("Replace")
    {
        rig.answer("Replace");
        CHECK(rig.hasClosed);
        REQUIRE(rig.keeper->files.contains(pathTo(wanted)));
        CHECK(rig.keeper->files.at(pathTo(wanted)).song.tempo == Tempo{133});
    }
    SUBCASE("Other name, with a new place")
    {
        rig.answer("Other name");
        REQUIRE(rig.windows->isOpen());
        CHECK_FALSE(rig.hasClosed);
        const auto other = rig.folders.exports.getChildFile("Other.rib");
        rig.windows->choose(other);
        rig.settle();
        CHECK(rig.hasClosed);
        REQUIRE(rig.keeper->files.contains(pathTo(other)));
        CHECK(rig.keeper->files.at(pathTo(other)).song.tempo == Tempo{133});
    }
    SUBCASE("Other name, and then the file window is closed")
    {
        rig.answer("Other name");
        REQUIRE(rig.windows->isOpen());
        CHECK_FALSE(rig.hasClosed);
        rig.windows->cancel();
        rig.settle();
        CHECK(rig.hasClosed);
        CHECK_FALSE(rig.keeper->files.contains(pathTo(wanted)));
    }
    SUBCASE("Cancel")
    {
        rig.answer("Cancel");
        CHECK(rig.hasClosed);
        CHECK_FALSE(rig.keeper->files.contains(pathTo(wanted)));
    }
    CHECK(rig.closeCount == 1);
}

TEST_CASE("after giving up an own sound that cannot be finished yet, Quit closes with no question coming back")
{
    ClosingRig rig;
    test::DiskWithOthers disk;
    juce::PropertySet settings;
    auto own = std::make_unique<OwnPresetsOnDisk>(
        rig.folders, soundRulesOf(controlTable()), settings,
        [&rig](Question question, auto then) { rig.desk.ask(std::move(question), std::move(then)); }, disk);
    const auto settleOwn = [&] {
        const auto end = juce::Time::getMillisecondCounter() + 5000;
        do {
            test::deliverMessages();
            juce::Thread::sleep(1);
            REQUIRE(juce::Time::getMillisecondCounter() < end);
        } while (own->isWorking());
    };
    settleOwn();
    REQUIRE(own->save({{.name = "Air"}}));
    settleOwn();

    disk.beforeRemoveOurs = [](const auto& path) -> std::optional<DiskResult> {
        return path.filename().string().find(" backup") != std::string::npos ? std::optional{DiskResult::inUse}
                                                                             : std::nullopt;
    };
    const auto& control = controlTable().front();
    const OwnPreset changed{Instrument{
        .name = "Air", .isDrum = false, .controls = {{std::string{control.id}, toStore(control, control.highest)}}}};
    REQUIRE(own->replace(own->all()[0].number, changed));
    settleOwn();
    REQUIRE(rig.desk.question() != nullptr);
    CHECK(rig.desk.question()->title.contains("is not finished"));

    disk.beforeRead = [](const auto& path) -> std::optional<DiskResult> {
        return path.extension() == ".note" ? std::optional{DiskResult::notAllowed} : std::nullopt;
    };
    rig.answer("Give up");
    settleOwn();
    REQUIRE(rig.desk.question() == nullptr);

    rig.desk.finishBeforeClosing(*own);
    rig.close();
    rig.settle(); // The lists of the app itself come first.
    settleOwn();
    rig.settle();
    CHECK(rig.hasClosed);
    CHECK(rig.closeCount == 1);
    CHECK(rig.desk.question() == nullptr);
}

TEST_CASE("closing with no export under way does not wait for one")
{
    ClosingRig rig;
    rig.saveOpenSongAs("Bus");
    rig.close();
    rig.settle();
    CHECK(rig.hasClosed);
    CHECK(rig.closeCount == 1);
}

TEST_CASE("the app closes only after everything that it had to say was read")
{
    ClosingRig rig;
    rig.close();
    rig.keeper->onTrouble({.kind = KeeperTrouble::Kind::noCopies,
                           .error = {ErrorKind::cannotWrite, "The disk is full."},
                           .save = {},
                           .number = 0});
    rig.settle();
    CHECK_FALSE(rig.hasClosed);
    rig.answer("OK");
    CHECK(rig.hasClosed);
}

namespace {
struct ReadingRig : ClosingRig {
    ReadingRig() { saveOpenSongAs("Bus"); }

    void tell(Question message)
    {
        const auto noteThat = [this](const char* what) { return [this, what] { done.add(what); }; };
        desk.ask(std::move(message), {noteThat("read"), noteThat("more")});
        settle();
        REQUIRE(desk.question() != nullptr);
    }
    void tryToClose()
    {
        close();
        settle();
    }

    juce::StringArray done;
};
} // namespace

TEST_CASE("a message that only has to be read goes when the app closes")
{
    const auto onlyWithOk = questions::nothingToExport({ErrorKind::refused, "No notes."});
    const auto withFolderToShow = questions::exported(juce::File{}.getChildFile("Bus.wav"), {});
    for (const auto& message : {onlyWithOk, withFolderToShow}) {
        for (const auto hasChanges : {false, true}) {
            CAPTURE(message.title);
            CAPTURE(hasChanges);
            ReadingRig rig;
            if (hasChanges)
                rig.edit();
            rig.tell(message);
            rig.tryToClose();
            CHECK(rig.hasClosed != hasChanges);
            CHECK(rig.asked().startsWith("Save changes") == hasChanges);
            CHECK_FALSE(rig.desk.isClosingHeldUp());
            if (hasChanges)
                rig.answer("Don't save");
            CHECK(rig.closeCount == 1);
            CHECK(rig.done == juce::StringArray{"read"});
        }
    }
}

TEST_CASE("a message that was behind another one is still shown before the app closes")
{
    ReadingRig rig;
    rig.tell(questions::exported(rig.song("Bus"), {}));
    rig.tell(questions::soundNotSaved("Air", {ErrorKind::cannotWrite, "The disk is full."}));
    rig.tryToClose();
    CHECK_FALSE(rig.hasClosed);
    CHECK(rig.asked().contains("Air"));
    rig.tryToClose();
    CHECK(rig.closeCount == 1);
    CHECK(rig.done == juce::StringArray{"read", "read"});
}

TEST_CASE("behind a message, a question says that the closing waits, and another message does not")
{
    const auto otherMessage = questions::soundNotSaved("Air", {ErrorKind::cannotWrite, "The disk is full."});
    const auto choice = questions::saveChanges("Bus");
    for (const auto isChoice : {false, true}) {
        CAPTURE(isChoice);
        ReadingRig rig;
        rig.tell(questions::exported(rig.song("Bus"), {}));
        rig.tell(isChoice ? choice : otherMessage);
        rig.tryToClose();
        CHECK_FALSE(rig.hasClosed);
        CHECK(rig.asked() == (isChoice ? choice : otherMessage).title);
        CHECK(rig.desk.isClosingHeldUp() == isChoice);
    }
}

TEST_CASE("a Save that waits behind a message is done before the app closes")
{
    ReadingRig rig;
    rig.edit(133);
    rig.tell(questions::exported(rig.song("Bus"), {}));
    rig.desk.save();
    REQUIRE(rig.keeper->allSaves.empty());
    rig.tryToClose();
    CHECK(rig.closeCount == 1);
    CHECK(rig.desk.question() == nullptr);
    CHECK(rig.keeper->files.at(pathTo(rig.song("Bus"))).song.tempo.value() == 133);
}

TEST_CASE("a Save that waits behind a message still gets its name when the app should close")
{
    ClosingRig rig;
    rig.edit(133);
    rig.desk.ask(questions::soundNotSaved("Air", {ErrorKind::cannotWrite, "The disk is full."}), {});
    rig.desk.save();
    REQUIRE_FALSE(rig.windows->isOpen());
    rig.close();
    rig.settle();
    CHECK(rig.desk.question() == nullptr);
    CHECK_FALSE(rig.hasClosed);
    REQUIRE(rig.windows->isOpen());
    rig.windows->choose(rig.song("Bus"));
    rig.settle();
    CHECK(rig.keeper->files.at(pathTo(rig.song("Bus"))).song.tempo.value() == 133);
    rig.close();
    rig.settle();
    CHECK(rig.closeCount == 1);
}

TEST_CASE("a question with a choice stays when the app should close, and shows that the closing waits")
{
    ReadingRig rig;
    rig.edit();
    rig.desk.newSong();
    rig.settle();
    const auto question = rig.asked();
    REQUIRE(question.isNotEmpty());
    CHECK_FALSE(rig.desk.isClosingHeldUp());
    rig.tryToClose();
    CHECK(rig.asked() == question);
    CHECK(rig.desk.isClosingHeldUp());
    rig.answer("Cancel");
    CHECK_FALSE(rig.hasClosed); // Whoever cancels goes on with the song.
    CHECK_FALSE(rig.desk.isClosingHeldUp());
    rig.tryToClose();
    CHECK(rig.asked().startsWith("Save changes"));
    CHECK_FALSE(rig.desk.isClosingHeldUp());
}

TEST_CASE("a song that waits behind a message does not open when the app closes, and opens after Cancel")
{
    ReadingRig rig;
    const auto tram = rig.addSong("Tram");
    rig.tell(questions::exported(rig.song("Bus"), {}));
    rig.desk.open(tram);
    SUBCASE("with nothing to save")
    {
        rig.tryToClose();
        CHECK(rig.closeCount == 1);
        CHECK(rig.desk.file() == rig.song("Bus"));
    }
    SUBCASE("with changes to save, and Cancel")
    {
        rig.edit();
        rig.tryToClose();
        CHECK(rig.asked().startsWith("Save changes"));
        rig.answer("Cancel");
        CHECK_FALSE(rig.hasClosed);
        CHECK(rig.askedText().contains("Tram"));
        rig.answer("Lose changes");
        CHECK(rig.desk.file() == tram);
    }
}

TEST_CASE("the app closes at once after the message that a song could not be opened")
{
    ReadingRig rig;
    rig.desk.open(rig.song("Gone"));
    rig.settle();
    REQUIRE(rig.asked().contains("was not opened"));
    rig.tryToClose();
    CHECK(rig.closeCount == 1);
}
