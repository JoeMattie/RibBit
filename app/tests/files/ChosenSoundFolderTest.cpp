// New sounds go to a folder that somebody has chosen in Settings, and the list has the sounds of both folders.

#include "ChosenFolderRig.h"
#include "SoundsRig.h"
#include "songfile/format/SoundText.h"

#include <filesystem>

using namespace iconsequence;
using test::soundCalled;

namespace {
juce::File soundIn(const juce::File& folder, const juce::String& name)
{
    return folder.getChildFile(name + toText(soundFile.ending));
}

using SoundValue = decltype(test::valueOf(soundCalled("")));

std::optional<SoundValue> soundValueIn(const juce::File& folder, const juce::String& name)
{
    auto read = readOwnSounds(realDisk(), pathTo(folder), soundRulesOf(controlTable()));
    if (!read)
        return std::nullopt;
    const auto found = std::ranges::find_if(read.value().sounds, [&](const OwnSound& sound) {
        return sound.sound.name == name.toStdString();
    });
    if (found == read.value().sounds.end())
        return std::nullopt;
    return test::valueOf(found->sound);
}

// As somebody does it with the mouse, outside the app.
void putSoundInto(const juce::File& folder, const char* name)
{
    const auto text = soundToText(soundCalled(name), soundRulesOf(controlTable()));
    REQUIRE(text);
    REQUIRE(folder.createDirectory().wasOk());
    REQUIRE(soundIn(folder, name).replaceWithText(toText(text.value()), false, false, nullptr));
}

struct SoundFolderRig : test::ChosenFolderRig {
    using ChosenFolderRig::ChosenFolderRig;

    ChosenFolder& sounds() { return *desk.chosenFolders()[2]; }
    void choose(const juce::File& chosen) { ChosenFolderRig::choose(sounds(), chosen); }
    void save(const char* name, const char* folder = "")
    {
        REQUIRE(own.save({.sound = soundCalled(name), .folder = folder}).ok());
        settle();
    }
    void rename(const char* name, const char* newName)
    {
        REQUIRE(own.rename({name}, newName).ok());
        settle();
    }
    // Waits for the files of the sounds only, not for a look that a slow drive holds.
    void settleOwn()
    {
        auto* onDisk = dynamic_cast<OwnPresetsOnDisk*>(&own);
        REQUIRE(onDisk != nullptr);
        const auto start = juce::Time::getMillisecondCounter();
        do {
            test::deliverMessages();
            if (!onDisk->isWorking())
                break;
            juce::Thread::sleep(1);
            REQUIRE(juce::Time::getMillisecondCounter() - start < 4000);
        } while (true);
        test::deliverMessages();
    }

    // Such as "Custom 1/Air, Drums/Kick".
    juce::String shownSounds() const
    {
        juce::StringArray names;
        for (const auto& preset : own.all())
            names.add(shownFolderName(preset.folder) + "/" + toText(preset.sound.name));
        names.sort(false);
        return names.joinIntoString(", ");
    }
    juce::String shownFolders() const
    {
        juce::StringArray names;
        for (const auto& name : own.folders())
            names.add(shownFolderName(name));
        return names.joinIntoString(", ");
    }

    OwnPresets& own = app.ownPresets;
};
} // namespace

TEST_CASE("chosen folder for sounds: new ones go there at once and after a restart, and the list has those of both")
{
    SoundFolderRig rig;
    rig.start();
    rig.save("Air");
    const auto band = rig.make("Band");
    putSoundInto(band, "Bell");
    rig.choose(band);
    CHECK(rig.shownSounds() == "Custom 1/Air, Custom 1/Bell");

    rig.save("Clap");
    rig.save("Kick", "Drums");
    REQUIRE(rig.own.makeFolder("Pads").ok());
    rig.settle();
    CHECK(soundIn(band, "Clap").existsAsFile());
    CHECK(soundIn(band.getChildFile("Drums"), "Kick").existsAsFile());
    CHECK(band.getChildFile("Pads").isDirectory());
    CHECK(rig.folders.sounds.getNumberOfChildFiles(juce::File::findFilesAndDirectories) == 1);
    CHECK(rig.asked().isEmpty());

    SoundFolderRig next{rig.app.settings, rig.folders};
    next.start();
    CHECK(next.asked().isEmpty());
    CHECK(next.shownSounds() == "Custom 1/Air, Custom 1/Bell, Custom 1/Clap, Drums/Kick");
    CHECK(next.shownFolders() == "Custom 1, Drums, Pads");
    next.save("Drone");
    CHECK(soundIn(band, "Drone").existsAsFile());
    next.sounds().useUsual();
    next.settle();
    next.save("Echo");
    CHECK(soundIn(rig.folders.sounds, "Echo").existsAsFile());
}

TEST_CASE("chosen folder for sounds: a sound stays in its folder when it is saved again or gets another name")
{
    SoundFolderRig rig;
    rig.start();
    rig.save("Air");
    const auto band = rig.make("Band");
    rig.choose(band);
    rig.save("Bell");
    rig.save("Kick", "Drums");
    const auto drums = band.getChildFile("Drums");
    SUBCASE("while its folder is chosen") {}
    SUBCASE("after another choice")
    {
        rig.sounds().useUsual();
        rig.settle();
    }
    rig.rename("Air", "Wind");
    rig.rename("Bell", "Gong");
    REQUIRE(rig.own.rename({"Kick", "Drums"}, "Thud").ok());
    rig.settle();
    for (const auto& [folder, before, now] : {std::tuple{rig.folders.sounds, "Air", "Wind"},
                                              std::tuple{band, "Bell", "Gong"}, std::tuple{drums, "Kick", "Thud"}}) {
        CAPTURE(now);
        CHECK(soundIn(folder, now).existsAsFile());
        CHECK_FALSE(soundIn(folder, before).exists());
    }
    const auto gong = soundIn(band, "Gong").loadFileAsString();
    REQUIRE(test::replaceOwn(rig.own, {.sound = soundCalled("Gong", 0.75)}).ok());
    rig.settle();
    CHECK(soundIn(band, "Gong").loadFileAsString() != gong);
    CHECK(rig.folders.sounds.getNumberOfChildFiles(juce::File::findFilesAndDirectories) == 1);
    CHECK(rig.asked().isEmpty());
    CHECK(rig.shownSounds() == "Custom 1/Gong, Custom 1/Wind, Drums/Thud");
}

TEST_CASE("chosen folder for sounds: a sound that goes into another folder of the list stays in the chosen one")
{
    SoundFolderRig rig;
    rig.start();
    rig.save("Air");
    REQUIRE(rig.own.makeFolder("Drums").ok()); // Only in the usual folder.
    rig.settle();
    const auto band = rig.make("Band");
    rig.choose(band);
    rig.save("Bell");
    juce::String name = "Bell";
    SUBCASE("with its name") {}
    SUBCASE("with another name")
    {
        name = "Gong";
    }
    for (const auto& [before, now] :
         {std::pair{juce::String{"Bell"}, name}, std::pair{juce::String{"Air"}, juce::String{"Air"}}}) {
        const auto all = rig.own.all();
        const auto sound = std::ranges::find(all, before.toStdString(), [](const auto& one) { return one.sound.name; });
        REQUIRE(sound != all.end());
        REQUIRE(rig.own.move(sound->number, {now.toStdString(), "Drums"}).ok());
        rig.settle();
    }
    CHECK(soundIn(band.getChildFile("Drums"), name).existsAsFile());
    CHECK_FALSE(soundIn(band, "Bell").exists());
    CHECK(soundIn(rig.folders.sounds.getChildFile("Drums"), "Air").existsAsFile());
    CHECK(rig.asked().isEmpty());
}

TEST_CASE("chosen folder for sounds: a folder of the list gets another name and goes there too, and no other folder")
{
    SoundFolderRig rig;
    rig.start();
    rig.save("Air", "Drums");
    const auto music = rig.make("Music");
    const auto letter = music.getChildFile("Pictures/Letter.txt");
    REQUIRE(letter.create().wasOk());
    rig.choose(music);
    rig.save("Kick", "Drums");
    rig.save("Bell", "Pads");
    SUBCASE("another name")
    {
        REQUIRE(rig.own.renameFolder("Drums", "Beats").ok());
        rig.settle();
        CHECK(rig.shownSounds() == "Beats/Air, Beats/Kick, Pads/Bell");
        CHECK(soundIn(music.getChildFile("Beats"), "Kick").existsAsFile());
        CHECK(soundIn(rig.folders.sounds.getChildFile("Beats"), "Air").existsAsFile());
    }
    SUBCASE("deleted")
    {
        REQUIRE(rig.own.removeFolder("Drums").ok());
        rig.settle();
        CHECK(rig.shownSounds() == "Pads/Bell");
        CHECK(soundIn(music.getChildFile("Pads"), "Bell").existsAsFile());
    }
    CHECK_FALSE(music.getChildFile("Drums").exists());
    CHECK_FALSE(rig.folders.sounds.getChildFile("Drums").exists());

    REQUIRE(rig.own.makeFolder("Pictures").ok()); // The list did not have that one, because no sound is in it.
    rig.settle();
    REQUIRE(rig.own.renameFolder("Pictures", "Photos").ok());
    rig.settle();
    REQUIRE(rig.own.removeFolder("Photos").ok());
    rig.settle();
    CHECK(letter.existsAsFile());
    CHECK(rig.asked().isEmpty());
}

TEST_CASE(
    "chosen folder for sounds: when it goes while the app runs, new sounds go to the usual one and the app says so")
{
    SoundFolderRig rig;
    rig.start();
    const auto band = rig.make("Band"), away = rig.disk.folder.getChildFile("Away");
    rig.choose(band);
    rig.save("Air");
    REQUIRE(band.moveFileTo(away));

    rig.save("Bell");
    CHECK(rig.asked() == "The folder for your sounds is not there.");
    CHECK(rig.askedText().contains(rig.folders.sounds.getFullPathName()));
    rig.answer("OK");
    CHECK(soundIn(rig.folders.sounds, "Bell").existsAsFile());
    rig.save("Clap");
    CHECK(rig.asked().isEmpty()); // Once is enough.
    CHECK(soundIn(rig.folders.sounds, "Clap").existsAsFile());
    CHECK_FALSE(band.exists());

    REQUIRE(away.moveFileTo(band));
    rig.sounds().look();
    rig.settle();
    rig.save("Drone");
    CHECK(soundIn(band, "Drone").existsAsFile());
    CHECK(rig.shownSounds() == "Custom 1/Air, Custom 1/Bell, Custom 1/Clap, Custom 1/Drone");
}

TEST_CASE("chosen folder for sounds: while it is gone, nothing happens to a sound that is in it")
{
    SoundFolderRig rig;
    rig.start();
    const auto band = rig.make("Band"), away = rig.disk.folder.getChildFile("Away");
    rig.choose(band);
    rig.save("Air");
    const auto before = soundIn(band, "Air").loadFileAsString();
    REQUIRE(band.moveFileTo(away));
    SUBCASE("saved again")
    {
        REQUIRE(test::replaceOwn(rig.own, {.sound = soundCalled("Air", 0.75)}).ok());
    }
    bool isRefused = false; // Then the page says so, and not the desk.
    SUBCASE("saved over its file")
    {
        rig.own.saveOver(rig.own.all().front().number, {.sound = soundCalled("Air", 0.75)},
                         [&](const SavedOver& over) { isRefused = over.end == SavedOver::End::refused; });
    }
    SUBCASE("renamed")
    {
        REQUIRE(rig.own.rename({"Air"}, "Wind").ok());
    }
    SUBCASE("deleted")
    {
        REQUIRE(rig.own.remove({"Air"}).ok());
    }
    rig.settle();
    CHECK((isRefused || rig.asked().isNotEmpty()));
    CHECK(rig.shownSounds() == "Custom 1/Air");
    CHECK_FALSE(band.exists());
    CHECK(rig.folders.sounds.getNumberOfChildFiles(juce::File::findFilesAndDirectories) == 0);
    CHECK(soundIn(away, "Air").loadFileAsString() == before);
}

TEST_CASE("chosen folder for sounds: one that is gone at the start gets no new sounds until it is back")
{
    const test::TemporaryFolder stick;
    const auto band = stick.folder.getChildFile("Band");
    juce::PropertySet settings;
    settings.setValue("files.chosenSoundFolder", band.getFullPathName());
    SoundFolderRig rig{settings};
    rig.start();
    CHECK(rig.asked() == "The folder for your sounds is not there.");
    rig.save("Air");
    CHECK(soundIn(rig.folders.sounds, "Air").existsAsFile());
    CHECK_FALSE(band.exists());

    putSoundInto(band, "Bell");
    rig.answer("Try again");
    CHECK(rig.asked().isEmpty());
    CHECK(rig.shownSounds() == "Custom 1/Air, Custom 1/Bell");
    rig.save("Clap");
    CHECK(soundIn(band, "Clap").existsAsFile());
}

TEST_CASE("chosen folder for sounds: a slow one holds up neither the list nor a new sound")
{
    auto& disk = test::newDisk();
    const test::TemporaryFolder stick;
    const auto band = stick.folder.getChildFile("Band");
    putSoundInto(band, "Bell");
    test::SlowFolder slow{disk, band};
    juce::PropertySet settings;
    settings.setValue("files.chosenSoundFolder", band.getFullPathName());
    SoundFolderRig rig{settings, std::nullopt, disk};
    putSoundInto(rig.folders.sounds, "Air");
    slow.stop();
    rig.desk.start();
    rig.waitInVain();
    CHECK(rig.asked() == "The folder for your sounds is not there.");
    rig.answer("OK");
    rig.save("Clap");
    CHECK(soundIn(rig.folders.sounds, "Clap").existsAsFile());

    slow.answer();
    rig.waitFor([&] { return !rig.sounds().places().isGone; });
    rig.settle();
    CHECK(rig.shownSounds().contains("Custom 1/Bell"));
    rig.save("Drone");
    CHECK(soundIn(band, "Drone").existsAsFile());
}

TEST_CASE("chosen folder for sounds: of the folders in it, the list has those with sounds and the empty ones")
{
    SoundFolderRig rig;
    rig.start();
    const auto music = rig.make("Music");
    putSoundInto(music.getChildFile("Pads"), "Air");
    REQUIRE(music.getChildFile("Letters/2026").createDirectory().wasOk());
    REQUIRE(music.getChildFile("Pictures/Cover.png").create().wasOk());
    REQUIRE(music.getChildFile("Drums").createDirectory().wasOk());
    rig.choose(music);
    CHECK(rig.shownFolders() == "Custom 1, Drums, Pads");
    CHECK(rig.shownSounds() == "Pads/Air");
}

TEST_CASE("chosen folder for sounds: one inside the usual folder is refused, because the list has it already")
{
    SoundFolderRig rig;
    rig.start();
    rig.save("Kick", "Drums");
    rig.choose(rig.folders.sounds.getChildFile("Drums"));
    CHECK(rig.asked() == "This folder cannot be used.");
    CHECK(rig.askedText().contains("it is a folder of your list of sounds already"));
    rig.answer("Cancel");
    CHECK(rig.sounds().places().chosen == juce::File{});
}

TEST_CASE("chosen folder for sounds: the app says once which sound in it cannot be opened")
{
    SoundFolderRig rig;
    rig.start();
    const auto band = rig.make("Band");
    const auto broken = soundIn(band, "Broken");
    REQUIRE(broken.replaceWithText("not a sound"));
    rig.choose(band);
    CHECK(rig.desk.question() != nullptr);
    CHECK(rig.desk.question()->lines.joinIntoString("\n").contains(broken.getFullPathName()));
    rig.answer("OK");

    SoundFolderRig next{rig.app.settings, rig.folders};
    next.start();
    CHECK(next.asked().isEmpty());
}


TEST_CASE("chosen folder for sounds: one that holds the usual folder is refused, also deeper, by a link and in another case")
{
    const test::TemporaryFolder disk;
    auto folders = disk.appFolders();
    folders.sounds = disk.folder.getChildFile("Band/App/Sounds");
    SoundFolderRig rig{{}, folders};
    rig.start();
    REQUIRE(folders.sounds.createDirectory().wasOk());
    const auto before = disk.folder.getChildFile("Before");
    REQUIRE(before.createDirectory().wasOk());
    rig.choose(before);
    REQUIRE(rig.sounds().places().chosen == before);

    const auto isRefused = [&] {
        CHECK(rig.asked() == "This folder cannot be used.");
        CHECK(rig.askedText().contains("usual folder"));
        rig.answer("Cancel");
        CHECK(rig.sounds().places().chosen == before);
        CHECK(folders.sounds.isDirectory());
    };
    SUBCASE("the folder above it, with more folders in between") { rig.choose(disk.folder); isRefused(); }
    SUBCASE("a link to that folder")
    {
        const auto link = disk.folder.getChildFile("Link");
        std::error_code error;
        std::filesystem::create_directory_symlink(pathTo(disk.folder), pathTo(link), error);
        if (error) // Windows needs a right for this.
            return;
        rig.choose(link);
        isRefused();
    }
    SUBCASE("the same path in another case")
    {
        const auto upper = juce::File{disk.folder.getFullPathName().toUpperCase()};
        if (!upper.isDirectory())
            return;
        rig.choose(upper);
        isRefused();
    }
}

TEST_CASE("chosen folder for sounds: after it is back, the next new sound goes there without a look by itself")
{
    SoundFolderRig rig;
    rig.start();
    const auto band = rig.make("Band");
    const auto away = rig.disk.folder.getChildFile("Away");
    rig.choose(band);
    rig.save("Air");
    REQUIRE(band.moveFileTo(away));

    rig.save("Bell");
    CHECK(rig.asked() == "The folder for your sounds is not there.");
    rig.answer("OK");
    CHECK(soundIn(rig.folders.sounds, "Bell").existsAsFile());
    REQUIRE(away.moveFileTo(band));

    rig.save("Clap");
    CHECK(soundIn(band, "Clap").existsAsFile());
    CHECK_FALSE(soundIn(rig.folders.sounds, "Clap").exists());
    CHECK(rig.asked().isEmpty());
}

TEST_CASE("chosen folder for sounds: a list folder with other files keeps its name, and the app says why")
{
    SoundFolderRig rig;
    rig.start();
    const auto music = rig.make("Music");
    const auto pictures = music.getChildFile("Pictures");
    REQUIRE(pictures.createDirectory().wasOk());
    rig.choose(music);
    rig.save("Kick", "Pictures");
    CHECK(rig.shownSounds() == "Pictures/Kick");

    SUBCASE("a file from another program")
    {
        const auto letter = pictures.getChildFile("Letter.txt");
        REQUIRE(letter.replaceWithText("Mine"));
        REQUIRE(rig.own.renameFolder("Pictures", "Photos").ok());
        rig.settle();
        CHECK(rig.asked().contains("Pictures"));
        CHECK(rig.asked().contains("was not renamed"));
        CHECK(rig.askedText().contains("Something else is in this folder"));
        CHECK(pictures.isDirectory());
        CHECK_FALSE(music.getChildFile("Photos").exists());
        CHECK(letter.loadFileAsString() == "Mine");
        CHECK(soundIn(pictures, "Kick").existsAsFile());
        CHECK(rig.shownSounds() == "Pictures/Kick");
        CHECK(rig.shownFolders() == "Custom 1, Pictures");
        rig.answer("OK");
    }
    SUBCASE("only files that the system leaves")
    {
        for (const auto* name : {".DS_Store", "desktop.ini", "Thumbs.db"})
            REQUIRE(pictures.getChildFile(name).replaceWithText("system"));
        REQUIRE(rig.own.renameFolder("Pictures", "Photos").ok());
        rig.settle();
        CHECK(rig.asked().isEmpty());
        CHECK_FALSE(pictures.exists());
        CHECK(soundIn(music.getChildFile("Photos"), "Kick").existsAsFile());
        CHECK(rig.shownSounds() == "Photos/Kick");
    }
}

TEST_CASE("chosen folder for sounds: one that cannot be listed counts as gone, and new sounds go to the usual folder")
{
    auto& disk = test::newDisk();
    SUBCASE("at the start")
    {
        const test::TemporaryFolder stick;
        const auto band = stick.folder.getChildFile("Band");
        putSoundInto(band, "Bell");
        juce::PropertySet settings;
        settings.setValue("files.chosenSoundFolder", band.getFullPathName());
        int lists = 0;
        disk.insteadOfList = [&](const auto& folder) {
            if (folder != pathTo(band))
                return std::optional<DiskResult>{};
            ++lists;
            return std::optional{DiskResult::notAllowed};
        };
        SoundFolderRig rig{settings, std::nullopt, disk};
        rig.start();
        CHECK(lists == 1); // A look lists a sound folder once.
        CHECK(rig.asked() == "The folder for your sounds is not there.");
        CHECK(rig.askedText().contains(band.getFullPathName()));
        rig.answer("OK");
        rig.save("Air");
        CHECK(soundIn(rig.folders.sounds, "Air").existsAsFile());
        CHECK_FALSE(soundIn(band, "Air").exists());
        CHECK(band.isDirectory());
        CHECK(soundIn(band, "Bell").existsAsFile());
    }
    SUBCASE("while the app runs")
    {
        SoundFolderRig rig{{}, std::nullopt, disk};
        rig.start();
        const auto band = rig.make("Band");
        putSoundInto(band, "Bell");
        rig.choose(band);
        disk.insteadOfList = [&](const auto& folder) {
            return folder == pathTo(band) ? std::optional{DiskResult::notAllowed} : std::nullopt;
        };
        rig.save("Air");
        CHECK(rig.asked() == "The folder for your sounds is not there.");
        rig.answer("OK");
        CHECK(soundIn(rig.folders.sounds, "Air").existsAsFile());
        CHECK_FALSE(soundIn(band, "Air").exists());
        CHECK(soundIn(band, "Bell").existsAsFile());
    }
}


TEST_CASE("chosen folder for sounds: a drive is not inside another one, also with Windows paths")
{
    CHECK_FALSE(isFolderInside(std::filesystem::path{"C:\\Users"}, std::filesystem::path{"E:\\"}));
    CHECK_FALSE(isFolderInside(std::filesystem::path{"E:\\"}, std::filesystem::path{"E:\\"}));
    CHECK(isFolderInside(std::filesystem::path{"E:\\Users\\Kim"}, std::filesystem::path{"E:\\"}));
    CHECK(isFolderInside(std::filesystem::path{"e:\\Users\\Kim"}, std::filesystem::path{"E:\\"}));
    CHECK_FALSE(isFolderInside(std::filesystem::path{"C:\\Users"}, std::filesystem::path{"E:\\Users"}));
}

TEST_CASE("chosen folder for sounds: changes during a slow look follow the new sound and match the list")
{
    auto& disk = test::newDisk();
    SoundFolderRig rig{{}, std::nullopt, disk};
    rig.start();
    const auto band = rig.make("Band");
    rig.choose(band);
    test::SlowFolder slow{disk, band};
    slow.stop();
    REQUIRE(rig.own.save({.sound = soundCalled("Air"), .folder = ""}).ok());
    rig.waitFor([&] { return slow.timesAsked() > 0; });
    const auto number = rig.own.all().front().number;

    SUBCASE("saving over it")
    {
        bool isSaved = false;
        rig.own.saveOver(number, {.sound = soundCalled("Air", 0.75), .folder = ""},
                         [&](const SavedOver& over) { isSaved = over.end == SavedOver::End::saved; });
        rig.settleOwn();
        slow.answer();
        rig.settle();
        CHECK(isSaved);
        CHECK(test::valueOf(rig.own.all().front().sound) == test::valueOf(soundCalled("", 0.75)));
        CHECK(soundValueIn(band, "Air") == test::valueOf(soundCalled("", 0.75)));
    }
    SUBCASE("renaming it")
    {
        REQUIRE(rig.own.rename({"Air"}, "Wind").ok());
        rig.settleOwn();
        slow.answer();
        rig.settle();
        CHECK(rig.own.all().size() == 1);
        CHECK(rig.own.all().front().sound.name == "Wind");
        CHECK_FALSE(soundIn(band, "Air").exists());
        CHECK(soundIn(band, "Wind").existsAsFile());
        CHECK(soundValueIn(band, "Wind") == test::valueOf(soundCalled("", 0.25)));
    }
    SUBCASE("deleting it")
    {
        REQUIRE(rig.own.remove({"Air"}).ok());
        rig.settleOwn();
        slow.answer();
        rig.settle();
        CHECK(rig.own.all().empty());
        CHECK_FALSE(soundIn(band, "Air").exists());
    }
    SUBCASE("closing")
    {
        rig.own.saveOver(number, {.sound = soundCalled("Air", 0.75), .folder = ""}, [](const SavedOver&) {});
        rig.settleOwn();
        bool hasClosed = false;
        rig.desk.close([&] { hasClosed = true; });
        test::deliverMessages();
        CHECK_FALSE(hasClosed);
        slow.answer();
        rig.waitFor([&] { return hasClosed; });
        rig.settle();
        CHECK(hasClosed);
        CHECK(soundIn(band, "Air").existsAsFile());
        CHECK(soundValueIn(band, "Air") == test::valueOf(soundCalled("", 0.75)));
    }
}
