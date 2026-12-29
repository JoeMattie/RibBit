// New presets for effects go to a folder that somebody has chosen in Settings, with a folder for each kind of effect in
// it. The files are written by the same code as sounds, see ChosenSoundFolderTest.cpp.

#include "ChosenFolderRig.h"
#include "files/OwnPresetsOnDisk.h"
#include "mixer/OwnEffects.h"

using namespace iconsequence;

namespace {
struct PresetFolderRig : test::ChosenFolderRig {
    using ChosenFolderRig::ChosenFolderRig;

    ChosenFolder& presets() { return *desk.chosenFolders()[3]; }
    void choose(const juce::File& chosen) { ChosenFolderRig::choose(presets(), chosen); }
    OwnPresetsOf<NamedEffect>& own(const Effect& kind) { return app.ownEffects.of(kind); }
    void save(const char* name, const Effect& settings, const char* folder = "")
    {
        REQUIRE(own(settings).save({{name, settings}, folder}).ok());
        settle();
    }

    // Such as "Air, Live/Bell".
    juce::String shown(const Effect& kind)
    {
        juce::StringArray names;
        for (const auto& preset : own(kind).all())
            names.add((preset.folder.empty() ? "" : toText(preset.folder) + "/") + toText(preset.sound.name));
        names.sort(false);
        return names.joinIntoString(", ");
    }
};

juce::File presetIn(const juce::File& folder, const juce::String& name)
{
    return folder.getChildFile(name + toText(effectFile.ending));
}
int filesIn(const juce::File& folder)
{
    return folder.getNumberOfChildFiles(juce::File::findFiles, "*" + toText(effectFile.ending));
}
} // namespace

TEST_CASE("chosen folder for presets: each kind has its folder in it, and the lists have those of both places")
{
    PresetFolderRig rig;
    rig.start();
    rig.save("Air", Pumper{});
    const auto band = rig.make("Band");
    rig.choose(band);
    CHECK(rig.asked().isEmpty());
    CHECK(band.getNumberOfChildFiles(juce::File::findFilesAndDirectories) == 0); // Until there is something to keep.

    rig.save("Bell", Pumper{});
    rig.save("Far", Delay{}, "Live");
    CHECK(presetIn(band.getChildFile("Pumper"), "Bell").existsAsFile());
    CHECK(presetIn(band.getChildFile("Delay/Live"), "Far").existsAsFile());
    CHECK(filesIn(band) == 0);
    CHECK(rig.asked().isEmpty());
    CHECK(rig.shown(Pumper{}) == "Air, Bell");

    PresetFolderRig next{rig.app.settings, rig.folders};
    next.start();
    CHECK(next.asked().isEmpty());
    CHECK(next.shown(Pumper{}) == "Air, Bell");
    CHECK(next.shown(Delay{}) == "Live/Far");
    CHECK(next.shown(Reverb{}).isEmpty());
    next.presets().useUsual();
    next.settle();
    next.save("Clap", Pumper{});
    CHECK(filesIn(rig.folders.effects.getChildFile("Pumper")) == 2);
    CHECK(filesIn(band.getChildFile("Pumper")) == 1);
}

TEST_CASE("chosen folder for presets: somebody deletes the folder of a kind in it, and the next preset makes a new one")
{
    PresetFolderRig rig;
    rig.start();
    const auto band = rig.make("Band");
    rig.choose(band);
    rig.save("Air", Pumper{});
    REQUIRE(band.getChildFile("Pumper").deleteRecursively());
    rig.save("Bell", Pumper{});
    CHECK(rig.asked().isEmpty());
    CHECK(presetIn(band.getChildFile("Pumper"), "Bell").existsAsFile());
    CHECK_FALSE(rig.folders.effects.getChildFile("Pumper").exists());
}

TEST_CASE("chosen folder for presets: while it is gone, new ones go to the usual folder, and the app says so once")
{
    PresetFolderRig rig;
    rig.start();
    const auto band = rig.make("Band"), away = rig.disk.folder.getChildFile("Away");
    rig.choose(band);
    rig.save("Air", Pumper{});
    REQUIRE(band.moveFileTo(away));

    rig.save("Bell", Pumper{});
    CHECK(rig.asked() == "The folder for your presets is not there.");
    CHECK(rig.askedText().contains(rig.folders.effects.getFullPathName()));
    rig.answer("OK");
    rig.save("Far", Delay{}); // Another list, and the same folder.
    CHECK(rig.asked().isEmpty());
    CHECK(presetIn(rig.folders.effects.getChildFile("Pumper"), "Bell").existsAsFile());
    CHECK(presetIn(rig.folders.effects.getChildFile("Delay"), "Far").existsAsFile());
    CHECK_FALSE(band.exists());

    REQUIRE(away.moveFileTo(band));
    rig.presets().look();
    rig.settle();
    rig.save("Clap", Pumper{});
    rig.save("Near", Delay{});
    CHECK(presetIn(band.getChildFile("Pumper"), "Clap").existsAsFile());
    CHECK(presetIn(band.getChildFile("Delay"), "Near").existsAsFile());
    CHECK(rig.shown(Pumper{}) == "Air, Bell, Clap");
}

TEST_CASE("chosen folder for presets: while it is gone, nothing happens to a preset that is in it")
{
    PresetFolderRig rig;
    rig.start();
    const auto band = rig.make("Band"), away = rig.disk.folder.getChildFile("Away");
    rig.choose(band);
    rig.save("Air", Pumper{});
    const auto before = presetIn(away.getChildFile("Pumper"), "Air");
    REQUIRE(band.moveFileTo(away));
    const auto text = before.loadFileAsString();
    auto& own = rig.own(Pumper{});
    bool isRefused = false; // Then the page says so, and not the desk.
    SUBCASE("saved over its file")
    {
        own.saveOver(own.all().front().number, {{"Air", Pumper{.depth = PumperDepth{90}}}},
                     [&](const SavedOver& over) { isRefused = over.end == SavedOver::End::refused; });
    }
    SUBCASE("renamed")
    {
        REQUIRE(own.rename({"Air"}, "Wind").ok());
    }
    SUBCASE("deleted")
    {
        REQUIRE(own.remove({"Air"}).ok());
    }
    rig.settle();
    CHECK((isRefused || rig.asked().isNotEmpty()));
    CHECK(rig.shown(Pumper{}) == "Air");
    CHECK_FALSE(band.exists());
    CHECK(filesIn(rig.folders.effects.getChildFile("Pumper")) == 0);
    CHECK(before.loadFileAsString() == text);
}

TEST_CASE("chosen folder for presets: one in the usual folder is refused, and so is one around it")
{
    PresetFolderRig rig;
    rig.start();
    rig.save("Air", Pumper{});
    const auto& usual = rig.folders.effects;
    juce::File chosen;
    juce::String why;
    SUBCASE("the folder of a kind")
    {
        chosen = usual.getChildFile("Pumper");
        why = "It is in the usual folder, which your lists of presets show already.";
    }
    SUBCASE("the folder around the usual one")
    {
        chosen = usual.getParentDirectory();
        why = "It holds the usual folder, so it cannot be used for your presets.";
    }
    rig.choose(chosen);
    CHECK(rig.asked() == "This folder cannot be used.");
    CHECK(rig.askedText().contains(why));
    rig.answer("Cancel");
    CHECK(rig.presets().places().chosen == juce::File{});
}

TEST_CASE("chosen folder for presets: the usual one for sounds is refused, and so is the one for presets for sounds")
{
    PresetFolderRig rig;
    rig.start();
    auto& sounds = *rig.desk.chosenFolders()[2];
    ChosenFolder* wanted = nullptr;
    juce::File chosen;
    juce::String why;
    SUBCASE("the one for sounds, for presets")
    {
        wanted = &rig.presets();
        chosen = rig.folders.sounds;
        why = "It is the usual folder for your sounds, so it cannot be used for your presets.";
    }
    SUBCASE("a folder of the list of sounds, for presets")
    {
        wanted = &rig.presets();
        chosen = rig.folders.sounds.getChildFile("Drums");
        why = "It is in the usual folder for your sounds, so it cannot be used for your presets.";
    }
    SUBCASE("the one for presets, for sounds")
    {
        wanted = &sounds;
        chosen = rig.folders.effects;
        why = "It is the usual folder for your presets, so it cannot be used for your sounds.";
    }
    SUBCASE("the folder of a kind of effect, for sounds")
    {
        wanted = &sounds;
        chosen = rig.folders.effects.getChildFile("Pumper");
        why = "It is in the usual folder for your presets, so it cannot be used for your sounds.";
    }
    REQUIRE(chosen.createDirectory().wasOk());
    rig.ChosenFolderRig::choose(*wanted, chosen);
    CHECK(rig.asked() == "This folder cannot be used.");
    CHECK(rig.askedText().contains(why));
    rig.answer("Cancel");
    CHECK(wanted->places().chosen == juce::File{});
}

TEST_CASE("chosen folder: sounds and presets can share one that is none of the usual ones")
{
    PresetFolderRig rig;
    rig.start();
    const auto band = rig.make("Band");
    rig.ChosenFolderRig::choose(*rig.desk.chosenFolders()[2], band);
    rig.choose(band);
    CHECK(rig.asked().isEmpty());
    CHECK(rig.presets().places().chosen == band);
    rig.save("Air", Pumper{});
    CHECK(presetIn(band.getChildFile("Pumper"), "Air").existsAsFile());
}
