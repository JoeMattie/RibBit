// What somebody sets in the mixer has to be in both files, the song and the exported sound.

#include "ExportRig.h"
#include "RealRig.h"
#include "export/render/SongRender.h"
#include "files/SynthRules.h"
#include "mixer/MixerPanel.h"
#include "songfile/format/SongText.h"
#include "songfile/storage/LeftCopies.h"
#include "synth/AutomationText.h"

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

// Four steps of 125 ms. The note is over within the first one.
Song oneShortNote()
{
    auto song = songCalled("Night bus");
    song.instruments.front().controls = {{"attack", 1.0}, {"decay", 50.0}, {"sustain", 0.0}, {"release", 10.0}};
    slotIn(song, 0, {0, 0}) = Note{};
    slotIn(song, 0, {0, 4}) = PatternBreak{};
    return song;
}

// The same, but it takes two seconds to fade out.
Song oneLongNote()
{
    auto song = oneShortNote();
    song.instruments.front().controls = {{"attack", 1.0}, {"decay", 2000.0}, {"sustain", 0.0}, {"release", 2000.0}};
    return song;
}

struct Mixed : Exporting<PageRig> {
    using Exporting::Exporting;

    void set(const juce::String& box, int amount)
    {
        find<mixer::SliderBox>(page(), box).setValue(amount, juce::sendNotificationSync);
        settle();
    }
};

Song savedAndOpened(const Song& song)
{
    const auto rules = soundRulesOf(controlTable());
    const auto file = songToText(song, rules);
    REQUIRE(file.ok());
    auto opened = songFromText(file.value(), rules);
    REQUIRE(opened.ok());
    CHECK_FALSE(opened.value().report.keepOriginal());
    return std::move(opened).value().song;
}

std::vector<float> heard(const Song& song)
{
    std::vector<float> left;
    const auto keep = [&](StereoBlock block) {
        left.insert(left.end(), block.left.begin(), block.left.end());
        return Status{Done{}};
    };
    REQUIRE(renderSong(song, {.longestTailSeconds = 0}, keep).ok());
    return left;
}

} // namespace

TEST_CASE("a delay from the mixer sounds in the exported file, and just the same after Save and Open")
{
    Mixed rig{oneShortNote()};
    rig.press(rig.page(), "Mixer");
    rig.set("Track 1 send to FX 1", 80);
    rig.set("FX 1 Delay Left", EchoSteps{6}.place());
    rig.set("FX 1 Delay Right", EchoSteps{8}.place());
    rig.set("FX 1 Delay Repeats", 50);
    rig.press(rig.page(), "Mixer");
    rig.exportTo(rig.wav);

    const auto wav = readWav(rig.wav);
    const auto loudest = [&wav](int side, double from, double to) {
        const auto frameAt = [&wav](double seconds) { return static_cast<int>(seconds * wav.sampleRate); };
        REQUIRE(frameAt(to) <= wav.sound.getNumSamples());
        return wav.sound.getMagnitude(side, frameAt(from), frameAt(to) - frameAt(from));
    };
    constexpr float dither = 0.001f, clearlyHeard = 0.01f;
    constexpr int left = 0, right = 1;
    CHECK(loudest(left, 0.2, 0.74) < dither);
    CHECK(loudest(left, 0.75, 0.85) > clearlyHeard);
    CHECK(loudest(left, 1.5, 1.6) > clearlyHeard); // The second echo.
    CHECK(loudest(right, 0.2, 0.99) < dither);
    CHECK(loudest(right, 1.0, 1.1) > clearlyHeard);

    Mixed later{savedAndOpened(rig.app.editor.song())};
    later.exportTo(later.wav);
    CHECK(bytesOf(later.wav) == bytesOf(rig.wav));
}

TEST_CASE("a reverb from the mixer sounds in the exported file, and just the same after Save and Open")
{
    Mixed without{oneShortNote()};
    without.exportTo(without.wav);
    const auto dry = readWav(without.wav);

    Mixed rig{oneShortNote()};
    REQUIRE(rig.app.workspace.change(setEffect(1, Reverb{})));
    rig.settle();
    rig.press(rig.page(), "Mixer");
    rig.set("Track 1 send to FX 2", 80);
    rig.set("FX 2 Reverb Length", 30);
    click(rig.page(), "FX 2 Reverb Gap sync");
    rig.settle();
    rig.press(rig.page(), "Mixer");
    rig.exportTo(rig.wav);

    const auto wav = readWav(rig.wav);
    CHECK(wav.sound.getNumSamples() > dry.sound.getNumSamples() + wav.sampleRate); // It rings on.
    const auto afterNote = static_cast<int>(0.5 * wav.sampleRate);
    for (const int side : {0, 1})
        CHECK(wav.sound.getMagnitude(side, afterNote, afterNote) > 0.001f);

    Mixed later{savedAndOpened(rig.app.editor.song())};
    later.exportTo(later.wav);
    CHECK(bytesOf(later.wav) == bytesOf(rig.wav));
}

TEST_CASE("a pumper from the mixer ducks the exported file on the beat, and just the same after Save and Open")
{
    Song held = oneShortNote();
    held.instruments.front().controls = {{"attack", 1.0}, {"sustain", 100.0}, {"release", 10.0}};
    slotIn(held, 0, {0, 4}) = Empty{}; // It lasts for the whole pattern of four seconds.
    Mixed rig{held};
    REQUIRE(rig.app.workspace.change(setEffect(1, Pumper{})));
    rig.settle();
    rig.press(rig.page(), "Mixer");
    rig.set("Track 1 send to FX 2", 100);
    rig.set("FX 2 Pumper Depth", 100);
    rig.set("FX 2 Pumper Release", 10);
    rig.set("FX 2 Pumper Shift", 25);
    rig.press(rig.page(), "Mixer");
    rig.exportTo(rig.wav);

    const auto wav = readWav(rig.wav);
    const auto loudest = [&](double from, double to) {
        const auto frameAt = [&](double seconds) { return static_cast<int>(seconds * wav.sampleRate); };
        REQUIRE(frameAt(to) <= wav.sound.getNumSamples());
        return wav.sound.getMagnitude(0, frameAt(from), frameAt(to) - frameAt(from));
    };
    // The second beat is after 0.5 s, and the duck comes a quarter of a beat later.
    CHECK(loudest(0.2, 0.4) > 0.01f);
    CHECK(loudest(0.5, 0.6) > 0.01f);
    CHECK(loudest(0.624, 0.626) < 0.1f * loudest(0.2, 0.4));
    CHECK(loudest(0.7, 0.9) > 0.01f);

    Mixed later{savedAndOpened(rig.app.editor.song())};
    later.exportTo(later.wav);
    CHECK(bytesOf(later.wav) == bytesOf(rig.wav));
}

TEST_CASE("a steeper High pass and a Low shelf from the pedal of an EQ are heard, also after Save and Open")
{
    Mixed without{oneShortNote()};
    REQUIRE(without.app.workspace.change(setMasterEffect(0, Eq{})));
    without.exportTo(without.wav);

    Mixed rig{oneShortNote()};
    REQUIRE(rig.app.workspace.change(setMasterEffect(0, Eq{})));
    rig.settle();
    rig.press(rig.page(), "Mixer");
    const auto set = [&](const juce::String& setting, int amount) { rig.set("Master 1 EQ " + setting, amount); };
    const auto soundNow = [&rig] { return heard(rig.app.editor.song()); };
    const auto asNew = soundNow();
    set("Band", 3);
    set("Band 3 Type", static_cast<int>(EqBand::Type::highPass));
    const auto withPass = soundNow();
    set("Band 3 Slope", static_cast<int>(EqBand::Slope::of36));
    const auto steeper = soundNow();
    set("Band", 2);
    set("Band 2 Type", static_cast<int>(EqBand::Type::lowShelf));
    set("Band 2 Gain", 20);
    const auto withShelf = soundNow();
    set("Band 2 Shift", 60);
    const auto withShift = soundNow();
    CHECK(withPass != asNew);
    CHECK(steeper != withPass);
    CHECK(withShelf != steeper);
    CHECK(withShift != withShelf);

    Eq expected;
    expected.bands[1].type = EqBand::Type::lowShelf;
    expected.bands[1].gain = EqGain{20};
    expected.bands[1].shift = EqShift{60};
    expected.bands[2].type = EqBand::Type::highPass;
    expected.bands[2].slope = EqBand::Slope::of36;
    CHECK(rig.app.editor.song().masterEffects[0] == Effect{expected});
    rig.press(rig.page(), "Mixer");
    rig.exportTo(rig.wav);
    CHECK(bytesOf(rig.wav) != bytesOf(without.wav));

    Mixed later{savedAndOpened(rig.app.editor.song())};
    CHECK(later.app.editor.song().masterEffects[0] == Effect{expected});
    later.exportTo(later.wav);
    CHECK(bytesOf(later.wav) == bytesOf(rig.wav));
    later.press(later.page(), "Mixer");
    const auto words = [&](const juce::String& name) {
        auto& slider = find<mixer::SliderBox>(later.page(), "Master 1 EQ " + name);
        return slider.getTextFromValue(slider.getValue());
    };
    CHECK(words("Band 3 Type") == "High pass");
    CHECK(words("Band 3 Slope") == "36 dB");
    CHECK(words("Band 2 Type") == "Low shelf");
    CHECK(words("Band 2 Shift") == "+60%");
}

TEST_CASE("only a new song has the EQ on Master, and neither New nor closing asks about it")
{
    const TemporaryFolder disk;
    const auto folders = disk.appFolders();
    REQUIRE(folders.songs.createDirectory().wasOk());
    const auto older = folders.songs.getChildFile("Older.rib"), newer = folders.songs.getChildFile("Newer.rib");
    auto known = oneShortNote();
    known.masterEffects = {};
    const auto text = songToText(known, soundRulesOf(controlTable()));
    REQUIRE(text.ok());
    REQUIRE(older.replaceWithText(juce::String{text.value()}, false, false, nullptr));

    const MasterPlaces ofNewSong{Eq{}, NoEffect{}, NoEffect{}, NoEffect{}}, none{};
    const auto onMaster = [](const RealRig& rig) { return rig.app.editor.song().masterEffects; };
    const auto closeWithoutQuestion = [](RealRig& rig) {
        // At first, it still looks for songs that a crash left behind.
        REQUIRE(rig.waitUntil([&] { return rig.desk.canChangeSongs() && !rig.desk.isLookingAtDisk(); }));
        CHECK_FALSE(rig.desk.hasUnsavedChanges());
        bool hasClosed = false;
        rig.desk.close([&] { hasClosed = true; });
        REQUIRE(rig.waitUntil([&] { return hasClosed; })); // A question would keep it open.
    };
    {
        RealRig rig{folders};
        CHECK(onMaster(rig) == ofNewSong);
        closeWithoutQuestion(rig);
    }
    {
        RealRig rig{folders};
        rig.open(older);
        CHECK(onMaster(rig) == none);
        CHECK_FALSE(rig.desk.hasUnsavedChanges());
        rig.desk.newSong();
        REQUIRE(rig.waitUntil([&] { return rig.desk.file() == juce::File{}; }));
        CHECK(onMaster(rig) == ofNewSong);
        rig.saveIn(newer);
        rig.open(older);
        CHECK(onMaster(rig) == none);
        rig.open(newer);
        CHECK(onMaster(rig) == ofNewSong);
        closeWithoutQuestion(rig);
    }
    CHECK(older.loadFileAsString() == juce::String{text.value()});
    CHECK(newer.loadFileAsString().contains("\"formatVersion\": " + juce::String{masterEffectsVersion} + ","));

    { // What a crash leaves behind.
        SongFolder stopped{realDisk(), RunFolder::make(realDisk(), pathTo(folders.recovery)), {}};
        CopyFacts facts;
        facts.title = known.name;
        facts.openAs = WhichSong::a;
        REQUIRE(stopped.copies.write(1, text.value(), facts));
    }
    RealRig rig{folders};
    rig.answer("Recover");
    REQUIRE(rig.waitUntil([&] { return rig.app.editor.song().name == known.name; }));
    CHECK(onMaster(rig) == none);
}

TEST_CASE("a tremolo from the mixer goes from side to side in the exported file, also after Save and Open")
{
    Song held = oneShortNote();
    held.instruments.front().controls = {{"attack", 1.0}, {"sustain", 100.0}, {"release", 10.0}};
    slotIn(held, 0, {0, 4}) = Empty{}; // It lasts for the whole pattern of four seconds.
    Mixed without{held};
    without.exportTo(without.wav);

    bool isOnMaster = false;
    SUBCASE("of a track")
    {
        Mixed unused{held};
        REQUIRE(unused.app.workspace.change(setEffect(1, Tremolo{})));
        unused.exportTo(unused.wav); // The effect is there, but no track goes through it.
        CHECK(bytesOf(unused.wav) == bytesOf(without.wav));
    }
    SUBCASE("of Master")
    {
        isOnMaster = true;
    }
    const juce::String tremolo{isOnMaster ? "Master 1 Tremolo " : "FX 2 Tremolo "};
    Mixed rig{held};
    const Tremolo onceInABeat{.steps = TremoloSteps{4}};
    REQUIRE(rig.app.workspace.change(isOnMaster ? setMasterEffect(0, onceInABeat) : setEffect(1, onceInABeat)));
    rig.settle();
    rig.press(rig.page(), "Mixer");
    if (!isOnMaster)
        rig.set("Track 1 send to FX 2", 100);
    for (const char* name : {"Depth", "Shape", "Stereo"})
        rig.set(tremolo + name, 100);
    rig.press(rig.page(), "Mixer");
    rig.exportTo(rig.wav);

    const auto wav = readWav(rig.wav);
    const auto loudest = [&wav](int side, double from, double to) {
        const auto frameAt = [&wav](double seconds) { return static_cast<int>(seconds * wav.sampleRate); };
        REQUIRE(frameAt(to) <= wav.sound.getNumSamples());
        return wav.sound.getMagnitude(side, frameAt(from), frameAt(to) - frameAt(from));
    };
    constexpr float dither = 0.001f, clearlyHeard = 0.01f;
    constexpr int left = 0, right = 1;
    for (const double beat : {0.0, 0.5, 1.0, 3.5}) { // Each side has half of a wave.
        CAPTURE(beat);
        CHECK(loudest(left, beat + 0.02, beat + 0.23) > clearlyHeard);
        CHECK(loudest(right, beat + 0.02, beat + 0.23) < dither);
        CHECK(loudest(left, beat + 0.27, beat + 0.48) < dither);
        CHECK(loudest(right, beat + 0.27, beat + 0.48) > clearlyHeard);
    }

    Mixed later{savedAndOpened(rig.app.editor.song())};
    later.exportTo(later.wav);
    CHECK(bytesOf(later.wav) == bytesOf(rig.wav));
}

TEST_CASE("a track that goes through a filter from the mixer is quieter in the exported file, also after Save and Open")
{
    Mixed without{oneShortNote()};
    without.exportTo(without.wav);
    const auto dry = readWav(without.wav);

    Mixed rig{oneShortNote()};
    REQUIRE(rig.app.workspace.change(setEffect(1, TrackFilter{.type = TrackFilter::Type::high})));
    rig.settle();
    rig.press(rig.page(), "Mixer");
    rig.set("Track 1 send to FX 2", 100);
    rig.set("FX 2 Filter Cutoff", 59);
    rig.press(rig.page(), "Mixer");
    rig.exportTo(rig.wav);

    const auto wav = readWav(rig.wav);
    for (const int side : {0, 1}) {
        const auto loudest = [side](const Wav& file) {
            return file.sound.getMagnitude(side, 0, file.sound.getNumSamples());
        };
        CHECK(loudest(wav) < 0.5f * loudest(dry)); // Nothing of the track is heard beside the filter.
    }
    Mixed later{savedAndOpened(rig.app.editor.song())};
    later.exportTo(later.wav);
    CHECK(bytesOf(later.wav) == bytesOf(rig.wav));
}

TEST_CASE(
    "a track that goes through a tube drive sounds dirty in the exported file, and just the same after Save and Open")
{
    Mixed without{oneShortNote()};
    without.exportTo(without.wav);

    Mixed unused{oneShortNote()};
    REQUIRE(unused.app.workspace.change(setEffect(1, TubeDrive{})));
    unused.exportTo(unused.wav); // The effect is there, but no track goes through it.
    CHECK(bytesOf(unused.wav) == bytesOf(without.wav));

    Mixed rig{oneShortNote()};
    REQUIRE(rig.app.workspace.change(setEffect(1, TubeDrive{})));
    rig.settle();
    rig.press(rig.page(), "Mixer");
    rig.set("Track 1 send to FX 2", 100);
    rig.set("FX 2 Tube drive Drive", 100);
    rig.set("FX 2 Tube drive Tone", 80);
    rig.set("FX 2 Tube drive Clean bass", 9); // 150 Hz.
    find<juce::Button>(rig.page(), "FX 2 Tube drive Tape").onClick();
    rig.settle();
    rig.set("FX 2 Tube drive Volume", -12);
    CHECK(std::get<TubeDrive>(rig.app.editor.song().effects[1]).cleanBass == TubeDriveBass{150});
    CHECK(std::get<TubeDrive>(rig.app.editor.song().effects[1]).mode == TubeDrive::Mode::tape);
    rig.press(rig.page(), "Mixer");
    rig.exportTo(rig.wav);
    CHECK(bytesOf(rig.wav) != bytesOf(without.wav));

    Mixed later{savedAndOpened(rig.app.editor.song())};
    later.exportTo(later.wav);
    CHECK(bytesOf(later.wav) == bytesOf(rig.wav));
}

TEST_CASE("a track that goes through an amp sounds other in the exported file, and just the same after Save and Open")
{
    Mixed without{oneShortNote()};
    without.exportTo(without.wav);

    Mixed unused{oneShortNote()};
    REQUIRE(unused.app.workspace.change(setEffect(1, Amp{})));
    unused.exportTo(unused.wav); // The effect is there, but no track goes through it.
    CHECK(bytesOf(unused.wav) == bytesOf(without.wav));

    Mixed rig{oneShortNote()};
    REQUIRE(rig.app.workspace.change(setEffect(1, Amp{})));
    rig.settle();
    rig.press(rig.page(), "Mixer");
    rig.set("Track 1 send to FX 2", 100);
    rig.set("FX 2 Amp Model", mixer::kindOf(Amp{})->lists[0].read(Amp{.model = Amp::Model::americanTweed}));
    CHECK(std::get<Amp>(rig.app.editor.song().effects[1]).model == Amp::Model::americanTweed);
    rig.set("FX 2 Amp Gain", 90);
    rig.set("FX 2 Amp Bass", 70);
    rig.set("FX 2 Amp Mid", 20);
    rig.set("FX 2 Amp Sweet spot", 20);
    rig.set("FX 2 Amp Treble", 80);
    rig.set("FX 2 Amp Volume", -12);
    const auto withDefaultBoxMic = heard(rig.app.editor.song());
    rig.set("FX 2 Amp Box", mixer::kindOf(Amp{})->lists[1].read(Amp{.box = Amp::Box::wall}));
    rig.set("FX 2 Amp Mic", mixer::kindOf(Amp{})->lists[2].read(Amp{.mic = Amp::Mic::farRim}));
    CHECK(std::get<Amp>(rig.app.editor.song().effects[1]).box == Amp::Box::wall);
    CHECK(std::get<Amp>(rig.app.editor.song().effects[1]).mic == Amp::Mic::farRim);
    CHECK(heard(rig.app.editor.song()) != withDefaultBoxMic);
    rig.press(rig.page(), "Mixer");
    rig.exportTo(rig.wav);
    CHECK(bytesOf(rig.wav) != bytesOf(without.wav));

    Mixed later{savedAndOpened(rig.app.editor.song())};
    CHECK(std::get<Amp>(later.app.editor.song().effects[1]).box == Amp::Box::wall);
    CHECK(std::get<Amp>(later.app.editor.song().effects[1]).mic == Amp::Mic::farRim);
    later.exportTo(later.wav);
    CHECK(bytesOf(later.wav) == bytesOf(rig.wav));
}

TEST_CASE("a track that goes through a fuzz sounds other in the exported file, and just the same after Save and Open")
{
    Mixed without{oneShortNote()};
    without.exportTo(without.wav);

    Mixed unused{oneShortNote()};
    REQUIRE(unused.app.workspace.change(setEffect(1, Fuzz{})));
    unused.exportTo(unused.wav); // The effect is there, but no track goes through it.
    CHECK(bytesOf(unused.wav) == bytesOf(without.wav));

    Mixed base{oneShortNote()};
    REQUIRE(base.app.workspace.change(setEffect(1, Fuzz{})));
    base.settle();
    base.press(base.page(), "Mixer");
    base.set("Track 1 send to FX 2", 100);
    base.set("FX 2 Fuzz Drive", 100);
    base.set("FX 2 Fuzz Fuzz", 80);
    base.set("FX 2 Fuzz Tone", 90);
    base.set("FX 2 Fuzz Volume", -12);
    base.press(base.page(), "Mixer");
    base.exportTo(base.wav);
    CHECK(bytesOf(base.wav) != bytesOf(without.wav));

    Mixed rig{oneShortNote()};
    REQUIRE(rig.app.workspace.change(setEffect(1, Fuzz{})));
    rig.settle();
    rig.press(rig.page(), "Mixer");
    rig.set("Track 1 send to FX 2", 100);
    rig.set("FX 2 Fuzz Drive", 100);
    rig.set("FX 2 Fuzz Fuzz", 80);
    rig.set("FX 2 Fuzz Octave", 80);
    rig.set("FX 2 Fuzz Tone", 90);
    rig.set("FX 2 Fuzz Starve", 75);
    rig.set("FX 2 Fuzz Volume", -12);
    rig.press(rig.page(), "Mixer");
    rig.exportTo(rig.wav);
    CHECK(bytesOf(rig.wav) != bytesOf(without.wav));
    CHECK(bytesOf(rig.wav) != bytesOf(base.wav));

    Mixed later{savedAndOpened(rig.app.editor.song())};
    later.exportTo(later.wav);
    CHECK(bytesOf(later.wav) == bytesOf(rig.wav));
}

TEST_CASE("a crusher from the mixer holds the sound in steps in the exported file, also after Save and Open")
{
    Song held = oneShortNote();
    held.instruments.front().controls = {
        {"waveform", std::string{"sine"}}, {"attack", 1.0}, {"sustain", 100.0}, {"release", 10.0}};
    slotIn(held, 0, {0, 4}) = Empty{}; // It lasts for the whole pattern of four seconds.
    Mixed without{held};
    without.exportTo(without.wav);

    bool isOnMaster = false;
    SUBCASE("of a track")
    {
        Mixed unused{held};
        REQUIRE(unused.app.workspace.change(setEffect(1, Crusher{})));
        unused.exportTo(unused.wav); // The effect is there, but no track goes through it.
        CHECK(bytesOf(unused.wav) == bytesOf(without.wav));
    }
    SUBCASE("of Master")
    {
        isOnMaster = true;
    }
    const juce::String crusher{isOnMaster ? "Master 1 Crusher " : "FX 2 Crusher "};
    Mixed rig{held};
    REQUIRE(rig.app.workspace.change(isOnMaster ? setMasterEffect(0, Crusher{}) : setEffect(1, Crusher{})));
    rig.settle();
    rig.press(rig.page(), "Mixer");
    if (!isOnMaster)
        rig.set("Track 1 send to FX 2", 100);
    rig.set(crusher + "Bits", 3);
    rig.set(crusher + "Rate", 0); // 1 kHz.
    rig.set(crusher + "Tone", 100);
    rig.press(rig.page(), "Mixer");
    rig.exportTo(rig.wav);

    // How much of the time the sound stays where it is.
    const auto shareThatStays = [](const juce::File& file) {
        const auto wav = readWav(file);
        const int from = static_cast<int>(wav.sampleRate), count = from; // The second second.
        REQUIRE(from + count < wav.sound.getNumSamples());
        const float small = 0.02f * wav.sound.getMagnitude(0, from, count);
        REQUIRE(small > 0.0005f);
        int staying = 0;
        for (int frame = from; frame < from + count; ++frame)
            staying += std::abs(wav.sound.getSample(0, frame + 1) - wav.sound.getSample(0, frame)) < small ? 1 : 0;
        return static_cast<double>(staying) / count;
    };
    CHECK(shareThatStays(without.wav) < 0.5);
    CHECK(shareThatStays(rig.wav) > 0.75); // Each jump takes about six samples of 44 or 48.

    Mixed later{savedAndOpened(rig.app.editor.song())};
    later.exportTo(later.wav);
    CHECK(bytesOf(later.wav) == bytesOf(rig.wav));
}

TEST_CASE("a distortion from the mixer sounds in the exported file, also after Save and Open")
{
    Mixed without{oneShortNote()};
    without.exportTo(without.wav);

    bool isOnMaster = false;
    SUBCASE("of a track")
    {
        Mixed unused{oneShortNote()};
        REQUIRE(unused.app.workspace.change(setEffect(1, Distortion{})));
        unused.exportTo(unused.wav); // The effect is there, but no track goes through it.
        CHECK(bytesOf(unused.wav) == bytesOf(without.wav));
    }
    SUBCASE("of Master")
    {
        isOnMaster = true;
    }
    const juce::String dist{isOnMaster ? "Master 1 Distortion " : "FX 2 Distortion "};
    Mixed rig{oneShortNote()};
    REQUIRE(rig.app.workspace.change(isOnMaster ? setMasterEffect(0, Distortion{}) : setEffect(1, Distortion{})));
    rig.settle();
    rig.press(rig.page(), "Mixer");
    if (!isOnMaster)
        rig.set("Track 1 send to FX 2", 100);
    rig.set(dist + "Gain", 85);
    rig.set(dist + "Scoop", 40);
    rig.set(dist + "Magic", 70);
    click(rig.page(), dist + "Shoot");
    rig.settle();
    rig.press(rig.page(), "Mixer");
    rig.exportTo(rig.wav);
    CHECK(bytesOf(rig.wav) != bytesOf(without.wav));

    Mixed later{savedAndOpened(rig.app.editor.song())};
    later.exportTo(later.wav);
    CHECK(bytesOf(later.wav) == bytesOf(rig.wav));
}

TEST_CASE("a type of filter that only a newer version knows stays in the note, and the song sounds as without it")
{
    const std::string cutoff{"effect.2.filter.cutoff"}, type{"effect.2.filter.type"}, notch{"notch"};
    constexpr SlotPosition place{0, 0};
    auto known = oneShortNote();
    known.masterEffects = {}; // With the EQ of a new song, the file would have a newer version anyway.
    known.effects[1] = TrackFilter{.type = TrackFilter::Type::high};
    known.tracks[0].sends[1] = Volume{100};
    known.patterns[0].automation[place].changes = {{cutoff, 800.0}};
    const auto withType = [&](const std::string& word) {
        auto song = known;
        song.patterns[0].automation[place].changes[type] = word;
        return song;
    };
    const auto rules = soundRulesOf(controlTable());
    const auto text = songToText(withType(notch), rules);
    REQUIRE(text.ok());
    const juce::String number{"\"formatVersion\": "}, now{automatedSwitchesVersion};
    REQUIRE(juce::String{text.value()}.contains(number + now));
    const auto newer = juce::String{text.value()}.replace(number + now, number + "99");

    const TemporaryFolder disk;
    const auto folders = disk.appFolders();
    const auto file = folders.songs.getChildFile("Night bus.rib"), copy = folders.songs.getChildFile("Night bus 2.rib");
    REQUIRE(folders.songs.createDirectory().wasOk());
    REQUIRE(file.replaceWithText(newer, false, false, nullptr)); // The ends of the lines stay as they are.
    const auto changesIn = [&](const RealRig& rig) {
        return rig.app.editor.song().patterns[0].automation.at(place).changes;
    };
    const auto openAndRead = [&](RealRig& rig, const juce::File& song) {
        rig.open(song);
        rig.waitForQuestion();
        CHECK(rig.desk.question()->text.contains("made with a newer version"));
        CHECK(rig.desk.question()->lines == juce::StringArray{"Pattern 00: " + toText(type)});
        rig.answer("OK");
    };
    {
        RealRig rig{folders};
        openAndRead(rig, file);
        CHECK(changesIn(rig) == ControlChanges{{cutoff, 800.0}, {type, notch}});
        juce::StringArray listed;
        for (const auto& change : textOf(changesIn(rig), rig.app.editor.song()))
            listed.add(inOneLine(change));
        CHECK(listed == juce::StringArray{"FX 2 Filter, Type: notch", "FX 2 Filter, Cutoff: 800 Hz"});

        const auto sound = heard(rig.app.editor.song());
        const bool isAsWithout = sound == heard(known), isAsLow = sound == heard(withType("low"));
        CHECK(isAsWithout);
        CHECK_FALSE(isAsLow);

        // Another change in the same note, and then Save, which never replaces the newer file.
        rig.app.workspace.showSide(PatternSide::automation);
        rig.app.workspace.tapSlot(place);
        rig.app.workspace.setArmed(true);
        REQUIRE(rig.app.workspace.moveControl(*ControlName::from("effect.2.filter.resonance"), 40.0));
        rig.desk.save();
        REQUIRE(rig.waitUntil([&] { return rig.windows->isOpen(); }));
        CHECK(rig.windows->startedAt == copy);
        rig.windows->choose(copy);
        REQUIRE(rig.waitUntil([&] { return rig.desk.file() == copy && !rig.desk.hasUnsavedChanges(); }));
        bool hasClosed = false;
        rig.desk.close([&] { hasClosed = true; });
        REQUIRE(rig.waitUntil([&] { return hasClosed; }));
    }
    CHECK(file.loadFileAsString() == newer);
    RealRig next{folders};
    openAndRead(next, copy);
    CHECK(changesIn(next) == ControlChanges{{cutoff, 800.0}, {"effect.2.filter.resonance", 40.0}, {type, notch}});
}

TEST_CASE("a sound through a gate from the mixer is over earlier in the exported file, also after Save and Open")
{
    Mixed without{oneLongNote()};
    without.exportTo(without.wav);
    const auto dry = readWav(without.wav);

    bool isOnMaster = false;
    SUBCASE("of a track")
    {
        Mixed unused{oneLongNote()};
        REQUIRE(unused.app.workspace.change(setEffect(1, Gate{})));
        unused.exportTo(unused.wav); // The effect is there, but no track goes through it.
        CHECK(bytesOf(unused.wav) == bytesOf(without.wav));
    }
    SUBCASE("of Master")
    {
        isOnMaster = true;
    }
    const juce::String gate{isOnMaster ? "Master 1 Gate " : "FX 2 Gate "};
    const int threshold = isOnMaster ? -23 : -14; // The same loudness, because 0 dB is 9 dB higher on Master.
    Mixed rig{oneLongNote()};
    REQUIRE(rig.app.workspace.change(isOnMaster ? setMasterEffect(0, Gate{}) : setEffect(1, Gate{})));
    rig.settle();
    rig.press(rig.page(), "Mixer");
    if (!isOnMaster)
        rig.set("Track 1 send to FX 2", 100);
    rig.set(gate + "Threshold", threshold);
    rig.set(gate + "Attack", 3);
    rig.set(gate + "Hold", 8);
    rig.set(gate + "Release", 8);
    const Song& song = rig.app.editor.song();
    CHECK((isOnMaster ? song.masterEffects[0] : song.effects[1]) ==
          Effect{Gate{GateThreshold{threshold}, GateAttack{4}, GateHold{30}, GateRelease{30}}});
    rig.press(rig.page(), "Mixer");
    rig.exportTo(rig.wav);

    // The note begins at -10 dB and loses 30 dB in each second. So it is 6 dB under Threshold after a third of one.
    const auto wav = readWav(rig.wav);
    constexpr float dither = 0.001f, clearlyHeard = 0.01f;
    for (const int side : {0, 1}) {
        const auto loudest = [side](const Wav& file, double from, double to) {
            const auto frameAt = [&file](double seconds) { return static_cast<int>(seconds * file.sampleRate); };
            REQUIRE(frameAt(to) <= file.sound.getNumSamples());
            return file.sound.getMagnitude(side, frameAt(from), frameAt(to) - frameAt(from));
        };
        CHECK(loudest(wav, 0, 0.25) > 0.9f * loudest(dry, 0, 0.25));
        CHECK(loudest(dry, 0.5, 0.6) > clearlyHeard);
        CHECK(loudest(wav, 0.5, 0.6) < dither);
    }

    Mixed later{savedAndOpened(rig.app.editor.song())};
    later.exportTo(later.wav);
    CHECK(bytesOf(later.wav) == bytesOf(rig.wav));
}

TEST_CASE("a pumper with a custom curve exports identically after Save and Open at v32 and across A/B copy")
{
    Song held = oneShortNote();
    held.instruments.front().controls = {{"attack", 1.0}, {"sustain", 100.0}, {"release", 10.0}};
    slotIn(held, 0, {0, 4}) = Empty{};
    const Pumper custom{.steps = PumperSteps{4}, .depth = PumperDepth{100}, .customCurve = doublePumperCurve()};
    held.effects[1] = custom;
    held.tracks[0].sends[1] = Volume{100};

    Mixed rig{held};
    rig.exportTo(rig.wav);

    const auto rules = soundRulesOf(controlTable());
    const auto text = songToText(rig.app.editor.song(), rules);
    REQUIRE(text.ok());
    CHECK(text.value().find("\"formatVersion\": " + std::to_string(pumperCurveVersion) + ",") != std::string::npos);
    CHECK(text.value().find("\"custom_curve\"") != std::string::npos);
    const Song reopened = savedAndOpened(rig.app.editor.song());
    CHECK(reopened.effects[1] == Effect{custom});
    Mixed later{reopened};
    later.exportTo(later.wav);
    CHECK(bytesOf(later.wav) == bytesOf(rig.wav));

    Song songB = rig.app.editor.song();
    songB.identity = Identity();
    CHECK(songB.effects[1] == Effect{custom});
    Mixed copyB{songB};
    copyB.exportTo(copyB.wav);
    CHECK(bytesOf(copyB.wav) == bytesOf(rig.wav));
}
