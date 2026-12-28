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

TEST_CASE("an arp note keeps its speed in the file, in a recovery copy, with Undo and in a copy of its instrument")
{
    const auto rules = soundRulesOf(controlTable());
    auto ofTest54 = rules;
    auto& speedOfNew = *std::ranges::find(ofTest54.settings, std::string{"arpeggio_speed"}, &SettingRule::id);
    speedOfNew.startingValue = speedOfNew.whenMissing;
    const auto speedOf = [](const Song& song, size_t instrument = 0) {
        return song.instruments.at(instrument).controls.at("arpeggio_speed");
    };
    auto song = songWith({.name = "Untouched", .controls = {{"waveform", "saw"}}});
    ArpPitches chord;
    chord.set(1, 4);
    chord.set(2, 7);
    song.patterns[0].at({0, 2}) = Note{.arp = chord};
    const auto withSpeed = [&](const char* speed) {
        auto other = song;
        other.instruments[0].controls["arpeggio_speed"] = speed;
        return other;
    };
    REQUIRE(soundOf(withSpeed("1_per_step")) != soundOf(withSpeed("4_per_step")));

    for (const bool isOld : {true, false}) {
        CAPTURE(isOld);
        const auto* speed = isOld ? "4_per_step" : "1_per_step";
        const auto text = songToText(song, isOld ? ofTest54 : rules);
        REQUIRE(text.ok());
        CHECK(toText(text.value()).contains("arpeggio_speed") == !isOld);
        const test::TemporaryFolder disk;
        const auto folders = disk.appFolders();
        const auto file = folders.songs.getChildFile("Arp.rib");
        REQUIRE(file.create());
        REQUIRE(file.replaceWithText(toText(text.value())));
        const auto hasCopy = [&](const char* ending) {
            return !folders.recovery.findChildFiles(juce::File::findFiles, true, ending).isEmpty();
        };
        {
            RealRig rig{folders};
            rig.open(file);
            CHECK(soundOf(rig.app.editor.song()) == soundOf(withSpeed(speed)));
            CHECK_FALSE(rig.desk.hasUnsavedChanges());
            REQUIRE(rig.app.workspace.change(
                setInstrumentControl(InstrumentNumber{1}, "arpeggio_speed", "8_per_step")));
            rig.app.workspace.undo();
            CHECK(speedOf(rig.app.editor.song()) == ControlValue{speed});
            REQUIRE(rig.app.workspace.change(addInstrument(rig.app.editor.song().instruments[0])));
            REQUIRE(rig.waitUntil([&] { return hasCopy("copy-*.song") && hasCopy("copy-*.json"); }));
        } // Without closing, as in a crash.
        RealRig rig{folders};
        rig.answer("Recover");
        REQUIRE(rig.waitUntil([&] { return rig.app.editor.song().instruments.size() == 2; }));
        CHECK(speedOf(rig.app.editor.song(), 0) == ControlValue{speed});
        CHECK(speedOf(rig.app.editor.song(), 1) == ControlValue{speed});
        CHECK(soundOf(rig.app.editor.song()) == soundOf(withSpeed(speed)));
    }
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

TEST_CASE("a song whose arpeggiator began with another pitch than the note itself names those sounds until it is saved")
{
    const auto rules = soundRulesOf(controlTable());
    auto arpeggiated = pad;
    for (const auto& [setting, value] : ControlValues{{"chord", "off"}, {"arpeggio", "on"}, {"arpeggio_2", 4.0}})
        arpeggiated.controls[setting] = value;
    auto old = songWith(arpeggiated);
    old.instruments.push_back(arpeggiated);
    old.instruments.back().sound = Identity{};
    old.patterns[0].at({0, 2}) = Note{.arp = ArpPitches{}};
    const auto expected = finishedSong(old, rules);

    old.instruments[0].controls["arpeggio_1"] = -5.0;
    old.savedSounds = {old.instruments[0]};
    SUBCASE("in a sound") {}
    SUBCASE("in an arp note")
    {
        old.instruments[0] = arpeggiated;
        std::get<Note>(old.patterns[0].at({0, 2})).arp->set(0, std::nullopt);
        std::get<Note>(old.patterns[0].at({0, 2})).arp->set(4, 12);
    }
    const auto text = songToText(old, oldRules());
    REQUIRE(text.ok());
    const auto opened = songFromText(text.value(), rules);
    REQUIRE(opened.ok());
    const auto& song = opened.value().song;
    CHECK(opened.value().report.differentSounds.kept() ==
          std::vector<std::string>{"Instrument 1: Old pad", "Saved sound \"Old pad\""});
    CHECK(opened.value().report.keepOriginalSong());
    CHECK(song.instruments == expected.instruments);
    CHECK(std::get<Note>(song.patterns[0].at({0, 2})).arp->at(0) == 0);

    const auto saved = songToText(song, rules);
    REQUIRE(saved.ok());
    const auto again = songFromText(saved.value(), rules);
    REQUIRE(again.ok());
    CHECK(again.value().song == song);
    CHECK(again.value().report.differentSounds.empty());
}

TEST_CASE("with Track Lock, an arp note that began with another pitch names the sounds of all rows with its pattern")
{
    const auto rules = soundRulesOf(controlTable());
    auto old = makeNewSong();
    while (old.instruments.size() < static_cast<size_t>(trackCount))
        old.instruments.push_back({.name = "Sound " + std::to_string(old.instruments.size() + 1), .controls = {}});
    old.instruments[0].name = "Sound 1";
    auto& pattern = old.patterns[0];
    old.order[0].patterns = {pattern.id, std::nullopt, pattern.id, std::nullopt};
    pattern.at({1, 2}) = Note{.instrument = InstrumentNumber{2}, .arp = ArpPitches{}};
    std::get<Note>(pattern.at({1, 2})).arp->set(0, 12);
    std::vector<std::string> named{"Instrument 2: Sound 2"};
    SUBCASE("without it, only the sound that the note names") {}
    SUBCASE("with it")
    {
        old.trackLock = true;
        named.push_back("Instrument 10: Sound 10");
    }
    const auto text = songToText(old, oldRules());
    REQUIRE(text.ok());
    const auto opened = songFromText(text.value(), rules);
    REQUIRE(opened.ok());
    CHECK(opened.value().song.trackLock == old.trackLock);
    CHECK(opened.value().report.differentSounds.kept() == named);
    CHECK(std::get<Note>(opened.value().song.patterns[0].at({1, 2})).arp->at(0) == 0);

    const auto saved = songToText(opened.value().song, rules);
    REQUIRE(saved.ok());
    CHECK(songFromText(saved.value(), rules).value().report.differentSounds.empty());
}

TEST_CASE("an automation note that changed only the first pitch stays in its place, empty, also once it is saved")
{
    const auto rules = soundRulesOf(controlTable());
    auto old = songWith(pad);
    old.patterns[0].automation[{0, 8}].changes = {{"instrument.1.arpeggio_1", 5.0}};
    old.patterns[0].automation[{1, 4}].changes = {{"instrument.1.arpeggio_1", 5.0}, {"instrument.1.arpeggio_2", 7.0}};
    auto text = songToText(old, oldRules());
    for (int opening = 0; opening < 2; ++opening) {
        CAPTURE(opening);
        REQUIRE(text.ok());
        const auto opened = songFromText(text.value(), rules);
        REQUIRE(opened.ok());
        CHECK(opened.value().report.repairs.empty());
        const auto& automation = opened.value().song.patterns[0].automation;
        REQUIRE(automation.size() == 2);
        CHECK(automation.at({0, 8}).changes.empty());
        CHECK(automation.at({1, 4}).changes == ControlChanges{{"instrument.1.arpeggio_2", 7.0}});
        text = songToText(opened.value().song, rules);
    }
}

TEST_CASE("Save asks for a new name when an old song sounds a little different, also after a crash, and its file stays")
{
    const auto text = songToText(
        songWith({.name = "Octave first", .controls = {{"arpeggio", "on"}, {"arpeggio_1", 12.0}}}), oldRules());
    REQUIRE(text.ok());
    for (const bool isRecovered : {false, true}) {
        CAPTURE(isRecovered);
        const test::TemporaryFolder disk;
        const auto folders = disk.appFolders();
        const auto file = folders.songs.getChildFile("Arp.rib");
        REQUIRE(file.create());
        REQUIRE(file.replaceWithText(toText(text.value())));
        const auto bytes = file.loadFileAsString();
        const auto hasCopy = [&](const char* ending) {
            return !folders.recovery.findChildFiles(juce::File::findFiles, true, ending).isEmpty();
        };
        auto rig = std::make_unique<RealRig>(folders);
        rig->open(file);
        rig->answer("OK");
        rig->edit(133);
        if (isRecovered) {
            REQUIRE(rig->waitUntil([&] { return hasCopy("copy-*.song") && hasCopy("copy-*.json"); }));
            rig.reset(); // Without closing, as in a crash.
            rig = std::make_unique<RealRig>(folders);
            rig->answer("Recover");
            REQUIRE(rig->waitUntil([&] { return rig->tempo() == Tempo{133} && !rig->desk.isLookingAtDisk(); }));
        }

        rig->desk.save();
        REQUIRE(rig->waitUntil([&] { return rig->windows->isOpen(); }));
        CHECK(file.loadFileAsString() == bytes);
        const auto chosen = rig->windows->startedAt;
        CHECK(chosen != file);
        rig->windows->choose(chosen);
        REQUIRE(rig->waitUntil([&] { return rig->desk.file() == chosen && !rig->desk.hasUnsavedChanges(); }));
        rig->edit(140);
        rig->desk.save(); // It has a file of its own now.
        REQUIRE(rig->waitUntil([&] { return !rig->desk.hasUnsavedChanges(); }));
        CHECK_FALSE(rig->windows->isOpen());
        CHECK(file.loadFileAsString() == bytes);
        const auto again = songFromText(chosen.loadFileAsString().toStdString(), soundRulesOf(controlTable()));
        REQUIRE(again.ok());
        CHECK_FALSE(again.value().report.keepOriginalSong());
    }
}
