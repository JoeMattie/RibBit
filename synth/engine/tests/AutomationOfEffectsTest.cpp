// What automation notes do to the effects, in the rack and on Master, and to the sends. As in AutomationTest.cpp, each
// change has to sound as if a person had made it by hand.

#include "synth/engine/tests/AutomationRig.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::test;

TEST_CASE("every setting of the effects and how much goes through them is changed on its step in the same way")
{
    Song song = ringingSong();
    song.effects[2] = Reverb{};
    Eq eq; // As it comes into the rack, it changes nothing.
    for (EqBand& band : eq.bands)
        band.gain = EqGain{12};
    eq.bands.front().type = eq.bands.back().type = EqBand::Type::bell; // The notes make a pass of each.
    song.effects[3] = eq;
    song.effects[4] = Compressor{.threshold = CompressorThreshold{-30}};
    song.effects[5] = Pumper{.speed = PumperSpeed{35}, .shape = PumperShape{20}, .shift = PumperShift{20}};
    song.effects[1] = Gate{};
    song.effects[6] = TubeDrive{.tone = TubeDriveTone{90}, .volume = TubeDriveVolume{6}};
    song.effects[7] = TrackFilter{.wobble = Wobble{50}, .follow = Follow{40}};
    song.instruments[0].controls["pan"] = 40.0; // Stereo, so Middle and Sides of an EQ are heard too.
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
    // Gap in steps counts only with Sync, and both kinds of Speed in hertz only without. A Bell has no slope and no
    // shift.
    CHECK(heardWhenChanged(song, all) == static_cast<int>(all.size()) - 3 - 2 * Eq::bandCount);
}

TEST_CASE("every setting of the effects of Master changes on the first sample of its step in the same way")
{
    Eq eq;
    for (EqBand& band : eq.bands)
        band.gain = EqGain{12};
    eq.bands.front().type = eq.bands.back().type = EqBand::Type::bell; // The notes make a pass of each.
    const std::vector<Effect> effects{Delay{}, Reverb{}, eq, Compressor{.threshold = CompressorThreshold{-30}},
        Pumper{.speed = PumperSpeed{35}, .shape = PumperShape{20}, .shift = PumperShift{20}},
        TrackFilter{.wobble = Wobble{50}, .follow = Follow{40}},
        Maximizer{.loudness = MaximizerLoudness{40}},
        TubeDrive{.tone = TubeDriveTone{90}, .volume = TubeDriveVolume{6}}, Gate{},
        Tremolo{.speed = TremoloSpeed{35}, .shape = TremoloShape{60}},
        Amp{.gain = AmpGain{80},
            .bass = AmpBass{90},
            .mid = AmpMid{10},
            .treble = AmpTreble{90},
            .volume = AmpVolume{6}},
        Fuzz{.tone = FuzzTone{90}, .volume = FuzzVolume{6}}, Crusher{},
        Vinyl{},
        Distortion{.gain = DistortionGain{80},
            .bass = DistortionBass{90},
            .treble = DistortionTreble{90},
            .scoop = DistortionScoop{80},
            .sweetSpot = DistortionSweetSpot{300},
            .volume = DistortionVolume{6},
            .magic = DistortionMagic{75},
            .ball = Distortion::Ball::roll,
            .sync = true,
            .steps = DistortionSteps{4},
            .speed = DistortionSpeed{35}},
        Stutter{.length = StutterLength{7},
            .every = StutterEvery{2},
            .pitch = StutterPitch{3},
            .fade = StutterFade{-40},
            .slowDown = StutterSlow{20},
            .mix = EffectMix{80}},
        RingMod{.frequency = RingModFrequency{300},
            .transpose = RingModTranspose{5},
            .wave = RingModWave{25},
            .direction = RingMod::Direction::both,
            .wobble = RingModWobble{40},
            .sync = false,
            .steps = RingModSteps{4},
            .speed = RingModSpeed{350},
            .followNotes = false,
            .mix = RingModMix{75}},
        Chorus{.sync = true,
            .steps = ChorusSteps{8},
            .speed = ChorusSpeed{120},
            .depth = ChorusDepth{60},
            .voices = ChorusVoices{3},
            .stereo = ChorusStereo{75},
            .cleanBass = ChorusBass{150},
            .warm = false,
            .mix = ChorusMix{80}},
        Flanger{.sync = false,
            .steps = FlangerSteps{4},
            .speed = FlangerSpeed{120},
            .depth = FlangerDepth{80},
            .delay = FlangerDelay{15},
            .feedback = FlangerFeedback{65},
            .stereo = FlangerStereo{90},
            .mix = FlangerMix{75}},
        TinySpeaker{.size{20}}};
    int count = 0;
    int heard = 0;
    for (std::size_t number = 0; number < effects.size(); ++number) {
        const std::size_t place = number % masterPlaceCount;
        Song song = ringingSong();
        for (Instrument& instrument : song.instruments) { // So a gate opens and shuts for every note.
            instrument.controls["decay"] = 300.0;
            instrument.controls["sustain"] = 0.0;
            instrument.controls["pan"] = 40.0; // Stereo, so Middle and Sides of an EQ are heard too.
        }
        song.masterEffects[place] = effects[number];
        song.effects[place] = effects[number]; // Nothing goes through it, so a change of this one is not heard.
        std::vector<std::pair<std::string, ControlValue>> all;
        for (const EffectControl& control : effectControls())
            if (const auto now = control.valueIn(effects[number])) {
                // Turn Chance all the way down so a missed fill never depends on the slot.
                const int other = control.setting == "chance" ? 0 : (control.lowest + control.highest + 1) / 2;
                all.emplace_back("master.effect." + std::to_string(place + 1) + "." + std::string(control.kind) + "."
                        + std::string(control.setting),
                    control.stored(control.words.size() == 2 ? 1 - *now : other));
            }
        heard += heardWhenChanged(song, all);
        count += static_cast<int>(all.size());
    }
    CHECK(count == static_cast<int>(effectControlCount));
    CHECK(heard == count - 9 - 2 * Eq::bandCount); // As in the rack. Chorus and RingMod have two Speeds. RingMod has Follow/Transpose.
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
    const std::vector<std::pair<std::string, ControlValue>> all{{"effect.2.amp.on", "off"},
        {"effect.2.amp.model", "tiny_radio"}, {"effect.2.amp.gain", 30.0},
        {"effect.2.amp.bass", 40.0}, {"effect.2.amp.mid", 70.0}, {"effect.2.amp.sweet_spot", 2000.0},
        {"effect.2.amp.treble", 20.0}, {"effect.2.amp.volume", -4.5}};
    CHECK(heardWhenChanged(song, all) == static_cast<int>(all.size()));
}

TEST_CASE("a note gives a band of an EQ any type, and each sounds as if a hand had done it")
{
    std::size_t count = 0;
    for (const std::string type : {"off", "bell", "low_pass", "high_pass", "band_pass", "low_shelf", "high_shelf"}) {
        CAPTURE(type);
        const std::size_t band = count++ % Eq::bandCount; // All types on all bands take too long.
        Eq eq;
        eq.bands.fill({.type = EqBand::Type::off, .frequency = EqFrequency{800}, .gain = EqGain{12}});
        eq.bands[band].type = type == "bell" ? EqBand::Type::highPass : EqBand::Type::bell;
        Song song = ringingSong();
        song.effects[0] = song.masterEffects[0] = eq;
        song.tracks[1].sends[0] = Volume{100};
        const std::string control = "effect.1.eq.band." + std::to_string(band + 1) + ".type";
        CHECK(heardWhenChanged(song, {{control, type}, {"master." + control, type}}) == 2);
    }
}

TEST_CASE("a note gives a compressor another track to listen to, or none, and that sounds as if a hand had done it")
{
    for (const int before : {0, 2}) {
        CAPTURE(before);
        Song song = ringingSong();
        song.tracks[5].mute = true; // Number 6 is heard only by a compressor.
        song.tracks[0].sends[0] = song.tracks[1].sends[0] = Volume{100};
        song.effects[0] = song.masterEffects[0] = song.trackGroups[0].effects[0] =
            Compressor{.threshold = CompressorThreshold{-30},
                .ratio = CompressorRatio{40},
                .sidechain = CompressorSidechain{before}};
        std::vector<std::pair<std::string, ControlValue>> all;
        for (const std::string rack : {"", "master.", "group.1."})
            for (const double after : {6.0, 2.0 - before})
                all.emplace_back(rack + "effect.1.compressor.sidechain", after);
        CHECK(heardWhenChanged(song, all) == static_cast<int>(all.size()));
    }
}

TEST_CASE("a note gives a pass of an EQ another slope, and that sounds as if a hand had done it")
{
    using Type = EqBand::Type;
    const std::vector<std::pair<Type, std::string>> all{
        {Type::lowPass, "24"}, {Type::highPass, "36"}, {Type::bandPass, "48"}, {Type::bandPass, "12"}};
    for (std::size_t band = 0; band < all.size(); ++band) {
        const auto& [type, slope] = all[band];
        CAPTURE(slope);
        Eq eq;
        eq.bands[band] = {.type = type, .frequency = EqFrequency{800}};
        eq.bands[band].slope = slope == "12" ? EqBand::Slope::of36 : EqBand::Slope::of12;
        Song song = ringingSong();
        song.effects[0] = song.masterEffects[0] = eq;
        song.tracks[1].sends[0] = Volume{100};
        const std::string control = "effect.1.eq.band." + std::to_string(band + 1) + ".slope";
        CHECK(heardWhenChanged(song, {{control, slope}, {"master." + control, slope}}) == 2);
    }
}

TEST_CASE("a note gives a shelf of an EQ another shift, and that sounds as if a hand had done it")
{
    for (std::size_t band = 0; band < Eq::bandCount; ++band) {
        CAPTURE(band);
        Eq eq;
        eq.bands[band] = {.type = band % 2 == 0 ? EqBand::Type::lowShelf : EqBand::Type::highShelf,
            .frequency = EqFrequency{800},
            .gain = EqGain{18}};
        Song song = ringingSong();
        song.effects[0] = song.masterEffects[0] = eq;
        song.tracks[1].sends[0] = Volume{100};
        const std::string control = "effect.1.eq.band." + std::to_string(band + 1) + ".shift";
        CHECK(heardWhenChanged(song, {{control, 80.0}, {"master." + control, -100.0}}) == 2);
    }
}

TEST_CASE("a note turns Clean bass of a crusher on, off or to another frequency, and that sounds as if a hand had")
{
    for (const std::optional<CrusherBass> before : {std::optional<CrusherBass>(), std::optional(CrusherBass{200})}) {
        CAPTURE(before.has_value());
        Song song = ringingSong();
        song.effects[0] = song.masterEffects[0] = Crusher{.cleanBass = before};
        song.tracks[1].sends[0] = Volume{100};
        const ControlValue after = before ? 0.0 : 200.0;
        const std::string control = "effect.1.crusher.clean_bass";
        CHECK(heardWhenChanged(song, {{control, after}, {"master." + control, after}, {control, 500.0}}) == 3);
    }
}
