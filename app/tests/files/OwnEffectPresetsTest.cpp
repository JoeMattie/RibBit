// Presets for effects are kept by the same code as own sounds, whose tests have the hard cases for both.

#include "SoundsRig.h"
#include "songfile/storage/FolderNote.h"

using namespace iconsequence;

namespace {
using PresetsOnDisk = OwnPresetsOnDiskOf<NamedEffect>;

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
    // Another copy of the app, or the same one with other lists.
    explicit EffectsRig(const AppFolders& sameFolders, Disk& sameDisk = realDisk())
        : folders(sameFolders), usedDisk(sameDisk)
    {
        restart();
    }

    std::unique_ptr<PresetsOnDisk> listFor(const Effect& effect, const char* folder)
    {
        return std::make_unique<PresetsOnDisk>(
            folders, PresetsOnDisk::Rules{effect.index(), folder}, settings,
            [this](const Question& question, const auto&) { asked.push_back(question); }, usedDisk);
    }

    void restart()
    {
        pumpers.reset(); // Finishes its work first.
        delays.reset();
        delays = listFor(Delay{}, "Delay");
        settle(); // So this one is always the first that looks for what the last run has left.
        pumpers = listFor(Pumper{}, "Pumper");
        settle();
    }

    void settle() const
    {
        const auto end = juce::Time::getMillisecondCounter() + 5000;
        const auto isWorking = [](const auto& list) { return list != nullptr && list->isWorking(); };
        do {
            test::deliverMessages();
            juce::Thread::sleep(1);
            REQUIRE(juce::Time::getMillisecondCounter() < end);
        } while (isWorking(pumpers) || isWorking(delays));
    }

    static juce::String shown(const PresetsOnDisk& list)
    {
        juce::StringArray all;
        for (const auto& preset : list.all())
            all.add(shownFolderName(preset.folder, wordsForPresets) + "/" + toText(preset.sound.name));
        return all.joinIntoString(", ");
    }
    static juce::String shownFolders(const PresetsOnDisk& list)
    {
        juce::StringArray all;
        for (const auto& folder : list.folders())
            all.add(shownFolderName(folder, wordsForPresets));
        return all.joinIntoString(", ");
    }

    juce::File pumperFile(const juce::String& path) const { return folders.effects.getChildFile("Pumper/" + path); }

    // The number of the only preset for a Pumper with this name.
    OwnPresetNumber numberOf(const std::string& name) const
    {
        const auto found = std::ranges::find_if(pumpers->all(), [&](const auto& one) { return one.sound.name == name; });
        REQUIRE(found != pumpers->all().end());
        return found->number;
    }
    SavedOver::End saveOver(const char* name, int depth)
    {
        std::optional<SavedOver::End> end;
        pumpers->saveOver(numberOf(name), {pumperCalled(name, depth)}, [&](const SavedOver& how) { end = how.end; });
        settle();
        REQUIRE(end);
        return *end;
    }

    test::TemporaryFolder disk;
    AppFolders folders = disk.appFolders();
    juce::PropertySet settings;
    std::vector<Question> asked;
    test::DiskWithOthers theDisk;
    Disk& usedDisk = theDisk;
    std::unique_ptr<PresetsOnDisk> pumpers;
    std::unique_ptr<PresetsOnDisk> delays;
};

int depthIn(const juce::File& file)
{
    const auto opened = effectFromText(file.loadFileAsString().toStdString());
    REQUIRE(opened);
    return std::get<Pumper>(opened.value().preset.settings).depth.value();
}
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

TEST_CASE("a preset whose save has waited since the last run cannot be deleted before it has ended either")
{
    EffectsRig rig;
    REQUIRE(rig.pumpers->save({pumperCalled("Deep", 50)}));
    rig.settle();
    std::atomic<int> looks = 0;
    rig.theDisk.beforeChecksum = [&](const std::filesystem::path& path) -> std::optional<DiskResult> {
        const auto works = path.filename() != pathTo(rig.pumperFile("Deep" + ending)).filename() || ++looks <= 2;
        return works ? std::nullopt : std::optional{DiskResult::unreachable};
    };
    REQUIRE(rig.pumpers->replace(rig.numberOf("Deep"), {pumperCalled("Deep", 90)}));
    rig.settle();
    REQUIRE(rig.asked.size() == 1);
    REQUIRE(rig.asked[0].title.contains("is not finished"));

    rig.restart(); // The list for the Delay looks first, and leaves this alone.
    REQUIRE(rig.shown(*rig.pumpers) == "My presets/Deep, My presets/Deep 2"); // What it was before is there too.
    rig.asked.clear();
    REQUIRE(rig.pumpers->remove({"Deep"}));
    rig.settle();
    REQUIRE(rig.asked.size() == 1);
    CHECK(rig.asked[0].title.contains("was not deleted"));
    CHECK(rig.shown(*rig.pumpers) == "My presets/Deep, My presets/Deep 2");

    rig.theDisk.beforeChecksum = nullptr;
    REQUIRE(rig.pumpers->remove({"Deep"}));
    rig.settle();
    rig.restart();
    CHECK(rig.shown(*rig.pumpers).isEmpty());
}

TEST_CASE("the lists of presets leave a sound alone whose save has waited since the last run")
{
    test::SoundsRig sounds;
    sounds.settle();
    REQUIRE(sounds.own->save({test::soundCalled("A")}));
    sounds.settle();
    sounds.stopAnsweringAbout("A", 2);
    REQUIRE(sounds.replace({test::soundCalled("A", 0.75)}));
    sounds.settle();
    REQUIRE(sounds.asked.size() == 1);
    REQUIRE(sounds.asked[0].first.title.contains("is not finished"));
    sounds.own.reset(); // The app closes, and at the next start the presets are read first.
    sounds.folders.effects = sounds.folders.sounds.getSiblingFile("Effects");
    const EffectsRig presets{sounds.folders, sounds.theDisk};
    CHECK(presets.asked.empty());

    sounds.restart();
    REQUIRE(sounds.names() == "A, A 2");
    sounds.asked.clear();
    REQUIRE(sounds.own->remove({"A"})); // Or the save would bring it back later.
    sounds.settle();
    REQUIRE(sounds.asked.size() == 1);
    CHECK(sounds.asked[0].first.title.contains("was not deleted"));
    CHECK(sounds.names() == "A, A 2");
}

TEST_CASE("two copies of the app are open with the same presets, and neither loses what the other has saved")
{
    EffectsRig rig;
    REQUIRE(rig.pumpers->save({pumperCalled("Deep", 50)}));
    rig.settle();
    EffectsRig other{rig.folders};
    REQUIRE(other.shown(*other.pumpers) == "My presets/Deep");
    REQUIRE(rig.saveOver("Deep", 70) == SavedOver::End::saved);
    const auto deep = rig.pumperFile("Deep" + ending);

    SUBCASE("Save asks for another name")
    {
        CHECK(other.saveOver("Deep", 20) == SavedOver::End::refused);
        CHECK(depthIn(deep) == 70);
    }
    SUBCASE("replacing it gives a second file")
    {
        REQUIRE(other.pumpers->replace(other.numberOf("Deep"), {pumperCalled("Deep", 20)}));
        other.settle();
        CHECK(depthIn(deep) == 70);
        CHECK(depthIn(rig.pumperFile("Deep 2" + ending)) == 20);
    }
    SUBCASE("a new one with the same name, but other capitals, gets a number")
    {
        REQUIRE(rig.pumpers->save({pumperCalled("Fast", 10)}));
        rig.settle();
        REQUIRE(other.pumpers->save({pumperCalled("fast", 30)}));
        other.settle();
        CHECK(depthIn(rig.pumperFile("Fast" + ending)) == 10);
        CHECK(depthIn(rig.pumperFile("fast 2" + ending)) == 30);
        CHECK(other.shown(*other.pumpers) == "My presets/Deep, My presets/fast 2");
    }
    SUBCASE("Delete leaves it")
    {
        REQUIRE(other.pumpers->remove({"Deep"}));
        other.settle();
        CHECK(depthIn(deep) == 70);
        CHECK(other.shown(*other.pumpers) == "My presets/Deep");
        CHECK(other.asked.size() == 1);
    }
    SUBCASE("Rename leaves it, and gives a second file")
    {
        REQUIRE(other.pumpers->rename({"Deep"}, "Low"));
        other.settle();
        CHECK(depthIn(deep) == 70);
        CHECK(depthIn(rig.pumperFile("Low" + ending)) == 50);
        CHECK(other.asked.size() == 1);
    }
    SUBCASE("after the other copy has deleted it, Save asks, and saving it again brings it back")
    {
        REQUIRE(rig.pumpers->remove({"Deep"}));
        rig.settle();
        REQUIRE_FALSE(deep.exists());
        CHECK(other.saveOver("Deep", 20) == SavedOver::End::refused);
        CHECK_FALSE(deep.exists());
        REQUIRE(other.pumpers->replace(other.numberOf("Deep"), {pumperCalled("Deep", 20)}));
        other.settle();
        CHECK(depthIn(deep) == 20);
    }
}
