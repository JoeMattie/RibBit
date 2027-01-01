// The automation notes on the back of a pattern, in the song file.

#include "core/model/EffectControls.h"
#include "core/model/Racks.h"
#include "songfile/format/FileKind.h"
#include "songfile/format/FileLimits.h"
#include "songfile/format/FilterNames.h"
#include "songfile/format/SongText.h"
#include "songfile/format/tests/TestSongs.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <random>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace iconsequence;
using test::with;
using test::withoutAppVersion;

namespace {

const SoundRules& rules = test::synthRules();

using Lines = std::vector<std::string>;

bool has(const std::string& text, const std::string& part)
{
    return text.find(part) != std::string::npos;
}

OpenedSong opened(const std::string& text, const SoundRules& known = rules)
{
    auto song = songFromText(text, known);
    REQUIRE(song.ok());
    return std::move(song).value();
}

std::string textOf(const Song& song, const SoundRules& known = rules)
{
    const auto text = songToText(song, known);
    REQUIRE(text.ok());
    return text.value();
}

/// The sample with one automation note in pattern 0 that makes these changes.
std::string songWithChanges(const std::string& changes, const std::string& more = {})
{
    return with(test::sampleSong(), "\"number\": 0,",
                R"("number": 0, "automation": [{"track": 2, "step": 5, "glide": false, "changes": {)" + changes + "}}" + more
                    + "],");
}

const Automation& automationOf(const Song& song, int number = 0)
{
    const Pattern* pattern = song.findPattern(patternWithNumber(number));
    REQUIRE(pattern);
    return pattern->automation;
}

ControlChanges changesOf(const Song& song)
{
    REQUIRE(automationOf(song).contains({1, 4}));
    return automationOf(song).at({1, 4}).changes;
}

Song songWith(const AutomationNote& note)
{
    Song song = songWithFourPatterns();
    song.masterEffects = {}; // The EQ of a new song has a version of its own.
    song.patterns.at(0).automation[{0, 0}] = note;
    return song;
}

/// Names and values of all kinds, also ones that only a newer app has.
std::pair<std::string, ControlValue> randomChange(std::mt19937& random)
{
    static const std::vector<std::pair<std::string, ControlValue>> all{
        {"cutoff", 987.5}, {"cutoff", 0.1 + 0.2 + 100}, {"waveform", "pulse"}, {"waveform", "later_wave"},
        {"lfo_steps", "2_steps"}, {"later_setting", UnknownValue{"[1,2.50]"}}, {"width", 12.5}, {"pan", -7.0}};
    static const std::vector<std::pair<std::string, ControlValue>> mixer{
        {"volume", 0.0}, {"volume", 100.0}, {"mute", "on"}, {"solo", "off"}, {"later", UnknownValue{"true"}},
        {"send_1", 100.0}, {"send_8", 1.0}, {"send_9", UnknownValue{"3"}}};
    static const std::vector<std::pair<std::string, ControlValue>> fourTracks{
        {"volume", 0.0}, {"volume", 100.0}, {"mute", "off"}, {"solo", "on"}, {"send_1", UnknownValue{"3"}}};
    const auto below = [&](std::size_t limit) { return std::uniform_int_distribution<std::size_t>(0, limit - 1)(random); };
    const auto& setting = all[below(all.size())];
    const auto& strip = mixer[below(mixer.size())];
    const auto& together = fourTracks[below(fourTracks.size())];
    switch (below(9)) {
    case 0: return {"own_instrument." + std::to_string(1 + below(4)) + "." + setting.first, setting.second};
    case 1: return {"own_track." + std::to_string(1 + below(4)) + "." + strip.first, strip.second};
    case 2: return {"track." + std::to_string(1 + below(16)) + "." + strip.first, strip.second};
    case 3: return {"master.volume", static_cast<double>(below(101))};
    case 4: {
        const std::array<std::string, 5> racks{
            "", "", "master.", "group." + std::to_string(1 + below(4)) + ".", "own_group."};
        const std::string& rack = racks[below(racks.size())];
        const int places = rack.empty() || rack == "master." ? 8 : 4;
        const std::string place = rack + "effect." + std::to_string(1 + below(static_cast<std::size_t>(places)));
        if (below(3) == 0)
            return {place + ".later.depth", UnknownValue{"\"a \\\" b\""}};
        const EffectControl& control = effectControls()[below(effectControlCount)];
        return {place + "." + std::string(control.kind) + "." + std::string(control.setting),
                control.stored(std::min(control.lowest + static_cast<int>(below(4)), control.highest))};
    }
    case 5:
        return {"instrument." + std::to_string(1 + below(99)) + ".oscillator." + std::to_string(2 + below(3)) + "."
                    + setting.first,
                setting.second};
    case 6: return {"group." + std::to_string(1 + below(4)) + "." + together.first, together.second};
    case 7: return {"own_group." + together.first, together.second};
    default: return {"instrument." + std::to_string(1 + below(99)) + "." + setting.first, setting.second};
    }
}

} // namespace

TEST_CASE("the sample song with automation opens with every value, and is written back as it is")
{
    const std::string text = test::songWithAutomation();
    const OpenedSong song = opened(text);
    CHECK_FALSE(song.report.keepOriginal());
    CHECK(song.report.newerParts.empty());

    const Automation first{
        {{0, 0}, {.changes = {{"instrument.1.cutoff", 400.0}, {"instrument.1.lfo_steps", "2_steps"}}}},
        {{2, 0}, {.changes = {{"master.volume", 90.0}}}},
        {{0, 16}, {.changes = {{"instrument.1.cutoff", 8000.5}}, .glide = true}},
        {{3, 31}, {.changes = {{"own_instrument.2.pan", -25.0}, {"own_track.2.volume", 40.0},
                               {"track.3.mute", "on"}, {"track.16.solo", "off"}}}}};
    CHECK(automationOf(song.song, 0) == first);
    CHECK(automationOf(song.song, 3) == Automation{{{1, 8}, {}}});
    CHECK(automationOf(song.song, 12).empty());
    CHECK(withoutAppVersion(textOf(song.song)) == withoutAppVersion(text));

    Song without = song.song;
    for (Pattern& pattern : without.patterns)
        pattern.automation.clear();
    CHECK(without == opened(test::sampleSong()).song);
}

TEST_CASE("only a song with automation gets the new number and the new field, and every other text is as before")
{
    const std::string sample = test::sampleSong();
    CHECK(withoutAppVersion(textOf(opened(sample).song)) == withoutAppVersion(sample));
    CHECK(withoutAppVersion(textOf(opened(test::songWithTrackLock()).song)) == withoutAppVersion(test::songWithTrackLock()));

    Song song = opened(test::songWithAutomation()).song;
    CHECK(has(textOf(song), "\"formatVersion\": " + std::to_string(automationVersion) + ","));
    CHECK(has(textOf(song), "\"oldestReader\": 2,"));
    for (Pattern& pattern : song.patterns)
        pattern.automation.clear();
    CHECK(withoutAppVersion(textOf(song)) == withoutAppVersion(sample));

    // With both, the number is the one of the newer thing.
    Song both = opened(test::songWithTrackLock()).song;
    both.patterns.at(0).automation[{0, 0}].changes["master.volume"] = 10.0;
    CHECK(has(textOf(both), "\"formatVersion\": " + std::to_string(std::max(trackLockVersion, automationVersion)) + ","));
    CHECK(opened(textOf(both)).song == both);
}

TEST_CASE("a song whose notes change sends or effects gets the number of that, so older releases say that it is newer")
{
    CHECK(automatedSendsVersion == 14); // Songs out there have this number, so it stays.
    CHECK(automatedSettingsVersion > eqVersion);
    CHECK(automatedSwitchesVersion > automatedSettingsVersion);
    CHECK(automatedBandsVersion > automatedSwitchesVersion);
    CHECK(tubeDriveVersion > automatedBandsVersion);
    CHECK(songFile.version >= tubeDriveVersion);
    CHECK(automatedBandTypesVersion > automatedBandsVersion);
    CHECK(songFile.version >= automatedBandTypesVersion);
    CHECK(automatedBandTypesVersion == trackGroupsVersion); // They came with the same release.
    CHECK(ampVersion > groupEffectsVersion); // A release that reads up to this one knows neither the amp nor the fuzz.
    CHECK(songFile.version >= std::max(ampVersion, fuzzVersion));
    CHECK(automatedSidechainVersion > sidechainVersion); // The first release with a Sidechain knows no notes for it.
    CHECK(songFile.version >= automatedSidechainVersion);
    CHECK(automatedSweetSpotVersion > sweetSpotVersion); // The first release with a Sweet spot knows no notes for it.
    CHECK(songFile.version >= automatedSweetSpotVersion);
    CHECK(automatedAmpModelVersion > ampModelVersion); // The first release with amp models knows no notes for them.
    CHECK(songFile.version >= automatedAmpModelVersion);
    const auto numberOf = [](const std::string& control, const ControlValue& value) {
        const std::string text = textOf(songWith({.changes = {{"track.1.volume", 5.0}, {control, value}}}));
        const std::string field = "\"formatVersion\": ";
        return std::stoi(text.substr(text.find(field) + field.size()));
    };
    CHECK(numberOf("track.16.send_1", 0.0) == automatedSendsVersion);
    CHECK(numberOf("own_track.4.send_8", 100.0) == automatedSendsVersion);
    CHECK(numberOf("track.16.mute", std::string("on")) == automationVersion);
    CHECK(numberOf("group.4.volume", 100.0) == trackGroupsVersion);
    CHECK(numberOf("own_group.solo", std::string("off")) == trackGroupsVersion);
    CHECK(numberOf("group.4.send_1", UnknownValue{"5"}) == automationVersion);
    for (const EffectControl& control : effectControls()) {
        CAPTURE(control.setting);
        std::string name = "effect.8." + std::string(control.kind) + "." + std::string(control.setting);
        const int numberOfAmount = control.setting.ends_with(".threshold") ? eqThresholdVersion
            : control.setting.ends_with(".shift")                          ? eqTypesVersion
            : control.kind == "eq"                                         ? automatedBandsVersion
                                                                           : automatedSettingsVersion;
        int wanted = control.words.empty() ? numberOfAmount : automatedSwitchesVersion;
        if (control.setting.starts_with("band.") && !control.words.empty()) // Its highest is a High shelf, 48 or Sides.
            wanted = control.setting.ends_with(".part") ? eqPartVersion
                : control.setting == "band.5.type"      ? automatedBandTypesVersion
                                                        : eqTypesVersion;
        if (control.kind == "pumper")
            wanted = pumperVersion;
        if (control.kind == "filter" && control.setting == "gain")
            wanted = filterGainVersion;
        if (control.kind == "filter" && control.setting == "slope")
            wanted = filterSlopeVersion;
        const std::set<std::string_view> ofWobble{"wobble", "shape", "speed_steps", "speed_hz", "sync"};
        if (control.kind == "filter" && ofWobble.contains(control.setting))
            wanted = filterWobbleVersion;
        if (control.kind == "filter" && control.setting == "follow")
            wanted = filterFollowVersion;
        if (control.setting == "mix" || control.setting == "sidechain")
            wanted = control.kind == "pumper"   ? pumperSidechainVersion
                     : control.kind == "filter" ? filterFollowVersion
                                                : automatedSidechainVersion;
        if (control.setting == "bass_only")
            wanted = pumperBassVersion;
        if (control.setting == "bass_cut")
            wanted = bassCutVersion;
        if (control.setting == "auto_gain")
            wanted = autoGainVersion;
        if (control.setting == "duck")
            wanted = duckVersion;
        if (control.setting == "ping_pong")
            wanted = pingPongVersion;
        if (control.setting == "tape")
            wanted = tapeVersion;
        if (control.kind == "tube_drive")
            wanted = control.setting == "volume"                                 ? louderTubeDriveVersion
                : control.setting == "clean_bass" || control.setting == "mode"   ? tubeDriveModesVersion
                                                                                 : tubeDriveVersion;
        if (control.kind == "amp")
            wanted = control.setting == "model"                                ? automatedAmpModelVersion
                     : control.setting == "sweet_spot"                         ? automatedSweetSpotVersion
                     : control.setting == "box" || control.setting == "mic"    ? ampCabMicVersion
                                                                               : ampVersion;
        if (control.kind == "fuzz")
            wanted = control.setting == "octave" || control.setting == "starve" ? fuzzOctaveStarveVersion : fuzzVersion;
        if (control.kind == "gate")
            wanted = control.setting == "range" ? gateRangeVersion
                : control.setting == "sidechain" ? gateSidechainVersion
                                                 : gateVersion;
        if (control.setting == "freeze")
            wanted = freezeVersion;
        if (control.kind == "reverb" && (control.setting == "duck" || control.setting == "shimmer"))
            wanted = shimmerVersion;
        if (control.kind == "tremolo")
            wanted = control.setting == "steps" ? tremoloStepsVersion : tremoloVersion;
        if (control.kind == "crusher")
            wanted = crusherVersion;
        if (control.kind == "distortion")
            wanted = distortionVersion;
        if (control.kind == "flanger")
            wanted = flangerVersion;
        if (control.kind == "chorus")
            wanted = chorusVersion;
        if (control.kind == "ring_mod")
            wanted = ringModVersion;
        if (control.kind == "maximizer")
            wanted = maximizerVersion;
        if (control.setting == "mix" && control.kind != "compressor" && control.kind != "ring_mod"
            && control.kind != "chorus" && control.kind != "flanger")
            wanted = effectMixVersion;
        if (control.kind == "tiny_speaker")
            wanted = tinySpeakerVersion;
        if (control.kind == "stutter")
            wanted = stutterVersion;
        if (control.kind == "vinyl")
            wanted = vinylVersion;
        CHECK(numberOf(name, control.stored(control.highest)) == wanted);
        name.replace(name.find('8'), 1, "4");
        CHECK(numberOf("master." + name, control.stored(control.highest))
            == std::max(automatedMasterEffectsVersion, wanted));
        const std::string setting = name.substr(name.find("4.") + 1);
        for (const std::string place : {"5", "8"})
            CHECK(numberOf("master.effect." + place + setting, control.stored(control.highest))
                == std::max(moreMasterPlacesVersion, wanted));
        const int wantedInGroup = std::max(groupEffectsVersion, wanted);
        CHECK(numberOf("group.4." + name, control.stored(control.highest)) == wantedInGroup);
        CHECK(numberOf("own_group." + name, control.stored(control.highest)) == wantedInGroup);
    }
    CHECK(numberOf("effect.8.tube_drive.volume", 12.0) == tubeDriveVersion); // Here it ended before.
    CHECK(numberOf("effect.8.tube_drive.volume", 12.5) == louderTubeDriveVersion);
    CHECK(numberOf("effect.8.amp.sweet_spot", 525.0) == 29); // Test 68 reads up to 28 and knows no notes for it.
    CHECK(numberOf("effect.8.amp.model", std::string("metal")) == 30); // Test 69 reads up to 29 without model notes.
    CHECK(numberOf("effect.8.amp.model", std::string("american_tweed")) == 30);
    CHECK(numberOf("effect.8.delay.left", 1.0) == automatedSettingsVersion);
    for (const std::string rack : {"effect.8.", "master.effect.8.", "own_group.effect.4."})
        for (const std::string time : {"delay.left", "delay.right", "pumper.speed_steps", "tremolo.speed_steps"})
            CHECK(numberOf(rack + time, 1.0 / 3) == partsOfStepVersion);
    CHECK(numberOf("group.4.effect.5.filter.cutoff", 1234.0) == 34);
    CHECK(numberOf("own_group.effect.8.filter.cutoff", 1234.0) == 34);
    CHECK(numberOf("effect.8.pumper.speed_steps", 1.0) == pumperVersion);
    CHECK(numberOf("effect.8.tremolo.speed_steps", 1.0) == tremoloVersion);
    CHECK(groupEffectsVersion > trackGroupsVersion);
    CHECK(groupEffectsVersion > automatedMasterEffectsVersion);
    CHECK(automatedMasterEffectsVersion >= masterEffectsVersion);
    CHECK(automatedMasterEffectsVersion >= maximizerVersion);
    CHECK(numberOf("effect.8.eq.band.6.gain", UnknownValue{"5"}) == automationVersion);
    CHECK(numberOf("effect.8.eq.band.6.type", UnknownValue{"\"bell\""}) == automationVersion);
    CHECK(numberOf("effect.8.later.depth", UnknownValue{"5"}) == automationVersion);
    CHECK(numberOf("master.effect.4.later.depth", UnknownValue{"5"}) == automationVersion);
    CHECK(numberOf("group.4.effect.4.later.depth", UnknownValue{"5"}) == automationVersion);
    // What this app does not know has the number of a newer one, which is not known here.
    CHECK(numberOf("track.16.send_9", UnknownValue{"5"}) == automationVersion);
    CHECK(numberOf("master.send_1", UnknownValue{"5"}) == automationVersion);
}

TEST_CASE("the notes of a song from before Master had eight places are still for the same effects")
{
    // A filter in the first and in the last place of each rack. Each has its own Cutoff, which is in its note, too.
    const auto filters = [](int cutoffOfFirst, int cutoffOfLast) {
        const auto filterIn = [](int place, int cutoff) {
            return R"({"place": )" + std::to_string(place) + R"(, "kind": "filter", "settings": {"type": "low", )"
                + R"("cutoff": )" + std::to_string(cutoff) + R"(, "resonance": 0}})";
        };
        return R"("effects": [)" + filterIn(1, cutoffOfFirst) + ", " + filterIn(4, cutoffOfLast) + "]";
    };
    std::string groups;
    std::string changes = R"("master.effect.1.filter.cutoff": 901, "master.effect.4.filter.cutoff": 904)";
    for (int row = 1; row <= 4; ++row) {
        groups += (row == 1 ? "" : ", ") + (R"({"volume": 100, "mute": false, "solo": false, )"
                + filters(100 * row + 1, 100 * row + 4) + "}");
        for (const int place : {1, 4})
            changes += R"(, "group.)" + std::to_string(row) + ".effect." + std::to_string(place)
                + R"(.filter.cutoff": )" + std::to_string(100 * row + place);
    }
    const std::string old = with(with(songWithChanges(changes), "\"formatVersion\": 2", "\"formatVersion\": 24"),
        "\"master\": {", "\"trackGroups\": [" + groups + "], \"master\": {" + filters(901, 904) + ",");

    const OpenedSong opening = opened(old);
    CHECK_FALSE(opening.report.keepOriginal());
    const ControlChanges found = changesOf(opening.song);
    REQUIRE(found.size() == 10);
    for (const auto& [text, value] : found) {
        CAPTURE(text);
        const int place = ControlName::from(text).value().placeOfEffect().value();
        const auto* filter = std::get_if<TrackFilter>(&effectAt(opening.song, place));
        REQUIRE(filter != nullptr);
        CHECK(ControlValue(static_cast<double>(filter->cutoff.value())) == value);
    }
    CHECK(has(textOf(opening.song), "\"formatVersion\": 24,")); // An older app still reads all of it.
}

TEST_CASE("each time of a delay in a note comes back as it was, and one that is not in the list becomes the nearest")
{
    const EffectControl& left = effectControls()[findEffectControl("delay", "left").value()];
    for (int place = 0; place < EchoSteps::count; ++place) {
        CAPTURE(place);
        const Song song = songWith({.changes = {{"effect.1.delay.left", left.stored(place)}}});
        const OpenedSong again = opened(textOf(song));
        CHECK_FALSE(again.report.keepOriginal());
        CHECK(automationOf(again.song) == automationOf(song));
        CHECK(left.stored(place) == ControlValue(EchoSteps::at(place).inSteps()));
    }
    CHECK(has(textOf(songWith({.changes = {{"effect.1.delay.left", 3.0}}})), "\"effect.1.delay.left\": 3"));
    CHECK_FALSE(has(textOf(songWith({.changes = {{"effect.1.delay.left", 3.0}}})), "\"effect.1.delay.left\": 3.0"));
    const OpenedSong byHand = opened(songWithChanges(R"("effect.1.delay.left": 0.66, "effect.1.delay.right": 0.1)"));
    CHECK(changesOf(byHand.song)
        == ControlChanges{{"effect.1.delay.left", 2.0 / 3}, {"effect.1.delay.right", 0.25}});
}

TEST_CASE("a note calls the types of a filter as the list of effects does")
{
    const EffectControl& type = effectControls()[findEffectControl("filter", "type").value()];
    for (const auto each : {TrackFilter::Type::low, TrackFilter::Type::band, TrackFilter::Type::high})
        CHECK(type.stored(static_cast<int>(each)) == ControlValue(std::string(nameInFile(each))));
}

TEST_CASE("the types of a band that older apps can have in a note keep their names in the file and their number")
{
    struct Case {
        std::string control, word, inFile;
        int number;
    };
    const std::vector<Case> all{
        {"effect.4.eq.band.1.type", "bell", "bell", automatedBandTypesVersion},
        {"effect.4.eq.band.1.type", "low_shelf", "shelf", automatedBandTypesVersion},
        {"effect.4.eq.band.1.type", "high_pass", "pass", automatedBandTypesVersion},
        {"effect.4.eq.band.1.type", "low_pass", "low_pass", eqTypesVersion},
        {"effect.4.eq.band.1.type", "high_shelf", "high_shelf", eqTypesVersion},
        {"effect.4.eq.band.1.type", "band_pass", "band_pass", eqTypesVersion},
        {"effect.4.eq.band.1.type", "off", "off", eqTypesVersion},
        {"master.effect.4.eq.band.5.type", "high_shelf", "shelf", automatedBandTypesVersion},
        {"master.effect.4.eq.band.5.type", "low_pass", "pass", automatedBandTypesVersion},
        {"master.effect.4.eq.band.5.type", "high_pass", "high_pass", eqTypesVersion},
        {"master.effect.4.eq.band.5.type", "low_shelf", "low_shelf", eqTypesVersion},
        {"effect.8.eq.band.3.type", "bell", "bell", eqTypesVersion}, // No older app has this control.
        {"effect.8.eq.band.3.type", "low_shelf", "low_shelf", eqTypesVersion},
        {"effect.8.eq.band.1.slope", "48", "48", eqTypesVersion}};
    for (const Case& each : all) {
        CAPTURE(each.control);
        CAPTURE(each.word);
        const Song song = songWith({.changes = {{each.control, each.word}}});
        const std::string text = textOf(song);
        CHECK(has(text, "\"" + each.control + "\": \"" + each.inFile + "\""));
        CHECK(has(text, "\"formatVersion\": " + std::to_string(each.number) + ","));
        const OpenedSong again = opened(text);
        CHECK_FALSE(again.report.keepOriginal());
        CHECK(automationOf(again.song) == automationOf(song));
    }
}

TEST_CASE("a word for a type that this app does not know stays in the note, also an old one where it never was")
{
    const std::string changes = R"("effect.4.eq.band.1.type": "notch", "effect.4.eq.band.2.type": "shelf",
        "effect.4.filter.type": "pass")";
    const OpenedSong song = opened(songWithChanges(changes));
    CHECK(changesOf(song.song) == ControlChanges{{"effect.4.eq.band.1.type", "notch"},
                                                 {"effect.4.eq.band.2.type", "shelf"},
                                                 {"effect.4.filter.type", "pass"}});
    CHECK(song.report.repairs.empty());
    CHECK(opened(textOf(song.song)).song == song.song);
}

TEST_CASE("songs with random automation come back with every value the same")
{
    std::mt19937 random(6);
    int notes = 0;
    for (int round = 0; round < 40; ++round) {
        CAPTURE(round);
        Song song = test::randomSong(random);
        for (Pattern& pattern : song.patterns)
            for (std::size_t count = random() % 12; count > 0; --count, ++notes) {
                AutomationNote& note = pattern.automation[{static_cast<int>(random() % 4), static_cast<int>(random() % 32)}];
                note.glide = random() % 2 == 0;
                for (std::size_t change = random() % 6; change > 0; --change)
                    note.changes.insert(randomChange(random));
            }
        song = finishedSong(std::move(song), rules);
        const std::string text = textOf(song);
        const OpenedSong again = opened(text);
        CHECK(again.report.repairs.empty()); // Some of these songs hold something of a newer app, which is no repair.
        CHECK(again.song == song);
        CHECK(textOf(again.song) == text);
    }
    CHECK(notes > 1'000);
}

TEST_CASE("changes that only a newer app knows are reported, kept and written back")
{
    const std::string changes = R"("instrument.1.cutoff": 500, "effect.1.later.depth": [1, 2.50], "song.tempo": 90,
        "instrument.1.later": "x", "instrument.1.waveform": "later_wave", "track.3.send.1": 5, "own_track.1.send": null)";
    const std::string more = R"(, {"track": 1, "step": 9, "glide": true, "changes": {"effect.1.later.depth": 3}})";
    const OpenedSong song = opened(with(songWithChanges(changes, more), "\"formatVersion\": 2", "\"formatVersion\": 99"));
    CHECK(song.report.newer);
    CHECK(song.report.keepOriginal());
    CHECK_FALSE(song.report.losesParts);
    CHECK(song.report.repairs.empty());
    CHECK(song.report.newerParts.kept() ==
          Lines{"Pattern 00: effect.1.later.depth, song.tempo, instrument.1.later, instrument.1.waveform, track.3.send.1, "
                "own_track.1.send"});
    CHECK(changesOf(song.song) == ControlChanges{{"instrument.1.cutoff", 500.0},
                                                 {"effect.1.later.depth", UnknownValue{"[1,2.50]"}},
                                                 {"song.tempo", UnknownValue{"90"}},
                                                 {"instrument.1.later", UnknownValue{"\"x\""}},
                                                 {"instrument.1.waveform", "later_wave"},
                                                 {"track.3.send.1", UnknownValue{"5"}},
                                                 {"own_track.1.send", UnknownValue{"null"}}});
    CHECK(opened(textOf(song.song)).song == song.song);
}

TEST_CASE("a change can belong to one of the other oscillators, and never gives it a setting of the whole sound")
{
    const std::string changes = R"("instrument.1.oscillator.2.cutoff": 1e9, "own_instrument.4.oscillator.4.pan": -7,
        "instrument.1.glide_time": 2, "instrument.1.oscillator.3.glide_time": 2)";
    const OpenedSong song = opened(songWithChanges(changes));
    CHECK(changesOf(song.song) == ControlChanges{{"instrument.1.oscillator.2.cutoff", rules.find("cutoff")->highest},
                                                 {"own_instrument.4.oscillator.4.pan", -7.0},
                                                 {"instrument.1.glide_time", 2.0},
                                                 {"instrument.1.oscillator.3.glide_time", UnknownValue{"2"}}});
    CHECK(song.report.newerParts.kept() == Lines{"Pattern 00: instrument.1.oscillator.3.glide_time"});
    CHECK(opened(textOf(song.song)).song == song.song);
}

TEST_CASE("an app with fewer controls keeps the changes of the others")
{
    Song song = opened(test::sampleSong()).song;
    song.patterns.at(0).automation[{0, 0}].changes = {{"instrument.1.width", 12.5}, {"instrument.1.cutoff", 700.0}};
    const std::string text = textOf(song);
    const SoundRules before = test::rulesBeforeWidth();
    const OpenedSong there = opened(text, before);
    CHECK(there.report.newerParts.kept() == Lines{"Pattern 00: instrument.1.width"});
    CHECK_FALSE(there.report.losesParts);
    CHECK(automationOf(opened(textOf(there.song, before)).song) == automationOf(song));
}

TEST_CASE("wrong values are moved into range, and a change that makes no sense is left out instead of guessed")
{
    struct Case {
        std::string written;
        ControlChanges kept;
    };
    for (const auto& [written, kept] : std::vector<Case>{
             {R"("instrument.1.cutoff": 1e9)", {{"instrument.1.cutoff", rules.find("cutoff")->highest}}},
             {R"("master.volume": 101)", {{"master.volume", 100.0}}},
             {R"("own_track.4.volume": -3)", {{"own_track.4.volume", 0.0}}},
             {R"("track.1.volume": 50.4)", {{"track.1.volume", 50.0}}},
             {R"("own_track.2.send_8": 100.6)", {{"own_track.2.send_8", 100.0}}},
             {R"("track.1.send_1": "on")", {}},
             {R"("group.3.volume": 100.6)", {{"group.3.volume", 100.0}}},
             {R"("own_group.volume": "on")", {}},
             {R"("group.3.effect.4.filter.cutoff": 5)", {{"group.3.effect.4.filter.cutoff", 20.0}}},
             {R"("own_group.effect.1.eq.band.2.gain": -3.3)", {{"own_group.effect.1.eq.band.2.gain", -3.5}}},
             {R"("group.3.effect.4.filter.on": 1)", {}},
             {R"("group.3.mute": true)", {}},
             {R"("effect.3.filter.cutoff": 5)", {{"effect.3.filter.cutoff", 20.0}}},
             {R"("effect.3.reverb.gap_steps": 20.6)", {{"effect.3.reverb.gap_steps", 2.0}}},
             {R"("effect.3.reverb.gap_steps": 0.72)", {{"effect.3.reverb.gap_steps", 0.7}}},
             {R"("effect.3.compressor.ratio": 4.4)", {{"effect.3.compressor.ratio", 4.5}}},
             {R"("effect.3.compressor.gain": 1e300)", {{"effect.3.compressor.gain", 24.0}}},
             {R"("effect.3.eq.band.1.frequency": 30000)", {{"effect.3.eq.band.1.frequency", 20000.0}}},
             {R"("effect.3.eq.band.2.gain": -3.3)", {{"effect.3.eq.band.2.gain", -3.5}}},
             {R"("effect.3.eq.band.5.q": 0.1)", {{"effect.3.eq.band.5.q", 0.3}}},
             {R"("effect.3.eq.band.2.gain": "bell")", {}},
             {R"("effect.3.gate.threshold": -60.6)", {{"effect.3.gate.threshold", -60.0}}},
             {R"("effect.3.gate.hold_ms": 5)", {{"effect.3.gate.hold_ms", 10.0}}},
             {R"("effect.3.tremolo.speed_hz": 20.6)", {{"effect.3.tremolo.speed_hz", 20.0}}},
             {R"("effect.3.tremolo.stereo": -1)", {{"effect.3.tremolo.stereo", 0.0}}},
             {R"("effect.3.crusher.rate_hz": 900)", {{"effect.3.crusher.rate_hz", 1000.0}}},
             {R"("effect.3.crusher.bits": 17)", {{"effect.3.crusher.bits", 16.0}}},
             {R"("effect.3.crusher.volume": -3.3)", {{"effect.3.crusher.volume", -3.5}}},
             {R"("effect.3.crusher.clean_bass": 501)", {{"effect.3.crusher.clean_bass", 500.0}}},
             {R"("effect.3.crusher.clean_bass": "off")", {}},
             {R"("effect.3.distortion.gain": 105)", {{"effect.3.distortion.gain", 100.0}}},
             {R"("effect.3.distortion.scoop": -120)", {{"effect.3.distortion.scoop", -100.0}}},
             {R"("effect.3.distortion.sweet_spot": 100)", {{"effect.3.distortion.sweet_spot", 150.0}}},
             {R"("effect.3.distortion.volume": -3.3)", {{"effect.3.distortion.volume", -3.5}}},
             {R"("effect.3.flanger.speed_hz": 12.5)", {{"effect.3.flanger.speed_hz", 10.0}}},
             {R"("effect.3.flanger.delay_ms": 0.1)", {{"effect.3.flanger.delay_ms", 0.2}}},
             {R"("effect.3.flanger.feedback": -100)", {{"effect.3.flanger.feedback", -95.0}}},
             {R"("effect.3.flanger.mix": 120)", {{"effect.3.flanger.mix", 100.0}}},
             {R"("effect.3.flanger.through_zero": 1)", {}},
             {R"("effect.3.delay.left": "2_steps")", {}},
             {R"("effect.3.filter.on": 1)", {}},
             {R"("instrument.1.cutoff": "loud")", {}},
             {R"("instrument.1.cutoff": [])", {}},
             {R"("instrument.1.waveform": 4)", {}},
             {R"("track.1.mute": true)", {}},
             {R"("master.volume": null)", {}}}) {
        CAPTURE(written);
        const OpenedSong song = opened(songWithChanges(written));
        CHECK(changesOf(song.song) == kept);
        const std::string name = written.substr(1, written.find('"', 1) - 1);
        CHECK(song.report.repairs.kept() == Lines{"Pattern 00, automation on track 2, step 5: " + name});
        CHECK_FALSE(song.report.newer);
    }

    const OpenedSong twice = opened(songWithChanges(R"("master.volume": 10, "master.volume": 20)"));
    CHECK(changesOf(twice.song) == ControlChanges{{"master.volume", 10.0}});
    CHECK(twice.report.repairs.count() == 1);
}

TEST_CASE("an automation note without a place of its own is left out, and the others stay")
{
    for (const std::string wrong :
         {R"({"track": 5, "step": 1, "glide": false, "changes": {}})",
          R"({"track": 1, "step": 33, "glide": false, "changes": {}})",
          R"({"track": 0, "step": 1, "glide": false, "changes": {}})", R"({"step": 1, "glide": false, "changes": {}})", "7",
          R"({"track": 2, "step": 5, "glide": true, "changes": {"master.volume": 1}})"}) {
        CAPTURE(wrong);
        const OpenedSong song = opened(songWithChanges("\"master.volume\": 10", "," + wrong));
        CHECK(automationOf(song.song) == Automation{{{1, 4}, {.changes = {{"master.volume", 10.0}}}}});
        CHECK(song.report.repairs.kept() == Lines{"Left out: 1 automation note of Pattern 00"});
    }
    const OpenedSong none = opened(with(test::sampleSong(), "\"number\": 0,", "\"number\": 0, \"automation\": 5,"));
    CHECK(automationOf(none.song).empty());
    CHECK(none.report.repairs.count() == 1);
}

TEST_CASE("a pattern that never plays stays when something is on its back, and so does an automation note without changes")
{
    Song song = songWithFourPatterns();
    song.patterns.push_back({.id = patternWithNumber(20)});
    song.patterns.push_back({.id = patternWithNumber(21), .automation = {{{0, 0}, {}}}});
    const Song again = opened(textOf(song)).song;
    CHECK_FALSE(again.findPattern(patternWithNumber(20)));
    CHECK(automationOf(again, 21) == Automation{{{0, 0}, {}}});
}

TEST_CASE("a file with more automation than a song can hold opens with the first part, and says what is missing")
{
    std::string many = "\"master.volume\": 1";
    for (int count = 0; count < mostChangesInNote; ++count)
        many += ",\"later." + std::to_string(count) + "\": 1";
    const OpenedSong note = opened(songWithChanges(many));
    CHECK(changesOf(note.song).size() == mostChangesInNote);
    CHECK(note.report.repairs.kept() == Lines{"Left out: 1 change above the limit for automation"});

    Song song = test::largestSong(false);
    const std::string text = textOf(song);
    const std::string back = "\"number\": " + std::to_string(mostPatterns - 1) + ",";
    const std::string extra = R"( "automation": [{"track": 1, "step": 1, "glide": false, "changes": {"master.volume": 1}}],)";
    const OpenedSong full = opened(with(text, back, back + extra));
    CHECK(full.report.repairs.kept() == Lines{"Left out: 1 automation note after the first 20000"});
    CHECK(full.song == opened(text).song);

    // One note less, but as many changes.
    song.patterns.at(0).automation.at({0, 1}).changes.merge(song.patterns.at(0).automation.at({0, 0}).changes);
    ControlChanges& changes = song.patterns.at(0).automation.at({0, 1}).changes;
    while (changes.size() < 5)
        changes["track." + std::to_string(changes.size()) + ".volume"] = 1.0;
    song.patterns.at(0).automation.erase(SlotPosition{0, 0});
    const OpenedSong changed = opened(with(textOf(song), back, back + extra));
    CHECK(changed.report.repairs.kept() == Lines{"Left out: 1 change above the limit for automation"});
}

TEST_CASE("a song with more automation than a file can hold is not written, and the person learns why")
{
    AutomationNote note;
    for (int count = 0; count <= mostChangesInNote; ++count)
        note.changes["later." + std::to_string(count)] = UnknownValue{"1"};
    const auto result = songToText(songWith(note), rules);
    REQUIRE_FALSE(result.ok());
    CHECK(result.error().kind == ErrorKind::refused);
    CHECK(result.error().message == "An automation note can have 200 changes at most.");
}

TEST_CASE("changes that this app does not know have a limit, which counts for reading and writing")
{
    const auto noteOf = [](std::size_t length) {
        return AutomationNote{.changes = {{"later", UnknownValue{'"' + std::string(length, 'a') + '"'}}}};
    };
    std::size_t fits = 0;
    std::size_t tooMuch = mostUnknownAutomationBytes;
    REQUIRE_FALSE(songToText(songWith(noteOf(tooMuch)), rules).ok());
    while (tooMuch - fits > 1) {
        const std::size_t middle = (fits + tooMuch) / 2;
        (songToText(songWith(noteOf(middle)), rules).ok() ? fits : tooMuch) = middle;
    }
    CHECK(mostUnknownAutomationBytes - fits < 100);
    const std::string text = textOf(songWith(noteOf(fits)));
    CHECK(opened(text).song == finishedSong(songWith(noteOf(fits)), rules));

    // Changes that this app knows do not count, also when they come after the others.
    AutomationNote both = noteOf(fits);
    both.changes["track.3.volume"] = 40.0;
    CHECK(opened(textOf(songWith(both))).song == finishedSong(songWith(both), rules));

    // The file of another program, with a little more.
    const auto result = songFromText(with(text, "\"later\": \"", "\"later\": \"" + std::string(200, 'a')), rules);
    REQUIRE_FALSE(result.ok());
    CHECK(result.error().message == "This song is too big to open.");
}

TEST_CASE("a change that is not JSON is refused before it gets into a file")
{
    for (const char* broken : {"[", "", "1,2", "{\"a\":}", "\"\xff\""}) {
        CAPTURE(std::string(broken));
        const auto result = songToText(songWith({.changes = {{"later", UnknownValue{broken}}}}), rules);
        REQUIRE_FALSE(result.ok());
        CHECK(result.error().kind == ErrorKind::refused);
        CHECK(result.error().message == "An automation note in Pattern 00 is damaged and cannot be saved.");
    }
}

TEST_CASE("a song with automation can always be saved, whatever its values are")
{
    Song song = songWith({.changes = {{"instrument.1.cutoff", 1e12},
                                      {"instrument.1.waveform", 3.0},
                                      {"instrument.2.cutoff", "loud"},
                                      {"master.volume", 33.3},
                                      {"later", 0.5}}});
    const OpenedSong again = opened(textOf(song));
    CHECK(again.report.repairs.empty());
    const ControlChanges& kept = automationOf(again.song, 0).at({0, 0}).changes;
    CHECK(kept.at("instrument.1.cutoff") == ControlValue(rules.find("cutoff")->highest));
    CHECK_FALSE(kept.contains("instrument.1.waveform"));
    CHECK_FALSE(kept.contains("instrument.2.cutoff"));
    CHECK(kept.at("master.volume") == ControlValue(33.0));
    CHECK(kept.at("later") == ControlValue(UnknownValue{"0.5"}));
    CHECK(again.song == finishedSong(song, rules));
}

TEST_CASE("Mix automation notes with glide on strips and Master round-trip at formatVersion 31")
{
    const AutomationNote note{.changes = {{"group.1.effect.1.filter.mix", 25.0}, {"master.effect.2.tube_drive.mix", 60.0}},
        .glide = true};
    const Song song = songWith(note);
    const std::string text = textOf(song);
    CHECK(text.find("\"formatVersion\": 31,") != std::string::npos);
    const OpenedSong again = opened(text);
    CHECK(again.report.repairs.empty());
    CHECK(automationOf(again.song, 0).at({0, 0}) == note);
}
