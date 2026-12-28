// Sounds that go into another folder, and folders that somebody renames or deletes, with real files.

#include "FoldersRig.h"
#include "synth/PresetList.h"

using namespace iconsequence;
using test::FoldersRig;
using test::soundCalled;
using test::valueOf;

namespace {
const DrawnWave tent{"Tent", {-10'000, 10'000, -10'000}};

struct MovingRig : FoldersRig {
    MovingRig()
    {
        for (const auto* folder : {"Bass", "Drums"})
            REQUIRE(own->makeFolder(folder));
        REQUIRE(own->save({soundCalled("Air", 0.1)}));
        REQUIRE(own->save({soundCalled("Kick", 0.2), "Drums"}));
        REQUIRE(own->save({soundCalled("Snare", 0.3), "Drums"}));
        listen();
        settle();
        REQUIRE(asked.empty());
    }

    void startAgain()
    {
        restart();
        listen();
    }

    // As the spare copies do.
    void listen()
    {
        own->fileWasRenamed = [this](const RenameEnd& end) {
            CHECK(end.renamed);
            moved.add(fileOf(end.file).getFileName());
        };
    }

    Status move(const OwnPresetId& id, const std::string& folder) { return moveTo(id, {id.name, folder}); }
    Status moveTo(const OwnPresetId& id, const OwnPresetId& to) { return own->move(numberOf(id), to); }

    void refuseToWriteInto(const juce::String& folder)
    {
        theDisk.beforeRename = [folder](const auto&, const auto& to) -> std::optional<DiskResult> {
            const auto isThere = fileOf(to).getParentDirectory().getFileName() == folder;
            return isThere ? std::optional{DiskResult::notAllowed} : std::nullopt;
        };
    }
    OwnPresetNumber numberOf(const OwnPresetId& id) const
    {
        const auto found =
            std::ranges::find_if(own->all(), [&](const auto& one) { return isSamePreset(one.id(), id); });
        REQUIRE(found != own->all().end());
        return found->number;
    }
    juce::File file(const juce::String& place) const
    {
        return folders.sounds.getChildFile(place + toText(soundFile.ending));
    }

    juce::StringArray moved; // The names of files that the spare copies have heard of.
};
} // namespace

TEST_CASE("a sound goes into another folder with its file, and is still there after a restart")
{
    MovingRig rig;
    const auto content = rig.file("Drums/Kick").loadFileAsString();
    REQUIRE(rig.move({"Kick", "Drums"}, "Bass"));
    CHECK(rig.shownSounds() == "Bass/Kick, Custom 1/Air, Drums/Snare"); // At once.
    CHECK_FALSE(rig.own->areFinished());
    rig.settle();
    CHECK(rig.own->areFinished());
    CHECK_FALSE(rig.file("Drums/Kick").exists());
    CHECK(rig.file("Bass/Kick").loadFileAsString() == content);
    CHECK(rig.moved.joinIntoString(", ") == "Kick" + toText(soundFile.ending));

    REQUIRE(rig.move({"Kick", "Bass"}, ""));
    REQUIRE(rig.move({"Air"}, "Drums"));
    rig.startAgain();
    CHECK(rig.shownSounds() == "Custom 1/Kick, Drums/Air, Drums/Snare");
    CHECK(rig.shownFolders() == "Custom 1, Bass, Drums");
    CHECK(rig.files().size() == 3);
    CHECK(rig.asked.empty());
}

TEST_CASE("a sound never goes where another one has its name")
{
    MovingRig rig;
    REQUIRE(rig.own->save({soundCalled("KICK", 0.9), "Bass"}));
    CHECK_FALSE(rig.move({"Kick", "Drums"}, "Bass"));
    CHECK(rig.shownSounds() == "Bass/KICK, Custom 1/Air, Drums/Kick, Drums/Snare");
    rig.settle();
    CHECK(rig.moved.isEmpty());

    // Somebody has put a file there that the list does not know yet. It stays, and the moved one gets another name.
    const auto stranger = rig.putSoundInto(rig.folderOnDisk("Bass"), "Snare", 0.7);
    const auto content = stranger.loadFileAsString();
    REQUIRE(rig.move({"Snare", "Drums"}, "Bass"));
    rig.settle();
    CHECK(stranger.loadFileAsString() == content);
    CHECK(rig.files().size() == 5);
    CHECK(rig.asked.empty());
}

TEST_CASE("a sound can get another name on its way, in the list and in its file")
{
    MovingRig rig;
    REQUIRE(rig.own->save({soundCalled("Kick", 0.9), "Bass"}));
    REQUIRE(rig.own->save({soundCalled("Boom", 0.5), "Drums"})); // This name is only taken where it comes from.
    rig.settle();
    CHECK_FALSE(rig.moveTo({"Kick", "Drums"}, {"kick", "Bass"}));
    const auto number = rig.numberOf({"Kick", "Drums"});
    REQUIRE(rig.moveTo({"Kick", "Drums"}, {"Boom", "Bass"}));
    CHECK(rig.numberOf({"Boom", "Bass"}) == number);
    CHECK_FALSE(rig.own->mayTake({"Kick", "Drums"}, 0));
    rig.settle();
    CHECK(rig.own->mayTake({"Kick", "Drums"}, 0));
    CHECK_FALSE(rig.file("Drums/Kick").exists());
    rig.startAgain();
    CHECK(rig.shownSounds() == "Bass/Boom, Bass/Kick, Custom 1/Air, Drums/Boom, Drums/Snare");
    CHECK(valueOf(rig.own->all()[1].sound) == valueOf(soundCalled("", 0.2)));
    CHECK(rig.files().size() == 5);
    CHECK(rig.asked.empty());
}

TEST_CASE("a sound that the disk does not move is back in its folder, and the person hears why")
{
    MovingRig rig;
    rig.refuseToWriteInto("Bass");
    auto value = 0.2;
    SUBCASE("alone") { REQUIRE(rig.move({"Kick", "Drums"}, "Bass")); }
    SUBCASE("with another name") { REQUIRE(rig.moveTo({"Kick", "Drums"}, {"Boom", "Bass"})); }
    SUBCASE("and what was changed after that is saved there")
    {
        value = 0.8;
        REQUIRE(rig.move({"Kick", "Drums"}, "Bass"));
        REQUIRE(rig.replace({soundCalled("Kick", value), "Bass"}));
    }
    rig.settle();
    CHECK(rig.shownSounds() == "Custom 1/Air, Drums/Kick, Drums/Snare");
    CHECK(rig.moved.isEmpty());
    REQUIRE(rig.asked.size() == 1);
    CHECK(rig.asked.front().first.title.contains("Kick"));
    CHECK(rig.asked.front().first.title.contains("Bass"));
    rig.startAgain();
    CHECK(rig.shownSounds() == "Custom 1/Air, Drums/Kick, Drums/Snare");
    CHECK(valueOf(rig.own->all()[1].sound) == valueOf(soundCalled("", value)));
}

TEST_CASE("changes of a sound that is on its way follow it")
{
    MovingRig rig;
    REQUIRE(rig.move({"Kick", "Drums"}, "Bass"));
    REQUIRE(rig.replace({soundCalled("Kick", 0.8), "Bass"}));
    REQUIRE(rig.own->rename({"Kick", "Bass"}, "Boom"));
    REQUIRE(rig.move({"Boom", "Bass"}, ""));
    CHECK_FALSE(rig.own->mayTake({"Kick", "Drums"}, 0)); // Until the disk has let go of the name.
    rig.settle();
    CHECK(rig.own->mayTake({"Kick", "Drums"}, 0));
    CHECK(rig.shownSounds() == "Custom 1/Air, Custom 1/Boom, Drums/Snare");
    rig.startAgain();
    CHECK(rig.shownSounds() == "Custom 1/Air, Custom 1/Boom, Drums/Snare");
    CHECK(valueOf(rig.own->all()[1].sound) == valueOf(soundCalled("", 0.8)));
    CHECK(rig.files().size() == 3);
    CHECK(rig.asked.empty());
}

TEST_CASE("a sound that Save could not write is back as its file has it, in the folder where that is by then")
{
    MovingRig rig;
    const auto kick = rig.numberOf({"Kick", "Drums"});
    REQUIRE(rig.file("Drums/Kick").replaceWithText("Somebody else's work"));
    std::optional<SavedOver::End> end;
    const auto save = [&](const char* folder) {
        rig.own->saveOver(kick, {soundCalled("Kick", 0.8), folder}, [&](const SavedOver& answer) { end = answer.end; });
    };
    juce::String folder;
    SUBCASE("the folder has got another name since then")
    {
        save("Drums");
        REQUIRE(rig.own->renameFolder("Drums", "Beats"));
        folder = "Beats";
    }
    SUBCASE("the disk has not moved it just before")
    {
        rig.refuseToWriteInto("Bass");
        REQUIRE(rig.move({"Kick", "Drums"}, "Bass"));
        save("Bass");
        folder = "Drums";
    }
    rig.settle();
    CHECK(end == SavedOver::End::refused);
    CHECK(rig.shownFolders() == "Custom 1, Bass, " + folder);
    CHECK(rig.numberOf({"Kick", folder.toStdString()}) == kick);
    CHECK(valueOf(std::ranges::find(rig.own->all(), kick, &OwnPreset::number)->sound) == valueOf(soundCalled("", 0.2)));
    CHECK(rig.file(folder + "/Kick").loadFileAsString() == "Somebody else's work");
}

TEST_CASE("a folder gets another name with everything in it")
{
    MovingRig rig;
    REQUIRE(rig.folderOnDisk("Drums").getChildFile("Notes.txt").replaceWithText("Mine"));
    const auto number = rig.numberOf({"Kick", "Drums"});
    juce::String name = "Beats";
    SUBCASE("another one") {}
    SUBCASE("the same with other capitals") { name = "DRUMS"; }
    REQUIRE(rig.own->renameFolder("Drums", name.toStdString()));
    CHECK(rig.shownFolders() == "Custom 1, Bass, " + name);
    CHECK(rig.numberOf({"Kick", name.toStdString()}) == number);
    REQUIRE(rig.own->save({soundCalled("Hat", 0.5), name.toStdString()})); // Before the disk is ready.
    rig.settle();
    CHECK(rig.folderOnDisk("Bass").getParentDirectory().findChildFiles(juce::File::findDirectories, false).size() == 2);
    CHECK(rig.file(name + "/Kick").existsAsFile());
    CHECK(rig.folderOnDisk(name.toRawUTF8()).getChildFile("Notes.txt").loadFileAsString() == "Mine");
    CHECK(rig.moved.size() == 2);

    REQUIRE(rig.replace({soundCalled("Kick", 0.8), name.toStdString()})); // In its file, wherever that is now.
    rig.settle(); // Or else nobody hears that it was not saved.
    rig.startAgain();
    const auto kick = rig.numberOf({"Kick", name.toStdString()});
    const auto saved = std::ranges::find(rig.own->all(), kick, &OwnPreset::number);
    CHECK(valueOf(saved->sound) == valueOf(soundCalled("", 0.8)));
    CHECK(rig.shownFolders() == "Custom 1, Bass, " + name);
    CHECK(rig.files().size() == 4);
    CHECK(rig.asked.empty());
}

TEST_CASE("a folder does not get the name of another one")
{
    MovingRig rig;
    CHECK_FALSE(rig.own->renameFolder("Drums", "bass"));
    CHECK_FALSE(rig.own->renameFolder("Nobody", "Beats"));
    SUBCASE("or of something that only the disk knows")
    {
        REQUIRE(rig.folders.sounds.getChildFile("Beats").replaceWithText("Not a folder"));
        REQUIRE(rig.own->renameFolder("Drums", "Beats"));
        rig.settle();
        CHECK(rig.folders.sounds.getChildFile("Beats").loadFileAsString() == "Not a folder");
        REQUIRE(rig.asked.size() == 1);
        CHECK(rig.asked.front().first.title.contains("Drums"));
        CHECK(rig.moved.isEmpty());
    }
    CHECK(rig.shownFolders() == "Custom 1, Bass, Drums");
    CHECK(rig.shownSounds() == "Custom 1/Air, Drums/Kick, Drums/Snare");
}

TEST_CASE("after a new name that the disk refuses, the list shows the folders that are on the disk")
{
    MovingRig rig;
    rig.theDisk.beforeRename = [](const auto&, const auto&) { return std::optional{DiskResult::notAllowed}; };
    REQUIRE(rig.folders.sounds.getChildFile("Loose").replaceWithText("Not a folder"));
    const juce::String folders = "Custom 1, Bass, Drums";
    juce::String sounds = "Custom 1/Air, Drums/Kick, Drums/Snare";
    SUBCASE("another one") { REQUIRE(rig.own->renameFolder("Drums", "Beats")); }
    SUBCASE("the same with other capitals") { REQUIRE(rig.own->renameFolder("Drums", "DRUMS")); }
    SUBCASE("one for Custom 1") { REQUIRE(rig.own->renameFolder("", "Loose")); }
    SUBCASE("one for Custom 1 without sounds")
    {
        REQUIRE(rig.own->remove({"Air"}));
        sounds = "Drums/Kick, Drums/Snare";
        REQUIRE(rig.own->renameFolder("", "Loose"));
    }
    SUBCASE("one for a new folder, with a sound that is on its way into it")
    {
        REQUIRE(rig.own->makeFolder("Loose"));
        REQUIRE(rig.move({"Air"}, "Loose"));
    }
    rig.settle();
    CHECK(rig.shownFolders() == folders);
    CHECK(rig.shownSounds() == sounds);
    CHECK_FALSE(rig.asked.empty());
    rig.startAgain();
    CHECK(rig.shownFolders() == folders);
    CHECK(rig.shownSounds() == sounds);
}

TEST_CASE("a folder that lies in two places gets its new name in both")
{
    MovingRig rig;
    rig.folders.homeInDocuments = rig.disk.folder.getChildFile("Documents/App");
    rig.folders.homeTakesFiles = false;
    const auto inDocuments = rig.folders.homeInDocuments.getChildFile(rig.folders.sounds.getFileName());
    rig.putSoundInto(inDocuments.getChildFile("drums"), "Tom", 0.9);
    rig.startAgain();
    REQUIRE(rig.shownSounds() == "Custom 1/Air, Drums/Kick, Drums/Snare, Drums/Tom");
    SUBCASE("in one go")
    {
        REQUIRE(rig.own->renameFolder("Drums", "Beats"));
        rig.settle();
        CHECK(rig.shownSounds() == "Beats/Kick, Beats/Snare, Beats/Tom, Custom 1/Air");
        CHECK_FALSE(inDocuments.getChildFile("drums").exists());
        CHECK(rig.asked.empty());
    }
    SUBCASE("or the list shows both names when one place refuses")
    {
        rig.theDisk.beforeRename = [&](const auto& from, const auto&) -> std::optional<DiskResult> {
            return fileOf(from).getFileName() == "drums" ? std::optional{DiskResult::inUse} : std::nullopt;
        };
        REQUIRE(rig.own->renameFolder("Drums", "Beats"));
        rig.settle();
        CHECK(rig.shownSounds() == "Beats/Kick, Beats/Snare, Custom 1/Air, Drums/Tom");
        CHECK(rig.asked.size() == 1);
    }
    const auto shown = rig.shownSounds();
    rig.startAgain();
    CHECK(rig.shownSounds().equalsIgnoreCase(shown));
}

TEST_CASE("a deleted folder goes with its sounds, and stays when something else is in it")
{
    MovingRig rig;
    SUBCASE("only sounds and what Finder leaves")
    {
        REQUIRE(rig.folderOnDisk("Drums").getChildFile(".DS_Store").replaceWithText("x"));
        REQUIRE(rig.own->removeFolder("Drums"));
        CHECK(rig.shownFolders() == "Custom 1, Bass");
        rig.settle();
        CHECK_FALSE(rig.folderOnDisk("Drums").exists());
        CHECK(rig.asked.empty());
    }
    SUBCASE("a file that is no sound")
    {
        const auto notes = rig.folderOnDisk("Drums").getChildFile("Notes.txt");
        REQUIRE(notes.replaceWithText("Mine"));
        REQUIRE(rig.own->removeFolder("Drums"));
        rig.settle();
        CHECK(notes.loadFileAsString() == "Mine");
        CHECK(rig.shownFolders() == "Custom 1, Bass, Drums");
        REQUIRE(rig.asked.size() == 1);
        CHECK(rig.asked.front().first.title.contains("Drums"));
    }
    CHECK(rig.shownSounds() == "Custom 1/Air");
    CHECK(rig.files().size() == 1);
    const auto folders = rig.shownFolders();
    rig.startAgain();
    CHECK(rig.shownFolders() == folders);
}

#if !JUCE_WINDOWS // Only an administrator can make links there.
TEST_CASE("a folder that is a link to another place stays, with every sound in that place")
{
    MovingRig rig;
    const auto elsewhere = rig.disk.folder.getChildFile("Elsewhere");
    const auto horn = rig.putSoundInto(elsewhere, "Horn", 0.6);
    const auto flute = rig.putSoundInto(elsewhere, "Flute", 0.7);
    REQUIRE(elsewhere.createSymbolicLink(rig.folderOnDisk("Band"), false));
    rig.startAgain();
    REQUIRE(rig.shownSounds() == "Band/Flute, Band/Horn, Custom 1/Air, Drums/Kick, Drums/Snare");
    REQUIRE(rig.own->removeFolder("Band"));
    rig.settle();
    CHECK(horn.existsAsFile());
    CHECK(flute.existsAsFile());
    CHECK(rig.folderOnDisk("Band").isSymbolicLink());
    CHECK(rig.shownSounds() == "Band/Flute, Band/Horn, Custom 1/Air, Drums/Kick, Drums/Snare");
    REQUIRE(rig.asked.size() == 1);
    CHECK(rig.asked.front().first.lines == juce::StringArray{"Flute", "Horn"});
    CHECK(rig.asked.front().first.text.contains("a link to another place"));
}
#endif

TEST_CASE("the person hears once about all sounds that stay in a folder")
{
    MovingRig rig;
    REQUIRE(rig.own->save({soundCalled("Hat", 0.4), "Drums"}));
    rig.settle();
    rig.theDisk.beforeRemoveOurs = [](const auto& file) -> std::optional<DiskResult> {
        return fileOf(file).getFileName().startsWith("Hat") ? std::nullopt : std::optional{DiskResult::notAllowed};
    };
    REQUIRE(rig.own->removeFolder("Drums"));
    rig.settle();
    CHECK(rig.shownSounds() == "Custom 1/Air, Drums/Kick, Drums/Snare");
    REQUIRE(rig.asked.size() == 1);
    CHECK(rig.asked.front().first.lines == juce::StringArray{"Kick", "Snare"});
}

TEST_CASE("Custom 1 with another name is a new folder, and comes back with a sound in it")
{
    MovingRig rig;
    REQUIRE(rig.own->save({soundCalled("Wind", 0.4)}));
    REQUIRE(rig.own->renameFolder("", "Effects"));
    CHECK(rig.shownFolders() == "Bass, Drums, Effects");
    rig.settle();
    CHECK(rig.file("Effects/Air").existsAsFile());
    CHECK(rig.moved.size() == 2);
    rig.startAgain();
    CHECK(rig.shownFolders() == "Bass, Drums, Effects");
    CHECK(rig.shownSounds() == "Drums/Kick, Drums/Snare, Effects/Air, Effects/Wind");

    rig.putSoundInto(rig.folders.sounds, "Loose", 0.5);
    SUBCASE("before a start") { rig.startAgain(); }
    SUBCASE("while the app runs")
    {
        rig.own->lookForNew();
        rig.settle();
    }
    CHECK(rig.shownFolders() == "Custom 1, Bass, Drums, Effects");
    REQUIRE(rig.own->remove({"Loose"}));
    rig.startAgain();
    CHECK(rig.shownFolders() == "Custom 1, Bass, Drums, Effects"); // Empty now, but nobody has deleted it again.
    CHECK(rig.asked.empty());
}

TEST_CASE("a deleted Custom 1 leaves the list, and the folders beside its sounds stay")
{
    MovingRig rig;
    REQUIRE(rig.own->removeFolder(""));
    rig.startAgain();
    CHECK(rig.shownFolders() == "Bass, Drums");
    CHECK(rig.shownSounds() == "Drums/Kick, Drums/Snare");
    REQUIRE(rig.own->makeFolder("custom 1")); // By its name it is this one again.
    rig.startAgain();
    CHECK(rig.shownFolders() == "Custom 1, Bass, Drums");
    CHECK_FALSE(rig.folderOnDisk("custom 1").exists());
    CHECK(rig.asked.empty());
}

TEST_CASE("there is always a folder for sounds")
{
    MovingRig rig;
    REQUIRE(rig.own->save(asOwnWave(tent)));
    REQUIRE(rig.own->removeFolder(""));
    REQUIRE(rig.own->removeFolder("Bass"));
    CHECK(rig.shownFolders() == "Drums, Waves");
    REQUIRE(rig.own->removeFolder("Drums"));
    CHECK(rig.shownFolders() == "Custom 1, Waves");
    rig.startAgain();
    CHECK(rig.shownFolders() == "Custom 1, Waves");
    REQUIRE(rig.own->makeFolder("Bass"));
    rig.startAgain();
    CHECK(rig.shownFolders() == "Custom 1, Bass, Waves"); // It does not go away again by itself.
    CHECK(rig.asked.empty());
}

TEST_CASE("the waves stay when somebody renames or deletes the folder that shows a sound beside them")
{
    MovingRig rig;
    REQUIRE(rig.own->save(asOwnWave(tent)));
    REQUIRE(rig.own->save({soundCalled("Sea", 0.4), "Waves"}));
    SUBCASE("another name")
    {
        REQUIRE(rig.own->renameFolder("Waves", "Beach"));
        rig.settle();
        CHECK(rig.file("Beach/Sea").existsAsFile());
    }
    SUBCASE("deleted")
    {
        REQUIRE(rig.own->removeFolder("Waves"));
        rig.settle();
        CHECK(rig.files().size() == 4);
    }
    CHECK(rig.file("Waves/Tent").existsAsFile());
    rig.startAgain();
    const auto waves = PresetList::ofWaves(*rig.own);
    CHECK(waves.allNamed("Tent").size() == 1);
    CHECK(rig.asked.empty());
}
