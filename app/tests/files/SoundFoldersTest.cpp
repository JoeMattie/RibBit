#include "FoldersRig.h"
#include "PageRig.h"
#include "core/edit/SavedSoundCommands.h"
#include "shell/Picture.h"
#include "synth/SynthPage.h"

using namespace iconsequence;
using test::FoldersRig;
using test::soundCalled;
using test::valueOf;

TEST_CASE("the list waits for the first read before offering Custom 1 as an empty folder")
{
    test::SoundsRig rig;
    REQUIRE_FALSE(rig.own->save({soundCalled("Air")}).ok());
    CHECK(rig.own->folders().empty());
    rig.settle();
    CHECK(rig.own->folders() == std::vector<std::string>{""});
}

TEST_CASE("a new folder is in the list at once, and still there after a restart when it is empty")
{
    FoldersRig rig;
    CHECK(rig.shownFolders() == "Custom 1");
    REQUIRE(rig.own->makeFolder("Drums"));
    REQUIRE(rig.own->makeFolder("Bass"));
    CHECK(rig.shownFolders() == "Custom 1, Bass, Drums");
    CHECK_FALSE(rig.own->areFinished()); // Closing waits for them.
    rig.settle();
    CHECK(rig.own->areFinished());
    CHECK(rig.folderOnDisk("Drums").isDirectory());

    rig.restart();
    CHECK(rig.shownFolders() == "Custom 1, Bass, Drums");
    CHECK(rig.asked.empty());
}

TEST_CASE("a sound can go into a new folder before the disk has made it, and the folder stays without it")
{
    FoldersRig rig;
    REQUIRE(rig.own->makeFolder("Drums"));
    REQUIRE(rig.own->save({soundCalled("Kick"), "Drums"}));
    rig.settle();
    CHECK(rig.folderOnDisk("Drums").getChildFile("Kick" + toText(soundFile.ending)).existsAsFile());
    rig.restart();
    CHECK(rig.shownSounds() == "Drums/Kick");

    REQUIRE(rig.own->remove({"Kick", "Drums"}));
    CHECK(rig.shownFolders() == "Custom 1, Drums");
    rig.settle();
    rig.restart();
    CHECK(rig.shownFolders() == "Custom 1, Drums");
}

TEST_CASE("a folder that cannot be made leaves the list, and the person hears why")
{
    FoldersRig rig;
    REQUIRE(rig.folders.sounds.createDirectory().wasOk());
    REQUIRE(rig.folderOnDisk("Drums").replaceWithText("Not a folder"));
    REQUIRE(rig.own->makeFolder("Drums"));
    rig.settle();
    CHECK(rig.shownFolders() == "Custom 1");
    REQUIRE(rig.asked.size() == 1);
    CHECK(rig.asked.front().first.title.contains("Drums"));
    CHECK(rig.folderOnDisk("Drums").loadFileAsString() == "Not a folder");
}

TEST_CASE("a folder called Custom 1 on the disk is part of Custom 1, and none of its files changes")
{
    FoldersRig rig;
    const auto loose = rig.putSoundInto(rig.folders.sounds, "Air", 0.1);
    const auto inFolder = rig.putSoundInto(rig.folderOnDisk("custom 1"), "Air", 0.9);
    const auto looseBefore = loose.loadFileAsString();
    const auto inFolderBefore = inFolder.loadFileAsString();
    rig.restart();
    CHECK(rig.shownFolders() == "Custom 1");
    CHECK(rig.shownSounds() == "Custom 1/Air, Custom 1/Air 2");
    CHECK(loose.loadFileAsString() == looseBefore);
    CHECK(inFolder.loadFileAsString() == inFolderBefore);

    REQUIRE(rig.replace({soundCalled("Air 2", 0.5)}));
    rig.settle();
    CHECK(loose.loadFileAsString() == looseBefore);
    CHECK(inFolder.loadFileAsString() != inFolderBefore); // Its own file, where it was.
    CHECK(rig.files().size() == 2);
    CHECK(rig.asked.empty());
}

TEST_CASE("renaming a sound in a handmade Custom 1 folder keeps it in that folder")
{
    FoldersRig rig;
    const auto folder = rig.folderOnDisk("Custom 1");
    rig.putSoundInto(folder, "Air", 0.5);
    rig.restart();
    REQUIRE(rig.own->rename({"Air"}, "Wind"));
    rig.settle();
    REQUIRE(rig.files().size() == 1);
    CHECK(rig.files()[0].getParentDirectory() == folder);
    rig.restart();
    CHECK(rig.shownSounds() == "Custom 1/Wind");
}

TEST_CASE("folders with one name in two places are one in the list, and new things go into the last place")
{
    FoldersRig rig;
    rig.folders.homeInDocuments = rig.disk.folder.getChildFile("Documents/App");
    rig.folders.homeTakesFiles = false;
    const auto inDocuments = rig.folders.homeInDocuments.getChildFile(rig.folders.sounds.getFileName());
    rig.putSoundInto(rig.folderOnDisk("Drums"), "Kick", 0.1);
    rig.putSoundInto(inDocuments.getChildFile("DRUMS"), "Kick", 0.9);
    rig.restart();
    CHECK(rig.shownFolders() == "Custom 1, Drums");
    CHECK(rig.shownSounds() == "Drums/Kick, Drums/Kick 2");

    REQUIRE(rig.own->makeFolder("Bass"));
    rig.settle();
    CHECK(inDocuments.getChildFile("Bass").isDirectory());
    CHECK_FALSE(rig.folderOnDisk("Bass").exists());
    CHECK(rig.asked.empty());
}

TEST_CASE("New folder shows the sounds already in a folder made outside the app")
{
    FoldersRig rig;
    rig.putSoundInto(rig.folderOnDisk("Drums"), "Kick", 0.5);
    REQUIRE(rig.own->makeFolder("Drums"));
    rig.settle();
    CHECK(rig.shownSounds() == "Drums/Kick");
    CHECK(rig.asked.empty());
}

TEST_CASE("folders that somebody makes outside the app come into the list, except hidden ones")
{
    FoldersRig rig;
    REQUIRE(rig.folderOnDisk("Empty").createDirectory().wasOk());
    REQUIRE(rig.folderOnDisk(".hidden").createDirectory().wasOk());
    rig.putSoundInto(rig.folderOnDisk("Drums"), "Kick", 0.1);
    SUBCASE("while it runs")
    {
        rig.own->lookForNew();
        rig.settle();
    }
    SUBCASE("before it starts")
    {
        rig.restart();
    }
    CHECK(rig.shownFolders() == "Custom 1, Drums, Empty");
    CHECK(rig.shownSounds() == "Drums/Kick");
}

TEST_CASE("a sound and a wave that have one name at the start both stay, each in its own file")
{
    FoldersRig rig;
    const DrawnWave tent{"Tent", {-10'000, 10'000, -10'000}};
    REQUIRE(rig.own->save(asOwnWave(tent)));
    rig.settle();
    const auto waveFile = rig.files().getFirst();
    const auto wave = waveFile.loadFileAsString();
    // The name is in the file too, so somebody who gives a file another name makes two with one name.
    juce::String fileName;
    SUBCASE("the wave is read first") { fileName = "Zelt"; }
    SUBCASE("the sound is read first") { fileName = "A tent"; }
    const auto soundFileThere = waveFile.getSiblingFile(fileName + waveFile.getFileExtension());
    REQUIRE(rig.putSoundInto(rig.disk.folder.getChildFile("Elsewhere"), "Tent", 0.8).moveFileTo(soundFileThere));
    rig.restart();

    test::Rig app;
    const auto inWaves = [](const PresetList& list) {
        const auto found = list.soundsIn({SoundFolder::Kind::own, "Waves"});
        REQUIRE(found.size() == 1);
        return found.front();
    };
    const auto sound = [&] { return inWaves(PresetList{builtInPresets(), *rig.own, app.app}); };
    const auto drawn = [&] { return inWaves(PresetList::ofWaves(*rig.own)); };
    CHECK_FALSE(isSamePreset(sound().ownId(), drawn().ownId()));
    CHECK(drawnWaveIn(drawn().sound->controls)->points == tent.points);

    auto changed = *sound().sound;
    changed.controls = soundCalled("", 0.3).controls;
    REQUIRE(rig.replace({changed, "Waves"}));
    rig.restart();
    CHECK(waveFile.loadFileAsString() == wave);
    CHECK(valueOf(*sound().sound) == valueOf(changed));
    CHECK(rig.files().size() == 2);
    CHECK(rig.asked.empty());
}

TEST_CASE("200 sounds in five folders are where they were after a restart")
{
    FoldersRig rig;
    const std::vector<std::string> folders{"", "Bass", "Drums", "Keys", "Leads"};
    for (int index = 0; index < 200; ++index) {
        const auto name = "Sound " + std::to_string(index / 5 + 1); // Each name is in every folder.
        // Without the last choice, because that needs a drawn wave.
        const auto sound = soundCalled(name.c_str(), index / 250.0);
        REQUIRE(rig.own->save({sound, folders[static_cast<size_t>(index) % folders.size()]}));
    }
    const auto before = rig.own->all();
    rig.restart();
    CHECK(rig.shownFolders() == "Custom 1, Bass, Drums, Keys, Leads");
    REQUIRE(rig.own->all().size() == 200);
    for (const auto& preset : before) {
        const auto same =
            std::ranges::find_if(rig.own->all(), [&](const auto& one) { return isSamePreset(one.id(), preset.id()); });
        REQUIRE(same != rig.own->all().end());
        CHECK(valueOf(same->sound) == valueOf(preset.sound));
    }
    CHECK(rig.asked.empty());
}

TEST_CASE("Rename says which sound gets another name, also while another folder is open")
{
    test::TemporaryFolder disk;
    test::PageRig rig{disk.appFolders()};
    rig.press(rig.window, "Edit");
    auto& page = *test::partOf<SynthPage>(rig.window);
    page.show(SynthPage::Shows::sounds);
    for (const auto* folder : {"Soft", "Hard"})
        REQUIRE(rig.app.ownPresets.save({soundCalled("Bass"), folder}));
    rig.app.ownPresets.changes.sendChangeMessage();
    rig.settle();
    rig.press(page, "Hard");
    rig.press(page, "Bass");
    rig.press(page, "Defaults");
    rig.press(page, "Rename");
    auto& line = *test::find<juce::TextEditor>(page.titleRow(), "Name of the sound").getParentComponent();
    CHECK(test::find<juce::Label>(line, "").getText() == juce::String::fromUTF8("Renames “Bass” in Hard."));
}

// Draws the page with the list of sounds when this names a folder:
//   ICONSEQUENCE_PICTURES=/tmp/pictures app_files_tests -tc="pictures of sounds in folders"
TEST_CASE("pictures of sounds in folders")
{
    const auto pictures = juce::SystemStats::getEnvironmentVariable("ICONSEQUENCE_PICTURES", {});
    if (pictures.isEmpty())
        return;
    look::AppLookAndFeel style;
    juce::LookAndFeel::setDefaultLookAndFeel(&style);
    const juce::ScopeGuard usualStyle{[] { juce::LookAndFeel::setDefaultLookAndFeel(nullptr); }};

    test::TemporaryFolder disk;
    test::PageRig rig{disk.appFolders()};
    rig.press(rig.window, "Edit");
    auto& page = *test::partOf<SynthPage>(rig.window);
    page.show(SynthPage::Shows::sounds);
    const auto save = [&](const juce::String& what) {
        for (const auto size : {juce::Point{960, 600}, juce::Point{1280, 800}}) {
            rig.page().setSize(size.x, size.y);
            rig.settle();
            const auto name = "sounds-" + what + "-" + juce::String(size.x) + ".png";
            CHECK(savePicture(rig.page(), juce::File{pictures}.getChildFile(name)).wasOk());
        }
    };
    const auto type = [&](const char* field, const char* text) {
        test::find<juce::TextEditor>(page.titleRow(), field).setText(text);
        rig.settle();
    };
    save("1-at-first");
    for (const auto* name : {"Leads", "Pads", "Bass"}) {
        rig.press(page, "New folder");
        type("Name of the folder", name);
        rig.press(page.titleRow(), "Create");
    }
    rig.press(page, "New folder");
    type("Name of the folder", "Drums");
    save("2-new-folder");
    rig.press(page.titleRow(), "Create");
    save("3-empty-folder");

    const std::vector<std::string> kinds{"Kick", "Snare", "Hat", "Clap", "Cymbal", "Tom", "Rim", "Shaker"};
    for (int index = 0; index < 40; ++index) {
        const auto name = kinds[static_cast<size_t>(index) % kinds.size()] + " " + std::to_string(index / 8 + 1);
        REQUIRE(rig.app.ownPresets.save({soundCalled(name.c_str()), "Drums"}));
    }
    rig.app.ownPresets.changes.sendChangeMessage();
    rig.settle();
    save("4-forty-sounds");
    rig.press(page, "Defaults");
    rig.press(page, "Kick");
    save("5-defaults");
    rig.press(page.titleRow(), "Save as");
    save("6-save-as");
    rig.press(page.titleRow(), "Save");
    page.show(SynthPage::Shows::sounds);
    save("10-this-song");
    for (int number = 2; number <= 9; ++number) {
        const auto& sound = builtInPresets().at(static_cast<size_t>(2 * number)).sound;
        REQUIRE(rig.app.workspace.change(addInstrument(sound)));
        if (number % 2 == 0)
            REQUIRE(rig.app.workspace.change(
                saveSound(InstrumentNumber{number}, sound.name + " " + std::to_string(number))));
    }
    rig.settle();
    save("11-this-song-in-use");
    rig.press(page.titleRow(), "Save as");
    rig.press(page, "Bass");
    const auto taken = test::find<juce::TextEditor>(page.titleRow(), "Name of the sound").getText();
    rig.press(page.titleRow(), "Save");
    page.show(SynthPage::Shows::sounds);
    save("7-own-sound");
    rig.press(page, "Delete");
    save("8-really-delete");
    rig.press(page.titleRow(), "Save as");
    rig.press(page, "Bass");
    type("Name of the sound", taken.toRawUTF8());
    save("9-save-as-replaces");
    rig.press(page.titleRow(), "Cancel");
    rig.press(page, "Drums");
    rig.press(page, "Rename folder");
    save("12-rename-folder");
    rig.press(page.titleRow(), "Cancel");
    rig.press(page, "Delete folder");
    save("13-delete-folder");
}
