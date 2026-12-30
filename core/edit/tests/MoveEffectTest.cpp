// An effect moves to another place, or changes places with another one. Places count as in Racks.h.

#include "core/edit/AutomationCommands.h"
#include "core/edit/Editor.h"
#include "core/edit/MoveEffect.h"
#include "core/edit/SongCommands.h"
#include "core/model/EffectControls.h"
#include "core/model/Racks.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <string>
#include <utility>
#include <vector>

using namespace iconsequence;

namespace {

constexpr int fx(int number)
{
    return firstPlaceOf(Rack::tracks) + number - 1;
}

constexpr int onMaster(int number)
{
    return firstPlaceOf(Rack::master) + number - 1;
}

/// Of the four tracks in this row. Both numbers count from 1.
constexpr int onStrip(int row, int number)
{
    return firstPlaceOf(rackOfGroup(row - 1)) + number - 1;
}

constexpr Compressor listening{.sidechain = CompressorSidechain{13}, .isOn = false};
constexpr Compressor squeezed{.threshold = CompressorThreshold{-30},
    .mix = CompressorMix{60},
    .sidechain = listening.sidechain, // A preset does not change it.
    .bassCut = CompressorBassCut{120},
    .autoGain = true,
    .isOn = false};
constexpr Reverb hall{.length = ReverbLength{4000}};

Song songWithout(std::vector<int> places)
{
    Song song = songWithFourPatterns();
    for (const int place : places)
        effectAt(song, place) = NoEffect{};
    return song;
}

bool isSame(const Song& one, const Song& other)
{
    return one == other && haveSameIdentities(one, other);
}

void checkUndoneAtOnce(Editor& editor, const Song& before)
{
    CHECK(editor.undo()->label == "Move effect");
    CHECK(isSame(editor.song(), before));
    CHECK(editor.song().effectIdentities.value == before.effectIdentities.value);
}

void checkRefused(const Song& song, int from, int to, const std::string& why)
{
    const Status status = checkEffectMove(song, from, to);
    REQUIRE_FALSE(status.ok());
    CHECK(status.error().message == why);
    Editor editor{song};
    CHECK_FALSE(editor.apply(moveEffect(from, to)).ok());
    CHECK(isSame(editor.song(), song));
}

using Names = std::vector<std::string>;

/// The first of these gets the value 1, the next one 2, and so on.
AutomationNote changing(const Names& names)
{
    AutomationNote note{.glide = true};
    for (const std::string& name : names)
        note.changes.emplace(name, static_cast<double>(note.changes.size() + 1));
    return note;
}

const Automation& automationIn(const Song& song, int column, int row)
{
    return song.findPattern(song.order.at(column).at(row).value())->automation;
}

} // namespace

TEST_CASE("Vinyl keeps one Mix on a strip and Master, and Undo restores the previous pedal")
{
    for (const int place : {onStrip(1, 1), onMaster(2)}) {
        Editor a{songWithout({place})};
        REQUIRE(a.apply(setEffectAt(place, Vinyl{.mix = VinylMix{42}})).ok());
        Editor b{a.song()};
        REQUIRE(rowMixOf(effectAt(b.song(), place)) == 42);
        REQUIRE(b.apply(setControl(ControlName::ofEffect(place, "vinyl", "mix"), 17.0)).ok());
        CHECK(std::get<Vinyl>(effectAt(b.song(), place)).mix == VinylMix{17});
        CHECK(rowMixOf(effectAt(a.song(), place)) == 42);
        REQUIRE(b.apply(moveEffect(place, fx(2))).ok());
        CHECK(rowMixOf(effectAt(b.song(), fx(2))) == 17);
        REQUIRE(b.undo());
        REQUIRE(b.undo());
        CHECK(b.song() == a.song());
    }
}

TEST_CASE("Vinyl automation copies between songs and undoes independently")
{
    Song source = songWithFourPatterns();
    AutomationNote note{.glide = true};
    note.changes = {{"effect.1.vinyl.year", 1930.0}, {"effect.1.vinyl.stop", "on"}};
    source.patterns.front().automation[{0, 0}] = note;
    Editor other{songWithFourPatterns()};
    const Song before = other.song();
    REQUIRE(other.apply(pasteAsCopies(copyPlaces(source, 0, 1), 0)).ok());
    const auto copy = copyPlaces(other.song(), 0, 1);
    REQUIRE_FALSE(copy.patterns.empty());
    CHECK(copy.patterns.front().automation == source.patterns.front().automation);
    REQUIRE(other.undo());
    CHECK(other.song() == before);
}

TEST_CASE("an effect moves from any rack to an empty place in any other with all that it has, and Undo takes it back")
{
    for (const Rack one : allRacks)
        for (const Rack other : allRacks) {
            const int from = firstPlaceOf(one) + placesIn(one) - 1;
            const int to = firstPlaceOf(other) + 1;
            CAPTURE(from);
            CAPTURE(to);
            Editor editor{songWithout({from, to})};
            const Identity preset;
            REQUIRE(editor.apply(setEffectAt(from, listening)).ok());
            REQUIRE(editor.apply(chooseEffectPreset(from, squeezed, preset)).ok());
            const Song before = editor.song();

            CHECK(checkEffectMove(before, from, to).ok());
            REQUIRE(editor.apply(moveEffect(from, to)).ok());
            Song expected = before;
            effectAt(expected, from) = NoEffect{};
            effectAt(expected, to) = squeezed;
            CHECK(editor.song() == expected);
            CHECK(editor.song().effectPresets.value.at(from) == std::nullopt);
            CHECK(editor.song().effectPresets.value.at(to) == preset);
            CHECK(editor.song().effectIdentities.value.at(to) == before.effectIdentities.value.at(from));
            checkUndoneAtOnce(editor, before);
        }
}

TEST_CASE("an effect that is dropped on another one changes places with it")
{
    for (const auto& [from, to] : {std::pair(fx(2), fx(5)), {fx(8), onMaster(1)}, {onStrip(4, 1), fx(1)},
             {onMaster(4), onStrip(2, 3)}, {onStrip(1, 1), onStrip(3, 4)}}) {
        CAPTURE(from);
        CAPTURE(to);
        Editor editor{songWithout({from, to})};
        const Identity ofOne, ofOther;
        REQUIRE(editor.apply(setEffectAt(from, listening)).ok());
        REQUIRE(editor.apply(chooseEffectPreset(from, squeezed, ofOne)).ok());
        REQUIRE(editor.apply(setEffectAt(to, Reverb{})).ok());
        REQUIRE(editor.apply(chooseEffectPreset(to, hall, ofOther)).ok());
        const Song before = editor.song();

        CHECK(checkEffectMove(before, from, to).ok());
        REQUIRE(editor.apply(moveEffect(from, to)).ok());
        Song expected = before;
        effectAt(expected, from) = hall;
        effectAt(expected, to) = squeezed;
        CHECK(editor.song() == expected);
        CHECK(editor.song().effectPresets.value.at(from) == ofOther);
        CHECK(editor.song().effectPresets.value.at(to) == ofOne);
        checkUndoneAtOnce(editor, before);
    }
}

TEST_CASE("the amounts of the tracks go along inside FX 1 to 8, and stay where they are for any other rack")
{
    Song before = songWithout({fx(2), fx(5), fx(6), onMaster(2)});
    effectAt(before, fx(2)) = squeezed;
    effectAt(before, fx(5)) = hall;
    for (int track = 0; track < trackCount; ++track) {
        before.tracks.at(track).sends.at(fx(2)) = Volume{track};
        before.tracks.at(track).sends.at(fx(5)) = Volume{100 - track};
    }
    Editor editor{before};
    const auto amounts = [&](int place) {
        std::vector<int> all;
        for (const TrackSettings& track : editor.song().tracks)
            all.push_back(track.sends.at(place).value());
        return all;
    };
    const std::vector<int> none(trackCount), ofTwo = amounts(fx(2)), ofFive = amounts(fx(5));

    SUBCASE("to an empty place")
    {
        REQUIRE(editor.apply(moveEffect(fx(2), fx(6))).ok());
        CHECK(amounts(fx(2)) == none);
        CHECK(amounts(fx(6)) == ofTwo);
        CHECK(amounts(fx(5)) == ofFive);
    }
    SUBCASE("in a swap")
    {
        REQUIRE(editor.apply(moveEffect(fx(2), fx(5))).ok());
        CHECK(amounts(fx(2)) == ofFive);
        CHECK(amounts(fx(5)) == ofTwo);
    }
    SUBCASE("to Master, and what comes from there to a place without amounts begins at 0")
    {
        REQUIRE(editor.apply(moveEffect(fx(2), onMaster(2))).ok());
        CHECK(amounts(fx(2)) == ofTwo);
        REQUIRE(editor.apply(moveEffect(onMaster(2), fx(6))).ok());
        CHECK(amounts(fx(6)) == none);
        editor.undo();
    }
    SUBCASE("in a swap with one of Master, which takes them over")
    {
        REQUIRE(editor.apply(setEffectAt(onMaster(2), Delay{})).ok());
        REQUIRE(editor.apply(moveEffect(onMaster(2), fx(5))).ok());
        CHECK(effectAt(editor.song(), fx(5)) == Effect{Delay{}});
        CHECK(amounts(fx(5)) == ofFive);
        editor.undo();
    }
    editor.undo();
    CHECK(editor.song() == before);
}

TEST_CASE("a Maximizer cannot come into FX 1 to 8, also not in a swap, but anywhere else")
{
    Song song = songWithout({fx(3), onMaster(2), onStrip(2, 1)});
    effectAt(song, onMaster(2)) = Maximizer{};
    const std::string why = "A Maximizer cannot stand in FX 1 to FX 8.";
    checkRefused(song, onMaster(2), fx(3), why);
    effectAt(song, fx(3)) = hall;
    checkRefused(song, onMaster(2), fx(3), why);
    checkRefused(song, fx(3), onMaster(2), why);

    Editor editor{song};
    REQUIRE(editor.apply(moveEffect(onMaster(2), onStrip(2, 1))).ok());
    CHECK(effectAt(editor.song(), onStrip(2, 1)) == Effect{Maximizer{}});
}

TEST_CASE("an empty place and one that does not exist have nothing to move, and its own place changes nothing")
{
    Song song = songWithout({fx(3), fx(4)});
    effectAt(song, fx(3)) = hall;
    checkRefused(song, fx(4), fx(3), "There is no effect in this place.");
    for (const int noPlace : {-1, allEffectPlaceCount}) {
        checkRefused(song, noPlace, fx(3), "There is no such place for an effect.");
        checkRefused(song, fx(3), noPlace, "There is no such place for an effect.");
    }
    Editor editor{song};
    CHECK(checkEffectMove(song, fx(3), fx(3)).ok());
    REQUIRE(editor.apply(moveEffect(fx(3), fx(3))).ok());
    CHECK_FALSE(editor.undo().has_value());
}

TEST_CASE("automation notes in all patterns go on changing the effect that has moved, and moving back undoes it")
{
    struct Case {
        int from, to;
        Names before, after;
    };
    // What still stands there for an effect that is gone goes to the other place, or it would change the one that comes.
    const std::vector<Case> cases{
        {fx(2), fx(5),
            {"effect.2.filter.cutoff", "effect.2.filter.on", "effect.5.filter.cutoff", "effect.5.newer.what",
                "track.7.send_2", "track.7.send_5", "own_track.2.send_2"},
            {"effect.5.filter.cutoff", "effect.5.filter.on", "effect.2.filter.cutoff", "effect.2.newer.what",
                "track.7.send_5", "track.7.send_2", "own_track.2.send_5"}},
        {fx(2), onMaster(3), {"effect.2.eq.band.2.gain", "master.effect.3.delay.on", "track.7.send_2"},
            {"master.effect.3.eq.band.2.gain", "effect.2.delay.on", "track.7.send_2"}},
        {onMaster(1), onStrip(2, 4), {"master.effect.1.filter.cutoff", "group.2.effect.4.filter.cutoff"},
            {"group.2.effect.4.filter.cutoff", "master.effect.1.filter.cutoff"}},
        {onStrip(3, 1), onStrip(4, 1), {"group.3.effect.1.gate.on"}, {"group.4.effect.1.gate.on"}},
        {fx(2), fx(5),
            {"effect.3.filter.cutoff", "master.effect.2.filter.cutoff", "track.7.volume", "instrument.2.cutoff",
                "master.volume", "something newer"},
            {"effect.3.filter.cutoff", "master.effect.2.filter.cutoff", "track.7.volume", "instrument.2.cutoff",
                "master.volume", "something newer"}},
    };
    for (const auto& [from, to, namesBefore, namesAfter] : cases) {
        CAPTURE(from);
        CAPTURE(to);
        CAPTURE(namesBefore.front());
        Song before = songWithout({from, to});
        effectAt(before, from) = TrackFilter{};
        const Automation automation{{{0, 4}, changing(namesBefore)}};
        before.findPattern(patternWithNumber(0))->automation = automation;
        before.findPattern(patternWithNumber(3))->automation = automation;
        before.patterns.push_back({.id = patternWithNumber(9), .automation = automation}); // It stands nowhere.
        Editor editor{before};
        REQUIRE(editor.apply(moveEffect(from, to)).ok());
        for (const int number : {0, 3, 9})
            CHECK(editor.song().findPattern(patternWithNumber(number))->automation
                == Automation{{{0, 4}, changing(namesAfter)}});
        CHECK(editor.song().patterns.size() == before.patterns.size());

        REQUIRE(editor.apply(moveEffect(to, from)).ok());
        CHECK(isSame(editor.song(), before));
        editor.undo();
        checkUndoneAtOnce(editor, before);
    }
}

TEST_CASE("with Instrument Track Lock Mode, the note of a pattern in one row follows an effect of its own four tracks")
{
    Song before = songWithout({onStrip(2, 1), onStrip(2, 3), onMaster(2)});
    while (before.instruments.size() < trackCount)
        before.instruments.emplace_back(before.instruments.front()).sound = Identity();
    before.trackLock = true;
    effectAt(before, onStrip(2, 1)) = TrackFilter{};
    const auto noteWith = [](const std::string& name) { return Automation{{{1, 8}, changing({name})}}; };
    before.findPattern(patternWithNumber(1))->automation = noteWith("own_group.effect.1.filter.cutoff");
    Editor editor{before};

    REQUIRE(editor.apply(moveEffect(onStrip(2, 1), onStrip(2, 3))).ok());
    CHECK(automationIn(editor.song(), 0, 1) == noteWith("own_group.effect.3.filter.cutoff"));
    REQUIRE(editor.apply(moveEffect(onStrip(2, 3), onMaster(2))).ok());
    CHECK(automationIn(editor.song(), 0, 1) == noteWith("master.effect.2.filter.cutoff"));
    REQUIRE(editor.apply(moveEffect(onMaster(2), onStrip(2, 1))).ok());
    CHECK(isSame(editor.song(), before));
}

TEST_CASE("a pattern in several rows gets a copy for the row whose effect moves, and keeps its number in the others")
{
    Song before = songWithout({onStrip(2, 1), onMaster(2), fx(4), fx(6)});
    effectAt(before, onStrip(2, 1)) = TrackFilter{};
    effectAt(before, fx(4)) = hall;
    const PatternId shared = patternWithNumber(0);
    const auto noteWith = [](const Names& names) { return Automation{{{1, 8}, changing(names)}}; };
    before.findPattern(shared)->at({2, 3}) = Note{.pitch = Pitch{50}};
    before.findPattern(shared)->automation = noteWith({"own_group.effect.1.filter.cutoff", "own_track.1.send_4"});
    before.order.push_back(before.order.front());
    before.order.back().identity = Identity();
    for (Column& column : before.order)
        column.at(1) = column.at(2) = shared;
    Editor editor{before};

    SUBCASE("only when it changes that effect")
    {
        REQUIRE(editor.apply(moveEffect(fx(4), fx(6))).ok());
        CHECK(editor.song().order == before.order);
        CHECK(automationIn(editor.song(), 1, 2)
            == noteWith({"own_group.effect.1.filter.cutoff", "own_track.1.send_6"}));
    }
    SUBCASE("which has the same notes")
    {
        REQUIRE(editor.apply(moveEffect(onStrip(2, 1), onMaster(2))).ok());
        const Song& song = editor.song();
        for (const int column : {0, 1}) {
            CHECK(song.order.at(column).at(0) == shared);
            CHECK(song.order.at(column).at(2) == shared);
            CHECK(automationIn(song, column, 1) == noteWith({"master.effect.2.filter.cutoff", "own_track.1.send_4"}));
        }
        CHECK(song.findPattern(shared)->automation == before.findPattern(shared)->automation);
        CHECK(song.order.at(0).at(1) == song.order.at(1).at(1));
        CHECK(song.findPattern(*song.order.at(0).at(1))->slots == song.findPattern(shared)->slots);
    }
    checkUndoneAtOnce(editor, before);
}

TEST_CASE("moving a mixable effect keeps its Mix between strips and Master, resets it into FX 1-8, and presets keep it")
{
    const TrackFilter halfWet{.cutoff = Cutoff{900}, .mix = EffectMix{45}};
    const TrackFilter presetFilter{.cutoff = Cutoff{2400}, .mix = EffectMix{100}};

    // Strip to Master keeps Mix; Master to another strip keeps Mix.
    Editor editor{songWithout({onStrip(1, 1), onMaster(2), onStrip(3, 2), fx(2)})};
    REQUIRE(editor.apply(setEffectAt(onStrip(1, 1), halfWet)).ok());
    REQUIRE(editor.apply(moveEffect(onStrip(1, 1), onMaster(2))).ok());
    CHECK(rowMixOf(effectAt(editor.song(), onMaster(2))) == 45);
    REQUIRE(editor.apply(moveEffect(onMaster(2), onStrip(3, 2))).ok());
    CHECK(rowMixOf(effectAt(editor.song(), onStrip(3, 2))) == 45);

    // Choosing a preset preserves row Mix on non-Compressor effects and Undo restores cleanly.
    const Identity presetId;
    REQUIRE(editor.apply(chooseEffectPreset(onStrip(3, 2), presetFilter, presetId)).ok());
    const auto& afterPreset = std::get<TrackFilter>(effectAt(editor.song(), onStrip(3, 2)));
    CHECK(afterPreset.cutoff == Cutoff{2400});
    CHECK(afterPreset.mix == EffectMix{45});
    REQUIRE(editor.undo().has_value());
    CHECK(std::get<TrackFilter>(effectAt(editor.song(), onStrip(3, 2))).cutoff == Cutoff{900});
    CHECK(std::get<TrackFilter>(effectAt(editor.song(), onStrip(3, 2))).mix == EffectMix{45});

    // Moving into FX 1-8 resets non-Compressor Mix to 100%, and Undo brings back 45%.
    const Song beforeFxMove = editor.song();
    REQUIRE(editor.apply(moveEffect(onStrip(3, 2), fx(2))).ok());
    CHECK(rowMixOf(effectAt(editor.song(), fx(2))) == 100);
    checkUndoneAtOnce(editor, beforeFxMove);

    // Effects with their own Mix keep it when moved into FX 1-8.
    REQUIRE(editor.apply(setEffectAt(onMaster(1), Compressor{.mix = CompressorMix{60}})).ok());
    REQUIRE(editor.apply(moveEffect(onMaster(1), fx(2))).ok());
    CHECK(std::get<Compressor>(effectAt(editor.song(), fx(2))).mix == CompressorMix{60});

    // Flanger keeps its own Flanger::mix across strips, Master, FX 1-8, presets, and Undo.
    const Flanger halfFlange{.mix = FlangerMix{40}, .throughZero = true};
    REQUIRE(editor.apply(setEffectAt(onStrip(1, 0), halfFlange)).ok());
    CHECK(rowMixOf(effectAt(editor.song(), onStrip(1, 0))) == 40);
    REQUIRE(editor.apply(moveEffect(onStrip(1, 0), onMaster(0))).ok());
    CHECK(rowMixOf(effectAt(editor.song(), onMaster(0))) == 40);
    REQUIRE(editor.apply(moveEffect(onMaster(0), fx(3))).ok());
    CHECK(std::get<Flanger>(effectAt(editor.song(), fx(3))).mix == FlangerMix{40});
    const Flanger presetFlange{.depth = FlangerDepth{90}, .mix = FlangerMix{65}};
    REQUIRE(editor.apply(chooseEffectPreset(fx(3), presetFlange, Identity{})).ok());
    CHECK(std::get<Flanger>(effectAt(editor.song(), fx(3))).mix == FlangerMix{65});
    REQUIRE(editor.undo().has_value());
    CHECK(std::get<Flanger>(effectAt(editor.song(), fx(3))).mix == FlangerMix{40});

    REQUIRE(editor.apply(setEffectAt(onMaster(1), RingMod{.frequency = RingModFrequency{440}, .mix = RingModMix{35}}))
                .ok());
    REQUIRE(editor.apply(moveEffect(onMaster(1), onStrip(1, 2))).ok());
    CHECK(rowMixOf(effectAt(editor.song(), onStrip(1, 2))) == 35);
    const Song beforeRingPreset = editor.song();
    REQUIRE(editor.apply(chooseEffectPreset(onStrip(1, 2), RingMod{.mix = RingModMix{80}}, Identity{})).ok());
    CHECK(rowMixOf(effectAt(editor.song(), onStrip(1, 2))) == 80);
    REQUIRE(editor.undo().has_value());
    CHECK(editor.song() == beforeRingPreset);
    REQUIRE(editor.apply(moveEffect(onStrip(1, 2), fx(2))).ok());
    CHECK(std::get<RingMod>(effectAt(editor.song(), fx(2))).mix == RingModMix{35});

    REQUIRE(editor.apply(setEffectAt(onStrip(1, 1), Chorus{.mix = ChorusMix{85}})).ok());
    REQUIRE(editor.apply(moveEffect(onStrip(1, 1), onMaster(2))).ok());
    CHECK(rowMixOf(effectAt(editor.song(), onMaster(2))) == 85);
    const Song beforeChorusPreset = editor.song();
    const Identity chorusPresetId;
    const Chorus vibrato{.voices = ChorusVoices{1}, .mix = ChorusMix{100}};
    REQUIRE(editor.apply(chooseEffectPreset(onMaster(2), vibrato, chorusPresetId)).ok());
    CHECK(std::get<Chorus>(effectAt(editor.song(), onMaster(2))).mix == ChorusMix{100});
    REQUIRE(editor.undo().has_value());
    CHECK(editor.song() == beforeChorusPreset);
    REQUIRE(editor.apply(moveEffect(onMaster(2), fx(2))).ok());
    CHECK(std::get<Chorus>(effectAt(editor.song(), fx(2))).mix == ChorusMix{85});
}

TEST_CASE("ring mod row Mix edits the pedal in the copied song and Undo belongs to that song")
{
    const auto index = findEffectControl("ring_mod", "mix");
    REQUIRE(index.has_value());
    const EffectControl& mix = effectControls()[*index];
    for (const int place : {onStrip(2, 1), onMaster(2)}) {
        Editor editor{songWithout({place})};
        const RingMod bell{.transpose = RingModTranspose{7}, .followNotes = true, .mix = RingModMix{35}};
        REQUIRE(editor.apply(setEffectAt(place, bell)).ok());
        EditedSong other{editor.song()};
        editor.swapSong(other);
        Effect copy = effectAt(editor.song(), place);
        REQUIRE(rowMixOf(copy) == 35);
        mix.write(copy, 80);
        REQUIRE(editor.apply(setEffectAt(place, copy)).ok());
        CHECK(std::get<RingMod>(effectAt(editor.song(), place)).mix == RingModMix{80});
        editor.swapSong(other);
        CHECK(effectAt(editor.song(), place) == Effect{bell});
        editor.swapSong(other);
        CHECK(rowMixOf(effectAt(editor.song(), place)) == 80);
        REQUIRE(editor.undo().has_value());
        CHECK(effectAt(editor.song(), place) == Effect{bell});
    }
}

TEST_CASE("the strip and Master Mix boxes edit the same Chorus setting in each copy of a song")
{
    int place = onMaster(1);
    std::string name = "master.effect.1.chorus.mix";
    SUBCASE("Master") {}
    SUBCASE("strip")
    {
        place = onStrip(1, 1);
        name = "group.1.effect.1.chorus.mix";
    }
    Editor a{songWithout({place})};
    REQUIRE(a.apply(setEffectAt(place, Chorus{.warm = true, .mix = ChorusMix{85}})).ok());
    Editor b{a.song()};
    REQUIRE(rowMixOf(effectAt(b.song(), place)) == 85);
    REQUIRE(b.apply(setControl(ControlName::from(name).value(), 30.0)).ok());
    CHECK(std::get<Chorus>(effectAt(b.song(), place)).mix == ChorusMix{30});
    CHECK(rowMixOf(effectAt(a.song(), place)) == 85);
    REQUIRE(b.undo().has_value());
    CHECK(b.song() == a.song());
}

TEST_CASE("Tiny speaker edits on the B copy leave A alone and Undo restores the settings")
{
    Editor a{songWithout({onMaster(2)})};
    const TinySpeaker toy{.speaker = TinySpeaker::Speaker::toy, .battery{13}, .mix{58}};
    REQUIRE(a.apply(setEffectAt(onMaster(2), toy)).ok());
    Editor b{a.song()};
    REQUIRE(b.apply(setEffectAt(onMaster(2), TinySpeaker{})).ok());
    CHECK(std::get<TinySpeaker>(a.song().masterEffects[1]) == toy);
    CHECK(std::get<TinySpeaker>(b.song().masterEffects[1]) == TinySpeaker{});
    REQUIRE(b.undo());
    CHECK(isSame(b.song(), a.song()));
}
