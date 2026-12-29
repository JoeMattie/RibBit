// Presets for effects are kept by the same code as own sounds, whose tests have the hard cases for both.

#include "DeskRig.h"
#include "files/OwnPresetsOnDisk.h"
#include "files/Paths.h"
#include "songfile/storage/FolderNote.h"

using namespace iconsequence;

namespace {
using OwnEffects = OwnPresetsOnDiskOf<NamedEffect>;

const auto ending = toText(effectFile.ending);

NamedEffect pumperCalled(const char* name, int depth = 50)
{
    return {name, Pumper{.depth = PumperDepth{depth}}};
}

// The presets for a Pumper and those for a Delay, each with a folder of its own. The app can close and start again.
struct EffectsRig {
    EffectsRig()
    {
        folders.effects = folders.sounds.getSiblingFile("Effects");
        restart();
    }

    std::unique_ptr<OwnEffects> listFor(const Effect& effect, const char* folder)
    {
        return std::make_unique<OwnEffects>(
            folders, OwnEffects::Rules{effect.index(), folder}, settings,
            [this](const Question& question, const auto&) { asked.push_back(question); });
    }

    void restart()
    {
        pumpers.reset(); // Finishes its work first.
        delays.reset();
        pumpers = listFor(Pumper{}, "Pumper");
        delays = listFor(Delay{}, "Delay");
        settle();
    }

    void settle() const
    {
        const auto end = juce::Time::getMillisecondCounter() + 5000;
        do {
            test::deliverMessages();
            juce::Thread::sleep(1);
            REQUIRE(juce::Time::getMillisecondCounter() < end);
        } while (pumpers->isWorking() || delays->isWorking());
    }

    static juce::String shown(const OwnEffects& list)
    {
        juce::StringArray all;
        for (const auto& preset : list.all())
            all.add(shownFolderName(preset.folder, wordsForPresets) + "/" + toText(preset.sound.name));
        return all.joinIntoString(", ");
    }
    static juce::String shownFolders(const OwnEffects& list)
    {
        juce::StringArray all;
        for (const auto& folder : list.folders())
            all.add(shownFolderName(folder, wordsForPresets));
        return all.joinIntoString(", ");
    }

    juce::File pumperFile(const juce::String& path) const { return folders.effects.getChildFile("Pumper/" + path); }

    test::TemporaryFolder disk;
    AppFolders folders = disk.appFolders();
    juce::PropertySet settings;
    std::vector<Question> asked;
    std::unique_ptr<OwnEffects> pumpers;
    std::unique_ptr<OwnEffects> delays;
};
} // namespace

TEST_CASE(
    "own presets are still there the next time the app starts, those for each kind of effect in a folder of its own")
{
    EffectsRig rig;
    CHECK_FALSE(rig.folders.effects.exists()); // Made when it is first needed.
    CHECK(rig.shownFolders(*rig.pumpers) == "My presets");
    REQUIRE(rig.pumpers->save({pumperCalled("Deep", 90)}));
    REQUIRE(rig.delays->save({{"Deep", Delay{.volume = Volume{20}}}}));
    rig.settle();
    CHECK(rig.pumperFile("Deep" + ending).existsAsFile());
    CHECK(rig.folders.effects.getChildFile("Delay/Deep" + ending).existsAsFile());
    CHECK_FALSE(rig.folders.sounds.exists());

    rig.restart();
    REQUIRE(rig.shown(*rig.pumpers) == "My presets/Deep");
    REQUIRE(rig.shown(*rig.delays) == "My presets/Deep");
    CHECK(rig.pumpers->all()[0].sound == pumperCalled("Deep", 90));
    CHECK(rig.delays->all()[0].sound == NamedEffect{"Deep", Delay{.volume = Volume{20}}});

    REQUIRE(rig.pumpers->rename({"Deep"}, "Low"));
    REQUIRE(rig.pumpers->save({pumperCalled("Fast")}));
    REQUIRE(rig.delays->remove({"Deep"}));
    rig.settle();
    rig.restart();
    CHECK(rig.shown(*rig.pumpers) == "My presets/Fast, My presets/Low");
    CHECK(rig.shown(*rig.delays).isEmpty());
    CHECK(rig.asked.empty());
}

TEST_CASE("presets go into folders of the list, which can get other names")
{
    EffectsRig rig;
    REQUIRE(rig.pumpers->makeFolder("Waves")); // For sounds, this one is only for waves.
    REQUIRE(rig.pumpers->save({pumperCalled("Deep"), "Waves"}));
    REQUIRE(rig.pumpers->save({pumperCalled("Deep", 60)}));
    rig.settle();
    CHECK(rig.shownFolders(*rig.pumpers) == "My presets, Waves");
    CHECK(rig.pumperFile("Waves/Deep" + ending).existsAsFile());

    REQUIRE(rig.pumpers->renameFolder("Waves", "Kicks"));
    rig.settle();
    rig.restart();
    CHECK(rig.shownFolders(*rig.pumpers) == "My presets, Kicks");
    CHECK(rig.pumperFile("Kicks/Deep" + ending).existsAsFile());
    CHECK_FALSE(rig.pumperFile("Waves").exists());

    const auto inKicks =
        std::ranges::find(rig.pumpers->all(), std::string{"Kicks"}, &OwnPresetOf<NamedEffect>::folder)->number;
    CHECK_FALSE(rig.pumpers->move(inKicks, {"Deep", ""}).ok()); // Another one has this name there.
    REQUIRE(rig.pumpers->move(inKicks, {"Deeper", ""}));
    REQUIRE(rig.pumpers->removeFolder("Kicks"));
    rig.settle();
    rig.restart();
    CHECK(rig.shown(*rig.pumpers) == "My presets/Deep, My presets/Deeper");
    CHECK_FALSE(rig.pumperFile("Kicks").exists());
    CHECK(rig.shownFolders(*rig.delays) == "My presets");
    CHECK(rig.asked.empty());
}

TEST_CASE("My presets that somebody has deleted for one effect are not deleted for another")
{
    EffectsRig rig;
    REQUIRE(rig.pumpers->makeFolder("Kicks"));
    REQUIRE(rig.pumpers->removeFolder(""));
    rig.settle();
    rig.restart();
    CHECK(rig.shownFolders(*rig.pumpers) == "Kicks");
    CHECK(rig.shownFolders(*rig.delays) == "My presets");
}

TEST_CASE("Save goes over a preset only while its file is the one that the list knows")
{
    EffectsRig rig;
    REQUIRE(rig.pumpers->save({pumperCalled("Deep", 50)}));
    rig.settle();
    const auto number = rig.pumpers->all()[0].number;
    std::optional<SavedOver> end;
    const auto saveOver = [&](int depth) {
        end.reset();
        rig.pumpers->saveOver(number, {pumperCalled("Deep", depth)}, [&](const SavedOver& how) { end = how; });
        rig.settle();
        REQUIRE(end);
    };
    saveOver(70);
    CHECK(end->end == SavedOver::End::saved);

    const auto file = rig.pumperFile("Deep" + ending);
    const auto byOther = file.loadFileAsString().replace("\"depth\": 70", "\"depth\": 33");
    REQUIRE(byOther.contains("33"));
    REQUIRE(file.replaceWithText(byOther, false, false, nullptr)); // With its line endings.
    saveOver(80);
    CHECK(end->end == SavedOver::End::refused);
    CHECK(end->why == "Something else has changed the file of this preset.");
    CHECK(file.loadFileAsString() == byOther);

    REQUIRE(file.deleteFile());
    saveOver(80);
    CHECK(end->end == SavedOver::End::refused);
    CHECK(end->isFileGone);
    CHECK(end->why == "The file of this preset is gone.");
}

TEST_CASE("the person hears about presets that cannot be written or opened, in words for presets")
{
    EffectsRig rig;
    REQUIRE(rig.folders.effects.create().wasOk()); // A file where the folder should be.
    REQUIRE(rig.pumpers->save({pumperCalled("Deep")}));
    rig.settle();
    REQUIRE(rig.asked.size() == 1);
    CHECK(rig.asked[0].title.startsWith("The preset "));
    CHECK(rig.asked[0].title.endsWith(" was not saved as a file."));
    CHECK(rig.shown(*rig.pumpers) == "My presets/Deep");
    CHECK_FALSE(rig.pumpers->areFinished());

    REQUIRE(rig.folders.effects.deleteFile());
    REQUIRE(rig.pumperFile("").createDirectory().wasOk());
    const auto broken = rig.pumperFile("Broken" + ending);
    REQUIRE(broken.replaceWithText("Not a preset"));
    rig.asked.clear();
    rig.restart();
    REQUIRE(rig.asked.size() == 1); // And nothing about it from the list for the Delay.
    CHECK(rig.asked[0].title == "Some of your own presets could not be opened.");
    REQUIRE(rig.asked[0].lines.size() == 1);
    CHECK(rig.asked[0].lines[0].startsWith(broken.getFileName()));
    CHECK(broken.loadFileAsString() == "Not a preset");
    rig.restart();
    CHECK(rig.asked.size() == 1); // Once.
}

TEST_CASE("when the folder of the app takes no files, new presets go into the one in Documents")
{
    EffectsRig rig;
    REQUIRE(rig.pumpers->save({pumperCalled("Old")}));
    rig.settle();
    rig.folders.homeInDocuments = rig.disk.folder.getChildFile("Documents/App");
    rig.folders.homeTakesFiles = false;
    rig.restart();
    REQUIRE(rig.pumpers->save({pumperCalled("New")}));
    rig.settle();
    CHECK(rig.folders.homeInDocuments.getChildFile("Effects/Pumper/New" + ending).existsAsFile());
    CHECK_FALSE(rig.pumperFile("New" + ending).exists());
    rig.restart();
    CHECK(rig.shown(*rig.pumpers) == "My presets/New, My presets/Old");
    CHECK(rig.asked.empty());
}

TEST_CASE("a preset of another stick that came into the place of the first one stays, and the app says why")
{
    EffectsRig rig;
    const auto home = rig.disk.folder.getChildFile("Stick");
    const auto other = rig.disk.folder.getChildFile("Other stick");
    REQUIRE(home.createDirectory().wasOk());
    REQUIRE_FALSE(giveMark(realDisk(), pathTo(home)).empty());
    rig.folders.home = home;
    rig.folders.effects = home.getChildFile("Effects");
    rig.restart();
    REQUIRE(rig.pumpers->save({pumperCalled("Deep")}));
    rig.settle();
    REQUIRE(rig.asked.empty());

    REQUIRE(rig.folders.effects.copyDirectoryTo(other.getChildFile("Effects")));
    REQUIRE(giveMark(realDisk(), pathTo(other)) != markOf(realDisk(), pathTo(home)));
    REQUIRE(home.moveFileTo(rig.disk.folder.getChildFile("First stick")));
    REQUIRE(other.moveFileTo(home));
    REQUIRE(rig.pumpers->remove({"Deep"}));
    rig.settle();
    REQUIRE(rig.asked.size() == 1);
    CHECK(rig.asked[0].title == "The preset " + nameWithFolder({"Deep"}, wordsForPresets) + " was not deleted.");
    CHECK(rig.asked[0].text == "It has changed since the app asked. The file is still there.");
    CHECK(rig.pumperFile("Deep" + ending).existsAsFile());
    CHECK(rig.shown(*rig.pumpers) == "My presets/Deep");
}
