#include "core/edit/AutomationCommands.h"
#include "core/edit/Editor.h"
#include "core/edit/SongCommands.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <string>
#include <utility>
#include <vector>

using namespace iconsequence;

namespace {

AutomationNote changing(const std::string& control, double value, bool glide = false)
{
    return {.changes = {{control, value}}, .glide = glide};
}

/// Its first column has a pattern in each row, with a note on its front that no command here may touch.
Song songWithNotes(bool isTrackLocked = false)
{
    Song song = songWithFourPatterns();
    song.trackLock = isTrackLocked;
    while (isTrackLocked && song.instruments.size() < trackCount)
        song.instruments.emplace_back(song.instruments.front()).sound = Identity();
    for (int pattern = 0; pattern < rowCount; ++pattern)
        song.patterns[static_cast<std::size_t>(pattern)].at({1, 5}) = Note{.pitch = Pitch{60 + pattern}};
    return song;
}

Automation backOf(const Editor& editor, int place = 0)
{
    return automationOf(editor.song(), editor.song().order.at(static_cast<std::size_t>(place)));
}

/// What a pattern itself holds, with the names as they are saved.
const Automation& stored(const Editor& editor, int pattern)
{
    return editor.song().findPattern(patternWithNumber(pattern))->automation;
}

void checkFrontsAreAsIn(const Song& before, const Editor& editor)
{
    CHECK(slotsOf(editor.song(), editor.song().order.front()) == slotsOf(before, before.order.front()));
}

void checkRefused(Editor& editor, const Command& command)
{
    const auto before = editor.snapshot();
    const Status status = editor.apply(command);
    REQUIRE_FALSE(status.ok());
    CHECK_FALSE(status.error().message.empty());
    CHECK(editor.snapshot() == before);
}

} // namespace

TEST_CASE("an automation note is put on the back of the pattern in its row, and Undo takes it away")
{
    const Song before = songWithNotes();
    Editor editor(before);
    const AutomationNote note = changing("instrument.1.cutoff", 400);
    REQUIRE(editor.apply(setAutomationNote(0, {6, 5}, note)).ok());
    CHECK(backOf(editor) == Automation{{{6, 5}, note}});
    CHECK(stored(editor, 1) == Automation{{{2, 5}, note}});
    checkFrontsAreAsIn(before, editor);

    const AutomationNote other = changing("master.volume", 10, true);
    REQUIRE(editor.apply(setAutomationNote(0, {6, 5}, other)).ok());
    CHECK(backOf(editor) == Automation{{{6, 5}, other}});
    REQUIRE(editor.undo());
    REQUIRE(editor.undo());
    CHECK(editor.song() == before);
}

TEST_CASE("in an empty slot of the song, the first automation note puts a new pattern")
{
    Song song = songWithNotes();
    song.order.front().at(2).reset();
    const Song before = song;
    Editor editor(song);
    REQUIRE(editor.apply(clearAutomation(0, SlotRect::wholeGrid())).ok());
    CHECK_FALSE(editor.canUndo());
    REQUIRE(editor.apply(setAutomationNote(0, {9, 0}, {})).ok());
    CHECK(editor.song().order.front().at(2).has_value());
    CHECK(backOf(editor) == Automation{{{9, 0}, {}}});
    REQUIRE(editor.undo());
    CHECK(editor.song() == before);
}

TEST_CASE("clear, cut, copy and paste work on the back and leave the front alone")
{
    const Song before = songWithNotes();
    Editor editor(before);
    const AutomationNote one = changing("instrument.1.cutoff", 400);
    const AutomationNote two = changing("track.2.volume", 50, true);
    REQUIRE(editor.apply(setAutomationNote(0, {0, 5}, one)).ok());
    REQUIRE(editor.apply(setAutomationNote(0, {4, 7}, two)).ok());
    const SlotRect both{.track = 0, .step = 5, .tracks = 5, .steps = 3};
    const AutomationBlock block = copyAutomation(backOf(editor), both);
    CHECK(block.notes == Automation{{{0, 0}, one}, {{4, 2}, two}});

    REQUIRE(editor.apply(cutAutomation(0, both)).ok());
    CHECK(backOf(editor).empty());
    REQUIRE(editor.apply(setAutomationNote(0, {8, 20}, one)).ok());
    REQUIRE(editor.apply(setAutomationNote(0, {9, 21}, one)).ok());

    SUBCASE("gaps erase")
    {
        REQUIRE(editor.apply(pasteAutomation(0, {8, 20}, block)).ok());
        CHECK(backOf(editor) == Automation{{{8, 20}, one}, {{12, 22}, two}});
    }
    SUBCASE("gaps keep")
    {
        REQUIRE(editor.apply(pasteAutomation(0, {8, 20}, block, {.gaps = Gaps::keep})).ok());
        CHECK(backOf(editor) == Automation{{{8, 20}, one}, {{9, 21}, one}, {{12, 22}, two}});
    }
    SUBCASE("what falls off the grid is dropped")
    {
        REQUIRE(editor.apply(pasteAutomation(0, {13, 31}, block)).ok());
        CHECK(backOf(editor) == Automation{{{8, 20}, one}, {{9, 21}, one}, {{13, 31}, one}});
    }
    checkFrontsAreAsIn(before, editor);
}

TEST_CASE("dragging moves or copies automation notes, as far as the grid allows, and keeps what lies in their gaps")
{
    Editor editor(songWithNotes());
    const AutomationNote one = changing("instrument.1.cutoff", 400);
    const AutomationNote two = changing("instrument.1.cutoff", 900);
    REQUIRE(editor.apply(setAutomationNote(0, {0, 0}, one)).ok());
    REQUIRE(editor.apply(setAutomationNote(0, {1, 1}, two)).ok());
    REQUIRE(editor.apply(setAutomationNote(0, {0, 9}, two)).ok());
    const SlotRect block{.track = 0, .step = 0, .tracks = 2, .steps = 2};
    SUBCASE("move")
    {
        REQUIRE(editor.apply(moveAutomation(0, block, {.tracks = 0, .steps = 8})).ok());
        CHECK(backOf(editor) == Automation{{{0, 8}, one}, {{0, 9}, two}, {{1, 9}, two}});
    }
    SUBCASE("copy")
    {
        REQUIRE(editor.apply(copyAutomation(0, block, {.tracks = 1, .steps = 1})).ok());
        CHECK(backOf(editor) == Automation{{{0, 0}, one}, {{1, 1}, one}, {{2, 2}, two}, {{0, 9}, two}});
    }
    SUBCASE("up to the edge")
    {
        REQUIRE(editor.apply(moveAutomation(0, block, {.tracks = 99, .steps = 99})).ok());
        CHECK(backOf(editor) == Automation{{{0, 9}, two}, {{14, 30}, one}, {{15, 31}, two}});
    }
}

TEST_CASE("rotate and Glide change the automation notes in the rectangle")
{
    Editor editor(songWithNotes());
    const AutomationNote one = changing("master.volume", 10);
    REQUIRE(editor.apply(setAutomationNote(0, {0, 4}, one)).ok());
    REQUIRE(editor.apply(setAutomationNote(0, {0, 7}, one)).ok());
    REQUIRE(editor.apply(setAutomationNote(0, {0, 8}, one)).ok());
    const SlotRect four{.track = 0, .step = 4, .tracks = 1, .steps = 4};
    REQUIRE(editor.apply(rotateAutomation(0, four, 1)).ok());
    CHECK(backOf(editor) == Automation{{{0, 4}, one}, {{0, 5}, one}, {{0, 8}, one}});
    REQUIRE(editor.apply(rotateAutomation(0, four, -6)).ok());
    CHECK(backOf(editor) == Automation{{{0, 6}, one}, {{0, 7}, one}, {{0, 8}, one}});

    REQUIRE(editor.apply(setGlideOfAutomation(0, four, true)).ok());
    const AutomationNote sliding = changing("master.volume", 10, true);
    CHECK(backOf(editor) == Automation{{{0, 6}, sliding}, {{0, 7}, sliding}, {{0, 8}, one}});
}

TEST_CASE("in Track Lock, controls of the pattern's own tracks get own names, and others keep their numbers")
{
    const AutomationNote note{.changes = {{"instrument.6.cutoff", 400.0}, {"track.8.mute", "on"},
                                  {"instrument.9.cutoff", 500.0}, {"track.4.volume", 20.0}, {"master.volume", 30.0},
                                  {"group.2.volume", 60.0}, {"group.1.solo", "on"}, {"something.newer", 1.0},
                                  {"group.2.effect.1.eq.on", "off"}, {"group.1.effect.4.filter.cutoff", 500.0}}};
    for (const bool isTrackLocked : {false, true}) {
        CAPTURE(isTrackLocked);
        Editor editor(songWithNotes(isTrackLocked));
        REQUIRE(editor.apply(setAutomationNote(0, {4, 0}, note)).ok());
        const AutomationNote own{.changes = {{"own_instrument.2.cutoff", 400.0}, {"own_track.4.mute", "on"},
                                     {"instrument.9.cutoff", 500.0}, {"track.4.volume", 20.0}, {"master.volume", 30.0},
                                     {"own_group.volume", 60.0}, {"group.1.solo", "on"}, {"something.newer", 1.0},
                                     {"own_group.effect.1.eq.on", "off"}, {"group.1.effect.4.filter.cutoff", 500.0}}};
        CHECK(stored(editor, 1) == Automation{{{0, 0}, isTrackLocked ? own : note}});
        CHECK(backOf(editor) == Automation{{{4, 0}, note}});

        // In another row it still changes the same controls.
        REQUIRE(editor.apply(moveAutomation(0, SlotRect::single({4, 0}), {.tracks = -4, .steps = 1})).ok());
        CHECK(backOf(editor) == Automation{{{0, 1}, note}});
        CHECK(stored(editor, 0).at({0, 1}).changes.contains(isTrackLocked ? "own_track.4.volume" : "track.4.volume"));
        CHECK(stored(editor, 0).at({0, 1}).changes.contains("instrument.6.cutoff"));
        CHECK(stored(editor, 0).at({0, 1}).changes.contains(isTrackLocked ? "own_group.solo" : "group.1.solo"));
        CHECK(stored(editor, 0).at({0, 1}).changes.contains("group.2.volume"));
        CHECK(stored(editor, 0).at({0, 1}).changes.contains("group.2.effect.1.eq.on"));
        CHECK(stored(editor, 0).at({0, 1}).changes.contains(
            isTrackLocked ? "own_group.effect.4.filter.cutoff" : "group.1.effect.4.filter.cutoff"));
    }
}

TEST_CASE("when a note has the number and the own name of the same control, the own one counts and the other goes")
{
    Song song = songWithNotes(true);
    song.patterns[1].automation[{0, 0}].changes = {{"instrument.6.cutoff", 100.0}, {"own_instrument.2.cutoff", 700.0},
                                                   {"group.2.volume", 10.0}, {"own_group.volume", 70.0}};
    Editor editor(song);
    CHECK(backOf(editor) ==
          Automation{{{4, 0}, {.changes = {{"instrument.6.cutoff", 700.0}, {"group.2.volume", 70.0}}}}});
    REQUIRE(editor.apply(setGlideOfAutomation(0, SlotRect::single({4, 0}), true)).ok());
    const ControlChanges own{{"own_instrument.2.cutoff", 700.0}, {"own_group.volume", 70.0}};
    CHECK(stored(editor, 1) == Automation{{{0, 0}, {.changes = own, .glide = true}}});
}

TEST_CASE("a pattern that stands in two rows gets each change once, and shows in each row what it changes there")
{
    Song song = songWithNotes(true);
    song.order.front().at(1) = song.order.front().at(0);
    Editor editor(song);
    REQUIRE(editor.apply(setAutomationNote(0, {0, 3}, changing("instrument.2.cutoff", 400))).ok());
    CHECK(stored(editor, 0) == Automation{{{0, 3}, changing("own_instrument.2.cutoff", 400)}});
    CHECK(backOf(editor) == Automation{{{0, 3}, changing("instrument.2.cutoff", 400)},
                                {{4, 3}, changing("instrument.6.cutoff", 400)}});

    REQUIRE(editor.apply(moveAutomation(0, SlotRect::single({4, 3}), {.tracks = 0, .steps = 2})).ok());
    CHECK(stored(editor, 0) == Automation{{{0, 5}, changing("own_instrument.2.cutoff", 400)}});
}

TEST_CASE("nothing is done outside the grid, in a column that has gone, or with nothing copied")
{
    Editor editor(songWithNotes());
    const SlotRect outside{.track = 15, .step = 31, .tracks = 2, .steps = 1};
    checkRefused(editor, setAutomationNote(0, {16, 0}, {}));
    checkRefused(editor, setAutomationNote(1, {0, 0}, {}));
    checkRefused(editor, clearAutomation(0, outside));
    checkRefused(editor, cutAutomation(-1, SlotRect::wholeGrid()));
    checkRefused(editor, moveAutomation(0, outside, {.tracks = -1}));
    checkRefused(editor, rotateAutomation(0, outside, 1));
    checkRefused(editor, setGlideOfAutomation(0, outside, true));
    checkRefused(editor, pasteAutomation(0, {0, 0}, {}));
    checkRefused(editor, pasteAutomation(0, {0, 32}, {.tracks = 1, .steps = 1}));
}

TEST_CASE("one control is put into an automation note and taken out again, and the rest of the note stays")
{
    for (const bool isTrackLocked : {false, true}) {
        CAPTURE(isTrackLocked);
        const Song before = songWithNotes(isTrackLocked);
        Editor editor(before);
        const SlotPosition there{5, 9};
        const ControlName cutoff = ControlName::from("instrument.6.cutoff").value();
        checkRefused(editor, setInAutomationNote(0, there, cutoff, 400.0)); // There is no note yet.

        REQUIRE(editor.apply(setAutomationNote(0, there, changing("master.volume", 10, true))).ok());
        REQUIRE(editor.apply(setInAutomationNote(0, there, cutoff, 400.0)).ok());
        REQUIRE(editor.apply(setInAutomationNote(0, there, cutoff, 500.0)).ok());
        REQUIRE(editor.apply(setInAutomationNote(0, there, *ControlName::from("track.6.mute"), std::string("on"))).ok());
        AutomationNote expected = changing("master.volume", 10, true);
        expected.changes["instrument.6.cutoff"] = 500.0;
        expected.changes["track.6.mute"] = std::string("on");
        CHECK(backOf(editor) == Automation{{there, expected}});
        CHECK(stored(editor, 1).at({1, 9}).changes.contains("own_track.2.mute") == isTrackLocked);

        REQUIRE(editor.apply(takeOutOfAutomationNote(0, there, cutoff)).ok());
        expected.changes.erase("instrument.6.cutoff");
        CHECK(backOf(editor) == Automation{{there, expected}});
        checkFrontsAreAsIn(before, editor);
        CHECK(editor.song().tracks == before.tracks);
        CHECK(editor.song().instruments == before.instruments);
    }
}

TEST_CASE("an automation note has whole volumes and sends, as the sound and the file do")
{
    Editor editor(songWithNotes());
    const SlotPosition there{0, 0};
    REQUIRE(editor.apply(setAutomationNote(0, there, {})).ok());
    for (const char* text : {"master.volume", "track.3.volume", "track.3.send_8", "effect.7.reverb.length_ms",
             "master.effect.2.reverb.length_ms", "group.3.effect.2.reverb.length_ms"}) {
        const ControlName volume = ControlName::from(text).value();
        const double around = volume.isOfEffect() ? 1000 : 50;
        REQUIRE(editor.apply(setInAutomationNote(0, there, volume, around + 0.4)).ok());
        CHECK(backOf(editor).at(there).changes.at(text) == ControlValue(around));
    }
}

TEST_CASE("a control of a note can also be called by its own name in the pattern")
{
    for (const bool isTrackLocked : {false, true}) {
        CAPTURE(isTrackLocked);
        Editor editor(songWithNotes(isTrackLocked));
        const SlotPosition there{5, 9};
        const ControlName mute = ControlName::from("own_track.2.mute").value(); // In the second row, that is track 6.
        REQUIRE(editor.apply(setAutomationNote(0, there, {})).ok());
        const std::string on = "on", off = "off";
        REQUIRE(editor.apply(setInAutomationNote(0, there, ControlName::from("track.6.mute").value(), on)).ok());
        REQUIRE(editor.apply(setInAutomationNote(0, there, mute, off)).ok());
        CHECK(backOf(editor).at(there).changes == ControlChanges{{"track.6.mute", off}});
        REQUIRE(editor.apply(takeOutOfAutomationNote(0, there, mute)).ok());
        CHECK(backOf(editor).at(there).changes.empty());
    }
}

TEST_CASE("no control gets a value that it cannot have, neither in an automation note nor in the song")
{
    Editor editor(songWithNotes());
    const SlotPosition there{0, 0};
    REQUIRE(editor.apply(setAutomationNote(0, there, {})).ok());
    const std::string on = "on";
    const std::vector<std::pair<std::string, ControlValue>> wrong{{"master.volume", on}, {"master.volume", 101.0},
        {"track.1.volume", -1.0}, {"track.1.mute", 1.0}, {"track.1.solo", std::string("yes")}, {"master.mute", on},
        {"track.1.pan", 5.0}, {"instrument.1.cutoff", UnknownValue{"[]"}}, {"track.1.send_2", 101.0},
        {"track.1.send_2", on}, {"track.1.send_9", 5.0}, {"master.send_2", 5.0},
        {"group.1.volume", 101.0}, {"group.1.volume", on}, {"group.1.mute", 1.0}, {"group.1.send_2", 5.0},
        {"effect.1.delay.left", 17.0}, {"effect.1.delay.left", on}, {"effect.1.delay.volume", -1.0},
        {"effect.1.delay.cutoff", 500.0}, {"effect.1.chorus.volume", 5.0}, {"effect.1.filter.type", on},
        {"effect.1.filter.on", 1.0}, {"effect.1.eq.band.2.gain", 18.5}, {"effect.1.eq.band.2.q", 0.2},
        {"effect.1.eq.band.6.gain", 5.0}, {"master.effect.1.delay.volume", 101.0},
        {"master.effect.1.maximizer.loudness", 24.5}, {"master.effect.1.maximizer.on", 1.0},
        {"group.2.effect.1.delay.volume", 101.0}, {"group.2.effect.1.filter.type", on}};
    for (const auto& [text, value] : wrong) {
        CAPTURE(text);
        const ControlName name = ControlName::from(text).value();
        checkRefused(editor, setInAutomationNote(0, there, name, value));
        checkRefused(editor, setControl(name, value));
    }
    checkRefused(editor, setControl(ControlName::from("own_track.1.volume").value(), 5.0));
    checkRefused(editor, setControl(ControlName::from("own_group.volume").value(), 5.0));
    checkRefused(editor, setControl(ControlName::from("own_group.effect.1.filter.cutoff").value(), 500.0));
    checkRefused(editor, setControl(ControlName::from("instrument.9.cutoff").value(), 5.0));
    const ControlName chord{.owner = ControlName::Owner::instrument, .number = 1, .setting = "chord"};
    checkRefused(editor, setInAutomationNote(0, there, chord, std::string("major")));
}

TEST_CASE("by hand, a control changes the settings of the song")
{
    Editor editor(songWithNotes());
    const std::string on = "on";
    for (const auto& [text, value] : std::vector<std::pair<std::string, ControlValue>>{{"master.volume", 12.0},
             {"track.3.volume", 34.0}, {"track.4.mute", on}, {"track.5.solo", on}, {"instrument.1.cutoff", 56.0},
             {"track.6.send_7", 78.0}, {"effect.1.delay.high_cut", 910.0},
             {"effect.1.delay.on", std::string("off")}})
        REQUIRE(editor.apply(setControl(ControlName::from(text).value(), value)).ok());
    const Song& song = editor.song();
    CHECK(song.masterVolume == Volume(12));
    CHECK(song.tracks[2].volume == Volume(34));
    CHECK(song.tracks[3].mute);
    CHECK(song.tracks[4].solo);
    CHECK(song.tracks[5].sends[6] == Volume(78));
    CHECK(song.effects[0] == Effect{Delay{.highCut = HighCut{910}, .isOn = false}});
    // Something else stands there.
    checkRefused(editor, setControl(ControlName::from("effect.1.filter.cutoff").value(), 910.0));
    checkRefused(editor, setControl(ControlName::from("effect.2.delay.high_cut").value(), 910.0));
    checkRefused(editor, setControl(ControlName::from("effect.1.eq.band.2.gain").value(), 6.0));
    CHECK(song.instruments[0].controls.at("cutoff") == ControlValue(56.0));

    Eq eq;
    eq.bands[1].gain = EqGain{12};
    REQUIRE(editor.apply(setEffect(3, eq)).ok());
    REQUIRE(editor.apply(setControl(ControlName::from("effect.4.eq.band.2.q").value(), 2.5)).ok());
    eq.bands[1].q = EqQ{25};
    CHECK(editor.song().effects[3] == Effect{eq});
}

TEST_CASE("by hand, a control of four tracks together changes the song, and has no value that it cannot have")
{
    Editor editor;
    const auto ofGroup = [](int number, const char* setting) {
        return ControlName{.owner = ControlName::Owner::trackGroup, .number = number, .setting = setting};
    };
    const ControlValue on = std::string("on"), off = std::string("off");
    REQUIRE(editor.apply(setControl(ofGroup(2, "volume"), 40.0)).ok());
    REQUIRE(editor.apply(setControl(ofGroup(2, "mute"), on)).ok());
    REQUIRE(editor.apply(setControl(ofGroup(4, "solo"), on)).ok());
    CHECK(editor.song().trackGroups[1] == TrackGroupSettings{.volume = Volume{40}, .mute = true});
    CHECK(editor.song().trackGroups[3] == TrackGroupSettings{.solo = true});
    CHECK(editor.song().tracks == Song{}.tracks);
    REQUIRE(editor.apply(setControl(ofGroup(2, "mute"), off)).ok());
    CHECK_FALSE(editor.song().trackGroups[1].mute);

    checkRefused(editor, setControl(ofGroup(2, "volume"), 101.0));
    checkRefused(editor, setControl(ofGroup(2, "volume"), on));
    checkRefused(editor, setControl(ofGroup(2, "mute"), 1.0));
    checkRefused(editor, setControl(ofGroup(2, "send_1"), 50.0));
    checkRefused(editor, setControl(ofGroup(5, "mute"), on));
}

TEST_CASE("by hand, a control of an effect on Master changes that one only")
{
    Editor editor(songWithNotes());
    REQUIRE(editor.apply(setMasterEffect(0, Delay{})).ok());
    REQUIRE(editor.apply(setMasterEffect(1, Delay{})).ok());
    const auto set = [](const char* text, const ControlValue& value) {
        return setControl(ControlName::from(text).value(), value);
    };
    Song expected = editor.song();
    REQUIRE(editor.apply(set("master.effect.2.delay.volume", 12.0)).ok());
    std::get<Delay>(expected.masterEffects[1]).volume = Volume{12};
    REQUIRE(editor.apply(set("master.effect.1.delay.on", std::string("off"))).ok());
    std::get<Delay>(expected.masterEffects[0]).isOn = false;
    CHECK(editor.song() == expected);
    REQUIRE(editor.undo());
    std::get<Delay>(expected.masterEffects[0]).isOn = true;
    CHECK(editor.song() == expected);

    checkRefused(editor, set("master.effect.2.filter.cutoff", 910.0)); // Something else stands there.
    checkRefused(editor, set("master.effect.3.delay.volume", 12.0));   // Nothing stands there.
}

TEST_CASE("by hand, a control of another oscillator changes that one only, and needs one that has been on")
{
    Song song = songWithNotes();
    song.instruments[0].controls = {{"cutoff", 100.0}};
    song.instruments[0].otherOscillators[1] = {{"cutoff", 200.0}, {"oscillator", std::string("off")}};
    Editor editor(song);
    REQUIRE(editor.apply(setControl(ControlName::from("instrument.1.oscillator.3.cutoff").value(), 300.0)).ok());
    const Instrument& instrument = editor.song().instruments[0];
    CHECK(instrument.controls == song.instruments[0].controls);
    CHECK(instrument.otherOscillators[1] == ControlValues{{"cutoff", 300.0}, {"oscillator", std::string("off")}});
    checkRefused(editor, setControl(ControlName::from("instrument.1.oscillator.2.cutoff").value(), 300.0));
    checkRefused(editor, setControl(ControlName::from("instrument.9.oscillator.2.cutoff").value(), 300.0));
}

TEST_CASE("moving pumper Attack, Hold, Release or Shape returns to sliders while other settings keep the own curve")
{
    const PumperCurve curve = doublePumperCurve();
    const Pumper start{.customCurve = curve};
    for (const std::string setting : {"attack", "hold", "release", "shape"}) {
        CAPTURE(setting);
        Editor editor;
        REQUIRE(editor.apply(setEffect(3, start)).ok());
        const auto name = ControlName::from("effect.4.pumper." + setting).value();
        REQUIRE(editor.apply(setControl(name, 25.0)).ok());
        const auto& after = std::get<Pumper>(editor.song().effects[3]);
        CHECK_FALSE(after.customCurve.has_value());
        REQUIRE(editor.undo().has_value());
        CHECK(std::get<Pumper>(editor.song().effects[3]).customCurve == curve);
    }

    // Depth, Speed, Shift, Sidechain, Bass only, Sync, On and Mix all preserve the own curve.
    Editor editor;
    REQUIRE(editor.apply(setEffect(3, start)).ok());
    for (const auto& [setting, value] : std::vector<std::pair<std::string, ControlValue>>{{"depth", 90.0},
             {"speed_steps", 2.0}, {"shift", 15.0}, {"sidechain", 2.0}, {"bass_only", 140.0},
             {"sync", std::string("off")}, {"speed_hz", 3.5}, {"on", std::string("off")}}) {
        CAPTURE(setting);
        REQUIRE(editor.apply(setControl(ControlName::from("effect.4.pumper." + setting).value(), value)).ok());
        CHECK(std::get<Pumper>(editor.song().effects[3]).customCurve == curve);
    }
}

TEST_CASE("an automation point moves only its control and Undo restores both notes")
{
    Editor editor(songWithNotes(true));
    const auto volume = ControlName::from("track.5.volume").value();
    AutomationNote source = changing("track.5.volume", 20, true);
    source.changes["master.volume"] = 60.0;
    REQUIRE(editor.apply(setAutomationNote(0, {4, 1}, source)).ok());
    const auto destination = changing("master.volume", 80);
    REQUIRE(editor.apply(setAutomationNote(0, {4, 3}, destination)).ok());
    const auto before = editor.snapshot();
    REQUIRE(editor.apply(setAutomationPoint(0, {4, 3}, volume, 45.7, 1)).ok());
    CHECK(backOf(editor).at({4, 1}) == changing("master.volume", 60, true));
    auto expected = destination;
    expected.changes["track.5.volume"] = 46.0;
    CHECK(backOf(editor).at({4, 3}) == expected);
    REQUIRE(editor.undo());
    CHECK(editor.song() == *before);
}

TEST_CASE("an automation point can create a note and refuses invalid or full destinations atomically")
{
    Editor editor(songWithNotes());
    const auto volume = ControlName::from("master.volume").value();
    REQUIRE(editor.apply(setAutomationPoint(0, {0, 1}, volume, 25.0)).ok());
    CHECK(backOf(editor).at({0, 1}) == changing("master.volume", 25));
    AutomationNote full;
    for (int i = 0; i < mostChangesInNote; ++i)
        full.changes["later." + std::to_string(i)] = 1.0;
    REQUIRE(editor.apply(setAutomationNote(0, {0, 2}, full)).ok());
    checkRefused(editor, setAutomationPoint(0, {0, 2}, volume, 40.0, 1));
    checkRefused(editor, setAutomationPoint(0, {0, 3}, volume, 101.0, 1));
    checkRefused(editor, setAutomationPoint(0, {0, 3}, volume, 40.0, 4));
    REQUIRE(editor.apply(setAutomationPoint(0, {0, 3}, volume, 40.0, 1)).ok());
    CHECK_FALSE(backOf(editor).contains({0, 1}));
    CHECK(backOf(editor).at({0, 3}) == changing("master.volume", 40));
}
