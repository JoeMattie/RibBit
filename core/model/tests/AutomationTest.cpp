#include "core/model/Racks.h"
#include "core/model/Song.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <limits>
#include <string>
#include <vector>

using namespace iconsequence;
using Owner = ControlName::Owner;

namespace {

AutomationNote noteWith(int changes)
{
    AutomationNote note;
    for (int number = 0; number < changes; ++number)
        note.changes["later." + std::to_string(number)] = 1.0;
    return note;
}

} // namespace

TEST_CASE("the name of a control says whose it is, and is written back as it was")
{
    const auto check = [](const std::string& text, const ControlName& expected) {
        CAPTURE(text);
        CHECK(ControlName::from(text) == expected);
        CHECK(expected.text() == text);
    };
    check("instrument.6.cutoff", {Owner::instrument, 6, "cutoff"});
    check("instrument.99.lfo_steps", {Owner::instrument, 99, "lfo_steps"});
    check("track.16.volume", {Owner::track, 16, "volume"});
    check("master.volume", {Owner::master, 0, "volume"});
    check("own_instrument.4.pan", {Owner::ownInstrument, 4, "pan"});
    check("own_track.1.mute", {Owner::ownTrack, 1, "mute"});
    check("track.3.send_5", {Owner::track, 3, "send_5"});
    check("group.4.volume", {Owner::trackGroup, 4, "volume"});
    check("own_group.solo", {Owner::ownTrackGroup, 0, "solo"});
    check("effect.8.filter.cutoff", {Owner::effect, 8, "cutoff", 1, "filter"});
    check("effect.1.later_kind.depth", {Owner::effect, 1, "depth", 1, "later_kind"});
    check("effect.4.eq.band.2.gain", {Owner::effect, 4, "band.2.gain", 1, "eq"});
    check("effect.1.delay.a.b", {Owner::effect, 1, "a.b", 1, "delay"});
    check("master.effect.4.maximizer.loudness", {Owner::masterEffect, 4, "loudness", 1, "maximizer"});
    check("master.effect.1.eq.band.2.gain", {Owner::masterEffect, 1, "band.2.gain", 1, "eq"});
    check("group.3.effect.4.maximizer.loudness", {Owner::groupEffect, 4, "loudness", 1, "maximizer", 3});
    check("group.1.effect.2.eq.band.2.gain", {Owner::groupEffect, 2, "band.2.gain", 1, "eq", 1});
    check("own_group.effect.2.eq.band.2.gain", {Owner::ownGroupEffect, 2, "band.2.gain", 1, "eq"});
    check("own_group.effect.1.later_kind.depth", {Owner::ownGroupEffect, 1, "depth", 1, "later_kind"});
    check("instrument.6.oscillator.2.cutoff", {Owner::instrument, 6, "cutoff", 2});
    check("own_instrument.4.oscillator.4.pan", {Owner::ownInstrument, 4, "pan", 4});
}

TEST_CASE("a name of another form is not one that this app knows")
{
    for (const char* text : {"", "cutoff", "instrument", "instrument.", "instrument.6", "instrument.6.", "instrument..cutoff",
             "instrument.0.cutoff", "instrument.100.cutoff", "instrument.-1.cutoff", "instrument.+6.cutoff",
             "instrument.06.cutoff", "instrument. 6.cutoff", "instrument.6 .cutoff", "instrument.99999999999.cutoff",
             "Instrument.6.cutoff", "track.0.volume", "track.17.volume", "track.3.send.1", "master.", "master.1.volume",
             "own_track.5.volume", "own_instrument.0.cutoff", "effect.9.delay.repeats", "effect.0.delay.repeats",
             "effect.1.repeats", "effect.1..repeats", "effect.1.delay.", "effect.1.eq.band.", "effect.1.eq..gain",
             "effect.1.eq.band..gain", "own_effect.1.eq.band.2.gain", "master.effect.0.eq.on", "master.effect.9.eq.on",
             "master.effect.01.eq.on", "master.effect.1.on", "master.effect.eq.on", "master.effect.",
             "instrument.6.oscillator.1.cutoff", "instrument.6.oscillator.5.cutoff",
             "instrument.6.oscillator.02.cutoff", "instrument.6.oscillator.2", "instrument.6.oscillator.2.",
             "instrument.6.oscillator.2.a.b", "instrument.6.oscillator.2.roll",
             "track.3.oscillator.2.volume", "master.oscillator.2.volume",
             "group.0.effect.1.eq.on", "group.5.effect.1.eq.on", "group.1.effect.0.eq.on", "group.1.effect.9.eq.on",
             "group.1.effect.01.eq.on", "group.01.effect.1.eq.on", "group.1.effect.1.on", "group.1.effect.eq.on",
             "group.1.effect.", "group.effect.1.eq.on", "own_group.effect.0.eq.on",
             "own_group.effect.9.eq.on", "own_group.effect.1.on", "own_group.effect.", "own_group.1.effect.1.eq.on",
             "group.0.volume", "group.5.volume", "group.volume", "own_group.1.volume", "own_group.", "own_group.send.1",
             "instrument.6.chord", "own_instrument.2.roll", "instrument.6.wave_start"}) {
        CAPTURE(text);
        CHECK(ControlName::from(text) == std::nullopt);
    }
}

TEST_CASE("the own name of four tracks together means those of the row that the pattern plays in")
{
    const ControlName own{Owner::ownTrackGroup, 0, "mute"};
    CHECK(own.isOwn());
    for (int row = 0; row < rowCount; ++row) {
        CAPTURE(row);
        const ControlName inRow{Owner::trackGroup, row + 1, "mute"};
        CHECK(own.inRow(row) == inRow);
        CHECK_FALSE(inRow.isOwn());
        for (int other = 0; other < rowCount; ++other) {
            CHECK(inRow.inRow(other) == inRow);
            CHECK(inRow.ownOf(other) == (other == row ? own : inRow));
        }
    }
}

TEST_CASE("the own name of an effect of four tracks means that of the row that the pattern plays in")
{
    const ControlName own{Owner::ownGroupEffect, 3, "band.2.gain", 1, "eq"};
    CHECK(own.isOwn());
    CHECK(own.isOfEffect());
    CHECK(own.placeOfEffect() == std::nullopt);
    for (int row = 0; row < rowCount; ++row) {
        CAPTURE(row);
        const ControlName inRow = own.inRow(row);
        CHECK(inRow.text() == "group." + std::to_string(row + 1) + ".effect.3.eq.band.2.gain");
        CHECK(inRow.placeOfEffect() == firstPlaceOf(rackOfGroup(row)) + 2);
        CHECK_FALSE(inRow.isOwn());
        for (int other = 0; other < rowCount; ++other) {
            CHECK(inRow.inRow(other) == inRow);
            CHECK(inRow.ownOf(other) == (other == row ? own : inRow));
        }
    }
}

TEST_CASE("a send is called by the number of its place on screen, and by nothing else")
{
    CHECK(nameOfSend(0) == "send_1");
    for (int place = 0; place < effectPlaceCount; ++place)
        CHECK(placeOfSend(nameOfSend(place)) == place);
    for (const char* text : {"", "send", "send_", "send_0", "send_9", "send_05", "send_1 ", "volume"}) {
        CAPTURE(text);
        CHECK(placeOfSend(text) == std::nullopt);
    }
}

TEST_CASE("an own name means the track of the row that the pattern plays in, and the instrument with its number")
{
    const ControlName cutoff{Owner::ownInstrument, 2, "cutoff"};
    const ControlName volume{Owner::ownTrack, 4, "volume"};
    CHECK(cutoff.inRow(0).text() == "instrument.2.cutoff");
    CHECK(cutoff.inRow(3).text() == "instrument.14.cutoff");
    CHECK(volume.inRow(1).text() == "track.8.volume");
    const ControlName third{Owner::ownInstrument, 2, "cutoff", 3};
    CHECK(third.inRow(3).text() == "instrument.14.oscillator.3.cutoff");
    CHECK(third.inRow(3).ownOf(3) == third);
    for (int row = 0; row < rowCount; ++row) {
        CHECK(cutoff.inRow(row).ownOf(row) == cutoff);
        CHECK(volume.inRow(row).ownOf(row) == volume);
    }
    // What belongs to another row, or to none, stays.
    for (const char* text : {"instrument.5.cutoff", "instrument.99.cutoff", "track.9.mute", "master.volume",
             "effect.2.delay.volume", "master.effect.2.delay.volume"}) {
        CAPTURE(text);
        const ControlName name = ControlName::from(text).value();
        CHECK(name.ownOf(0) == name);
        CHECK(name.inRow(2) == name);
    }
}

TEST_CASE("automation notes play step by step, and on the same step from the top track down")
{
    Pattern pattern;
    for (const SlotPosition position : {SlotPosition{0, 9}, {3, 2}, {1, 2}, {2, 0}})
        pattern.automation[position] = {};
    std::vector<SlotPosition> order;
    for (const auto& [position, note] : pattern.automation)
        order.push_back(position);
    CHECK(order == std::vector<SlotPosition>{{2, 0}, {1, 2}, {3, 2}, {0, 9}});
}

TEST_CASE("a pattern with an automation note is another one, and not an empty one")
{
    Pattern pattern;
    CHECK(isEmpty(pattern));
    const Pattern before = pattern;
    pattern.automation[{1, 5}] = {}; // Also while it changes nothing yet.
    CHECK_FALSE(isEmpty(pattern));
    CHECK_FALSE(pattern == before);
    const Pattern placed = pattern;
    pattern.automation[{1, 5}].changes["master.volume"] = 50.0;
    CHECK_FALSE(pattern == placed);
    pattern.automation.clear();
    CHECK(pattern == before);
    pattern.at({0, 0}) = Stop{};
    CHECK_FALSE(isEmpty(pattern));
}

TEST_CASE("a song says when it has too much automation, or some that is not right")
{
    Song song = songWithFourPatterns();
    Automation& automation = song.patterns.front().automation;

    SUBCASE("changes in one note")
    {
        automation[{0, 0}] = noteWith(mostChangesInNote);
        CHECK(findProblem(song) == std::nullopt);
        automation[{0, 0}] = noteWith(mostChangesInNote + 1);
        CHECK(findProblem(song) == "An automation note can have 200 changes at most.");
    }
    SUBCASE("notes and changes in the whole song")
    {
        const auto fill = [&](int count, const AutomationNote& note) {
            const int perPattern = tracksInPattern * stepCount;
            for (int added = 0; added < count; ++added) {
                const int number = 10 + added / perPattern;
                Pattern* pattern = song.findPattern(patternWithNumber(number));
                if (!pattern)
                    pattern = &song.patterns.emplace_back(Pattern{.id = patternWithNumber(number)});
                pattern->automation[{added % tracksInPattern, added / tracksInPattern % stepCount}] = note;
            }
        };
        fill(mostAutomationNotes, {});
        CHECK(findProblem(song) == std::nullopt);
        song.patterns.front().automation[{0, 0}] = {};
        CHECK(findProblem(song) == "A song can have 20000 automation notes at most.");
        song.patterns.front().automation.clear();
        fill(mostAutomationChanges / mostChangesInNote, noteWith(mostChangesInNote));
        CHECK(findProblem(song) == std::nullopt);
        song.patterns.back().automation.begin()->second = noteWith(1);
        CHECK(findProblem(song) == "A song can have 50000 changes in its automation notes at most.");
    }
    SUBCASE("a place outside the pattern")
    {
        for (const SlotPosition outside : {SlotPosition{-1, 0}, {tracksInPattern, 0}, {0, -1}, {0, stepCount}}) {
            automation = {{outside, {}}};
            CHECK(findProblem(song) == "An automation note stands outside its pattern.");
        }
    }
    SUBCASE("a value that is no number")
    {
        automation[{0, 0}].changes["master.volume"] = std::numeric_limits<double>::quiet_NaN();
        CHECK(findProblem(song) == "The change of \"master.volume\" in an automation note is not a number.");
    }
}

TEST_CASE("a setting of an effect has the name of its place, whichever rack that is in")
{
    const auto cutoffIn = [](int place) { return ControlName::ofEffect(place, "filter", "cutoff"); };
    CHECK(cutoffIn(0).text() == "effect.1.filter.cutoff");
    CHECK(cutoffIn(7).text() == "effect.8.filter.cutoff");
    CHECK(cutoffIn(8).text() == "master.effect.1.filter.cutoff");
    CHECK(cutoffIn(15).text() == "master.effect.8.filter.cutoff");
    CHECK(cutoffIn(16).text() == "group.1.effect.1.filter.cutoff");
    CHECK(cutoffIn(47).text() == "group.4.effect.8.filter.cutoff");
    for (int place = 0; place < allEffectPlaceCount; ++place) {
        CAPTURE(place);
        const auto name = ControlName::from(cutoffIn(place).text());
        REQUIRE(name);
        CHECK(*name == cutoffIn(place));
        CHECK(name->placeOfEffect() == place);
    }
    for (const auto* other : {"master.volume", "track.3.volume", "track.3.send_5", "instrument.6.cutoff"}) {
        const std::string text{other};
        CAPTURE(text);
        REQUIRE(ControlName::from(text));
        CHECK_FALSE(ControlName::from(text)->placeOfEffect());
    }
}
