#include "app.h"
#include "core/model/EffectControls.h"
#include "synth/AutomationText.h"
#include "synth/ControlLayout.h"
#include "synth/ToText.h"

#include <doctest/doctest.h>

using namespace iconsequence;

namespace {
juce::String linesOf(const ControlChanges& changes, const Song& song)
{
    juce::StringArray lines;
    for (const auto& change : textOf(changes, song)) {
        lines.add(change.control + " = " + change.value);
        CHECK((!change.name || changes.contains(change.name->text())));
    }
    return lines.joinIntoString("; ");
}

juce::String linesOf(const ControlChanges& changes)
{
    static const Song empty;
    return linesOf(changes, empty);
}
} // namespace

TEST_CASE("the changes of an automation note in words")
{
    const std::string on = "on", off = "off", steps = "8_steps", low = "low", never = "never", together = "all_at_once",
                      highPass = "high_pass", bandPass = "band_pass", steep = "48";
    CHECK(linesOf({{"instrument.6.lfo_steps", steps}}) == "Instrument 6, LFO speed = 8 steps");
    CHECK(linesOf({{"instrument.6.lfo_steps", std::string{"0.33_steps"}}}) ==
          juce::String::fromUTF8("Instrument 6, LFO speed = ⅓ step"));
    CHECK(linesOf({{"instrument.6.length_steps", steps}}) == "Instrument 6, Length = 8 steps (1/2)");
    CHECK(linesOf({{"instrument.2.cutoff", 400.0}}) == "Instrument 2, Cutoff = 400 Hz");
    CHECK(linesOf({{"instrument.2.filter_type", low}}) == "Instrument 2, Filter type = Low");
    CHECK(linesOf({{"instrument.2.sweep_time", 200.0}}) == "Instrument 2, Sweep time = 200 ms");
    CHECK(linesOf({{"instrument.2.oscillator.4.sweep_time", 200.0}}) ==
          "Instrument 2, oscillator 4, Sweep time = 200 ms");
    CHECK(linesOf({{"instrument.2.sound_volume", 0.5}}) == "Instrument 2, Volume of all four = -6 dB");
    CHECK(linesOf({{"instrument.2.volume", 0.5}}) == "Instrument 2, Volume = -6 dB");
    CHECK(linesOf({{"instrument.2.arpeggio", on}}) == "Instrument 2, Arp = On");
    CHECK(linesOf({{"instrument.2.arpeggio_3", 7.0}}) == "Instrument 2, Arp pitch 2 = +7 st");
    CHECK(linesOf({{"instrument.2.arpeggio_4", off}}) == "Instrument 2, Arp pitch 3 = Off");
    CHECK(linesOf({{"instrument.2.arpeggio_speed", together}}) == "Instrument 2, Arp speed = All at once");
    CHECK(linesOf({{"track.16.volume", 80.0}}) == "Track 16, Volume = 80%");
    CHECK(linesOf({{"track.3.mute", on}}) == "Track 3, MUTE = on");
    CHECK(linesOf({{"track.3.send_8", 40.0}}) == "Track 3, Send to FX 8 = 40%");
    CHECK(linesOf({{"group.2.volume", 70.0}}) == "Tracks 5-8, Volume = 70%");
    CHECK(linesOf({{"group.4.solo", on}}) == "Tracks 13-16, SOLO = on");
    CHECK(linesOf({{"master.volume", 100.0}}) == "Master, Volume = 100%");
    CHECK(linesOf({{"effect.1.delay.left", 1.0}}) == "FX 1 Delay, Left = 1 step");
    CHECK(linesOf({{"effect.1.delay.left", 1.0 / 3}}) == juce::String::fromUTF8("FX 1 Delay, Left = ⅓ step"));
    CHECK(linesOf({{"effect.1.delay.high_cut", 2500.0}}) == "FX 1 Delay, High cut = 2.5 kHz");
    CHECK(linesOf({{"effect.1.delay.duck", 40.0}}) == "FX 1 Delay, Duck = 40%");
    CHECK(linesOf({{"effect.1.delay.tape", 100.0}}) == "FX 1 Delay, Tape = 100%");
    CHECK(linesOf({{"effect.1.delay.ping_pong", on}}) == "FX 1 Delay, Ping-pong = On");
    CHECK(linesOf({{"effect.8.reverb.length_ms", 1500.0}}) == "FX 8 Reverb, Length = 1.5 s");
    CHECK(linesOf({{"effect.8.reverb.gap_ms", 25.0}}) == "FX 8 Reverb, Gap = 25 ms");
    CHECK(linesOf({{"effect.8.reverb.gap_steps", 1.5}}) == "FX 8 Reverb, Gap = 1.5 steps");
    CHECK(linesOf({{"effect.8.reverb.shimmer", 40.0}}) == "FX 8 Reverb, Shimmer = 40%");
    CHECK(linesOf({{"effect.8.reverb.duck", 60.0}}) == "FX 8 Reverb, Duck = 60%");
    CHECK(linesOf({{"effect.8.reverb.freeze", on}}) == "FX 8 Reverb, Freeze = On");
    CHECK(linesOf({{"effect.3.filter.resonance", 40.0}}) == "FX 3 Filter, Resonance = 40%");
    CHECK(linesOf({{"effect.4.eq.band.2.gain", 3.5}}) == "FX 4 EQ, band 2 Gain = +3.5 dB");
    CHECK(linesOf({{"effect.4.eq.band.1.frequency", 82.0}}) == "FX 4 EQ, band 1 Frequency = 82 Hz");
    CHECK(linesOf({{"effect.4.eq.band.5.q", 1.7}}) == "FX 4 EQ, band 5 Q = 1.7");
    CHECK(linesOf({{"effect.4.eq.band.1.type", highPass}}) == "FX 4 EQ, band 1 Type = High pass");
    CHECK(linesOf({{"effect.4.eq.band.3.type", bandPass}}) == "FX 4 EQ, band 3 Type = Band pass");
    CHECK(linesOf({{"effect.4.eq.band.5.type", off}}) == "FX 4 EQ, band 5 Type = Off");
    CHECK(linesOf({{"effect.4.eq.band.5.slope", steep}}) == "FX 4 EQ, band 5 Slope = 48 dB/oct");
    CHECK(linesOf({{"effect.4.eq.band.5.shift", 40.0}}) == "FX 4 EQ, band 5 Shift = +40%");
    CHECK(linesOf({{"effect.4.eq.band.5.shift", 0.0}}) == "FX 4 EQ, band 5 Shift = 0%");
    CHECK(linesOf({{"effect.4.eq.band.1.part", std::string("sides")}}) == "FX 4 EQ, band 1 Part = Sides");
    CHECK(linesOf({{"effect.4.eq.band.2.part", std::string("middle")}}) == "FX 4 EQ, band 2 Part = Middle");
    CHECK(linesOf({{"effect.4.eq.band.5.threshold", std::string("off")}}) == "FX 4 EQ, band 5 Threshold = Off");
    CHECK(linesOf({{"effect.4.eq.band.5.threshold", -30.0}})
          == juce::String::fromUTF8("FX 4 EQ, band 5 Threshold = −30 dB"));
    CHECK(linesOf({{"effect.4.eq.band.5.threshold", 0.0}}) == "FX 4 EQ, band 5 Threshold = 0 dB");
    CHECK(linesOf({{"effect.3.filter.type", low}}) == "FX 3 Filter, Type = Low");
    CHECK(linesOf({{"effect.3.filter.on", off}}) == "FX 3 Filter = Off");
    CHECK(linesOf({{"effect.8.reverb.gap_sync", on}}) == "FX 8 Reverb, Gap sync = On");
    CHECK(linesOf({{"effect.5.compressor.ratio", 3.5}}) == "FX 5 Compressor, Ratio = 3.5:1");
    CHECK(linesOf({{"effect.5.compressor.attack_ms", 33.0}}) == "FX 5 Compressor, Attack = 33 ms");
    CHECK(linesOf({{"effect.5.compressor.gain", 4.5}}) == "FX 5 Compressor, Gain = +4.5 dB");
    CHECK(linesOf({{"effect.5.compressor.mix", 40.0}}) == "FX 5 Compressor, Mix = 40%");
    CHECK(linesOf({{"effect.5.compressor.sidechain", 3.0}}) == "FX 5 Compressor, Sidechain = Track 3");
    CHECK(linesOf({{"group.2.effect.1.compressor.sidechain", 0.0}}) ==
          "Tracks 5-8 FX 1 Compressor, Sidechain = Off");
    CHECK(linesOf({{"effect.5.compressor.bass_cut", 120.0}}) == "FX 5 Compressor, Bass cut = 120 Hz");
    CHECK(linesOf({{"effect.5.compressor.bass_cut", 0.0}}) == "FX 5 Compressor, Bass cut = Off");
    CHECK(linesOf({{"effect.5.compressor.auto_gain", on}}) == "FX 5 Compressor, Auto Gain = On");
    CHECK(linesOf({{"effect.5.compressor.auto_gain", off}}) == "FX 5 Compressor, Auto Gain = Off");
    CHECK(linesOf({{"effect.6.pumper.depth", 70.0}}) == "FX 6 Pumper, Depth = 70%");
    CHECK(linesOf({{"effect.6.pumper.speed_steps", 8.0}}) == "FX 6 Pumper, Speed = 8 steps");
    CHECK(linesOf({{"effect.6.pumper.speed_steps", 0.25}}) == juce::String::fromUTF8("FX 6 Pumper, Speed = ¼ step"));
    CHECK(linesOf({{"effect.6.pumper.speed_hz", 2.5}}) == "FX 6 Pumper, Speed = 2.5 Hz");
    CHECK(linesOf({{"effect.6.pumper.sync", off}}) == "FX 6 Pumper, Speed sync = Off");
    CHECK(linesOf({{"effect.6.pumper.sidechain", 12.0}}) == "FX 6 Pumper, Sidechain = Track 12");
    CHECK(linesOf({{"effect.6.pumper.sidechain", 0.0}}) == "FX 6 Pumper, Sidechain = Off");
    CHECK(linesOf({{"effect.6.pumper.bass_only", 123.0}}) == "FX 6 Pumper, Bass only = below 123 Hz");
    CHECK(linesOf({{"effect.6.pumper.bass_only", 0.0}}) == "FX 6 Pumper, Bass only = Off");
    CHECK(linesOf({{"effect.6.pumper.on", off}}) == "FX 6 Pumper = Off");
    CHECK(linesOf({{"effect.6.gate.range", 12.0}}) == juce::String::fromUTF8("FX 6 Gate, Range = −12 dB"));
    CHECK(linesOf({{"effect.6.gate.range", 61.0}}) == "FX 6 Gate, Range = Full");
    CHECK(linesOf({{"effect.6.gate.sidechain", 2.0}}) == "FX 6 Gate, Sidechain = Track 2");
    CHECK(linesOf({{"effect.6.gate.sidechain", 0.0}}) == "FX 6 Gate, Sidechain = Off");
    CHECK(linesOf({{"master.effect.2.eq.band.2.gain", 3.5}}) == "Master 2 EQ, band 2 Gain = +3.5 dB");
    CHECK(linesOf({{"master.effect.4.maximizer.loudness", 6.0}}) == "Master 4 Maximizer, Loudness = +6.0 dB");
    CHECK(linesOf({{"master.effect.1.delay.on", off}}) == "Master 1 Delay = Off");
    CHECK(linesOf({{"master.effect.8.delay.volume", 40.0}}) == "Master 8 Delay, Volume = 40%");
    CHECK(linesOf({{"group.2.effect.1.eq.band.2.gain", 3.5}}) == "Tracks 5-8 FX 1 EQ, band 2 Gain = +3.5 dB");
    CHECK(linesOf({{"group.4.effect.4.gate.on", off}}) == "Tracks 13-16 FX 4 Gate = Off");
    CHECK(linesOf({{"effect.6.gate.hold_ms", 120.0}}) == "FX 6 Gate, Hold = 120 ms");
    CHECK(linesOf({{"effect.7.tube_drive.drive", 75.0}}) == "FX 7 Tube drive, Drive = 75%");
    CHECK(linesOf({{"effect.7.tube_drive.clean_bass", 150.0}}) == "FX 7 Tube drive, Clean bass = 150 Hz");
    CHECK(linesOf({{"effect.7.tube_drive.clean_bass", 123.0}}) == "FX 7 Tube drive, Clean bass = 123 Hz");
    CHECK(linesOf({{"effect.7.tube_drive.clean_bass", 0.0}}) == "FX 7 Tube drive, Clean bass = Off");
    CHECK(shortTextOf({{"effect.7.tube_drive.clean_bass", 150.0}}) == "Bass");
    CHECK(linesOf({{"effect.7.tube_drive.mode", std::string("tube")}}) == "FX 7 Tube drive, Mode = Tube");
    CHECK(linesOf({{"effect.7.tube_drive.mode", std::string("tape")}}) == "FX 7 Tube drive, Mode = Tape");
    CHECK(linesOf({{"effect.7.tube_drive.mode", std::string("transistor")}})
          == "FX 7 Tube drive, Mode = Transistor");
    CHECK(shortTextOf({{"effect.7.tube_drive.mode", std::string("tape")}}) == "Mode");
    CHECK(linesOf({{"effect.8.amp.treble", 75.0}}) == "FX 8 Amp, Treble = 75%");
    CHECK(linesOf({{"effect.8.amp.sweet_spot", 1230.0}}) == "FX 8 Amp, Sweet spot = 1.23 kHz");
    CHECK(linesOf({{"effect.8.amp.model", std::string("metal")}}) == "FX 8 Amp, Model = Metal");
    CHECK(linesOf({{"effect.8.amp.model", std::string("american_tweed")}}) == "FX 8 Amp, Model = American tweed");
    CHECK(linesOf({{"effect.8.amp.model", std::string("british_chime")}}) == "FX 8 Amp, Model = British chime");
    CHECK(linesOf({{"effect.8.amp.model", std::string("tiny_radio")}}) == "FX 8 Amp, Model = Tiny radio");
    CHECK(linesOf({{"effect.8.amp.box", std::string("standard")}}) == "FX 8 Amp, Box = Standard");
    CHECK(linesOf({{"effect.8.amp.box", std::string("small")}}) == "FX 8 Amp, Box = Small");
    CHECK(linesOf({{"effect.8.amp.box", std::string("open")}}) == "FX 8 Amp, Box = Open");
    CHECK(linesOf({{"effect.8.amp.box", std::string("wall")}}) == "FX 8 Amp, Box = Wall");
    CHECK(linesOf({{"effect.8.amp.box", std::string("direct")}}) == "FX 8 Amp, Box = Direct");
    CHECK(shortTextOf({{"effect.8.amp.box", std::string("wall")}}) == "Box");
    CHECK(linesOf({{"effect.8.amp.mic", std::string("near_center")}}) == "FX 8 Amp, Mic = Near center");
    CHECK(linesOf({{"effect.8.amp.mic", std::string("near_rim")}}) == "FX 8 Amp, Mic = Near rim");
    CHECK(linesOf({{"effect.8.amp.mic", std::string("far_center")}}) == "FX 8 Amp, Mic = Far center");
    CHECK(linesOf({{"effect.8.amp.mic", std::string("far_rim")}}) == "FX 8 Amp, Mic = Far rim");
    CHECK(shortTextOf({{"effect.8.amp.mic", std::string("far_rim")}}) == "Mic");
    {
        Song withAmp;
        withAmp.effects[7] = Amp{};
        withAmp.masterEffects[1] = Amp{};
        CHECK(inOneLine(textOf({{"effect.8.amp.box", std::string("wall")}}, withAmp).front()) == "FX 8 Amp, Box: Wall");
        CHECK(inOneLine(textOf({{"master.effect.2.amp.mic", std::string("far_rim")}}, withAmp).front()) ==
              "Master 2 Amp, Mic: Far rim");
    }
    CHECK(linesOf({{"effect.8.tremolo.speed_steps", 3.0}}) == "FX 8 Tremolo, Speed = 3 steps");
    CHECK(linesOf({{"effect.8.tremolo.speed_steps", 1.5}}) ==
          juce::String::fromUTF8("FX 8 Tremolo, Speed = 1½ steps"));
    CHECK(linesOf({{"effect.8.tremolo.speed_hz", 6.5}}) == "FX 8 Tremolo, Speed = 6.5 Hz");
    CHECK(linesOf({{"effect.8.tremolo.steps", on}}) == "FX 8 Tremolo, Steps = On");
    CHECK(linesOf({{"effect.8.tremolo.steps", off}}) == "FX 8 Tremolo, Steps = Off");
    CHECK(linesOf({{"master.effect.3.tremolo.stereo", 80.0}}) == "Master 3 Tremolo, Stereo = 80%");
    CHECK(linesOf({{"effect.1.crusher.bits", 1.0}}) == "FX 1 Crusher, Bits = 1");
    CHECK(linesOf({{"effect.1.crusher.rate_hz", 11000.0}}) == "FX 1 Crusher, Rate = 11 kHz");
    CHECK(linesOf({{"effect.1.crusher.jitter", 40.0}}) == "FX 1 Crusher, Jitter = 40%");
    CHECK(linesOf({{"effect.1.crusher.clean_bass", 123.0}}) == "FX 1 Crusher, Clean bass = 123 Hz");
    CHECK(linesOf({{"effect.1.crusher.clean_bass", 0.0}}) == "FX 1 Crusher, Clean bass = Off");
    CHECK(shortTextOf({{"effect.1.crusher.clean_bass", 123.0}}) == "Bass");
    CHECK(linesOf({{"master.effect.4.crusher.volume", 3.5}}) == "Master 4 Crusher, Volume = +3.5 dB");
    CHECK(linesOf({{"effect.8.fuzz.fuzz", 75.0}}) == "FX 8 Fuzz, Fuzz = 75%");
    CHECK(linesOf({{"effect.7.distortion.gain", 80.0}}) == "FX 7 Distortion, Gain = 80%");
    CHECK(linesOf({{"effect.7.distortion.bass", 40.0}}) == "FX 7 Distortion, Bass = 40%");
    CHECK(linesOf({{"effect.7.distortion.treble", 65.0}}) == "FX 7 Distortion, Treble = 65%");
    CHECK(linesOf({{"effect.7.distortion.scoop", -35.0}}) ==
          juce::String::fromUTF8("FX 7 Distortion, Scoop = −35%"));
    CHECK(linesOf({{"effect.7.distortion.sweet_spot", 1200.0}}) == "FX 7 Distortion, Sweet spot = 1.2 kHz");
    CHECK(linesOf({{"effect.7.distortion.magic", 55.0}}) == "FX 7 Distortion, Magic = 55%");
    CHECK(linesOf({{"effect.7.distortion.ball", std::string("shoot")}}) == "FX 7 Distortion, Ball = Shoot");
    CHECK(linesOf({{"effect.7.distortion.ball", std::string("roll")}}) == "FX 7 Distortion, Ball = Roll");
    CHECK(linesOf({{"effect.7.distortion.sync", off}}) == "FX 7 Distortion, Speed sync = Off");
    CHECK(linesOf({{"effect.7.distortion.speed_steps", 4.0}}) == "FX 7 Distortion, Speed = 4 steps");
    CHECK(linesOf({{"effect.7.distortion.speed_hz", 2.5}}) == "FX 7 Distortion, Speed = 2.5 Hz");
    CHECK(linesOf({{"effect.7.distortion.volume", -3.5}}) ==
          juce::String::fromUTF8("FX 7 Distortion, Volume = −3.5 dB"));
    CHECK(linesOf({{"master.effect.1.distortion.mix", 60.0}}) == "Master 1 Distortion, Mix = 60%");
    CHECK(linesOf({{"effect.2.chorus.warm", on}}) == "FX 2 Chorus, Warm = On");
    CHECK(linesOf({{"effect.2.chorus.speed_hz", 0.05}}) == "FX 2 Chorus, Speed = 0.05 Hz");
    CHECK(linesOf({{"master.effect.1.chorus.mix", 75.0}}) == "Master 1 Chorus, Mix = 75%");

    // A song of a newer version can have these. They are kept, so they are shown.
    CHECK(linesOf({{"instrument.2.wobble", 3.0}}) == "Instrument 2, a control of a newer version = 3");
    CHECK(linesOf({{"track.2.pan", -0.25}}) == "Track 2, a control of a newer version = -0.25");
    CHECK(linesOf({{"group.1.send_1", 40.0}}) == "Tracks 1-4, a control of a newer version = 40");
    CHECK(linesOf({{"track.2.send_9", 40.0}}) == "Track 2, a control of a newer version = 40");
    CHECK(linesOf({{"effect.2.chorus.volume", 40.0}}) == "FX 2, a control of a newer version = 40");
    CHECK(linesOf({{"effect.2.eq.band.6.type", highPass}}) == "FX 2, a control of a newer version = high_pass");
    CHECK(linesOf({{"effect.2.eq.band.6.gain", 4.0}}) == "FX 2, a control of a newer version = 4");
    CHECK(linesOf({{"master.effect.2.chorus.volume", 40.0}}) == "Master 2, a control of a newer version = 40");
    CHECK(linesOf({{"master.effect.9.delay.volume", 40.0}}) == "Something of a newer version = 40");
    CHECK(linesOf({{"effect 1", never}}) == "Something of a newer version = never");
}

TEST_CASE("every setting of an effect that a note can change has words, in the slot too")
{
    for (const std::string place : {"effect.2.", "master.effect.2."})
        for (const auto& control : effectControls()) {
            const auto name = place + std::string{control.kind} + "." + std::string{control.setting};
            CAPTURE(name);
            const ControlChanges changes{{name, control.stored(control.highest)}};
            CHECK_FALSE(linesOf(changes).contains("newer"));
            CHECK(linesOf(changes).contains("Gap sync") == (control.setting == "gap_sync"));
            CHECK(shortTextOf(changes) != "?");
            CHECK(shortTextOf(changes).length() <= 7);
        }
}

TEST_CASE("a note says when the effect that it changes is not there")
{
    const auto lineOf = [](const Song& song) {
        return inOneLine(textOf({{"effect.3.filter.cutoff", 800.0}}, song).front());
    };
    Song song;
    CHECK(lineOf(song) == "FX 3 Filter, Cutoff: 800 Hz (no Filter in FX 3 now)");
    song.effects[2] = Reverb{};
    CHECK(lineOf(song) == "FX 3 Filter, Cutoff: 800 Hz (no Filter in FX 3 now)");
    song.effects[2] = TrackFilter{.isOn = false};
    CHECK(lineOf(song) == "FX 3 Filter, Cutoff: 800 Hz");
}

TEST_CASE("a note gives the Gain of a filter in decibels")
{
    Song song;
    song.effects[2] = TrackFilter{};
    CHECK(inOneLine(textOf({{"effect.3.filter.gain", 8.0}}, song).front()) == "FX 3 Filter, Gain: +8.0 dB");
}

TEST_CASE("a note says whether it switches the 24 dB of a filter on or off")
{
    Song song;
    song.effects[2] = TrackFilter{};
    const auto lineOf = [&](const std::string& word) {
        return inOneLine(textOf({{"effect.3.filter.slope", word}}, song).front());
    };
    CHECK(lineOf("24") == "FX 3 Filter, 24 dB: On");
    CHECK(lineOf("12") == "FX 3 Filter, 24 dB: Off");
}

TEST_CASE("a note says when the effect that it changes is not on Master, whatever stands in the rack")
{
    const auto lineOf = [](const Song& song) {
        return inOneLine(textOf({{"master.effect.3.filter.cutoff", 800.0}}, song).front());
    };
    Song song;
    song.effects[2] = TrackFilter{};
    CHECK(lineOf(song) == "Master 3 Filter, Cutoff: 800 Hz (no Filter in Master 3 now)");
    song.masterEffects[2] = TrackFilter{};
    song.effects[2] = NoEffect{};
    CHECK(lineOf(song) == "Master 3 Filter, Cutoff: 800 Hz");
}

TEST_CASE("a note says when the effect that it changes is not on these four tracks, whatever others have")
{
    const auto lineOf = [](const Song& song) {
        return inOneLine(textOf({{"group.3.effect.3.filter.cutoff", 800.0}}, song).front());
    };
    Song song;
    song.effects[2] = TrackFilter{};
    song.masterEffects[2] = TrackFilter{};
    song.trackGroups[1].effects[2] = TrackFilter{};
    CHECK(lineOf(song) == "Tracks 9-12 FX 3 Filter, Cutoff: 800 Hz (no Filter in Tracks 9-12 FX 3 now)");
    song.trackGroups[2].effects[2] = TrackFilter{};
    CHECK(lineOf(song) == "Tracks 9-12 FX 3 Filter, Cutoff: 800 Hz");
}

TEST_CASE("a note says when it changes the Gain of a band that has none")
{
    const auto linesFor = [](EqBand::Type type, ControlChanges changes = {}) {
        Song song;
        Eq eq;
        eq.bands[0].type = type;
        song.effects[3] = eq;
        changes["effect.4.eq.band.1.gain"] = 3.0;
        changes["effect.4.eq.band.1.q"] = 1.0;
        juce::StringArray lines;
        for (const auto& change : textOf(changes, song))
            lines.add(inOneLine(change));
        return lines.joinIntoString("; ");
    };
    CHECK(linesFor(EqBand::Type::lowShelf) == "FX 4 EQ, band 1 Gain: +3.0 dB; FX 4 EQ, band 1 Q: 1.0");
    CHECK(linesFor(EqBand::Type::highPass) ==
          "FX 4 EQ, band 1 Gain: +3.0 dB (only with Shelf or Bell); FX 4 EQ, band 1 Q: 1.0");

    // A note that changes the type itself has the last word.
    const std::string highPass = "high_pass", lowPass = "low_pass", bell = "bell";
    CHECK(
        linesFor(EqBand::Type::lowShelf, {{"effect.4.eq.band.1.type", highPass}}) ==
        "FX 4 EQ, band 1 Type: High pass; FX 4 EQ, band 1 Gain: +3.0 dB (only with Shelf or Bell); "
        "FX 4 EQ, band 1 Q: 1.0");
    CHECK(linesFor(EqBand::Type::highPass, {{"effect.4.eq.band.1.type", bell}}) ==
          "FX 4 EQ, band 1 Type: Bell; FX 4 EQ, band 1 Gain: +3.0 dB; FX 4 EQ, band 1 Q: 1.0");
    // The type of another band is no reason.
    CHECK(linesFor(EqBand::Type::lowShelf, {{"effect.4.eq.band.5.type", lowPass}}) ==
          "FX 4 EQ, band 1 Gain: +3.0 dB; FX 4 EQ, band 1 Q: 1.0; FX 4 EQ, band 5 Type: Low pass");
}

TEST_CASE("a note says that its Gain needs a Shelf or a Bell when another note makes a Pass of the band")
{
    const ControlChanges gain{{"effect.4.eq.band.1.gain", 3.0}};
    const juce::String plain{"FX 4 EQ, band 1 Gain: +3.0 dB"}, withRemark = plain + " (only with Shelf or Bell)";
    Song song;
    song.effects[3] = Eq{};
    song.patterns.resize(2);
    auto& changesOfOther = song.patterns[1].automation[{2, 5}].changes;
    const auto lineOf = [&song](const ControlChanges& changes) {
        const auto all = textOf(changes, song);
        const auto line = std::ranges::find(all, juce::String{"FX 4 EQ, band 1 Gain"}, &ChangeText::control);
        REQUIRE(line != all.end());
        return inOneLine(*line);
    };
    const auto typeIn = [](const char* name, const char* type) { return ControlChanges{{name, std::string{type}}}; };
    CHECK(lineOf(gain) == plain);
    changesOfOther = typeIn("effect.4.eq.band.1.type", "high_pass");
    CHECK(lineOf(gain) == withRemark);
    auto withBell = gain;
    withBell["effect.4.eq.band.1.type"] = std::string{"bell"}; // This note says itself what the band is.
    CHECK(lineOf(withBell) == plain);

    for (const auto* other : {"effect.4.eq.band.5.type", "effect.5.eq.band.1.type", "master.effect.4.eq.band.1.type"}) {
        CAPTURE(other);
        changesOfOther = typeIn(other, "high_pass");
        CHECK(lineOf(gain) == plain);
    }
    changesOfOther = typeIn("effect.4.eq.band.1.type", "bell");
    CHECK(lineOf(gain) == plain);

    // The song has a Pass, and the other note makes a Bell of it. The words are right before that note and after it.
    std::get<Eq>(song.effects[3]).bands[0].type = EqBand::Type::highPass;
    CHECK(lineOf(gain) == withRemark);
}

TEST_CASE("for the Gain in an EQ of four tracks, a note counts whose own names mean these four")
{
    Song song;
    song.trackGroups[1].effects[0] = Eq{};
    song.patterns = {Pattern{.id = patternWithNumber(0)}, Pattern{.id = patternWithNumber(1)}};
    auto& other = song.patterns[1].automation[{2, 5}].changes;
    const auto hasRemark = [&song] {
        const auto line = inOneLine(textOf({{"group.2.effect.1.eq.band.1.gain", 3.0}}, song).front());
        REQUIRE(line.startsWith("Tracks 5-8 FX 1 EQ, band 1 Gain: +3.0 dB"));
        return line.endsWith("(only with Shelf or Bell)");
    };
    const std::string pass = "high_pass";
    other = {{"group.2.effect.1.eq.band.1.type", pass}};
    CHECK(hasRemark());
    other = {{"group.3.effect.1.eq.band.1.type", pass}};
    CHECK_FALSE(hasRemark());

    other = {{"own_group.effect.1.eq.band.1.type", pass}};
    song.order = {Column::with(patternWithNumber(0), 1)};
    CHECK_FALSE(hasRemark()); // It plays nowhere.
    song.order.push_back(Column::with(patternWithNumber(1), 2));
    CHECK_FALSE(hasRemark());
    song.order.push_back(Column::with(patternWithNumber(1), 1));
    CHECK(hasRemark());
    other = {{"own_group.effect.2.eq.band.1.type", pass}};
    CHECK_FALSE(hasRemark());
}

TEST_CASE("a note says that a Slope needs a Pass and a Shift needs a Shelf")
{
    Song song;
    Eq eq;
    const auto remarkWith = [&](EqBand::Type type, const ControlChanges& changes) {
        eq.bands[2].type = type;
        song.effects[3] = eq;
        return textOf(changes, song).front().remark;
    };
    const ControlChanges slope{{"effect.4.eq.band.3.slope", std::string{"24"}}};
    const ControlChanges shift{{"effect.4.eq.band.3.shift", 40.0}};
    using Type = EqBand::Type;
    for (const auto type : {Type::lowPass, Type::highPass, Type::bandPass})
        CHECK(remarkWith(type, slope).isEmpty());
    for (const auto type : {Type::off, Type::bell, Type::lowShelf, Type::highShelf})
        CHECK(remarkWith(type, slope) == "only with a Pass");
    for (const auto type : {Type::lowShelf, Type::highShelf})
        CHECK(remarkWith(type, shift).isEmpty());
    for (const auto type : {Type::off, Type::bell, Type::lowPass, Type::highPass, Type::bandPass})
        CHECK(remarkWith(type, shift) == "only with a Shelf");
}

TEST_CASE("a note says when the band whose settings it changes is off, or another note switches it off")
{
    const ControlChanges three{{"effect.4.eq.band.2.frequency", 500.0},
                               {"effect.4.eq.band.2.gain", 3.0},
                               {"effect.4.eq.band.2.q", 2.0},
                               {"effect.4.eq.band.2.part", std::string{"sides"}},
                               {"effect.4.eq.band.2.threshold", -30.0}};
    Song song;
    song.effects[3] = Eq{};
    song.patterns.resize(1);
    const auto remarks = [&song](const ControlChanges& changes) {
        juce::StringArray all;
        for (const auto& change : textOf(changes, song))
            all.add(change.remark);
        return all;
    };
    const juce::StringArray none{"", "", "", "", ""};
    const juce::StringArray whileOff{"not while Type is Off", "only with Shelf or Bell", "not while Type is Off",
                                     "not while Type is Off", "only with Shelf or Bell"};
    CHECK(remarks(three) == none);

    song.patterns[0].automation[{2, 5}].changes = {{"effect.4.eq.band.2.type", std::string{"off"}}};
    CHECK(remarks(three) == whileOff);
    song.patterns[0].automation[{2, 5}].changes = {{"effect.4.eq.band.2.type", std::string{"low_pass"}}};
    CHECK(remarks(three) == juce::StringArray{"", "only with Shelf or Bell", "", "", "only with Shelf or Bell"});
    song.patterns[0].automation.clear();
    std::get<Eq>(song.effects[3]).bands[1].type = EqBand::Type::off;
    CHECK(remarks(three) == whileOff);
    auto withBell = three;
    withBell["effect.4.eq.band.2.type"] = std::string{"bell"};
    CHECK(remarks(withBell) == juce::StringArray{"", "", "", "", "", ""});
}

TEST_CASE("a note says which of its Gaps counts only with Sync, and which only without")
{
    const auto lines = [](bool isSynced, const ControlChanges& changes) {
        Song song;
        song.effects[2] = Reverb{.gapSync = isSynced};
        song.effects[3] = Reverb{}; // Another one, with a Sync of its own.
        juce::StringArray all;
        for (const auto& change : textOf(changes, song))
            all.add(inOneLine(change));
        return all;
    };
    const ControlChanges both{{"effect.3.reverb.gap_ms", 25.0}, {"effect.3.reverb.gap_steps", 1.5}};
    const juce::String inTime{"FX 3 Reverb, Gap: 25 ms"}, inSteps{"FX 3 Reverb, Gap: 1.5 steps"};
    CHECK(lines(false, both) == juce::StringArray{inTime, inSteps + " (only with Sync on)"});
    CHECK(lines(true, both) == juce::StringArray{inTime + " (only with Sync off)", inSteps});
    CHECK(lines(true, {{"effect.3.reverb.length_ms", 1500.0}}) == juce::StringArray{"FX 3 Reverb, Length: 1.5 s"});

    // A note that switches Sync itself has the last word.
    auto switched = both;
    switched["effect.3.reverb.gap_sync"] = std::string{"on"};
    CHECK(lines(false, switched) ==
          juce::StringArray{inTime + " (only with Sync off)", inSteps, "FX 3 Reverb, Gap sync: On"});
    switched["effect.3.reverb.gap_sync"] = std::string{"off"};
    CHECK(lines(true, switched) ==
          juce::StringArray{inTime, inSteps + " (only with Sync on)", "FX 3 Reverb, Gap sync: Off"});
    // The Sync of another reverb is no reason.
    CHECK(lines(false, {{"effect.3.reverb.gap_steps", 1.5}, {"effect.4.reverb.gap_sync", std::string{"on"}}})[0] ==
          inSteps + " (only with Sync on)");
}

TEST_CASE("a note says the same of the two Speeds of a pumper")
{
    const auto lines = [](bool isSynced, const ControlChanges& changes) {
        Song song;
        song.effects[2] = Pumper{.sync = isSynced};
        juce::StringArray all;
        for (const auto& change : textOf(changes, song))
            all.add(inOneLine(change));
        return all;
    };
    const ControlChanges both{{"effect.3.pumper.speed_steps", 8.0}, {"effect.3.pumper.speed_hz", 2.5}};
    const juce::String inSteps{"FX 3 Pumper, Speed: 8 steps"}, inHertz{"FX 3 Pumper, Speed: 2.5 Hz"};
    CHECK(lines(true, both) == juce::StringArray{inSteps, inHertz + " (only with Sync off)"});
    CHECK(lines(false, both) == juce::StringArray{inSteps + " (only with Sync on)", inHertz});

    auto switched = both;
    switched["effect.3.pumper.sync"] = std::string{"off"};
    CHECK(lines(true, switched) ==
          juce::StringArray{inSteps + " (only with Sync on)", inHertz, "FX 3 Pumper, Speed sync: Off"});
}

TEST_CASE("a note gives Wobble and Follow with a sign and Shape as a word, and says which Speed of a filter counts")
{
    const ControlChanges all{{"effect.3.filter.wobble", -40.0},     {"effect.3.filter.shape", std::string{"random"}},
                             {"effect.3.filter.speed_steps", 64.0}, {"effect.3.filter.speed_hz", 0.25},
                             {"effect.3.filter.follow", 60.0},      {"effect.3.filter.sidechain", 7.0}};
    const auto lines = [&all](bool isSynced) {
        Song song;
        song.effects[2] = TrackFilter{.sync = isSynced};
        juce::StringArray found;
        for (const auto& change : textOf(all, song))
            found.add(inOneLine(change));
        return found;
    };
    const auto wobble = "FX 3 Filter, Wobble: " + juce::String::charToString(0x2212) + "40%";
    const juce::String shape{"FX 3 Filter, Shape: Random"};
    const juce::String inSteps{"FX 3 Filter, Speed: 64 steps"}, inHertz{"FX 3 Filter, Speed: 0.25 Hz"};
    const juce::String follow{"FX 3 Filter, Follow: +60%"}, side{"FX 3 Filter, Sidechain: Track 7"};
    CHECK(lines(true) == juce::StringArray{wobble, shape, inSteps, inHertz + " (only with Sync off)", follow, side});
    CHECK(lines(false) == juce::StringArray{wobble, shape, inSteps + " (only with Sync on)", inHertz, follow, side});
}

TEST_CASE("a note says the same of the two Speeds of a tremolo, also on Master")
{
    const ControlChanges both{{"effect.3.tremolo.speed_steps", 3.0}, {"effect.3.tremolo.speed_hz", 6.5}};
    const ControlChanges bothOnMaster{{"master.effect.2.tremolo.speed_steps", 3.0},
                                      {"master.effect.2.tremolo.speed_hz", 6.5}};
    for (const bool isSynced : {true, false}) {
        CAPTURE(isSynced);
        Song song;
        song.effects[2] = Tremolo{.sync = isSynced};
        song.masterEffects[1] = Tremolo{.sync = isSynced};
        const juce::String steps = isSynced ? "3 steps" : "3 steps (only with Sync on)";
        const juce::String hertz = isSynced ? "6.5 Hz (only with Sync off)" : "6.5 Hz";
        const auto check = [&](const ControlChanges& changes, const juce::String& place) {
            juce::StringArray lines;
            for (const auto& change : textOf(changes, song))
                lines.add(inOneLine(change));
            CHECK(lines == juce::StringArray{place + " Tremolo, Speed: " + steps, place + " Tremolo, Speed: " + hertz});
        };
        check(both, "FX 3");
        check(bothOnMaster, "Master 2");
    }
}

TEST_CASE("a note that chooses a drawn wave has the name of that wave in its list")
{
    Song song;
    song.instruments.resize(2);
    auto& sound = song.instruments[1];
    sound.controls[std::string{drawnWaveSetting}] = DrawnWave{"Crooked hill", {0, 5'000}};
    sound.otherOscillators[0][std::string{drawnWaveSetting}] = DrawnWave{"", {0, 5'000}};
    const std::string drawn{drawnWaveform}, saw = "saw";
    CHECK(linesOf({{"instrument.2.waveform", drawn}}, song) == "Instrument 2, Wave = Crooked hill");
    CHECK(linesOf({{"instrument.2.waveform", saw}}, song) == "Instrument 2, Wave = Saw");
    CHECK(linesOf({{"instrument.2.oscillator.2.waveform", drawn}}, song) == "Instrument 2, oscillator 2, Wave = Drawn");
    CHECK(linesOf({{"instrument.1.waveform", drawn}}, song) == "Instrument 1, Wave = Drawn"); // It has none.
}

TEST_CASE("the changes stand in the order of the screen, not of the alphabet")
{
    const ControlChanges changes{{"master.volume", 50.0},
                                 {"master.effect.2.delay.volume", 10.0},
                                 {"master.effect.1.reverb.volume", 1.0},
                                 {"track.2.volume", 10.0},
                                 {"track.10.volume", 20.0},
                                 {"track.4.volume", 20.0},
                                 {"track.5.send_1", 20.0},
                                 {"group.1.volume", 20.0},
                                 {"group.1.solo", std::string("on")},
                                 {"group.1.effect.2.delay.volume", 10.0},
                                 {"group.1.effect.1.reverb.volume", 1.0},
                                 {"instrument.10.cutoff", 400.0},
                                 {"instrument.2.volume", 1.0},
                                 {"instrument.2.cutoff", 400.0},
                                 {"instrument.2.attack", 10.0},
                                 {"something else", 1.0},
                                 {"instrument.2.oscillator.3.cutoff", 400.0},
                                 {"instrument.2.glide_time", 1.0},
                                 {"track.2.send_2", 10.0},
                                 {"track.2.send_1", 10.0},
                                 {"track.2.mute", std::string("on")},
                                 {"effect.2.reverb.volume", 1.0},
                                 {"effect.2.reverb.gap_ms", 1.0}};
    juce::StringArray controls;
    for (const auto& change : textOf(changes, Song{}))
        controls.add(change.control);
    CHECK(controls.joinIntoString("; ") ==
          "Instrument 2, Glide; Instrument 2, Volume; Instrument 2, Attack; Instrument 2, Cutoff; "
          "Instrument 2, oscillator 3, Cutoff; Instrument 10, Cutoff; Track 2, Send to FX 1; "
          "Track 2, Send to FX 2; Track 2, Volume; Track 2, MUTE; Track 4, Volume; "
          "Tracks 1-4 FX 1 Reverb, Volume; Tracks 1-4 FX 2 Delay, Volume; "
          "Tracks 1-4, Volume; Tracks 1-4, SOLO; Track 5, Send to FX 1; Track 10, Volume; "
          "FX 2 Reverb, Gap; FX 2 Reverb, Volume; Master 1 Reverb, Volume; Master 2 Delay, Volume; Master, Volume; "
          "Something of a newer version");
}

TEST_CASE("the controls of a sound stand in the list as they do on the Synth panel from left to right")
{
    std::vector<const ControlInfo*> onPanel;
    ControlChanges changes;
    for (const auto& info : controlTable())
        if (!info.hidden) {
            onPanel.push_back(&info);
            changes["instrument.1." + std::string{info.id}] = 0.0;
        }
    juce::StringArray listed, fromLeft;
    for (const auto& change : textOf(changes, Song{}))
        listed.add(toText(change.name.value().setting));
    for (const auto& block : synthpage::layOut(onPanel, {0, 0, 1248, 169}))
        for (const auto& place : block.places)
            fromLeft.add(toText(place.control->id));
    CHECK(listed.size() > 30);
    CHECK(listed == fromLeft);
}

TEST_CASE("in a slot of the grid, an automation note has one word or a number")
{
    CHECK(shortTextOf({}).isEmpty());
    CHECK(shortTextOf({{"instrument.6.lfo_amount", 1.0}}) == "LFO");
    CHECK(shortTextOf({{"instrument.6.resonance", 1.0}}) == "Reso");
    CHECK(shortTextOf({{"instrument.6.sub_octave", 1.0}}) == "Sub");
    CHECK(shortTextOf({{"instrument.6.arpeggio_2", 4.0}}) == "Arp");
    CHECK(shortTextOf({{"instrument.6.oscillator.2.sound_volume", 1.0}, {"instrument.6.sound_volume", 1.0}}) == "2");
    CHECK(shortTextOf({{"instrument.6.oscillator.2.cutoff", 1.0}}) == "Cutoff");
    CHECK(shortTextOf({{"instrument.6.sound_volume", 1.0}}) == "Volume");
    CHECK(shortTextOf({{"track.6.solo", std::string("on")}}) == "SOLO");
    CHECK(shortTextOf({{"group.2.mute", std::string("on")}}) == "MUTE");
    CHECK(shortTextOf({{"track.6.send_3", 1.0}}) == "FX 3");
    CHECK(shortTextOf({{"effect.6.filter.resonance", 1.0}}) == "Reso");
    CHECK(shortTextOf({{"effect.6.filter.slope", std::string("24")}}) == "24 dB");
    CHECK(shortTextOf({{"effect.6.filter.wobble", 1.0}}) == "Wobble");
    CHECK(shortTextOf({{"effect.6.filter.follow", 1.0}}) == "Follow");
    CHECK(shortTextOf({{"effect.6.filter.sidechain", 3.0}}) == "Side");
    CHECK(shortTextOf({{"effect.6.filter.shape", std::string("ramp")}}) == "Shape");
    CHECK(shortTextOf({{"effect.6.filter.sync", std::string("off")}}) == "Sync");
    CHECK(shortTextOf({{"effect.6.reverb.low_cut", 100.0}}) == "Lo cut");
    CHECK(shortTextOf({{"effect.6.reverb.shimmer", 40.0}}) == "Shimmer");
    CHECK(shortTextOf({{"effect.6.reverb.duck", 60.0}}) == "Duck");
    CHECK(shortTextOf({{"effect.6.reverb.freeze", std::string("on")}}) == "Freeze");
    CHECK(shortTextOf({{"effect.6.compressor.sidechain", 3.0}}) == "Side");
    CHECK(shortTextOf({{"effect.6.compressor.bass_cut", 120.0}}) == "Bass");
    CHECK(shortTextOf({{"effect.6.compressor.auto_gain", std::string("on")}}) == "Auto");
    CHECK(shortTextOf({{"effect.6.eq.band.2.frequency", 100.0}}) == "Freq");
    CHECK(shortTextOf({{"effect.6.eq.band.2.gain", 1.0}}) == "Gain");
    CHECK(shortTextOf({{"effect.6.eq.band.5.type", std::string("bell")}}) == "Type");
    CHECK(shortTextOf({{"effect.6.eq.band.5.part", std::string("sides")}}) == "Part");
    CHECK(shortTextOf({{"effect.6.eq.band.5.threshold", -30.0}}) == "Thresh");
    CHECK(shortTextOf({{"effect.6.delay.on", std::string("off")}}) == "On/Off");
    CHECK(shortTextOf({{"effect.6.delay.ping_pong", std::string("on")}}) == "Ping");
    CHECK(shortTextOf({{"effect.6.delay.duck", 50.0}}) == "Duck");
    CHECK(shortTextOf({{"effect.6.pumper.sync", std::string("off")}}) == "Sync");
    CHECK(shortTextOf({{"effect.6.tremolo.steps", std::string("on")}}) == "Steps");
    CHECK(shortTextOf({{"effect.6.crusher.clean_bass", 120.0}}) == "Bass");
    CHECK(shortTextOf({{"effect.6.distortion.sweet_spot", 920.0}}) == "Sweet");
    CHECK(shortTextOf({{"effect.6.distortion.ball", std::string("shoot")}}) == "Ball");
    CHECK(shortTextOf({{"effect.6.distortion.sync", std::string("off")}}) == "Sync");
    CHECK(shortTextOf({{"effect.6.distortion.magic", 50.0}}) == "Magic");
    CHECK(shortTextOf({{"master.effect.4.maximizer.loudness", 6.0}}) == "Loud");
    CHECK(shortTextOf({{"effect.6.amp.sweet_spot", 900.0}}) == "Sweet");
    CHECK(shortTextOf({{"effect.6.amp.model", std::string("metal")}}) == "Model");
    CHECK(shortTextOf({{"effect.6.fuzz.octave", 80.0}}) == "Octave");
    CHECK(shortTextOf({{"effect.6.fuzz.starve", 75.0}}) == "Starve");
    CHECK(shortTextOf({{"effect.6.chorus.volume", 1.0}}) == "?");
    CHECK(shortTextOf({{"nobody knows", 1.0}}) == "?");
    CHECK(shortTextOf({{"instrument.6.cutoff", 1.0}, {"track.6.volume", 1.0}, {"master.volume", 1.0}}) == "3");
}

TEST_CASE("a note says when a setting of a crusher changes nothing at 48 kHz or at 16 bits")
{
    Song song;
    song.effects[0] = Crusher{.bits = CrusherBits{16}, .rate = CrusherRate{48000}};
    const auto lineOf = [&song](const ControlChanges& changes) { return inOneLine(textOf(changes, song).front()); };
    CHECK(lineOf({{"effect.1.crusher.jitter", 40.0}}) == "FX 1 Crusher, Jitter: 40% (only below 48 kHz)");
    CHECK(lineOf({{"effect.1.crusher.tone", 50.0}}) == "FX 1 Crusher, Tone: 50% (not at 16 bits and 48 kHz)");
    CHECK(lineOf({{"effect.1.crusher.clean_bass", 120.0}}) ==
          "FX 1 Crusher, Clean bass: 120 Hz (not at 16 bits and 48 kHz)");
    song.effects[0] = Crusher{.bits = CrusherBits{8}, .rate = CrusherRate{48000}};
    CHECK(lineOf({{"effect.1.crusher.jitter", 40.0}}) == "FX 1 Crusher, Jitter: 40% (only below 48 kHz)");
    CHECK(lineOf({{"effect.1.crusher.tone", 50.0}}) == "FX 1 Crusher, Tone: 50%");
    CHECK(lineOf({{"effect.1.crusher.clean_bass", 120.0}}) == "FX 1 Crusher, Clean bass: 120 Hz");
    song.effects[0] = Crusher{};
    CHECK(lineOf({{"effect.1.crusher.jitter", 40.0}}) == "FX 1 Crusher, Jitter: 40%");
}

TEST_CASE("row Mix automation notes format as Mix with percent and no spurious remark")
{
    Song song;
    song.trackGroups[1].effects[0] = TubeDrive{};
    song.masterEffects[0] = TrackFilter{};
    song.masterEffects[1] = Crusher{};
    CHECK(linesOf({{"group.2.effect.1.tube_drive.mix", 35.0}}, song) == "Tracks 5-8 FX 1 Tube drive, Mix = 35%");
    CHECK(linesOf({{"master.effect.1.filter.mix", 50.0}}, song) == "Master 1 Filter, Mix = 50%");
    CHECK(linesOf({{"master.effect.2.crusher.mix", 0.0}}, song) == "Master 2 Crusher, Mix = 0%");
    CHECK(shortTextOf({{"master.effect.1.filter.mix", 50.0}}) == "Mix");
    CHECK(shortTextOf({{"group.2.effect.1.tube_drive.mix", 35.0}}) == "Mix");
    CHECK(inOneLine(textOf({{"master.effect.1.filter.mix", 50.0}}, song).front()) == "Master 1 Filter, Mix: 50%");
    CHECK(inOneLine(textOf({{"group.2.effect.1.tube_drive.mix", 35.0}}, song).front()) ==
          "Tracks 5-8 FX 1 Tube drive, Mix: 35%");
}

TEST_CASE("a note says which of the two Speeds of a distortion pedal counts, also on Master")
{
    const ControlChanges both{{"effect.7.distortion.speed_steps", 4.0}, {"effect.7.distortion.speed_hz", 2.5}};
    const ControlChanges bothOnMaster{{"master.effect.2.distortion.speed_steps", 4.0},
                                      {"master.effect.2.distortion.speed_hz", 2.5}};
    for (const bool isSynced : {true, false}) {
        CAPTURE(isSynced);
        Song song;
        song.effects[6] = Distortion{.sync = isSynced};
        song.masterEffects[1] = Distortion{.sync = isSynced};
        const juce::String steps = isSynced ? "4 steps" : "4 steps (only with Sync on)";
        const juce::String hertz = isSynced ? "2.5 Hz (only with Sync off)" : "2.5 Hz";
        const auto check = [&](const ControlChanges& changes, const juce::String& place) {
            juce::StringArray lines;
            for (const auto& change : textOf(changes, song))
                lines.add(inOneLine(change));
            CHECK(lines ==
                  juce::StringArray{place + " Distortion, Speed: " + steps, place + " Distortion, Speed: " + hertz});
        };
        check(both, "FX 7");
        check(bothOnMaster, "Master 2");
    }
}

TEST_CASE("fuzz Octave and Starve automation notes format with percent and no spurious remark")
{
    Song song;
    song.effects[1] = Fuzz{};
    song.masterEffects[1] = Fuzz{};
    CHECK(linesOf({{"effect.2.fuzz.octave", 80.0}}, song) == "FX 2 Fuzz, Octave = 80%");
    CHECK(linesOf({{"master.effect.2.fuzz.starve", 75.0}}, song) == "Master 2 Fuzz, Starve = 75%");
    CHECK(inOneLine(textOf({{"effect.2.fuzz.octave", 80.0}}, song).front()) == "FX 2 Fuzz, Octave: 80%");
    CHECK(inOneLine(textOf({{"master.effect.2.fuzz.starve", 75.0}}, song).front()) == "Master 2 Fuzz, Starve: 75%");
}

TEST_CASE("Final Bell II automation names the active frequency and speed modes")
{
    Song song;
    song.effects[2] = RingMod{};
    const auto line = [&](const std::string& key, const ControlValue& value) {
        return inOneLine(textOf({{"effect.3.ring_mod." + key, value}}, song).front());
    };
    CHECK(line("direction", std::string{"down"}) == "FX 3 Ring mod, Direction: Down");
    CHECK(line("follow_notes", std::string{"on"}) == "FX 3 Ring mod, Follow notes: On");
    CHECK(line("transpose", 7.0) == "FX 3 Ring mod, Frequency: +7 st (only with Follow notes on)");
    CHECK(line("speed_steps", 32.0) == "FX 3 Ring mod, Speed: 32 steps (only with Sync on)");
    song.effects[2] = RingMod{.sync = true, .followNotes = true};
    CHECK(line("frequency_hz", 220.0) == "FX 3 Ring mod, Frequency: 220 Hz (only with Follow notes off)");
    CHECK(line("speed_hz", 0.05) == "FX 3 Ring mod, Speed: 0.05 Hz (only with Sync off)");
}

TEST_CASE("4xAA automation shows the chosen speaker and slider units")
{
    Song song;
    song.effects[1] = TinySpeaker{};
    CHECK(linesOf({{"effect.2.tiny_speaker.speaker", std::string{"old_tv"}}}, song) == "FX 2 Tiny speaker, Speaker = Old TV");
    CHECK(linesOf({{"effect.2.tiny_speaker.battery", 15.0}}, song) == "FX 2 Tiny speaker, Battery = 15%");
    CHECK(linesOf({{"effect.2.tiny_speaker.volume", 2.7}}, song) == "FX 2 Tiny speaker, Volume = +2.7 dB");
}

TEST_CASE("Fry Switch automation names Hold and shows musical repeat intervals")
{
    Song song;
    song.effects[2] = Stutter{};
    const auto line = [&](const std::string& key, const ControlValue& value) {
        return inOneLine(textOf({{"effect.3.stutter." + key, value}}, song).front());
    };
    CHECK(line("hold", std::string{"on"}) == "FX 3 Stutter, Hold: On");
    CHECK(line("length", 0.0) == "FX 3 Stutter, Length: 1/16 step");
    CHECK(line("every", 6.0) == "FX 3 Stutter, Every: 64 steps");
    CHECK(line("fade", 20.0) == "FX 3 Stutter, Fade: +20%");
}

TEST_CASE("Astro-Matic automation shows delay, keys and both Speed units")
{
    Song song;
    song.effects[2] = Flanger{};
    const auto line = [&](const std::string& key, const ControlValue& value) {
        return inOneLine(textOf({{"effect.3.flanger." + key, value}}, song).front());
    };
    CHECK(line("through_zero", std::string{"on"}) == "FX 3 Flanger, Through zero: On");
    CHECK(line("delay_ms", 0.2) == "FX 3 Flanger, Delay: 0.2 ms");
    CHECK(line("speed_steps", 64.0) == "FX 3 Flanger, Speed: 64 steps (only with Sync on)");
    song.effects[2] = Flanger{.sync = true};
    CHECK(line("speed_hz", 0.05) == "FX 3 Flanger, Speed: 0.05 Hz (only with Sync off)");
}

TEST_CASE("The Bubbler automation shows a year, percentages and Stop")
{
    Song song;
    song.effects[1] = Vinyl{};
    CHECK(linesOf({{"effect.2.vinyl.year", 1962.0}}, song) == "FX 2 Vinyl, Year = 1962");
    CHECK(linesOf({{"effect.2.vinyl.crackle", 30.0}}, song) == "FX 2 Vinyl, Crackle = 30%");
    CHECK(linesOf({{"effect.2.vinyl.stop", std::string{"on"}}}, song) == "FX 2 Vinyl, Stop = On");
}
