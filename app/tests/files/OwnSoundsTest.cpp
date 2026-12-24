#include "DeskRig.h"
#include "files/OwnPresetsOnDisk.h"
#include "files/Paths.h"
#include "files/SynthRules.h"

using namespace iconsequence;

namespace {
Instrument soundCalled(const char* name, double value = 0.25)
{
    const auto& control = controlTable().front();
    return {.name = name,
            .isDrum = false,
            .controls = {{std::string{control.id},
                          toStore(control, control.lowest + value * (control.highest - control.lowest))}}};
}

// The person's sounds in a folder that is there for one test. The app can close and start again.
struct SoundsRig {
    SoundsRig() { start(); }

    void start()
    {
        own.reset(); // Finishes its work first.
        own = std::make_unique<OwnPresetsOnDisk>(
            folders, soundRulesOf(controlTable()), settings,
            [this](Question question, auto then) { asked.emplace_back(std::move(question), std::move(then)); });
    }

    void settle()
    {
        const auto end = juce::Time::getMillisecondCounter() + 5000;
        do {
            test::deliverMessages();
            juce::Thread::sleep(1);
            REQUIRE(juce::Time::getMillisecondCounter() < end);
        } while (own->isWorking());
    }

    void restart()
    {
        start();
        settle();
    }

    juce::String names() const
    {
        juce::StringArray all;
        for (const auto& preset : own->all())
            all.add(toText(preset.sound.name));
        return all.joinIntoString(", ");
    }

    juce::Array<juce::File> files() const
    {
        return folders.sounds.findChildFiles(juce::File::findFiles, false, "*" + toText(soundFile.ending));
    }

    test::TemporaryFolder disk;
    AppFolders folders = disk.appFolders();
    juce::PropertySet settings;
    std::vector<std::pair<Question, std::vector<std::function<void()>>>> asked;
    std::unique_ptr<OwnPresetsOnDisk> own;
};
} // namespace

TEST_CASE("own sounds are still there the next time the app starts")
{
    SoundsRig rig;
    rig.settle();
    CHECK(rig.own->areKeptForNextTime());
    CHECK_FALSE(rig.folders.sounds.exists()); // Made when it is first needed.
    REQUIRE(rig.own->save({soundCalled("Deep bass")}));
    REQUIRE(rig.own->save({soundCalled("Air")}));
    CHECK(rig.names() == "Air, Deep bass"); // At once.

    rig.restart(); // Without waiting for the disk first.
    REQUIRE(rig.names() == "Air, Deep bass");
    CHECK(rig.own->all()[1].sound.controls.at(std::string{controlTable().front().id}) ==
          soundCalled("").controls.begin()->second);
    CHECK(rig.asked.empty());

    SUBCASE("saving again replaces the file")
    {
        REQUIRE(rig.own->save({soundCalled("Deep bass", 0.75)}));
        rig.settle();
        CHECK(rig.files().size() == 2);
        rig.restart();
        CHECK(rig.own->all()[1].sound.controls.begin()->second != soundCalled("").controls.begin()->second);
    }
    SUBCASE("rename")
    {
        REQUIRE(rig.own->rename({"Deep bass"}, "Low bass"));
        REQUIRE(rig.own->rename({"Air"}, "AIR"));
        rig.settle();
        CHECK(rig.files().size() == 2);
        rig.restart();
        CHECK(rig.names() == "AIR, Low bass");
    }
    SUBCASE("delete")
    {
        REQUIRE(rig.own->remove({"Air"}));
        rig.settle();
        CHECK(rig.files().size() == 1);
        rig.restart();
        CHECK(rig.names() == "Deep bass");
    }
    for (const auto& [question, then] : rig.asked)
        FAIL_CHECK(question.title, " ", question.text);
}

TEST_CASE("nothing can be changed before the sounds have been read")
{
    SoundsRig rig;
    CHECK_FALSE(rig.own->save({soundCalled("Air")}).ok());
    CHECK_FALSE(rig.own->rename({"Air"}, "Water").ok());
    CHECK_FALSE(rig.own->remove({"Air"}).ok());
    CHECK(rig.own->all().empty());
    rig.settle();
    CHECK(rig.own->save({soundCalled("Air")}).ok());
}

TEST_CASE("a sound that cannot be written stays in the list, and the person hears why")
{
    SoundsRig rig;
    rig.settle();
    REQUIRE(rig.folders.sounds.create().wasOk()); // A file where the folder should be.
    REQUIRE(rig.own->save({soundCalled("Air")}));
    rig.settle();
    REQUIRE(rig.asked.size() == 1);
    CHECK(rig.asked[0].first.title.contains("Air"));
    CHECK(rig.asked[0].first.title.contains("was not saved"));
    CHECK(rig.names() == "Air");

    REQUIRE(rig.folders.sounds.deleteFile()); // Now it can work.
    SUBCASE("saving once more")
    {
        REQUIRE(rig.own->save({soundCalled("Air")}));
    }
    SUBCASE("renaming")
    {
        REQUIRE(rig.own->rename({"Air"}, "Water"));
    }
    const auto expected = rig.names();
    rig.settle();
    rig.restart();
    CHECK(rig.names() == expected);
    CHECK(rig.asked.size() == 1);
}

TEST_CASE("a file that something else has changed is never deleted, and the list says what is there")
{
    SoundsRig rig;
    rig.settle();
    REQUIRE(rig.own->save({soundCalled("Air")}));
    rig.settle();
    REQUIRE(rig.files().size() == 1);
    const auto file = rig.files()[0];
    REQUIRE(file.replaceWithText("Somebody else's work"));

    SUBCASE("delete")
    {
        REQUIRE(rig.own->remove({"Air"}));
        CHECK(rig.names() == "");
        rig.settle();
        CHECK(rig.names() == "Air");
        REQUIRE(rig.asked.size() == 1);
        CHECK(rig.asked[0].first.title.contains("was not deleted"));
    }
    SUBCASE("rename")
    {
        REQUIRE(rig.own->rename({"Air"}, "Water"));
        rig.settle();
        CHECK(rig.names() == "Water");
        REQUIRE(rig.asked.size() == 1);
        CHECK(rig.asked[0].first.title.contains("stays"));
    }
    CHECK(file.loadFileAsString() == "Somebody else's work");
}

TEST_CASE("sound files that do not open are named once, and left alone")
{
    SoundsRig rig;
    rig.settle();
    REQUIRE(rig.own->save({soundCalled("Air")}));
    rig.settle();
    const auto broken = rig.folders.sounds.getChildFile("Broken" + toText(soundFile.ending));
    REQUIRE(broken.replaceWithText("Not a sound"));

    rig.restart();
    CHECK(rig.names() == "Air");
    REQUIRE(rig.asked.size() == 1);
    REQUIRE(rig.asked[0].first.lines.size() == 1);
    CHECK(rig.asked[0].first.lines[0].startsWith(broken.getFileName()));
    CHECK(broken.loadFileAsString() == "Not a sound");

    rig.restart();
    CHECK(rig.asked.size() == 1);
}

TEST_CASE("the app keeps own sounds on disk when it has files, and tells about them through the desk")
{
    test::DeskRig rig;
    CHECK(rig.app.ownPresets.areKeptForNextTime());
    const auto end = juce::Time::getMillisecondCounter() + 5000;
    while (!rig.app.ownPresets.save({soundCalled("Air")}).ok() && juce::Time::getMillisecondCounter() < end)
        test::deliverMessages();
    while (rig.folders.sounds.getNumberOfChildFiles(juce::File::findFiles) == 0 &&
           juce::Time::getMillisecondCounter() < end)
        juce::Thread::sleep(1);
    CHECK(rig.folders.sounds.getNumberOfChildFiles(juce::File::findFiles) == 1);
    CHECK_FALSE(rig.desk.hasUnsavedChanges()); // Saving a sound changes nothing about the song.
}
