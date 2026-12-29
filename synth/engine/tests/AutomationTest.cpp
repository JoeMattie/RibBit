// What automation notes do to the sound. Most tests compare with a person who changes the same control by hand: one of
// a sound at the very sample at which the step begins, and one of the mixer 22 ms before, so that it is there on the
// step. Then the step is right, nothing else changes, and it clicks no more than that.

#include "core/model/Racks.h"
#include "core/playback/Timing.h"
#include "synth/engine/LiveEngine.h"
#include "synth/engine/tests/AutomationRig.h"
#include "synth/instruments/OldChords.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

/// Another value of the control than the song has, in the middle of what is allowed.
ControlValue anotherValue(const ControlInfo& info, const Instrument& instrument)
{
    const InstrumentSound sound(instrument);
    const double now = sound[info.control];
    for (const double position : {0.35, 0.7, 0.1})
        if (const double value = valueAt(info, position); std::abs(value - now) > 0.001)
            return toStore(info, value);
    return toStore(info, info.lowest);
}

/// Its settings can only be heard while it runs through more than one pitch.
void startArpeggiator(Instrument& instrument)
{
    instrument.controls["arpeggio"] = std::string("on");
    instrument.controls["arpeggio_2"] = 4.0;
}

/// All of these at once would hide a mistake, so each one is a song of its own. Gives back how many can be heard.
int heardWhenChanged(const Song& song, const std::vector<std::pair<std::string, ControlValue>>& all)
{
    constexpr int until = 16 * framesInStep;
    constexpr int after = 10 * framesInStep;
    const auto unchanged = playable(song);
    const std::vector<float> asBefore = played(song, until + after);
    int heard = 0;
    for (const auto& [name, value] : all) {
        CAPTURE(name);
        Song automated = song;
        automated.patterns[0].automation[{3, 16}].changes = {{name, value}};

        const int moved = until - framesBeforeStep(name);
        Recorder byHand;
        byHand.player->play({0, 0});
        byHand.record(*unchanged, moved);
        byHand.record(*playable(setByHand(song, {{name, value}})), until + after - moved);
        const std::vector<float> sound = played(automated, until + after);
        const std::vector<int> stepsOfFaders(isFader(name) ? 1 : 0, until);
        CHECK(isSameButBefore(sound, byHand.sound, stepsOfFaders, byHand.player->delayFrames()));
        heard += sound == asBefore ? 0 : 1;
    }
    MESSAGE(heard << " of " << all.size() << " are heard");
    return heard;
}

} // namespace

TEST_CASE("every control is changed on the first sample of its step, exactly as if a person had moved it in time")
{
    Song song = ringingSong();
    startArpeggiator(song.instruments[1]);
    std::vector<std::pair<std::string, ControlValue>> all{
        {"track.2.volume", 25.0}, {"track.6.mute", "on"}, {"track.2.solo", "on"}, {"master.volume", 30.0},
        {"group.1.volume", 25.0}, {"group.2.mute", "on"}, {"group.1.solo", "on"}};
    const std::size_t inMixer = all.size();
    for (const ControlInfo& info : controlTable())
        if (const std::string name = "instrument.2." + std::string(info.id);
            info.control != Control::arpeggio1 && ControlName::from(name)) // The root is always 0.
            all.emplace_back(name, anotherValue(info, song.instruments[1]));
    REQUIRE(all.size() == controlCount - 4 + inMixer);

    // All but the ones that do nothing here, such as the length in steps while Length is in ms.
    CHECK(heardWhenChanged(song, all) >= static_cast<int>(all.size()) - 8);
}

TEST_CASE("every setting of the effects and how much goes through them is changed on its step in the same way")
{
    Song song = ringingSong();
    song.effects[2] = Reverb{};
    Eq eq; // As it comes into the rack, it changes nothing.
    for (EqBand& band : eq.bands)
        band.gain = EqGain{12};
    eq.bands.front().type = eq.bands.back().type = EqBand::Type::bell; // The notes make a shelf of each.
    song.effects[3] = eq;
    song.effects[4] = Compressor{.threshold = CompressorThreshold{-30}};
    song.effects[5] = Pumper{.speed = PumperSpeed{35}, .shape = PumperShape{20}, .shift = PumperShift{20}};
    song.effects[1] = Gate{};
    song.effects[6] = TubeDrive{.tone = TubeDriveTone{90}, .volume = TubeDriveVolume{6}};
    song.effects[7] = TrackFilter{};
    song.instruments[2].controls["decay"] = 300.0; // So the gate opens and shuts for every note of track 6.
    song.instruments[2].controls["sustain"] = 0.0;
    song.tracks[0].sends[0] = Volume{60};
    song.tracks[0].sends[3] = Volume{50};
    song.tracks[0].sends[4] = Volume{100};
    song.tracks[1].sends[3] = Volume{100};
    song.tracks[5].sends[2] = Volume{30};
    song.tracks[1].sends[5] = Volume{100};
    song.tracks[5].sends[1] = Volume{100};
    song.tracks[0].sends[6] = Volume{100};
    song.tracks[1].sends[7] = Volume{40};
    // Not what goes into the delay and the reverb. SameStepTest.cpp has that, because a person takes longer.
    std::vector<std::pair<std::string, ControlValue>> all{{"track.2.send_7", 50.0}, {"track.2.send_8", 100.0}};
    const std::map<std::string_view, std::string> places{
        {"delay", "1"}, {"gate", "2"}, {"reverb", "3"}, {"eq", "4"}, {"compressor", "5"}, {"pumper", "6"},
        {"tube_drive", "7"}, {"filter", "8"}};
    for (const EffectControl& control : effectControls()) {
        if (!places.contains(control.kind)) // The next test has it on Master.
            continue;
        const std::string place = places.at(control.kind);
        const int now = control.valueIn(song.effects[std::stoul(place) - 1]).value();
        const int middle = (control.lowest + control.highest + 1) / 2;
        all.emplace_back("effect." + place + "." + std::string(control.kind) + "." + std::string(control.setting),
            control.stored(control.words.size() == 2 ? 1 - now : middle));
    }
    // Gap in steps counts only with Sync, and Speed in hertz only without.
    CHECK(heardWhenChanged(song, all) == static_cast<int>(all.size()) - 2);
}

TEST_CASE("every setting of the effects of Master changes on the first sample of its step in the same way")
{
    Eq eq;
    for (EqBand& band : eq.bands)
        band.gain = EqGain{12};
    eq.bands.front().type = eq.bands.back().type = EqBand::Type::bell; // The notes make a shelf of each.
    const std::vector<Effect> effects{Delay{}, Reverb{}, eq, Compressor{.threshold = CompressorThreshold{-30}},
        Pumper{.speed = PumperSpeed{35}, .shape = PumperShape{20}, .shift = PumperShift{20}}, TrackFilter{},
        Maximizer{.loudness = MaximizerLoudness{40}},
        TubeDrive{.tone = TubeDriveTone{90}, .volume = TubeDriveVolume{6}}, Gate{},
        Tremolo{.speed = TremoloSpeed{35}, .shape = TremoloShape{60}},
        Amp{.gain = AmpGain{80},
            .bass = AmpBass{90},
            .mid = AmpMid{10},
            .treble = AmpTreble{90},
            .volume = AmpVolume{6}}};
    int count = 0;
    int heard = 0;
    for (std::size_t number = 0; number < effects.size(); ++number) {
        const std::size_t place = number % chainPlaceCount;
        Song song = ringingSong();
        for (Instrument& instrument : song.instruments) { // So a gate opens and shuts for every note.
            instrument.controls["decay"] = 300.0;
            instrument.controls["sustain"] = 0.0;
        }
        song.masterEffects[place] = effects[number];
        song.effects[place] = effects[number]; // Nothing goes through it, so a change of this one is not heard.
        std::vector<std::pair<std::string, ControlValue>> all;
        for (const EffectControl& control : effectControls())
            if (const auto now = control.valueIn(effects[number])) {
                const int middle = (control.lowest + control.highest + 1) / 2;
                all.emplace_back("master.effect." + std::to_string(place + 1) + "." + std::string(control.kind) + "."
                        + std::string(control.setting),
                    control.stored(control.words.size() == 2 ? 1 - *now : middle));
            }
        heard += heardWhenChanged(song, all);
        count += static_cast<int>(all.size());
    }
    CHECK(count == static_cast<int>(effectControlCount));
    CHECK(heard == count - 3); // As in the rack. A tremolo has two kinds of Speed, too.
}

TEST_CASE("every setting of an amp changes on the first sample of its step in the same way")
{
    Song song = ringingSong();
    song.effects[1] = Amp{.gain = AmpGain{80},
        .bass = AmpBass{90},
        .mid = AmpMid{10},
        .treble = AmpTreble{90},
        .volume = AmpVolume{6}};
    song.tracks[0].sends[1] = Volume{100};
    const std::vector<std::pair<std::string, ControlValue>> all{{"effect.2.amp.on", "off"}, {"effect.2.amp.gain", 30.0},
        {"effect.2.amp.bass", 40.0}, {"effect.2.amp.mid", 70.0}, {"effect.2.amp.treble", 20.0},
        {"effect.2.amp.volume", -4.5}};
    CHECK(heardWhenChanged(song, all) == static_cast<int>(all.size()));
}

TEST_CASE("a note makes a band of an EQ a Pass, a Shelf or a Bell, and each sounds as if a hand had done it")
{
    for (const std::string type : {"pass", "shelf", "bell"}) {
        CAPTURE(type);
        Eq eq;
        for (EqBand* band : {&eq.bands.front(), &eq.bands.back()}) {
            band->type = type == "pass" ? EqBand::Type::bell : EqBand::Type::pass;
            band->gain = EqGain{12};
        }
        Song song = ringingSong();
        song.effects[0] = song.masterEffects[0] = eq;
        song.tracks[1].sends[0] = Volume{100};
        const std::vector<std::pair<std::string, ControlValue>> all{
            {"effect.1.eq.band.1.type", type}, {"effect.1.eq.band.5.type", type},
            {"master.effect.1.eq.band.1.type", type}, {"master.effect.1.eq.band.5.type", type}};
        CHECK(heardWhenChanged(song, all) == 4);
    }
}

TEST_CASE("every control of another oscillator changes in the same way, and a control of the whole sound changes for all")
{
    Song song = songWithOscillators();
    startArpeggiator(song.instruments[1]);
    std::vector<std::pair<std::string, ControlValue>> all;
    for (const ControlInfo& info : controlTable()) {
        const std::string setting(info.id);
        if (info.control == Control::arpeggio1 || !ControlName::from("instrument.2." + setting))
            continue;
        const Instrument& instrument = song.instruments[1];
        if (info.ofWholeSound) {
            all.emplace_back("instrument.2." + setting, anotherValue(info, instrument));
            continue;
        }
        const std::size_t oscillator = all.size() % 2 == 0 ? 2 : 4; // All controls of both would take twice the time.
        all.emplace_back("instrument.2.oscillator." + std::to_string(oscillator) + "." + setting,
                         anotherValue(info, {.name = "", .controls = instrument.otherOscillators[oscillator - 2]}));
    }
    CHECK(heardWhenChanged(song, all) >= static_cast<int>(all.size()) - 8);
}

TEST_CASE("each oscillator changes to its own drawn wave and back, and the drawn wave changes its width")
{
    const auto waveOf = [](std::int16_t middle) { return DrawnWave{"Mine", {0, 10'000, middle, -10'000, 0}}; };
    Song song = songWithOscillators();
    Instrument& instrument = song.instruments[1];
    instrument.controls["drawn_wave"] = waveOf(9'000);
    instrument.controls["waveform"] = "drawn";
    instrument.otherOscillators[0]["drawn_wave"] = waveOf(-9'000);
    instrument.otherOscillators[2]["drawn_wave"] = waveOf(2'000);
    instrument.otherOscillators[2]["waveform"] = "drawn";
    const std::vector<std::pair<std::string, ControlValue>> all{
        {"instrument.2.width", 20.0}, {"instrument.2.waveform", "saw"}, {"instrument.2.oscillator.2.waveform", "drawn"},
        {"instrument.2.oscillator.4.width", 12.5}};
    CHECK(heardWhenChanged(song, all) == static_cast<int>(all.size()));

    // Nothing is drawn in the first instrument, so it goes on with its own wave.
    Song without = song;
    without.patterns[0].automation[{3, 16}].changes = {{"instrument.1.waveform", "drawn"}};
    CHECK(isSame(played(without, 20 * framesInStep), played(song, 20 * framesInStep)));
}

TEST_CASE("a change of an oscillator that is off does nothing, nor one that gives it a setting of the whole sound")
{
    Song song = songWithOscillators();
    song.instruments[1].otherOscillators[2]["oscillator"] = std::string("off");
    Song automated = song;
    automated.patterns[0].automation[{3, 16}].changes = {{"instrument.2.oscillator.3.cutoff", 200.0},
                                                         {"instrument.2.oscillator.3.waveform", "pulse"},
                                                         {"instrument.2.oscillator.4.volume", 0.1},
                                                         {"instrument.2.oscillator.2.sound_volume", 0.1}};
    CHECK(isSame(played(automated, 26 * framesInStep), played(song, 26 * framesInStep)));
}

namespace {

/// Its second sound is a chord from before there were oscillators. It is heard on track 2, in the top row.
Song songWithOldChord(const std::string& chord)
{
    Song song = ringingSong();
    song.instruments[1].controls["chord"] = chord;
    song.instruments[1].controls["volume"] = 0.8;
    return song;
}

float largestGap(const std::vector<float>& one, const std::vector<float>& other)
{
    REQUIRE(one.size() == other.size());
    float largest = 0;
    for (std::size_t index = 0; index < one.size(); ++index)
        largest = std::max(largest, std::abs(one[index] - other[index]));
    return largest;
}

} // namespace

TEST_CASE("an old chord that becomes oscillators sounds as before, also with every change of an automation note")
{
    constexpr int frames = 21 * framesInStep;
    for (const auto& [chord, owner] : std::vector<std::pair<std::string, std::string>>{
             {"major", "instrument.2."}, {"minor_7", "own_instrument.2."}}) {
        const Song song = songWithOldChord(chord);
        for (const ControlInfo& info : controlTable()) {
            const std::string name = owner + std::string(info.id);
            if (!ControlName::from(name))
                continue;
            CAPTURE(chord);
            CAPTURE(name);
            Song automated = song;
            automated.patterns[0].automation[{3, 16}].changes = {
                {name, info.control == Control::tune       ? ControlValue(-5.0)
                       : info.control == Control::subLevel ? ControlValue(45.0)
                       : info.control == Control::waveform ? ControlValue("pulse")
                                                           : anotherValue(info, song.instruments[1])},
                {"instrument.1.pan", 20.0}};
            const Song converted = withOscillatorsForChords(automated);
            CHECK(converted.instruments[1].controls.at("chord") == ControlValue("off"));
            // Volume and Sub get to their new values in a few ms, and there the two may differ a little.
            const float allowed = info.control == Control::subLevel ? 0.01f : 0.0005f;
            CHECK(largestGap(played(converted, frames), played(automated, frames)) < allowed);
        }
    }
}

TEST_CASE("an old chord that becomes oscillators slides as before to an automation note with Glide")
{
    constexpr int frames = 19 * framesInStep;
    for (const auto& [setting, value] : Settings{{"tune", -5.0}, {"cutoff", 700.0}, {"volume", 0.3}, {"pan", -60.0}}) {
        CAPTURE(setting);
        Song song = songWithOldChord("major");
        song.patterns[0].automation[{3, 16}] = {.changes = {{"instrument.2." + setting, value}}, .glide = true};
        const Song converted = withOscillatorsForChords(song);
        REQUIRE(converted.instruments[1].controls.at("chord") == ControlValue("off"));
        CHECK(largestGap(played(converted, frames), played(song, frames)) < 0.0005f);
    }
}

TEST_CASE("automation that changes nothing here gives the same samples as none")
{
    const Song song = ringingSong();
    for (const Settings& changes : std::vector<Settings>{{},
             {{"instrument.2.cutoff", 3000.0}, {"track.2.volume", 60.0}, {"track.6.mute", "off"},
                 {"group.1.volume", 100.0}, {"group.4.mute", "on"}, {"own_group.solo", "off"},
                 {"group.1.send_1", 90.0}},
             {{"instrument.40.cutoff", 100.0}, {"own_instrument.4.cutoff", 100.0}},
             {{"instrument.2.oscillator.2.cutoff", 100.0}, {"own_instrument.2.oscillator.4.waveform", "pulse"}},
             {{"effect.1.chorus.depth", UnknownValue{"3"}}, {"instrument.1.later", 5.0}, {"instrument.1.waveform", "later"},
                 {"instrument.1.cutoff", UnknownValue{"[]"}}, {"track.1.mute", "maybe"}, {"instrument.1.chord", "major"}}}) {
        Song automated = song;
        automated.patterns[0].automation[{1, 7}].changes = changes;
        CHECK(isSame(played(automated, 30 * framesInStep), played(song, 30 * framesInStep)));
    }
}

namespace {

/// Something that a person does after so many frames. In the last moment before a step it waits until that has begun,
/// or the mixer would set out later than for the other steps.
struct Action {
    int frame;
    std::function<void(SongPlayer&)> act;
    bool isJump = true;
};

/// Everything that holds just before this step, when the song has played from its beginning up to there.
Settings heldBefore(const Song& song, const PlayPosition& until);

void addChangesOn(const Song& song, int place, int step, Settings& settings)
{
    for (int row = 0; row < rowCount; ++row) {
        const auto& id = song.order.at(static_cast<std::size_t>(place)).at(row);
        if (!id)
            continue;
        for (int track = 0; track < tracksInPattern; ++track) {
            const auto& automation = song.findPattern(*id)->automation;
            if (const auto note = automation.find({track, step}); note != automation.end())
                for (const auto& [name, value] : note->second.changes)
                    settings[ControlName::from(name).value().inRow(row).text()] = value;
        }
    }
}

Settings heldBefore(const Song& song, const PlayPosition& until)
{
    Settings settings;
    for (int place = 0; place <= *until.place; ++place) {
        const int steps =
            place == *until.place ? until.step : playedStepCount(song, song.order.at(static_cast<std::size_t>(place)));
        for (int step = 0; step < steps; ++step)
            addChangesOn(song, place, step, settings);
    }
    return settings;
}

/// Plays the song with its automation, and again without, while a person changes everything by hand at the right time.
/// The faders of the two differ just before a step, and a limiter would remember that for 100 ms. So there is none.
void checkAgainstHands(const Song& song, const PlayPosition& from, const PlayOptions& options, int frames,
                       std::vector<Action> actions, PlayDirection direction = PlayDirection::forwards)
{
    Recorder automated(options, Limiting::byCaller);
    const auto withNotes = playable(song);
    automated.player->add(SetDirection{direction});
    automated.player->play(from);
    for (Action& action : actions) {
        automated.record(*withNotes, action.frame - automated.frames());
        if (const auto left = automated.player->framesUntilNextStep(*withNotes); left && *left <= framesAhead) {
            automated.record(*withNotes, static_cast<int>(*left) + 1);
            action.frame = automated.frames();
        }
        action.act(*automated.player);
    }
    automated.record(*withNotes, frames - automated.frames());

    const Song plain = withoutAutomation(song);
    Recorder byHand(options, Limiting::byCaller);
    byHand.player->add(SetDirection{direction});
    byHand.player->play(from);
    auto action = actions.begin();
    auto playableNow = playable(plain);
    const auto recordUntil = [&](int frame) {
        for (; action != actions.end() && action->frame < frame; ++action) {
            byHand.record(*playableNow, action->frame - byHand.frames());
            action->act(*byHand.player);
        }
        byHand.record(*playableNow, frame - byHand.frames());
    };
    Settings settings;
    std::vector<int> stepsOfFaders;
    std::optional<StepCrossing> before;
    int steps = 0;
    while (const auto crossing = automated.times.next()) {
        const int frame = static_cast<int>(std::lround(crossing->start * sampleRate));
        if (frame >= frames)
            break;
        const bool wasJump = std::ranges::any_of(actions, [&](const Action& one) {
            return one.isJump && before && one.frame > before->start * sampleRate && one.frame <= frame;
        });
        const bool isOver = before && !options.loopPattern && *crossing->position.place < *before->position.place;
        const bool isSameAgain = before && !options.loopPattern && song.order.size() == 1 && crossing->position.step == 0;
        const Settings settingsBefore = settings;
        if (!before || wasJump || isOver || isSameAgain || direction == PlayDirection::backwards)
            settings = heldBefore(song, crossing->position);
        addChangesOn(song, *crossing->position.place, crossing->position.step, settings);
        if (before) {
            recordUntil(frame - framesAhead);
            playableNow = playable(setByHand(plain, justBefore(settingsBefore, settings)));
            if (fadersIn(settingsBefore) != fadersIn(settings))
                stepsOfFaders.push_back(frame);
        }
        recordUntil(frame);
        playableNow = playable(setByHand(plain, settings));
        before = crossing;
        ++steps;
    }
    recordUntil(frames);
    CHECK(steps > 5);
    for (Recorder* each : {&automated, &byHand}) // Automation may have set out for a step right after the end.
        each->sound.resize(each->sound.size() - 2 * static_cast<std::size_t>(framesAhead));
    CHECK_FALSE(isSilence(automated.sound));
    CHECK(isSameButBefore(automated.sound, byHand.sound, stepsOfFaders, byHand.player->delayFrames()));
}

/// What changes in the mixer. Effects on Master or on four tracks remember what came just before a step, and there a
/// fader that a person moves differs from one of automation. So checkAgainstHands() can take only one of them.
enum class Mixing { faders, effects, both };

/// A few columns with breaks, shuffle, patterns in two rows, and many changes of a few controls.
Song randomAutomatedSong(std::mt19937& random, Mixing mixing)
{
    const auto below = [&](int limit) { return static_cast<int>(random() % static_cast<unsigned>(limit)); };
    Song song = songWithOscillators();
    song.tempo = Tempo{140 + below(60)};
    song.shuffle = Shuffle{below(60)};
    song.tracks[0].volume = Volume{70};
    if (mixing != Mixing::faders) {
        song.masterEffects = {TrackFilter{}, Eq{}, Delay{}, Maximizer{.loudness = MaximizerLoudness{12}}};
        song.trackGroups[0].effects = {
            TubeDrive{}, Maximizer{.loudness = MaximizerLoudness{6}}, NoEffect{}, NoEffect{}};
        song.trackGroups[2].effects = {NoEffect{}, Eq{}, NoEffect{}, Reverb{}};
    }
    song.patterns.resize(4);
    for (int number = 0; number < 4; ++number) {
        Pattern& pattern = song.patterns[static_cast<std::size_t>(number)];
        pattern.id = patternWithNumber(number);
        pattern.identity = Identity();
        for (int count = 0; count < 9; ++count)
            pattern.at({below(4), below(16)}) =
                Note{.pitch = Pitch{40 + below(30)}, .instrument = InstrumentNumber{1 + below(3)}, .glide = below(4) == 0};
        pattern.at({3, 8 + below(8)}) = PatternBreak{};
        std::vector<std::pair<std::string, ControlValue>> changes{
            {"instrument.1.cutoff", 200.0 + below(8000)}, {"instrument.2.waveform", below(2) ? "pulse" : "organ"},
            {"instrument.2.width", 5.0 + below(45)}, {"instrument.3.lfo_hz", 1.0 + below(9)},
            {"own_instrument.1.volume", 20.0 + below(80)}, {"own_track.2.volume", below(101) * 1.0},
            {"track.1.mute", below(3) ? "off" : "on"}, {"track.2.solo", below(3) ? "off" : "on"},
            {"master.volume", 40.0 + below(60)}, {"instrument.1.pan", below(200) - 100.0},
            {"instrument.2.oscillator.2.width", 5.0 + below(45)},
            {"instrument.2.oscillator.2.waveform", below(2) ? "triangle" : "saw"},
            {"own_instrument.2.oscillator.4.cutoff", 200.0 + below(8000)}, {"instrument.2.sound_volume", below(200) / 100.0},
            {"own_group.volume", below(101) * 1.0}, {"group.2.volume", below(101) * 1.0},
            {"group.1.solo", below(3) ? "off" : "on"},
            {"master.effect.1.filter.cutoff", 300.0 + below(8000)},
            {"master.effect.1.filter.on", below(3) ? "on" : "off"},
            {"master.effect.2.eq.band.3.gain", below(12) * 1.0}, {"master.effect.3.delay.volume", below(101) * 1.0},
            {"master.effect.4.maximizer.loudness", below(24) * 1.0},
            {"master.effect.4.maximizer.on", below(3) ? "on" : "off"},
            {"group.1.effect.1.tube_drive.drive", below(30) * 1.0},
            {"group.1.effect.2.maximizer.on", below(3) ? "on" : "off"},
            {"group.3.effect.2.eq.band.3.gain", below(12) * 1.0}, {"group.3.effect.4.reverb.volume", below(101) * 1.0}};
        const auto isInChain = [](const std::string& name) {
            return !name.starts_with("effect.") && name.find(".effect.") != std::string::npos;
        };
        std::erase_if(changes, [&](const auto& change) {
            return (mixing == Mixing::faders && isInChain(change.first))
                || (mixing == Mixing::effects && isFader(change.first));
        });
        const int kinds = static_cast<int>(changes.size());
        for (int count = 0; count < 10; ++count)
            for (int each = 0; each < 1 + below(3); ++each)
                pattern.automation[{below(4), below(14)}].changes.insert(
                    changes[static_cast<std::size_t>(below(kinds))]);
    }
    song.order.clear();
    for (int place = 0; place < 4; ++place) {
        Column& column = song.order.emplace_back();
        column.at(0) = patternWithNumber(place);
        column.at(1 + below(3)) = patternWithNumber(below(4));
    }
    song.instruments.resize(16, song.instruments.front());
    for (Instrument& instrument : song.instruments)
        instrument.sound = Identity();
    return song;
}

} // namespace

TEST_CASE("the whole song, over and over: each time it begins with its own settings")
{
    std::mt19937 random(1);
    for (int round = 0; round < 3; ++round) {
        CAPTURE(round);
        const Song song = randomAutomatedSong(random, round == 1 ? Mixing::effects : Mixing::faders);
        checkAgainstHands(song, {0, 0}, {}, 7 * static_cast<int>(sampleRate), {});
    }
    Song single = randomAutomatedSong(random, Mixing::effects);
    single.order.resize(1);
    checkAgainstHands(single, {0, 0}, {}, 5 * static_cast<int>(sampleRate), {});
}

TEST_CASE("a start in the middle sounds as if the song had played up to there")
{
    std::mt19937 random(2);
    for (const PlayPosition from : {PlayPosition{1, 0}, {2, 3}, {3, 1}}) {
        CAPTURE(*from.place);
        const Song song = randomAutomatedSong(random, from.place == 2 ? Mixing::effects : Mixing::faders);
        checkAgainstHands(song, from, {.repeatSong = false}, 4 * static_cast<int>(sampleRate), {});
    }
}

TEST_CASE("in a loop, what an automation note has changed stays")
{
    std::mt19937 random(3);
    checkAgainstHands(randomAutomatedSong(random, Mixing::effects), {1, 0}, {.loopPattern = true},
        5 * static_cast<int>(sampleRate), {});
    const Song song = randomAutomatedSong(random, Mixing::faders);
    checkAgainstHands(song, {1, 2}, {.loopPattern = true, .group = PlaceRange{1, 2}}, 6 * static_cast<int>(sampleRate), {});

    // A change at the end of the pattern still holds at its start.
    Song simple = ringingSong();
    simple.patterns[0].automation[{0, 28}].changes["instrument.1.cutoff"] = 250.0;
    constexpr int once = stepCount * framesInStep;
    const std::vector<float> looped = played(simple, 2 * once, {0, 0}, {.loopPattern = true});
    const std::vector<float> repeated = played(simple, 2 * once, {0, 0}, {});
    CHECK(std::equal(looped.begin(), looped.begin() + 2 * once, repeated.begin()));
    CHECK(looped != repeated); // Without a loop, the song begins again with its own settings.
}

TEST_CASE("after a jump, everything is as if the song had played up to there")
{
    std::mt19937 random(4);
    for (int round = 0; round < 3; ++round) {
        CAPTURE(round);
        const Song song = randomAutomatedSong(random, round == 1 ? Mixing::effects : Mixing::faders);
        const auto second = static_cast<int>(sampleRate);
        checkAgainstHands(song, {0, 0}, {}, 5 * second,
                          {{second, [](SongPlayer& player) { player.jumpTo({3, 2}); }},
                           {2 * second + 1111, [](SongPlayer& player) { player.jumpToPlace(1); }},
                           {3 * second + 77, [](SongPlayer& player) { player.jumpTo({0, 0}); }}});
    }
}

TEST_CASE("backwards, every control stands on each step where it stands there forwards")
{
    std::mt19937 random(11);
    const auto second = static_cast<int>(sampleRate);
    for (const Mixing mixing : {Mixing::faders, Mixing::effects}) {
        const Song song = randomAutomatedSong(random, mixing);
        checkAgainstHands(song, {3, 5}, {}, 6 * second, {}, PlayDirection::backwards);
        checkAgainstHands(song, {1, 7}, {.loopPattern = true}, 3 * second, {}, PlayDirection::backwards);
        checkAgainstHands(song, {2, 3}, {.loopPattern = true, .group = PlaceRange{1, 2}}, 5 * second,
                          {{second, [](SongPlayer& player) { player.jumpTo({1, 6}); }},
                           {2 * second + 1111, [](SongPlayer& player) { player.jumpToPlace(2); }}},
                          PlayDirection::backwards);
    }
}

TEST_CASE("backwards too, what a person changes holds until the playhead comes to an automation note")
{
    Song song = ringingSong();
    song.patterns[0].automation[{0, 2}].changes = {{"instrument.1.cutoff", 400.0}, {"track.2.volume", 30.0}};
    song.patterns[0].automation[{0, 20}].changes = {{"instrument.1.cutoff", 600.0}};
    const Song plain = withoutAutomation(song);
    const Settings hand{{"instrument.1.cutoff", 9000.0}};
    constexpr int firstStep = 26;
    constexpr int handMoves = 3 * framesInStep + 1234;
    constexpr auto beginOf = [](int step) { return (firstStep - step) * framesInStep; };

    Recorder automated;
    automated.player->add(SetDirection{PlayDirection::backwards});
    automated.player->play({0, firstStep});
    automated.record(*playable(song), handMoves);
    automated.record(*playable(setByHand(song, hand)), beginOf(0) - handMoves);

    Recorder byHand;
    byHand.player->add(SetDirection{PlayDirection::backwards});
    byHand.player->play({0, firstStep});
    const auto until = [&](int frame, const Settings& settings) {
        byHand.record(*playable(setByHand(plain, settings)), frame - byHand.frames());
    };
    until(handMoves, {{"instrument.1.cutoff", 600.0}, {"track.2.volume", 30.0}});
    until(beginOf(20), {{"instrument.1.cutoff", 9000.0}, {"track.2.volume", 30.0}});
    until(beginOf(19), {{"instrument.1.cutoff", 600.0}, {"track.2.volume", 30.0}});
    until(beginOf(1) - framesAhead, {{"instrument.1.cutoff", 400.0}, {"track.2.volume", 30.0}});
    until(beginOf(1), {{"instrument.1.cutoff", 400.0}});
    until(beginOf(0), hand); // As the song has it since then.
    CHECK(isSameButBefore(automated.sound, byHand.sound, {beginOf(1)}, byHand.player->delayFrames()));
}

TEST_CASE("blocks of any size give the same samples")
{
    std::mt19937 random(5);
    const Song song = randomAutomatedSong(random, Mixing::both);
    constexpr int frames = 100'000;
    for (const PlayDirection direction : {PlayDirection::forwards, PlayDirection::backwards}) {
        const std::vector<float> whole = played(song, frames, {0, 0}, {}, direction);
        for (const int block : {7, 64, 100, 4096}) {
            CAPTURE(block);
            Recorder recorder;
            const auto same = playable(song);
            recorder.player->add(SetDirection{direction});
            recorder.player->play({0, 0});
            while (recorder.frames() < frames)
                recorder.record(*same, std::min(block, frames - recorder.frames()));
            CHECK(isSame(recorder.sound, whole));
        }
    }
}

TEST_CASE("of two changes on the same step, the one on the lower track counts, also in another row")
{
    Song song = ringingSong();
    song.patterns[0].automation[{2, 4}].changes["instrument.1.cutoff"] = 500.0;
    song.patterns[0].automation[{0, 4}].changes["instrument.1.cutoff"] = 900.0;
    Song expected = ringingSong();
    expected.patterns[0].automation[{0, 4}].changes["instrument.1.cutoff"] = 500.0;
    CHECK(isSame(played(song, 10 * framesInStep), played(expected, 10 * framesInStep)));

    song.patterns[1].automation[{0, 4}].changes["instrument.1.cutoff"] = 1500.0;
    expected.patterns[0].automation[{0, 4}].changes["instrument.1.cutoff"] = 1500.0;
    CHECK(isSame(played(song, 10 * framesInStep), played(expected, 10 * framesInStep)));
}

TEST_CASE("when a note names a control by its number and as its own, the own name counts")
{
    Song song = ringingSong();
    song.patterns[0].automation[{2, 4}].changes = {{"instrument.1.cutoff", 500.0}, {"own_instrument.1.cutoff", 900.0},
                                                   {"track.2.volume", 5.0}, {"own_track.2.volume", 80.0},
                                                   {"group.1.volume", 5.0}, {"own_group.volume", 60.0},
                                                   {"group.1.effect.1.filter.cutoff", 5000.0},
                                                   {"own_group.effect.1.filter.cutoff", 500.0}};
    song.trackGroups[0].effects[0] = TrackFilter{};
    Song expected = withoutAutomation(song);
    expected.patterns[0].automation[{2, 4}].changes = {{"instrument.1.cutoff", 900.0}, {"track.2.volume", 80.0},
                                                       {"group.1.volume", 60.0},
                                                       {"group.1.effect.1.filter.cutoff", 500.0}};
    CHECK(isSame(played(song, 10 * framesInStep), played(expected, 10 * framesInStep)));
}

TEST_CASE("own names mean the tracks of the row, so one pattern in two rows changes the instruments of each")
{
    Song song = ringingSong();
    song.trackLock = true;
    song.instruments.resize(16, song.instruments.front());
    for (Instrument& instrument : song.instruments)
        instrument.sound = Identity();
    storeTrackInstruments(song);
    song.order[0].at(1) = song.order[0].at(0); // Tracks 1 and 2, and again on tracks 5 and 6.
    for (TrackGroupSettings& group : song.trackGroups)
        group.effects[2] = TrackFilter{};
    REQUIRE(findProblem(song) == std::nullopt);
    Song named = song;
    song.patterns[0].automation[{0, 3}].changes = {{"own_instrument.2.cutoff", 300.0}, {"own_track.1.volume", 20.0},
                                                   {"own_group.volume", 50.0},
                                                   {"own_group.effect.3.filter.cutoff", 400.0}};
    named.patterns[0].automation[{0, 3}].changes = {{"instrument.2.cutoff", 300.0}, {"instrument.6.cutoff", 300.0},
                                                    {"track.1.volume", 20.0}, {"track.5.volume", 20.0},
                                                    {"group.1.volume", 50.0}, {"group.2.volume", 50.0},
                                                    {"group.1.effect.3.filter.cutoff", 400.0},
                                                    {"group.2.effect.3.filter.cutoff", 400.0}};
    const std::vector<float> sound = played(song, 10 * framesInStep);
    CHECK(isSame(sound, played(named, 10 * framesInStep)));
    CHECK(sound != played(withoutAutomation(song), 10 * framesInStep));
    for (const char* ofSecond : {"group.2.volume", "group.2.effect.3.filter.cutoff"}) {
        CAPTURE(ofSecond);
        Song without = named;
        without.patterns[0].automation[{0, 3}].changes.erase(ofSecond);
        CHECK(sound != played(without, 10 * framesInStep));
    }
}

TEST_CASE("notes can hold MUTE of four tracks and of one of them at once, and none of the two ends the other")
{
    Song song = ringingSong();
    auto& notes = song.patterns[0].automation;
    notes[{0, 2}].changes = {{"group.1.mute", "on"}, {"track.1.mute", "on"}};
    using Heard = std::array<bool, 3>; // Tracks 1 and 2, and track 6, which is not one of the four.
    Heard afterOne{};
    SUBCASE("that of the four ends first")
    {
        notes[{0, 14}].changes = {{"group.1.mute", "off"}};
        notes[{0, 22}].changes = {{"track.1.mute", "off"}};
        afterOne = {false, true, true};
    }
    SUBCASE("that of the one ends first")
    {
        notes[{0, 14}].changes = {{"track.1.mute", "off"}};
        notes[{0, 22}].changes = {{"group.1.mute", "off"}};
        afterOne = {false, false, true};
    }

    const auto same = playable(song);
    Recorder recorder;
    recorder.player->play({0, 0});
    const auto heardDuring = [&](int step) {
        recorder.record(*same, step * framesInStep - recorder.frames());
        recorder.record(*same, framesInStep);
        return Heard{recorder.levels.tracks[0] > 0, recorder.levels.tracks[1] > 0, recorder.levels.tracks[5] > 0};
    };
    CHECK(heardDuring(1) == Heard{true, true, true});
    CHECK(heardDuring(12) == Heard{false, false, true});
    CHECK(heardDuring(16) == afterOne);
    CHECK(heardDuring(24) == Heard{true, true, true});
}

TEST_CASE("what a person changes while the song plays is heard at once, and holds until the next automation note")
{
    Song song = ringingSong();
    song.patterns[0].automation[{0, 2}].changes = {{"instrument.1.cutoff", 400.0}, {"track.2.volume", 30.0}};
    song.patterns[0].automation[{0, 20}].changes = {{"instrument.1.cutoff", 600.0}};
    const Song plain = withoutAutomation(song);
    const Settings hand{{"instrument.1.cutoff", 9000.0}};
    constexpr int handMoves = 13 * framesInStep + 1234;

    Recorder automated;
    automated.player->play({0, 0});
    automated.record(*playable(song), handMoves);
    automated.record(*playable(setByHand(song, hand)), 26 * framesInStep - handMoves);

    Recorder byHand;
    byHand.player->play({0, 0});
    const auto until = [&](int frame, const Settings& settings) {
        byHand.record(*playable(setByHand(plain, settings)), frame - byHand.frames());
    };
    until(2 * framesInStep - framesAhead, {});
    until(2 * framesInStep, {{"track.2.volume", 30.0}});
    until(handMoves, {{"instrument.1.cutoff", 400.0}, {"track.2.volume", 30.0}});
    until(20 * framesInStep, {{"instrument.1.cutoff", 9000.0}, {"track.2.volume", 30.0}});
    until(26 * framesInStep, {{"instrument.1.cutoff", 600.0}, {"track.2.volume", 30.0}});
    CHECK(isSameButBefore(automated.sound, byHand.sound, {2 * framesInStep}, byHand.player->delayFrames()));
}

TEST_CASE("an oscillator that is switched on while the song plays has the automation notes that have passed")
{
    const Settings changes{{"instrument.2.oscillator.4.cutoff", 400.0}, {"instrument.2.oscillator.4.waveform", "saw"},
                           {"instrument.2.oscillator.4.width", 12.0}, {"instrument.2.sound_volume", 0.6}};
    Song on = songWithOscillators();
    on.patterns[0].automation[{3, 2}].changes = changes;
    Song off = on;
    off.instruments[1].otherOscillators[2]["oscillator"] = std::string("off");
    constexpr int switchedOn = 9 * framesInStep + 1000, switchedOff = 13 * framesInStep, onAgain = 16 * framesInStep + 10;
    constexpr int end = 24 * framesInStep;

    Recorder automated;
    automated.player->play({0, 0});
    const auto until = [](Recorder& recorder, int frame, const Song& song) {
        recorder.record(*playable(song), frame - recorder.frames());
    };
    until(automated, switchedOn, off);
    until(automated, switchedOff, on);
    until(automated, onAgain, off);
    until(automated, end, on);

    Recorder byHand;
    byHand.player->play({0, 0});
    const Song plainOn = withoutAutomation(on), plainOff = withoutAutomation(off);
    until(byHand, 2 * framesInStep, plainOff);
    until(byHand, switchedOn, setByHand(plainOff, changes));
    until(byHand, switchedOff, setByHand(plainOn, changes));
    until(byHand, onAgain, setByHand(plainOff, changes));
    until(byHand, end, setByHand(plainOn, changes));
    CHECK(isSame(automated.sound, byHand.sound));
}

TEST_CASE("an effect that is put in while the song plays has the automation notes that have passed, until it is moved")
{
    Rack rack = Rack::tracks;
    std::string place;
    SUBCASE("in the rack") { rack = Rack::tracks, place = "effect.3."; }
    SUBCASE("on Master") { rack = Rack::master, place = "master.effect.3."; }
    SUBCASE("on four tracks") { rack = Rack::group1, place = "group.1.effect.3."; }
    const Settings changes{{place + "filter.cutoff", 300.0}, {place + "filter.resonance", 80.0},
                           {place + "reverb.volume", 100.0}};
    Song song = ringingSong();
    song.tracks[0].sends[2] = Volume{100};
    song.patterns[0].automation[{3, 2}].changes = changes;
    const auto with = [rack](Song changed, const Effect& effect) {
        effectAt(changed, firstPlaceOf(rack) + 2) = effect;
        return changed;
    };
    const Effect moved = TrackFilter{.cutoff = Cutoff{5000}};
    const std::vector<std::pair<int, Effect>> until{{9 * framesInStep + 1000, NoEffect{}},
                                                    {12 * framesInStep, TrackFilter{}},
                                                    {15 * framesInStep + 10, Reverb{}},
                                                    {18 * framesInStep, TrackFilter{}},
                                                    {24 * framesInStep, moved}};
    Recorder automated;
    automated.player->play({0, 0});
    for (const auto& [frame, effect] : until)
        automated.record(*playable(with(song, effect)), frame - automated.frames());

    Recorder byHand;
    byHand.player->play({0, 0});
    const Song plain = withoutAutomation(song);
    byHand.record(*playable(plain), 2 * framesInStep);
    for (const auto& [frame, effect] : until) {
        Song now = setByHand(with(plain, effect), changes);
        if (effect == moved)
            now = with(now, TrackFilter{.cutoff = Cutoff{5000}, .resonance = Resonance{80}});
        byHand.record(*playable(now), frame - byHand.frames());
    }
    CHECK(isSame(automated.sound, byHand.sound));
}

TEST_CASE("a control that a person sets to the value that is saved already is heard with it again")
{
    Song song = ringingSong();
    Settings setByPerson{{"instrument.1.cutoff", 400.0}, {"instrument.2.waveform", "pulse"}}, others;
    SUBCASE("faders")
    {
        setByPerson.insert({{"track.6.mute", "on"}, {"master.volume", 40.0}});
        others = {{"track.2.volume", 30.0}};
    }
    SUBCASE("an effect on Master") // It would remember that automation moves a fader more quickly than a person.
    {
        song.masterEffects[3] = TrackFilter{};
        setByPerson.insert({"master.effect.4.filter.cutoff", 500.0});
    }
    Settings changes = setByPerson;
    changes.insert(others.begin(), others.end());
    song.patterns[0].automation[{0, 2}].changes = changes;
    song.patterns[0].automation[{0, 20}].changes = {{"instrument.1.cutoff", 600.0}};
    constexpr int handMoves = 13 * framesInStep + 1234;

    Recorder automated;
    automated.player->play({0, 0});
    automated.record(*playable(song), handMoves);
    const auto keep = [&](const std::string& control) {
        automated.player->add(KeepByHand{*automated::numberOf(*ControlName::from(control))});
    };
    for (const auto& setting : setByPerson)
        keep(setting.first);
    keep("track.9.volume"); // Nothing has changed this one.
    automated.record(*playable(song), 26 * framesInStep - handMoves);

    Recorder byHand;
    byHand.player->play({0, 0});
    const auto until = [&](int frame, const Settings& settings) {
        byHand.record(*playable(setByHand(withoutAutomation(song), settings)), frame - byHand.frames());
    };
    until(2 * framesInStep - framesAhead, {});
    until(2 * framesInStep, justBefore({}, changes));
    until(handMoves, changes);
    until(20 * framesInStep, others);
    others["instrument.1.cutoff"] = 600.0;
    until(26 * framesInStep, others);
    const std::vector<int> stepsOfFaders(fadersIn(changes).empty() ? 0 : 1, 2 * framesInStep);
    CHECK(isSameButBefore(automated.sound, byHand.sound, stepsOfFaders, byHand.player->delayFrames()));
}

TEST_CASE("a person who sets one oscillator to the value that is saved already leaves the others as they are")
{
    constexpr const char* ofSecond = "instrument.2.oscillator.2.cutoff";
    const Settings first{{"instrument.2.cutoff", 400.0}}, both{{"instrument.2.cutoff", 400.0}, {ofSecond, 300.0}};
    Song song = songWithOscillators();
    song.patterns[0].automation[{0, 2}].changes = both;
    constexpr int handMoves = 9 * framesInStep + 1234;

    Recorder automated;
    automated.player->play({0, 0});
    automated.record(*playable(song), handMoves);
    automated.player->add(KeepByHand{*automated::numberOf(*ControlName::from(ofSecond))});
    automated.record(*playable(song), 20 * framesInStep - handMoves);

    Recorder byHand;
    byHand.player->play({0, 0});
    const Song plain = withoutAutomation(song), onlyFirst = setByHand(plain, first);
    byHand.record(*playable(plain), 2 * framesInStep);
    byHand.record(*playable(setByHand(plain, both)), handMoves - byHand.frames());
    byHand.record(*playable(onlyFirst), 20 * framesInStep - handMoves);
    CHECK(isSame(automated.sound, byHand.sound));
}

TEST_CASE("another sound in the slot is heard as it is, also where it has the same settings as the one before")
{
    Song song = songWithOscillators();
    const Settings changes{{"instrument.1.cutoff", 400.0}, {"instrument.2.cutoff", 700.0},
                           {"instrument.2.oscillator.4.cutoff", 900.0}};
    song.patterns[0].automation[{0, 2}].changes = changes;
    Instrument other = song.instruments[0];
    other.sound = Identity();
    other.controls["resonance"] = 70.0;
    const auto withOther = [&](Song changed) {
        changed.instruments[0] = other;
        return changed;
    };
    constexpr int set = 9 * framesInStep + 1000;

    Recorder automated;
    automated.player->play({0, 0});
    automated.record(*playable(song), set);
    automated.record(*playable(withOther(song)), 20 * framesInStep - set);

    const Song plain = withoutAutomation(song);
    Recorder byHand;
    byHand.player->play({0, 0});
    byHand.record(*playable(plain), 2 * framesInStep);
    const Song changed = setByHand(plain, changes);
    byHand.record(*playable(changed), set - 2 * framesInStep);
    byHand.record(*playable(withOther(changed)), 20 * framesInStep - set);
    CHECK(isSame(automated.sound, byHand.sound));
}

TEST_CASE("when the pattern that plays is deleted, its changes hold like its notes, and no more of them come")
{
    Song song = ringingSong();
    song.patterns[0].automation[{0, 2}].changes = {{"instrument.1.cutoff", 400.0}};
    song.patterns[0].automation[{0, 14}].changes = {{"instrument.1.cutoff", 9000.0}};
    song.patterns[1].automation[{0, 18}].changes = {{"instrument.2.cutoff", 500.0}};
    Song deleted = song;
    deleted.order[0].at(0) = std::nullopt;
    deleted.patterns.erase(deleted.patterns.begin());
    Song erased = song;
    erased.patterns[0].automation.clear();
    std::vector<float> sounds[2];
    for (const bool isDeleted : {false, true}) {
        Recorder recorder;
        recorder.player->play({0, 0});
        recorder.record(*playable(song), 5 * framesInStep);
        recorder.record(*playable(isDeleted ? deleted : erased), 26 * framesInStep);
        sounds[isDeleted ? 1 : 0] = recorder.sound;
    }
    CHECK(isSame(sounds[0], sounds[1]));
}

TEST_CASE("an automation note that is erased while its change holds has done its work until the next start")
{
    Song song = ringingSong();
    song.masterEffects[0] = TrackFilter{};
    song.patterns[0].automation[{0, 2}].changes = {{"instrument.1.waveform", "organ"}, {"instrument.1.width", 20.0},
                                                   {"master.effect.1.filter.cutoff", 700.0}};
    constexpr int erased = 9 * framesInStep;
    Recorder recorder;
    recorder.player->play({0, 0});
    recorder.record(*playable(song), erased);
    recorder.record(*playable(withoutAutomation(song)), 16 * framesInStep - erased);
    CHECK(isSame(recorder.sound, played(song, 16 * framesInStep)));

    recorder.player->play({0, 0});
    recorder.record(*playable(withoutAutomation(song)), 5000); // Notes ring on from before, so only the state counts.
    recorder.player->stop();
    recorder.record(*playable(withoutAutomation(song)), 200'000);
    REQUIRE(recorder.player->isSilent());
}

TEST_CASE("after Stop, a key sounds as the song is saved, and Play begins without anything from before")
{
    Song song = ringingSong();
    song.masterEffects = {TrackFilter{}, NoEffect{}, Maximizer{}};
    song.patterns[0].automation[{0, 2}].changes = {{"instrument.1.cutoff", 200.0}, {"track.1.volume", 10.0},
                                                   {"master.effect.1.filter.cutoff", 300.0},
                                                   {"master.effect.3.maximizer.loudness", 20.0}};
    const auto same = playable(song);
    Recorder recorder;
    recorder.player->play({0, 0});
    recorder.record(*same, 5 * framesInStep);
    recorder.player->stop();
    recorder.record(*same, 2 * static_cast<int>(sampleRate));
    REQUIRE(recorder.player->isSilent());

    const Note note{.pitch = Pitch{60}};
    recorder.sound.clear();
    recorder.player->sound(0, note, 2);
    recorder.record(*same, static_cast<int>(sampleRate));
    Recorder fresh;
    fresh.player->sound(0, note, 2);
    fresh.record(*playable(withoutAutomation(song)), static_cast<int>(sampleRate));
    CHECK(isSame(recorder.sound, fresh.sound));

    recorder.record(*same, static_cast<int>(sampleRate));
    REQUIRE(recorder.player->isSilent());
    recorder.sound.clear();
    recorder.player->play({0, 0});
    recorder.record(*same, 5 * framesInStep);
    CHECK(isSame(recorder.sound, played(song, 5 * framesInStep)));
}

TEST_CASE("the first key after Stop is as loud as the song has it, and a tail that was muted stays silent")
{
    Song song = ringingSong();
    song.instruments[0].controls["release"] = 5000.0;
    song.patterns[0].automation[{0, 3}].changes = {{"track.1.mute", "on"}, {"track.2.volume", 5.0}};
    song.patterns[0].slots[1].fill(Empty{});
    song.patterns[1].slots[1].fill(Empty{});
    const auto same = playable(song);
    Recorder recorder;
    recorder.player->play({0, 0});
    recorder.record(*same, 6 * framesInStep);
    recorder.player->stop();
    recorder.record(*same, framesInStep);
    REQUIRE_FALSE(recorder.player->isSilent()); // The tail, which nobody hears.

    recorder.sound.clear();
    const Note note{.pitch = Pitch{60}, .instrument = InstrumentNumber{2}};
    recorder.player->sound(1, note, 2);
    recorder.record(*same, static_cast<int>(sampleRate));
    Recorder fresh;
    fresh.player->sound(1, note, 2);
    fresh.record(*same, static_cast<int>(sampleRate));
    CHECK_FALSE(isSilence(fresh.sound));
    CHECK(isSame(recorder.sound, fresh.sound));
}

TEST_CASE("the first note is as loud as its automation note says from its first sample on")
{
    Song song = ringingSong();
    song.patterns[0].automation[{0, 0}].changes = {{"track.1.volume", 0.0}, {"track.2.volume", 0.0}, {"track.6.mute", "on"}};
    CHECK(isSilence(played(song, 10 * framesInStep)));

    // Also at a later start, when the faders stand where they were.
    const auto same = playable(song);
    Recorder recorder;
    recorder.player->sound(0, Note{}, 1);
    recorder.record(*same, 2 * static_cast<int>(sampleRate));
    CHECK_FALSE(isSilence(recorder.sound));
    REQUIRE(recorder.player->isSilent());
    recorder.sound.clear();
    recorder.player->play({0, 0});
    recorder.record(*same, 10 * framesInStep);
    CHECK(isSilence(recorder.sound));
}

TEST_CASE("another song begins without the changes of the one before")
{
    Song song = ringingSong();
    song.masterEffects[0] = TrackFilter{};
    song.patterns[0].automation[{0, 0}].changes = {{"instrument.1.cutoff", 200.0}, {"master.volume", 5.0},
                                                   {"master.effect.1.filter.cutoff", 300.0}};
    Song other = withoutAutomation(ringingSong());
    other.masterEffects[0] = TrackFilter{};
    Recorder recorder;
    recorder.player->play({0, 0});
    recorder.record(*playable(song), 3 * framesInStep);
    recorder.player->stop();
    recorder.record(*playable(song), 2 * static_cast<int>(sampleRate));
    REQUIRE(recorder.player->isSilent());
    recorder.sound.clear();
    recorder.player->play({0, 0});
    recorder.record(*playable(other), 10 * framesInStep);
    CHECK(isSame(recorder.sound, played(other, 10 * framesInStep)));
}

TEST_CASE("with another sample rate, the song goes on with what automation notes have changed")
{
    Song song = ringingSong();
    song.patterns[0].automation[{0, 2}].changes = {{"track.1.mute", "on"}, {"track.2.mute", "on"}, {"track.6.mute", "on"}};
    LiveEngine engine;
    engine.prepare(sampleRate, 512);
    engine.setSong(std::make_shared<const Song>(song));
    engine.play({0, 0});
    std::vector<float> left(6 * framesInStep);
    std::vector<float> right(left.size());
    engine.process(left.data(), right.data(), static_cast<int>(left.size()));
    CHECK_FALSE(isSilence(left));
    engine.prepare(44100, 512);
    engine.process(left.data(), right.data(), static_cast<int>(left.size()));
    CHECK(engine.playhead().state == PlayState::playing);
    CHECK(isSilence(left));
}

TEST_CASE("as many changes on one step as a song can have are made without allocating anything")
{
    Song song = ringingSong();
    song.instruments.resize(99, song.instruments.front());
    for (Instrument& instrument : song.instruments)
        instrument.sound = Identity();
    int changed = 0;
    for (int row = 0; row < rowCount; ++row) {
        for (int track = 0; track < tracksInPattern; ++track) {
            ControlChanges& changes = song.patterns[static_cast<std::size_t>(row)].automation[{track, 1}].changes;
            for (; static_cast<int>(changes.size()) < mostChangesInNote; ++changed) {
                const ControlInfo& info = controlTable()[static_cast<std::size_t>(changed) % controlCount];
                changes["instrument." + std::to_string(1 + changed / static_cast<int>(controlCount) % 99) + "."
                        + std::string(info.id)] = anotherValue(info, song.instruments[0]);
            }
        }
    }
    REQUIRE(findProblem(song) == std::nullopt);
    CHECK_FALSE(isSilence(played(song, 3 * framesInStep))); // The recorder checks the allocations.
    CHECK_FALSE(isSilence(played(song, 3 * framesInStep, {0, 2}, {}, PlayDirection::backwards)));
}
