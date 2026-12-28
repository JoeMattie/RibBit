#include "AAndBRig.h"

using namespace iconsequence;
using test::a;
using test::AAndBRig;
using test::b;
using test::DeskRig;

// Two songs are open, and a file is on its way into one of them, or one of them into a file. That can go through a
// link, and it can take long.

namespace {
juce::String isNotOpenYet(const juce::String& name)
{
    return questions::quoted(name + ".rib") + " is not open yet.";
}

juce::String waitsForTram()
{
    return "Waiting for " + questions::quoted("Tram.rib") + " in A.";
}

// The drive that a link or a file is on. Until it answers, whoever asks where this path leads has to wait.
class SilentDrive {
public:
    SilentDrive(test::DiskWithOthers& disk, const juce::File& file)
    {
        disk.insteadOfResolved = [held = answers, path = pathTo(file)](const auto& asked) {
            if (asked == path)
                held->wait();
            return std::optional<std::filesystem::path>{};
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
    SlowDrive() : AAndBRig({.millisecondsUntilNoAnswer = 150})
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
        rig.desk.answer(0);
        rig.goOn(300);
        CHECK_FALSE(rig.isAsked());
        CHECK(rig.tempoIn("Ferry") == 120);
        rig.desk.newSong();
        CHECK(rig.asked() == isNotOpenYet("Tram"));
        rig.desk.answer(0);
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
    rig.goOn(300);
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
    AAndBRig rig{{.millisecondsUntilNoAnswer = 150}};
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
