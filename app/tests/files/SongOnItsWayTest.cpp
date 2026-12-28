#include "../TimeGoesBy.h"
#include "AAndBRig.h"

#include <atomic>

using namespace iconsequence;
using test::a;
using test::AAndBRig;
using test::b;
using test::DeskRig;

// Two songs are open, and a file is on its way into one of them, or one of them into a file. That can go through a
// link, and it can take long.

namespace {
constexpr int untilNoAnswer = 500; // Milliseconds. A busy computer needs some of them for the first checks.

juce::String isNotOpenYet(const juce::String& name)
{
    return questions::quoted(name + ".rib") + " is not open yet.";
}

juce::String waitsForTram()
{
    return "Waiting for " + questions::quoted("Tram.rib") + " in A.";
}

// The drive that a link or a file is on. Until it answers, whoever asks where this path leads has to wait. It can still
// answer the first few times.
class SilentDrive {
public:
    SilentDrive(test::DiskWithOthers& disk, const juce::File& file, const juce::File& leadsTo = {}, int looksBefore = 0)
    {
        disk.insteadOfResolved = [held = answers, path = pathTo(file), real = pathTo(leadsTo), looksBefore,
                                  looks = std::make_shared<std::atomic<int>>(0)](const auto& asked) {
            if (asked == path && ++*looks > looksBefore)
                held->wait();
            const auto isKnown = !real.empty() && (asked == path || asked == real);
            return isKnown ? std::optional{real} : std::nullopt;
        };
    }
    ~SilentDrive() { answer(); }
    SilentDrive(const SilentDrive&) = delete;
    SilentDrive& operator=(const SilentDrive&) = delete;

    void answer() { answers->signal(); }

private:
    const std::shared_ptr<juce::WaitableEvent> answers = std::make_shared<juce::WaitableEvent>(true);
};

// Bus is open in A. Ferry is in view, in B, with 120 in its file and 144 on the page.
struct SlowDrive : AAndBRig {
    SlowDrive() : AAndBRig({.millisecondsUntilNoAnswer = untilNoAnswer})
    {
        addSong("Tram");
        show(b);
        edit(120);
        saveOpenSongAs("Ferry");
        edit(144);
    }

    // Its drive stops before the app has found out where the file is, or while it reads it.
    void openTramInA(bool whileReading)
    {
        if (whileReading)
            keeper->holdsReadsBack = true;
        else
            drive = std::make_unique<SilentDrive>(spareDisk, song("Tram"));
        desk.open(song("Tram"), a);
        if (whileReading)
            REQUIRE(waitUntil([this] { return keeper->isReadHeld(); }));
        keeper->holdsReadsBack = false;
    }
    // Then Save is pressed for Ferry, and after some time the app asks whether to go on waiting.
    void saveFerryMeanwhile(bool whileReading)
    {
        openTramInA(whileReading);
        desk.save();
        CHECK(ear.message == waitsForTram() + " Save goes on after that.");
        CHECK_FALSE(isAsked());
        REQUIRE(waitUntil([this] { return isAsked(); }));
        CHECK(asked() == isNotOpenYet("Tram"));
        CHECK(tempoIn("Ferry") == 120);
    }
    void checkBothAreDone()
    {
        CHECK_FALSE(isAsked());
        CHECK(keeper->file() == pathTo(song("Tram")));
        CHECK(tempoIn("Ferry") == 144);
        CHECK(desk.songInView() == b);
    }
    void driveAnswers() { drive != nullptr ? drive->answer() : keeper->letReadGo(); }

    template <typename Test>
    bool waitUntil(Test test, int milliseconds = 5'000)
    {
        const auto end = juce::Time::getMillisecondCounter() + static_cast<juce::uint32>(milliseconds);
        do {
            keeper->deliver();
            if (keeperB != nullptr)
                keeperB->deliver();
            test::deliverMessages();
            juce::Thread::sleep(1);
        } while (!test() && juce::Time::getMillisecondCounter() < end);
        return test();
    }
    void goOn(int milliseconds)
    {
        waitUntil([] { return false; }, milliseconds);
    }
    bool isAsked() const { return desk.question() != nullptr; }

    std::unique_ptr<SilentDrive> drive;
};
} // namespace

TEST_CASE("a link does not bring one file into both songs")
{
    AAndBRig rig;
    DeskRig::putOnDisk(rig.addSong("Tram"), "tram");
    const auto tram = rig.song("Tram"), link = rig.addSong("Link");
    rig.spareDisk.insteadOfResolved = [link = pathTo(link), tram = pathTo(tram)](const auto& path) {
        return path == link || path == tram ? std::optional{tram} : std::nullopt;
    };
    const auto tempoOfTram = rig.tempoIn("Tram");
    rig.edit(133);
    rig.show(b);
    rig.edit(144);
    const auto saveAIn = [&rig](const juce::File& file) {
        rig.answer("Other place");
        rig.windows->choose(file);
        rig.settle();
    };
    const auto isRefusedInB = [&] {
        rig.open(tram);
        CHECK(rig.asked() == questions::quoted("Tram.rib") + " is already open in A.");
        rig.answer("OK");
        CHECK(rig.desk.file() == juce::File{});
    };
    rig.show(a);
    rig.beginSave();
    rig.show(b);
    SUBCASE("it is on its way into B, and A is to be saved into the file")
    {
        rig.keeperB->holdsDropsBack = true; // So it does not get there yet.
        rig.open(link);
        rig.answer("Lose changes");
        rig.keeper->endSaveBadly(SaveTrouble::other);
        rig.settle();
        saveAIn(tram);
        CHECK(rig.asked() == "Nothing was saved.");
        CHECK(rig.askedText().contains(questions::quoted("Tram.rib") + " is open in B."));
        rig.answer("Cancel");
        rig.keeperB->letDropGo();
        rig.settle();
        CHECK(rig.desk.file() == link);
        CHECK(rig.desk.hasUnsavedChanges(a));
    }
    SUBCASE("A is being saved through it, and B is to open the file")
    {
        rig.keeper->endSaveBadly(SaveTrouble::other);
        rig.settle();
        rig.keeper->holdsSavesBack = true;
        saveAIn(link);
        REQUIRE(rig.keeper->isSaving());
        isRefusedInB();
    }
    SUBCASE("nobody knows whether A was saved through it, and B is to open the file")
    {
        rig.keeper->links[pathTo(link)] = pathTo(tram);
        rig.keeper->endSaveBadly(SaveTrouble::other);
        rig.settle();
        rig.keeper->holdsSavesBack = true;
        saveAIn(link);
        rig.keeper->endSaveUnfinished();
        rig.settle();
        rig.answer("Keep trying");
        isRefusedInB();
    }
    CHECK(rig.tempoIn("Tram") == tempoOfTram);
}

TEST_CASE("until the drive says where a link leads, the file behind it does not open in the other song")
{
    SlowDrive rig;
    const auto tram = rig.song("Tram"), link = rig.song("Link");
    rig.show(a);
    rig.edit(133);
    rig.beginSave();
    rig.show(b);
    rig.keeper->endSaveBadly(SaveTrouble::other);
    rig.settle();
    rig.answer("Other place");
    // First the app looks what is in the file, and whether B has it. Only the third look, while A is being saved there,
    // takes long.
    SilentDrive drive{rig.spareDisk, link, tram, 2};
    rig.keeper->holdsSavesBack = true;
    rig.windows->choose(link);
    REQUIRE(rig.waitUntil([&rig] { return rig.keeper->isSaving(); }));

    rig.desk.open(tram);
    rig.desk.saveAs(); // This has to wait for it, so after some time the app asks.
    REQUIRE(rig.waitUntil([&rig] { return rig.isAsked(); }));
    CHECK(rig.asked() == isNotOpenYet("Tram"));
    rig.desk.answer(1, rig.desk.questionNumber()); // Do not open.
    CHECK(rig.desk.file() == rig.song("Ferry"));
    rig.desk.saveAs(); // The song in view does not have to wait for that drive.
    CHECK(rig.waitUntil([&rig] { return rig.windows->isOpen(); }));
    rig.windows->cancel();

    drive.answer();
    rig.settle();
    rig.desk.open(tram);
    rig.settle();
    CHECK(rig.asked() == questions::quoted("Tram.rib") + " is already open in A.");
}

TEST_CASE("a Save as from before song B was opened keeps only its own two files away from B")
{
    AAndBRig rig;
    const auto tram = rig.addSong("Tram");
    rig.edit(133);
    rig.beginSaveAs("Quay");
    std::unique_ptr<SilentDrive> drive;
    SUBCASE("at once") {}
    SUBCASE("or as soon as the drive says where the new file leads")
    {
        drive = std::make_unique<SilentDrive>(rig.spareDisk, rig.song("Quay"));
    }
    rig.desk.open(tram, b); // Only this opens B during a Save as.
    if (drive != nullptr) {
        test::waitInRealTime(50); // The look is on another thread.
        CHECK(rig.asked().isEmpty());
        drive->answer();
    }
    rig.settle();
    CHECK(rig.asked().isEmpty());
    REQUIRE(rig.keeperB != nullptr);
    CHECK(rig.keeperB->file() == pathTo(tram));
    for (const auto* name : {"Bus", "Quay"}) {
        rig.desk.open(rig.song(name), b);
        rig.settle();
        CHECK(rig.asked() == questions::quoted(juce::String{name} + ".rib") + " is already open in A.");
        rig.answer("OK");
    }
    CHECK(rig.keeperB->file() == pathTo(tram));

    rig.keeper->endSaveWell();
    rig.settle();
    CHECK(rig.keeper->file() == pathTo(rig.song("Quay")));
    CHECK(rig.tempoIn("Quay") == 133);
}

TEST_CASE("with one song, nothing waits for the drive to say where its new file leads")
{
    AAndBRig rig;
    SilentDrive drive{rig.spareDisk, rig.song("Quay")};
    rig.edit(133);
    rig.keeper->holdsSavesBack = true;
    rig.desk.saveNew(pathTo(rig.folders.songs), "Quay");
    rig.settle();
    REQUIRE(rig.keeper->isSaving());
    rig.desk.exportProjectFile();
    rig.settle();
    CHECK(rig.windows->isOpen());
    rig.windows->cancel();
    drive.answer();
    rig.keeper->endSaveWell();
    rig.settle();
    CHECK(rig.tempoIn("Quay") == 133);
}

TEST_CASE("a late click on Do not open does not answer the question that has come instead")
{
    SlowDrive rig;
    const auto van = rig.addSong("Van");
    rig.openTramInA(false);
    rig.desk.open(van);
    REQUIRE(rig.waitUntil([&rig] { return rig.isAsked(); }));
    REQUIRE(rig.asked() == isNotOpenYet("Tram"));
    const auto number = rig.desk.questionNumber();
    rig.driveAnswers();
    rig.settle();
    REQUIRE(rig.asked().contains("lose changes"));
    rig.desk.answer(1, number); // Here, the second answer is Lose changes.
    rig.settle();
    CHECK(rig.asked().contains("lose changes"));
    rig.answer("Cancel");
    CHECK(rig.desk.file() == rig.song("Ferry"));
    CHECK(rig.tempo() == 144);
}

TEST_CASE("a drive that does not answer for one song: Do not open lets the other one go on")
{
    for (const auto whileReading : {false, true}) {
        CAPTURE(whileReading);
        SlowDrive rig;
        rig.saveFerryMeanwhile(whileReading);
        rig.answer("Do not open");
        CHECK(rig.tempoIn("Ferry") == 144);
        CHECK(rig.keeper->file() == pathTo(rig.song("Bus")));
        rig.driveAnswers(); // Too late.
        rig.goOn(50);
        CHECK(rig.keeper->file() == pathTo(rig.song("Bus")));
        CHECK_FALSE(rig.isAsked());
        rig.desk.open(rig.song("Tram"), a);
        rig.settle();
        rig.checkBothAreDone();
    }
}

TEST_CASE("a drive that does not answer for one song: Keep waiting asks again only when somebody wants something")
{
    for (const auto whileReading : {false, true}) {
        CAPTURE(whileReading);
        SlowDrive rig;
        rig.saveFerryMeanwhile(whileReading);
        rig.desk.answer(0, rig.desk.questionNumber());
        rig.goOn(untilNoAnswer * 3 / 2);
        CHECK_FALSE(rig.isAsked());
        CHECK(rig.tempoIn("Ferry") == 120);
        rig.desk.newSong();
        CHECK(rig.asked() == isNotOpenYet("Tram"));
        rig.desk.answer(0, rig.desk.questionNumber());
        rig.driveAnswers();
        rig.settle();
        rig.checkBothAreDone();
    }
}

TEST_CASE("a drive that does not answer for one song: when it does after all, the question goes away by itself")
{
    for (const auto whileReading : {false, true}) {
        CAPTURE(whileReading);
        SlowDrive rig;
        rig.saveFerryMeanwhile(whileReading);
        rig.driveAnswers();
        rig.settle();
        rig.checkBothAreDone();
    }
}

TEST_CASE("after a drive that does not answer was given up, another file opens in the same place")
{
    SlowDrive rig;
    rig.addSong("Van");
    rig.openTramInA(false);
    rig.goOn(untilNoAnswer * 3 / 2);
    CHECK_FALSE(rig.isAsked()); // Nobody has wanted anything else so far.
    rig.desk.newSong();
    REQUIRE(rig.asked() == isNotOpenYet("Tram"));
    rig.answer("Do not open");
    rig.desk.open(rig.song("Van"), a); // Tram's drive still does not answer.
    rig.settle();
    CHECK_FALSE(rig.isAsked());
    CHECK(rig.keeper->file() == pathTo(rig.song("Van")));
}

TEST_CASE("while a file is on its way into one song, what is pressed for the other one says what it waits for")
{
    SlowDrive rig;
    rig.openTramInA(true);
    SUBCASE("New")
    {
        rig.desk.newSong();
    }
    SUBCASE("Save as")
    {
        rig.desk.saveAs();
    }
    SUBCASE("closing")
    {
        rig.desk.close([] { FAIL("it closes"); });
    }
    SUBCASE("the other song")
    {
        rig.desk.show(a);
    }
    CHECK(rig.ear.message == waitsForTram());
    CHECK_FALSE(rig.isAsked());
    rig.driveAnswers();
    rig.settle();
    CHECK(rig.keeper->file() == pathTo(rig.song("Tram")));
}

TEST_CASE("with one song, there is only a word about a drive that does not answer")
{
    AAndBRig rig{{.millisecondsUntilNoAnswer = untilNoAnswer}};
    rig.addSong("Tram");
    rig.keeper->holdsReadsBack = true;
    rig.desk.open(rig.song("Tram"));
    rig.settle();
    rig.desk.newSong();
    const auto waits = "Waiting for " + questions::quoted("Tram.rib") + ".";
    CHECK(rig.ear.message == waits);
    const auto start = juce::Time::getMillisecondCounter();
    while (rig.ear.message == waits && juce::Time::getMillisecondCounter() - start < 5'000)
        rig.settle();
    CHECK(rig.ear.message == waits + " Its drive does not answer.");
    CHECK(rig.desk.question() == nullptr);
    rig.keeper->letReadGo();
    rig.settle();
    CHECK(rig.desk.file() == rig.song("Tram"));
}

TEST_CASE("closing says which song is still being saved")
{
    AAndBRig rig;
    rig.edit(133);
    rig.beginSave();
    rig.show(b);
    rig.edit(144);
    rig.saveOpenSongAs("Ferry");
    auto isClosed = false;
    const auto close = [&] {
        rig.desk.close([&isClosed] { isClosed = true; });
        rig.settle();
    };
    close();
    close();
    CHECK(rig.ear.message == "Waiting until " + questions::quoted("Bus (A)") + " is saved.");
    CHECK_FALSE(isClosed);
    rig.keeper->endSaveWell();
    rig.settle();
    CHECK(isClosed);
}

TEST_CASE("when a second file takes the place of one that waits, the app says so")
{
    AAndBRig rig;
    for (const auto* name : {"Tram", "Van", "Ferry"})
        rig.addSong(name);
    rig.keeper->holdsReadsBack = true;
    rig.desk.open(rig.song("Tram"));
    rig.settle();
    rig.keeper->holdsReadsBack = false;
    rig.desk.open(rig.song("Van"));
    CHECK_FALSE(rig.ear.message.contains("Van.rib"));
    rig.desk.open(rig.song("Ferry"));
    CHECK(rig.ear.message ==
          questions::quoted("Ferry.rib") + " opens after that, and " + questions::quoted("Van.rib") + " does not.");
    rig.keeper->letReadGo();
    rig.settle();
    CHECK(rig.desk.file() == rig.song("Ferry"));
}
