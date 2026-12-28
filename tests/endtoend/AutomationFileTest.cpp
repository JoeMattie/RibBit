// Only what an automation note does leaves the song as it is. What a person moves while the song plays changes it.

#include "core/edit/Editor.h"
#include "core/edit/SongCommands.h"
#include "export/render/SongRender.h"
#include "songfile/format/SongText.h"
#include "songfile/format/SoundRules.h"
#include "synth/engine/LiveEngine.h"
#include "synth/instruments/ControlTable.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace iconsequence;

namespace {

constexpr int stepFrames = 6000; // At 120 beats per minute and 48,000 samples a second.

/// As the app makes them.
SoundRules rulesOfSynth()
{
    SoundRules rules;
    for (const ControlInfo& info : controlTable()) {
        SettingRule rule{.id = std::string(info.id), .lowest = lowestNumber(info), .highest = highestNumber(info),
                         .whole = info.scale == ControlScale::whole, .canBeOff = canBeOff(info), .ofWholeSound = info.ofWholeSound,
                         .leftOutUnlessChanged = info.cameLater, .ofArpeggiator = isOfArpeggiator(info.control), .choices = {},
                         .startingValue = toStore(info, info.defaultValue),
                         .whenMissing = toStore(info, info.whenMissing.value_or(info.defaultValue))};
        for (const ControlChoice& choice : info.choices)
            rule.choices.emplace_back(choice.id);
        rules.settings.push_back(std::move(rule));
    }
    return rules;
}

/// Two columns with a note on every fourth step. Automation notes change the sound, the faders, MUTE and the master.
Song songWithAutomation()
{
    Song song = songWithFourPatterns();
    song.order.push_back(Column::with(patternWithNumber(1)));
    for (const std::size_t pattern : {0, 1})
        for (int step = 0; step < stepCount; step += 4)
            song.patterns[pattern].at({0, step}) = Note{};
    song.patterns[0].automation = {
        {{0, 2}, {.changes = {{"instrument.1.cutoff", 700.0}, {"instrument.1.waveform", "saw"}}}},
        {{1, 4}, {.changes = {{"track.1.volume", 90.0}, {"master.volume", 60.0}}}},
        {{0, 8}, {.changes = {{"track.2.mute", "on"}, {"own_instrument.1.release", 900.0}}}}};
    song.patterns[1].automation = {{{0, 0}, {.changes = {{"track.1.volume", 20.0}, {"track.1.solo", "on"}}}}};
    return song;
}

/// The app without its windows.
struct Rig {
    explicit Rig(Song song) : editor{finishedSong(std::move(song), rules)}, saved{text()}
    {
        engine.prepare(48000, 512);
        editor.markSaved();
        editor.onChange = [this] { engine.setSong(editor.snapshot()); };
        editor.onChange();
    }

    std::string text() const { return songToText(editor.song(), rules).value(); }

    std::vector<float> play(int steps)
    {
        std::vector<float> left(static_cast<std::size_t>(steps * stepFrames));
        std::vector<float> right(left.size());
        for (std::size_t start = 0; start < left.size(); start += 480) {
            const auto frames = static_cast<int>(std::min<std::size_t>(480, left.size() - start));
            engine.process(left.data() + start, right.data() + start, frames);
        }
        return left;
    }

    const SoundRules rules = rulesOfSynth();
    Editor editor;
    const std::string saved;
    LiveEngine engine;
};

std::vector<float> exported(const Song& song)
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

TEST_CASE("after playing with automation and Stop, the song is the same byte for byte, with nothing to save or undo")
{
    Rig rig{songWithAutomation()};
    const auto before = rig.editor.snapshot();

    Song plain = songWithAutomation();
    for (Pattern& pattern : plain.patterns)
        pattern.automation.clear();
    Rig without{plain};
    REQUIRE(without.engine.play({0, 0}));
    REQUIRE(rig.engine.play({0, 0}));
    const bool isHeard = rig.play(20) != without.play(20);
    REQUIRE(isHeard);

    SUBCASE("in the middle") {}
    SUBCASE("after the end of the song") { rig.play(60); }
    SUBCASE("with Loop")
    {
        REQUIRE(rig.engine.setOptions({.loopPattern = true}));
        rig.play(50);
    }
    SUBCASE("after a jump")
    {
        REQUIRE(rig.engine.jumpTo({1, 6}));
        rig.play(10);
    }
    REQUIRE(rig.engine.stop());
    rig.play(4);
    CHECK(rig.engine.playhead().state == PlayState::stopped);

    CHECK(rig.editor.snapshot() == before);
    CHECK(rig.text() == rig.saved);
    CHECK_FALSE(rig.editor.hasUnsavedChanges());
    CHECK_FALSE(rig.editor.canUndo());
}

TEST_CASE("a fader that a person moves while automation plays is a change of the song, with Undo, and the only one")
{
    Rig rig{songWithAutomation()};
    REQUIRE(rig.engine.play({0, 0}));
    rig.play(6);
    REQUIRE(rig.editor.apply(setTrackVolume(0, Volume{33})).ok());
    rig.play(40);
    REQUIRE(rig.engine.stop());
    rig.play(1);

    CHECK(rig.editor.hasUnsavedChanges());
    Song expected = songWithAutomation();
    expected.tracks[0].volume = Volume{33};
    CHECK(rig.text() == songToText(finishedSong(expected, rig.rules), rig.rules).value());

    REQUIRE(rig.editor.undo());
    CHECK(rig.text() == rig.saved);
    CHECK_FALSE(rig.editor.hasUnsavedChanges());
}

TEST_CASE("an export has what an automation note does to each of the other oscillators, also after the song was saved")
{
    Song song = makeNewSong();
    song.patterns[0].at({0, 0}) = Note{};
    song.instruments[0].otherOscillators.fill({{"waveform", "saw"}});
    const std::vector<float> unchanged = exported(song);

    for (const std::size_t other : {0, 1, 2}) {
        CAPTURE(other);
        Song automated = song;
        const std::string name = "instrument.1.oscillator." + std::to_string(other + 2) + ".cutoff";
        automated.patterns[0].automation = {{{1, 0}, {.changes = {{name, 300.0}}}}};
        const SoundRules rules = rulesOfSynth();
        const Song opened = songFromText(songToText(automated, rules).value(), rules).value().song;

        Song expected = song;
        expected.instruments[0].otherOscillators[other]["cutoff"] = 300.0;
        const std::vector<float> heard = exported(opened);
        const bool isAsSetByHand = heard == exported(expected);
        const bool isAsBefore = heard == unchanged;
        CHECK(isAsSetByHand);
        CHECK_FALSE(isAsBefore);
    }
}
