#include "ExportRig.h"

using namespace iconsequence;
using test::DeskRig;
using test::SettingsFile;
using test::tune;

namespace {
juce::String inFile(const SettingsFile& settings, const juce::String& key)
{
    return settings.open()->getValue(key, "nothing");
}
} // namespace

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
