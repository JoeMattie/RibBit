#include "RealRig.h"
#include "songfile/format/SongText.h"
#include "songfile/format/SoundText.h"
#include "synth/OpenInstrument.h"

using namespace iconsequence;
using test::RealRig;

// The file of a song says which kept sound each instrument belongs to. With the real keeper and real files.

namespace {
// The app, and what the Synth panel knows about the sounds.
struct SoundsApp {
    explicit SoundsApp(const AppFolders& folders) : rig(folders) {}

    // One of the person's own. A built-in sound can have the same name, and it is there before the own ones are read.
    void waitForOwnSound(const std::string& name)
    {
        REQUIRE(rig.waitUntil([&] { return presets.ownNumber({name}) != 0; }));
        instrument.followSong(); // As the page does when it hears of it.
    }
    void saveSong(const juce::File& file)
    {
        REQUIRE(rig.waitUntil([&] { return rig.desk.canChangeSongs() && !rig.desk.isSaving(); }));
        rig.edit(rig.tempo().value() + 1);
        rig.desk.save();
        REQUIRE(rig.waitUntil([&] { return rig.desk.file() == file && !rig.desk.hasUnsavedChanges(); }));
    }
    void show(WhichSong song)
    {
        REQUIRE(rig.waitUntil([&] { return rig.desk.canChangeSongs(); }));
        rig.desk.show(song);
        REQUIRE(rig.desk.songInView() == song);
    }

    RealRig rig;
    PresetList presets{builtInPresets(), rig.app.ownPresets, rig.app};
    OpenInstrument instrument{rig.app, controlTable(), presets};
};

// Song Bus, whose first instrument belongs to the own sound Snare.
struct SongWithSnare {
    SongWithSnare()
    {
        SoundsApp app{folders};
        // The app takes no new ones before it has read those that are there. Once it is saved, the name is taken.
        bool isSaved = false;
        REQUIRE(app.rig.waitUntil([&] {
            isSaved = isSaved || app.instrument.saveAs("Snare", {SoundFolder::Kind::own}).ok();
            return isSaved;
        }));
        REQUIRE(app.rig.waitUntil([&] { return soundFileOf("Snare").existsAsFile(); }));
        app.rig.saveIn(bus);
    }

    juce::File soundFileOf(const juce::String& name) const
    {
        return folders.sounds.getChildFile(name + toText(soundFile.ending));
    }
    // Such as "own Snare".
    std::string soundInFile() const
    {
        const auto read = songFromText(bus.loadFileAsString().toStdString(), soundRulesOf(controlTable()));
        REQUIRE(read.ok());
        const auto& song = read.value().song;
        const auto origin = song.originOf(song.instruments.front());
        return (origin.place == SoundOrigin::Place::own ? "own " : "not own ") + origin.name;
    }

    test::TemporaryFolder disk;
    AppFolders folders = disk.appFolders();
    juce::File bus = folders.songs.getChildFile("Bus.rib");
};
} // namespace

TEST_CASE("after the app starts again, Save asks before replacing the named own sound and remembers Replace")
{
    const SongWithSnare song;
    REQUIRE(song.soundInFile() == "own Snare");
    SoundsApp app{song.folders};
    app.rig.open(song.bus);
    app.waitForOwnSound("Snare");
    const auto snare = song.soundFileOf("Snare");
    const auto before = snare.loadFileAsString();
    app.instrument.set(controlInfo(Control::tune), 7);
    std::optional<OpenInstrument::SaveAnswer> answer;
    app.instrument.save([&](const auto& given) { answer = given; });
    REQUIRE(app.rig.waitUntil([&] { return answer.has_value(); }));
    REQUIRE(answer->onlyWhenAsked);
    CHECK(answer->onlyWhenAsked->name == "Snare");
    const SoundFolder folder{SoundFolder::Kind::own};
    CHECK(answer->onlyWhenAsked->folder == folder);
    CHECK(answer->whereItIs.isEmpty());
    CHECK(snare.loadFileAsString() == before);
    CHECK(app.instrument.value(controlInfo(Control::tune)) == 7);

    REQUIRE(app.instrument.saveAs("Snare", folder, app.presets.soundNamed("Snare", folder)).ok());
    juce::String saved;
    app.instrument.whenSaved([&](const auto& where) { saved = where; });
    REQUIRE(app.rig.waitUntil([&] { return saved.isNotEmpty(); }));
    const auto checkTune = [&](double tune) {
        const auto read = soundFromText(snare.loadFileAsString().toStdString(), soundRulesOf(controlTable()));
        REQUIRE(read.ok());
        CHECK(read.value().sound.controls.at("tune") == ControlValue{tune});
    };
    checkTune(7);

    app.instrument.set(controlInfo(Control::tune), 8);
    answer.reset();
    app.instrument.save([&](const auto& given) { answer = given; });
    REQUIRE(app.rig.waitUntil([&] { return answer.has_value(); }));
    CHECK_FALSE(answer->onlyWhenAsked);
    CHECK(answer->whereItIs.isNotEmpty());
    checkTune(8);
    CHECK(app.rig.app.editor.song().savedSounds.empty());
}

TEST_CASE("a sound that gets another name while its song is not in view has that name in the next file of the song")
{
    const SongWithSnare song;
    SoundsApp app{song.folders};
    app.waitForOwnSound("Snare");
    app.rig.open(song.bus);
    app.show(WhichSong::b);
    REQUIRE(app.rig.app.ownPresets.makeFolder("Drums").ok());
    REQUIRE(app.instrument.movePreset(app.presets.ownNumber({"Snare"}), {"Crack", "Drums"}).ok());
    app.show(WhichSong::a);
    app.saveSong(song.bus);
    CHECK(song.soundInFile() == "own Crack");
}
