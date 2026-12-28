#include "RealRig.h"
#include "SoundsRig.h"
#include "songfile/format/SongText.h"
#include "songfile/format/SoundText.h"
#include "synth/engine/SongPlayer.h"

using namespace iconsequence;
using test::RealRig;
using test::SoundsRig;

// Files with a chord from before there were oscillators, on a real disk.

namespace {
const Instrument pad{.name = "Old pad",
                     .controls = {{"chord", "minor"}, {"waveform", "saw"}, {"cutoff", 2500.0}, {"sub_level", 30.0},
                                  {"release", 300.0}, {"tune", -3.0}, {"volume", 0.8}}};

// What the app wrote then. It knew no oscillators, so it left the chord as it was.
SoundRules oldRules()
{
    auto rules = soundRulesOf(controlTable());
    rules.bringSoundUpToDate = {};
    rules.bringSongUpToDate = {};
    return rules;
}

Song oldSong()
{
    auto song = makeNewSong();
    song.name = "Old song";
    song.instruments[0] = pad;
    auto& pattern = song.patterns[0];
    for (const int step : {0, 6, 12, 20})
        pattern.at({0, step}) = Note{.pitch = Pitch{48 + step / 2}, .glide = step == 6};
    pattern.automation[{0, 8}].changes = {{"instrument.1.cutoff", 900.0}, {"instrument.1.volume", 0.4}};
    return song;
}

juce::String oldText()
{
    const auto text = songToText(oldSong(), oldRules());
    REQUIRE(text.ok());
    const auto written = toText(text.value());
    CHECK(written.contains("\"minor\""));
    CHECK_FALSE(written.contains("oscillator"));
    return written;
}

std::vector<float> soundOf(const Song& song)
{
    constexpr double sampleRate = 48000;
    constexpr size_t frames = 4 * 48000;
    const PlayableSong playable{std::make_shared<const Song>(song)};
    SongPlayer player{sampleRate, {}};
    player.play({0, 0});
    std::vector<float> left(frames), right(frames);
    player.render(playable, {left, right});
    left.insert(left.end(), right.begin(), right.end());
    return left;
}

void checkSameSound(const Song& song, const Song& before)
{
    const auto now = soundOf(song), then = soundOf(before);
    float largest = 0, loudest = 0;
    for (size_t index = 0; index < now.size(); ++index) {
        largest = std::max(largest, std::abs(now[index] - then[index]));
        loudest = std::max(loudest, std::abs(then[index]));
    }
    CHECK(loudest > 0.05f);
    CHECK(largest < 0.0005f);
}

void checkHasOscillators(const Instrument& sound)
{
    CHECK(isOn(settingsOf(sound, 1)));
    CHECK(isOn(settingsOf(sound, 2)));
    CHECK(settingsOf(sound, 3).empty());
    CHECK(sound.controls.at("chord") == ControlValue{"off"});
}

// Files have names of their own for the usual widths of a pulse.
std::vector<std::pair<std::string, double>> allWaves()
{
    std::vector<std::pair<std::string, double>> waves;
    for (const auto& wave : controlInfo(Control::waveform).choices)
        waves.emplace_back(wave.id, 50);
    for (const double width : {40.0, 25.0, 12.5, 6.25, 3.0})
        waves.emplace_back("pulse", width);
    return waves;
}

void checkHasArpeggiator(const Instrument& sound, const std::vector<ControlValue>& pitches, const char* speed)
{
    CHECK(sound.controls.at("arpeggio") == ControlValue{"on"});
    CHECK(sound.controls.at("arpeggio_speed") == ControlValue{speed});
    for (size_t index = 0; index < pitches.size(); ++index)
        CHECK(sound.controls.at("arpeggio_" + std::to_string(index + 1)) == pitches[index]);
    CHECK(sound.controls.at("chord") == ControlValue{"off"});
    CHECK(sound.controls.at("roll") == ControlValue{"off"});
}

Song songWith(const Instrument& sound)
{
    auto song = oldSong();
    song.patterns[0].automation.clear();
    song.instruments[0] = sound;
    return song;
}
} // namespace

TEST_CASE("an old song with a chord sounds as before, has no unsaved changes, and stays the same once it is saved")
{
    const test::TemporaryFolder disk;
    const auto folders = disk.appFolders();
    const auto file = folders.songs.getChildFile("Old song.rib");
    REQUIRE(file.create());
    REQUIRE(file.replaceWithText(oldText()));
    const auto bytes = file.loadFileAsString();
    auto saved = makeNewSong();
    {
        RealRig rig{folders};
        rig.open(file);
        CHECK(rig.desk.question() == nullptr);
        CHECK_FALSE(rig.desk.hasUnsavedChanges());
        CHECK_FALSE(rig.app.editor.canUndo());
        CHECK(file.loadFileAsString() == bytes);
        checkHasOscillators(rig.app.editor.song().instruments[0]);
        checkSameSound(rig.app.editor.song(), oldSong());

        REQUIRE(rig.app.workspace.change(renameInstrument(InstrumentNumber{1}, "New name")));
        rig.desk.save();
        REQUIRE(rig.waitUntil([&] { return !rig.desk.hasUnsavedChanges() || rig.desk.question() != nullptr; }));
        CHECK(rig.desk.question() == nullptr);
        saved = rig.app.editor.song();
    }
    CHECK(file.loadFileAsString() != bytes);
    RealRig next{folders};
    next.open(file);
    CHECK(next.app.editor.song() == saved);
    CHECK_FALSE(next.desk.hasUnsavedChanges());
    checkSameSound(next.app.editor.song(), oldSong());
}

TEST_CASE("a recovery copy with a chord comes back with the same sound")
{
    const test::TemporaryFolder disk;
    const auto folders = disk.appFolders();
    const auto copies = [&](const char* name) {
        return folders.recovery.findChildFiles(juce::File::findFiles, true, name);
    };
    {
        RealRig rig{folders};
        rig.edit(133);
        REQUIRE(rig.waitUntil([&] { return !copies("copy-*.song").isEmpty() && !copies("copy-*.json").isEmpty(); }));
    } // Without closing, as in a crash.
    for (const auto& facts : copies("copy-*.json"))
        REQUIRE(facts.deleteFile()); // They belong to the song that was in the copy.
    REQUIRE(copies("copy-*.song").size() == 1);
    REQUIRE(copies("copy-*.song").getFirst().replaceWithText(oldText()));

    RealRig rig{folders};
    rig.answer("Recover");
    REQUIRE(rig.waitUntil([&] { return rig.app.editor.song().name == "Old song"; }));
    CHECK(rig.desk.hasUnsavedChanges()); // As with every song that is recovered.
    checkHasOscillators(rig.app.editor.song().instruments[0]);
    checkSameSound(rig.app.editor.song(), oldSong());
}

TEST_CASE("an own sound with a chord sounds as before, and its file stays as it is until somebody saves it")
{
    SoundsRig rig;
    rig.settle();
    const auto text = soundToText(pad, oldRules());
    REQUIRE(text.ok());
    const auto file = rig.fileCalled("Old pad");
    REQUIRE(file.create());
    REQUIRE(file.replaceWithText(toText(text.value())));
    const auto bytes = file.loadFileAsString();

    rig.restart();
    REQUIRE(rig.names() == "Old pad");
    CHECK(rig.asked.empty());
    CHECK(file.loadFileAsString() == bytes);
    const auto opened = rig.own->all().front();
    checkHasOscillators(opened.sound);
    checkSameSound(songWith(opened.sound), songWith(pad));

    REQUIRE(rig.replace(opened));
    rig.settle();
    CHECK(file.loadFileAsString() != bytes);
    rig.restart();
    REQUIRE(rig.names() == "Old pad");
    CHECK(rig.own->all().front().sound == opened.sound);
    checkSameSound(songWith(rig.own->all().front().sound), songWith(pad));
}

TEST_CASE("a chord of any wave becomes oscillators, also of a pulse, for which files have other names")
{
    const auto rules = soundRulesOf(controlTable());
    const auto waves = allWaves();
    int converted = 0;
    for (const auto& [wave, width] : waves) {
        CAPTURE(wave);
        CAPTURE(width);
        auto before = pad;
        before.controls["waveform"] = wave;
        before.controls["width"] = width;
        const auto soundText = soundToText(before, oldRules());
        const auto songText = songToText(songWith(before), oldRules());
        REQUIRE(soundText.ok());
        REQUIRE(songText.ok());
        const auto sound = soundFromText(soundText.value(), rules);
        const auto song = songFromText(songText.value(), rules);
        REQUIRE(sound.ok());
        REQUIRE(song.ok());
        CHECK(sound.value().sound.controls == song.value().song.instruments[0].controls);
        CHECK(sound.value().sound.otherOscillators == song.value().song.instruments[0].otherOscillators);
        CHECK(sound.value().sound.controls.at("chord") == ControlValue{"off"});
        checkSameSound(song.value().song, songWith(before));
        converted += hasOtherOscillators(sound.value().sound) ? 1 : 0;
    }
    CHECK(converted == static_cast<int>(waves.size()) - 3); // Crunch, Hiss and Clap never played a chord.
}

TEST_CASE("a Roll becomes the arpeggiator with every wave, in a song, a saved sound and an own sound alike")
{
    const auto rules = soundRulesOf(controlTable());
    for (const auto& [wave, width] : allWaves()) {
        CAPTURE(wave);
        CAPTURE(width);
        auto before = pad;
        before.controls["waveform"] = wave;
        before.controls["width"] = width;
        before.controls["roll"] = "6_per_step";
        auto old = songWith(before);
        old.savedSounds = {before};
        const auto soundText = soundToText(before, oldRules());
        const auto songText = songToText(old, oldRules());
        REQUIRE(soundText.ok());
        REQUIRE(songText.ok());
        const auto sound = soundFromText(soundText.value(), rules);
        const auto song = songFromText(songText.value(), rules);
        REQUIRE(sound.ok());
        REQUIRE(song.ok());
        CHECK(sound.value().sound.controls == song.value().song.instruments[0].controls);
        CHECK(sound.value().sound == song.value().song.savedSounds.at(0));

        auto expected = pad;
        expected.controls["waveform"] = wave;
        expected.controls["width"] = width;
        expected.controls["chord"] = "off";
        const bool isNoise = wave == "crunch" || wave == "hiss" || wave == "clap";
        for (const auto& [setting, value] : ControlValues{{"arpeggio", isNoise ? "off" : "on"}, {"arpeggio_1", 0.0},
                 {"arpeggio_2", 3.0}, {"arpeggio_3", 7.0}, {"arpeggio_speed", "6_per_step"}})
            expected.controls[setting] = value;
        CHECK(soundOf(song.value().song) == soundOf(songWith(expected)));
        CHECK(song.value().report.differentSounds.count() == (isNoise ? 0 : 2)); // They have a Sub.
    }
}

TEST_CASE("the Roll in the examples of every older format becomes the arpeggiator")
{
    const auto rules = soundRulesOf(controlTable());
    const juce::File examples{SONGFILE_FORMAT_TESTS};
    int songs = 0, sounds = 0;
    for (const auto& folder : examples.findChildFiles(juce::File::findDirectories, false, "version*")) {
        CAPTURE(folder.getFileName().toStdString());
        if (const auto file = folder.getChildFile("Sample.rib"); file.exists()) {
            const auto opened = songFromText(file.loadFileAsString().toStdString(), rules);
            REQUIRE(opened.ok());
            checkHasArpeggiator(opened.value().song.instruments[0], {0.0, 3.0, 7.0, 10.0, "off"}, "3_per_step");
            CHECK(opened.value().song.instruments[1].controls.at("arpeggio") == ControlValue{"off"});
            CHECK_FALSE(opened.value().report.keepOriginal());
            ++songs;
        }
        if (const auto file = folder.getChildFile("Sample.bit"); file.exists()) {
            const auto opened = soundFromText(file.loadFileAsString().toStdString(), rules);
            REQUIRE(opened.ok());
            checkHasArpeggiator(opened.value().sound, {0.0, 3.0, 7.0, 10.0, "off"}, "3_per_step");
            ++sounds;
        }
    }
    CHECK(songs >= 7);
    CHECK(sounds >= 4);
}
