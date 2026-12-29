#include "ExportRig.h"

#include <atomic>
#include <thread>

#if JUCE_MAC
#include <sys/stat.h>
#endif

using namespace iconsequence;
using test::DeskRig;
using test::SettingsFile;
using test::tune;

namespace {
juce::String inFile(const SettingsFile& settings, const juce::String& key)
{
    return settings.open()->getValue(key, "nothing");
}

// While it lives, everyone can read the file, but nobody can put another one in its place.
struct HeldInPlace {
#if JUCE_WINDOWS // Not with a juce::FileInputStream, because that lets others replace the file.
    explicit HeldInPlace(const juce::File& file)
        : handle(CreateFileW(file.getFullPathName().toWideCharPointer(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                             OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr))
    {
        REQUIRE(handle != INVALID_HANDLE_VALUE);
    }
    ~HeldInPlace() { CloseHandle(handle); }
    const HANDLE handle;
#else
    explicit HeldInPlace(const juce::File& toHold) : file(toHold)
    {
        REQUIRE(chflags(file.getFullPathName().toRawUTF8(), UF_IMMUTABLE) == 0);
    }
    ~HeldInPlace() { chflags(file.getFullPathName().toRawUTF8(), 0); }
    const juce::File file;
#endif
    HeldInPlace(const HeldInPlace&) = delete;
    HeldInPlace& operator=(const HeldInPlace&) = delete;
};

constexpr int settingsPerProcess = 40;
constexpr int longestWait = 30'000; // Milliseconds.
// A copy that closes waits this long for the others, and then it writes anyway. So it can take a setting of another one
// away when the computer was stuck for that long. The test says so in a file and tries again.
constexpr int waitOfACopy = 900; // A little less than the second in SharedSettings.cpp.
constexpr auto waitedTooLong = "waited too long";

bool waitUntil(const std::function<bool()>& isSo)
{
    const auto start = juce::Time::getMillisecondCounter();
    while (!isSo() && juce::Time::getMillisecondCounter() - start < longestWait)
        juce::Thread::sleep(5);
    return isSo();
}

int millisecondsToClose(std::unique_ptr<juce::PropertySet> copy)
{
    const auto start = juce::Time::getMillisecondCounter();
    copy.reset();
    return static_cast<int>(juce::Time::getMillisecondCounter() - start);
}

juce::File here(const juce::String& name)
{
    return juce::File::getCurrentWorkingDirectory().getChildFile(name);
}

bool saysReadyAndMayGo(const juce::String& name)
{
    return here(name + ".ready").create().wasOk() && waitUntil([] { return here("go").exists(); });
}

// It does not stay when the test has failed.
struct OtherProcess : juce::ChildProcess {
    ~OtherProcess()
    {
        if (isRunning())
            kill();
    }
};

// Other processes, each with one of the two test cases below. They run in the folder of the settings.
struct OtherProcesses {
    OtherProcesses(const SettingsFile& settings, const juce::String& testCase, int count) : folder(settings.disk.folder)
    {
        const auto program = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getFullPathName();
        const juce::StringArray command{program, "--no-skip", "--test-case=" + testCase};
        const auto before = juce::File::getCurrentWorkingDirectory();
        REQUIRE(folder.setAsCurrentWorkingDirectory());
        for (int i = 0; i < count; ++i)
            CHECK(processes.add(new OtherProcess)->start(command));
        REQUIRE(before.setAsCurrentWorkingDirectory());
        REQUIRE(waitUntil([&] { return folder.getNumberOfChildFiles(juce::File::findFiles, "*.ready") == count; }));
    }

    void letGo() const
    {
        REQUIRE(folder.getChildFile("go").create());
        for (auto* process : processes) {
            const auto hasEnded = process->waitForProcessToFinish(longestWait);
            if (!hasEnded)
                process->kill(); // Or reading what it said would never end.
            const auto said = process->readAllProcessOutput();
            INFO(said);
            REQUIRE(hasEnded);
            CHECK(process->getExitCode() == 0);
        }
    }

    const juce::File folder;
    juce::OwnedArray<OtherProcess> processes;
};
} // namespace

TEST_CASE("another process that writes settings" * doctest::skip())
{
    if (!here(SettingsFile::name).existsAsFile())
        return;
    const auto own = juce::Uuid{}.toString();
    REQUIRE(saysReadyAndMayGo(own));
    for (int i = 0; i < settingsPerProcess; ++i) {
        auto copy = std::make_unique<SharedSettings>(here(SettingsFile::name));
        copy->setValue(own + juce::String{i}, i);
        if (millisecondsToClose(std::move(copy)) >= waitOfACopy)
            here(waitedTooLong).create();
    }
}

TEST_CASE("another process that holds the lock" * doctest::skip())
{
    if (!here(SettingsFile::name).existsAsFile())
        return;
    juce::InterProcessLock lock{SharedSettings::lockFor(here(SettingsFile::name))};
    const juce::InterProcessLock::ScopedLockType isMine{lock};
    REQUIRE(isMine.isLocked());
    REQUIRE(saysReadyAndMayGo("holder"));
}

TEST_CASE("three processes that write at the same time lose no setting")
{
    constexpr int tries = 10;
    for (int i = 1; i <= tries; ++i) {
        const SettingsFile settings;
        settings.open()->setValue("old", "from the start");
        const OtherProcesses others{settings, "another process that writes settings", 3};
        others.letGo();
        if (i < tries && settings.disk.folder.getChildFile(waitedTooLong).exists())
            continue;
        CHECK(settings.open()->getAllProperties().size() == 1 + 3 * settingsPerProcess);
        return;
    }
}

TEST_CASE("only a copy that has something to write waits for the lock as it closes")
{
    const SettingsFile settings;
    settings.open()->setValue("old", "from the start");
    const OtherProcesses others{settings, "another process that holds the lock", 1};
    CHECK(millisecondsToClose(settings.open()) < 500);

    auto changed = settings.open();
    changed->setValue("new", "yes");
    CHECK(millisecondsToClose(std::move(changed)) >= waitOfACopy);
    CHECK(inFile(settings, "new") == "yes"); // It does not wait for ever.
    others.letGo();
}

TEST_CASE("a copy that could not write does not try again behind its own back")
{
    const SettingsFile settings;
    settings.open()->setValue("key", "old");
    auto copy = settings.open();
    auto held = std::make_unique<HeldInPlace>(settings.file);
    const auto another = settings.file.getSiblingFile("another");
    REQUIRE(another.replaceWithText("something else"));
    REQUIRE_FALSE(another.replaceFileIn(settings.file));

    // Every try has a file of its own beside the settings for half a second, such as "test_temp1a2b.settings".
    const juce::String nameOfTry = "*_temp*.settings";
    juce::StringArray tries;
    std::atomic<bool> hasTried{false}, isOver{false};
    std::thread watcher{[&] {
        while (!isOver) {
            for (const auto& file : settings.disk.folder.findChildFiles(juce::File::findFiles, false, nameOfTry))
                tries.addIfNotAlreadyThere(file.getFileName());
            hasTried = !tries.isEmpty();
            juce::Thread::sleep(1);
        }
    }};
    copy->setValue("key", "new");
    waitUntil([&] {
        test::deliverMessages();
        return hasTried.load();
    });
    isOver = true;
    watcher.join();
    INFO("tries: " << tries.joinIntoString(", "));
    CHECK(tries.size() == 1);
    CHECK(inFile(settings, "key") == "old");

    held.reset();
    copy.reset(); // Its last chance.
    CHECK(inFile(settings, "key") == "new");
}

TEST_CASE("a root chosen in one open copy and a scale chosen in another are both there after a restart")
{
    constexpr RootAndScale atFirst{};
    constexpr RootAndScale onlyRoot{.root = 2}, onlyScale{.scale = Scale::minor};
    for (const bool rootIsWrittenLast : {true, false}) {
        CAPTURE(rootIsWrittenLast);
        const SettingsFile settings;
        {
            const auto last = settings.open(), first = settings.open();
            REQUIRE(Toggles{*first}.rootAndScale() == atFirst);
            Toggles{*first}.setRootAndScale(rootIsWrittenLast ? onlyScale : onlyRoot);
            Toggles{*last}.setRootAndScale(rootIsWrittenLast ? onlyRoot : onlyScale);
        } // The first of the two closes last.
        const auto afterRestart = settings.open();
        CHECK(Toggles{*afterRestart}.rootAndScale() == RootAndScale{onlyRoot.root, onlyScale.scale});
    }
}

TEST_CASE("the sound device, its buffer and its mode in the file always come from the same copy")
{
    const SettingsFile settings;
    const SoundChoice atFirst{.device = "Speakers", .bufferFrames = 512};
    atFirst.save(*settings.open());
    const SoundChoice smaller{.device = "Speakers", .bufferFrames = 64};
    {
        const auto one = settings.open(), other = settings.open();
        SoundChoice{.device = "Headphones", .bufferFrames = 256, .lowLatency = true}.save(*other);
        smaller.save(*one);
        one->setValue("only one", "yes");
        other->setValue("only other", "yes");
    } // The first of the two closes last.
    CHECK(SoundChoice::load(*settings.open()) == smaller);
    CHECK(inFile(settings, "only other") == "yes");
    {
        const auto one = settings.open(), other = settings.open();
        SoundChoice{.device = "Headphones"}.save(*other);
        one->setValue("only one", "again");
    }
    CHECK(SoundChoice::load(*settings.open()) == SoundChoice{.device = "Headphones"});
}

TEST_CASE("two copies of the app: each writes only what it has changed")
{
    const SettingsFile settings;
    settings.open()->setValue("old", "from the start");
    {
        const auto one = settings.open(), other = settings.open();
        one->setValue("both", "one");
        one->setValue("only one", "yes");
        other->setValue("both", "other");
        other->setValue("only other", "yes");
        other->removeValue("old");
        CHECK(one->getValue("both") == "one"); // What a running copy shows stays as it is.
    } // The first of the two closes last.
    CHECK(inFile(settings, "both") == "one");
    CHECK(inFile(settings, "only one") == "yes");
    CHECK(inFile(settings, "only other") == "yes");
    CHECK(inFile(settings, "old") == "nothing");
}

TEST_CASE("a copy of the app that changes nothing writes nothing")
{
    const SettingsFile settings;
    settings.open()->setValue("key", "value");
    {
        const auto idle = settings.open();
        REQUIRE(settings.file.deleteFile());
    }
    CHECK_FALSE(settings.file.exists());
}

TEST_CASE("two settings whose names differ only in upper and lower case are two")
{
    const SettingsFile settings;
    settings.open()->setValue("name", "value");
    settings.open()->setValue("Name", "value");
    CHECK(inFile(settings, "name") == "value");
    CHECK(inFile(settings, "Name") == "value");
}

TEST_CASE("a settings file that is gone or damaged gets everything that this copy knows")
{
    const SettingsFile settings;
    settings.open()->setValue("old", "from the start");
    {
        const auto copy = settings.open();
        SUBCASE("gone")
        {
            REQUIRE(settings.file.deleteFile());
        }
        SUBCASE("empty")
        {
            REQUIRE(settings.file.replaceWithText(""));
        }
        SUBCASE("cut short")
        {
            REQUIRE(settings.file.replaceWithText("<?xml version=\"1.0\"?>\n<PROPERTIES>\n  <VALUE name=\"ol"));
        }
        copy->setValue("new", "yes");
    }
    CHECK(inFile(settings, "old") == "from the start");
    CHECK(inFile(settings, "new") == "yes");
}

TEST_CASE("an older release in the other window can undo a change, but never breaks the settings file")
{
    const SettingsFile settings;
    settings.open()->setValue("old", "from the start");
    // It keeps the settings as they were at its start, and writes all of them whenever it likes.
    juce::PropertiesFile::Options onlyWhenAsked;
    onlyWhenAsked.millisecondsBeforeSaving = -1;
    juce::PropertiesFile older{settings.file, onlyWhenAsked};

    for (int round = 0; round < 50; ++round) {
        CAPTURE(round);
        older.setValue("from older", round);
        std::thread otherWindow{[&older] { older.save(); }};
        settings.open()->setValue("from newer", round);
        otherWindow.join();
        juce::PropertiesFile now{settings.file, onlyWhenAsked};
        CHECK(settings.file.existsAsFile());
        CHECK(now.isValidFile());
        CHECK(now.getValue("old") == "from the start");
    }

    older.setValue("from older", "last");
    REQUIRE(older.save());
    settings.open()->setValue("from newer", "last");
    CHECK(inFile(settings, "from older") == "last");
    CHECK(inFile(settings, "from newer") == "last");
}

TEST_CASE("a copy that starts while an older release writes has all settings")
{
    const SettingsFile settings;
    juce::PropertiesFile::Options onlyWhenAsked;
    onlyWhenAsked.millisecondsBeforeSaving = -1;
    juce::PropertiesFile older{settings.file, onlyWhenAsked};
    older.setValue("old", "from the start");
    REQUIRE(older.save());

    std::atomic<bool> isOpen{true};
    std::thread otherWindow{[&] {
        for (int i = 0; isOpen; ++i) { // Now a long file, now a short one.
            older.setValue("length", juce::String::repeatedString("x", i % 2 == 0 ? 7000 : 1));
            older.save();
        }
    }};
    int withoutOld = 0;
    for (int i = 0; i < 1000; ++i)
        withoutOld += inFile(settings, "old") != "from the start";
    isOpen = false;
    otherWindow.join();
    CHECK(withoutOld == 0);
}

TEST_CASE("a change is in the file a moment later, while the app still runs")
{
    const SettingsFile settings;
    const auto copy = settings.open();
    copy->setValue("key", "value");
    const auto start = juce::Time::getMillisecondCounter();
    while (inFile(settings, "key") != "value" && juce::Time::getMillisecondCounter() - start < 10'000) {
        juce::Thread::sleep(20);
        test::deliverMessages();
    }
    CHECK(inFile(settings, "key") == "value");
}

TEST_CASE("an export that changes no choice keeps what was picked in another copy of the app")
{
    constexpr ExportChoices forLoops{.wavQuality = WavQuality::bits24, .songEnd = SongEnd::stopAtLastStep};
    const SettingsFile settings;
    {
        test::Exporting<DeskRig> one{tune(), settings.open()};
        {
            test::Exporting<DeskRig> other{tune(), settings.open()};
            other.exportTo(other.wav, forLoops);
        }
        one.exportTo(one.wav); // Its folder is new, so there is something to write.
    }
    CHECK(rememberedExportChoices(*settings.open()) == forLoops);
}
