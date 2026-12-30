// The file of an effect preset.

#include "songfile/format/EffectText.h"
#include "songfile/format/FileKind.h"
#include "songfile/format/SongText.h"
#include "songfile/format/SoundText.h"
#include "songfile/format/tests/TestSongs.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <string>
#include <utility>
#include <variant>
#include <vector>

using namespace iconsequence;
using test::with;

namespace {

/// Each kind of effect, with a setting that a new one does not have.
std::vector<Effect> oneOfEach()
{
    Eq eq;
    eq.bands[1].gain = EqGain{-7};
    return {
        Delay{.left = EchoSteps{5}, .duck = DuckAmount{45}, .pingPong = true, .tape = TapeAmount{30}},
        Reverb{.gapSync = true, .gapSteps = ReverbGapSteps{15}, .duck = DuckAmount{100},
            .shimmer = ShimmerAmount{35}},
        TrackFilter{.type = TrackFilter::Type::band, .gain = FilterGain{15}},
        eq,
        Compressor{.ratio = CompressorRatio{11}, .mix = CompressorMix{35}, .bassCut = CompressorBassCut{120},
            .autoGain = true},
        TubeDrive{.volume = TubeDriveVolume{-3}, .cleanBass = TubeDriveBass{150}, .mode = TubeDrive::Mode::tape},
        Pumper{.steps = PumperSteps{2}},
        Gate{.hold = GateHold{140}, .range = GateRange{12}},
        Tremolo{.depth = TremoloDepth{85}},
        Amp{.gain = AmpGain{80},
            .sweetSpot = AmpSweetSpot{2000},
            .model = Amp::Model::tinyRadio,
            .box = Amp::Box::wall,
            .mic = Amp::Mic::farRim},
        Fuzz{.tone = FuzzTone{15}, .octave = FuzzOctave{80}, .starve = FuzzStarve{75}},
        TinySpeaker{.speaker = TinySpeaker::Speaker::toy},
        Crusher{.rate = CrusherRate{11000}},
        Distortion{.gain = DistortionGain{85}, .scoop = DistortionScoop{40}, .sweetSpot = DistortionSweetSpot{1200}},
        RingMod{.frequency = RingModFrequency{640}, .wave = RingModWave{67}, .direction = RingMod::Direction::up,
            .mix = RingModMix{75}},
        Chorus{.sync = true, .steps = ChorusSteps{32}, .speed = ChorusSpeed{125}, .depth = ChorusDepth{65},
            .voices = ChorusVoices{6}, .stereo = ChorusStereo{90}, .cleanBass = ChorusBass{150}, .warm = true,
            .mix = ChorusMix{100}},
        Stutter{.pitch = StutterPitch{-7}, .reverse = true, .chop = true},
        Flanger{.sync = true,
            .steps = FlangerSteps{32},
            .speed = FlangerSpeed{125},
            .depth = FlangerDepth{75},
            .delay = FlangerDelay{25},
            .feedback = FlangerFeedback{-65},
            .stereo = FlangerStereo{80},
            .mix = FlangerMix{45},
            .throughZero = true},
        Vinyl{.year = VinylYear{1950}},
        Maximizer{.loudness = MaximizerLoudness{17}},
    };
}

std::string textOf(const NamedEffect& preset)
{
    const auto text = effectToText(preset);
    REQUIRE(text.ok());
    return text.value();
}

OpenedEffect opened(const std::string& text)
{
    auto preset = effectFromText(text);
    REQUIRE(preset.ok());
    return std::move(preset).value();
}

Error whyNot(const std::string& text)
{
    const auto preset = effectFromText(text);
    REQUIRE_FALSE(preset.ok());
    return preset.error();
}

/// From "settings" to the end of that object, without the spaces in front of the lines.
std::string settingsIn(const std::string& text)
{
    const auto start = text.find("\"settings\"", text.find("\"kind\""));
    REQUIRE(start != std::string::npos);
    std::size_t end = text.find('{', start);
    for (int open = 1; open > 0;) {
        end = text.find_first_of("{}", end + 1);
        open += text.at(end) == '{' ? 1 : -1;
    }
    std::string settings = text.substr(start, end + 1 - start);
    for (std::size_t line = settings.find('\n'); line != std::string::npos; line = settings.find('\n', line + 1))
        settings.erase(line + 1, settings.find_first_not_of(' ', line + 1) - line - 1);
    return settings;
}

std::string songWith(const Effect& effect)
{
    Song song = makeNewSong();
    song.effects.fill(NoEffect{});
    song.masterEffects[0] = effect;
    return songToText(song, test::synthRules()).value();
}

} // namespace

TEST_CASE("a preset for each kind of effect comes back from its file as it was")
{
    const auto effects = oneOfEach();
    REQUIRE(effects.size() == std::variant_size_v<Effect> - 1); // All but the empty place.
    for (const Effect& effect : effects) {
        CAPTURE(effect.index());
        const NamedEffect preset{"D\xc3\xa4mmerung", effect};
        const OpenedEffect back = opened(textOf(preset));
        CHECK(back.preset == preset);
        CHECK_FALSE(back.report.keepOriginal());
        CHECK(textOf(back.preset) == textOf(preset));
    }
    for (const auto model : {Amp::Model::americanClean, Amp::Model::americanTweed, Amp::Model::britishChime}) {
        const NamedEffect preset{"Warm", Amp{.gain = AmpGain{60}, .model = model}};
        const std::string text = textOf(preset);
        CHECK(text.find("\"formatVersion\": " + std::to_string(moreAmpModelsVersion) + ",") != std::string::npos);
        const OpenedEffect back = opened(text);
        CHECK(back.preset == preset);
        CHECK_FALSE(back.report.keepOriginal());
    }
}

TEST_CASE("the settings in the file of a preset are written as in a song")
{
    for (const Effect& effect : oneOfEach()) {
        CAPTURE(effect.index());
        CHECK(settingsIn(textOf({"Deep", effect})) == settingsIn(songWith(effect)));
    }
}

TEST_CASE("whether an effect is on is not in its preset")
{
    for (Effect effect : oneOfEach()) {
        const std::string on = textOf({"Deep", effect});
        std::visit(
            [](auto& kind) {
                if constexpr (!std::is_same_v<decltype(kind), NoEffect&>)
                    kind.isOn = false;
            },
            effect);
        CHECK(textOf({"Deep", effect}) == on);
        CHECK(on.find("\"on\"") == std::string::npos);
        const std::string byHand = with(on, "\"settings\"", "\"on\": false, \"settings\"");
        CHECK(isSwitchedOn(opened(byHand).preset.settings));
    }
}

TEST_CASE("the preset of a filter has the new number only with a Gain, and an older one without it has 0 dB")
{
    const auto numberIn = [](const std::string& text) {
        const std::string field = "\"formatVersion\": ";
        return std::stoi(text.substr(text.find(field) + field.size()));
    };
    const std::string without = textOf({"Deep", TrackFilter{}});
    CHECK(numberIn(without) == filterVersion);
    CHECK(without.find("\"gain\"") == std::string::npos);
    const OpenedEffect back = opened(without);
    CHECK(back.preset == NamedEffect{"Deep", TrackFilter{.gain = FilterGain{0}}});
    CHECK_FALSE(back.report.keepOriginal());
    CHECK(numberIn(textOf({"Deep", TrackFilter{.gain = FilterGain{1}}})) == filterGainVersion);
    CHECK(numberIn(textOf({"Quick", Delay{.left = EchoSteps{1, 2}}})) == partsOfStepVersion);
    CHECK(numberIn(textOf({"Quick", Pumper{.steps = PumperSteps{1, 2}}})) == partsOfStepVersion);
    CHECK(numberIn(textOf({"Quick", Tremolo{.steps = TremoloSteps{1, 2}}})) == partsOfStepVersion);
}

TEST_CASE("the preset of a filter keeps its 24 dB, and says nothing of 12 dB")
{
    const NamedEffect steep{"Steep", TrackFilter{.slope = TrackFilter::Slope::of24}};
    const std::string text = textOf(steep);
    CHECK(text.find("\"slope\": 24") != std::string::npos);
    CHECK(text.find("\"formatVersion\": " + std::to_string(filterSlopeVersion) + ",") != std::string::npos);
    CHECK(opened(text).preset == steep);
    CHECK(textOf({"Steep", TrackFilter{}}).find("\"slope\"") == std::string::npos);
}

TEST_CASE("the preset of a filter keeps Wobble and all that belongs to it, and says nothing of it at the start values")
{
    const NamedEffect wobbling{"Wob", TrackFilter{.wobble = Wobble{-60},
                                          .shape = TrackFilter::Shape::random,
                                          .sync = false,
                                          .steps = WobbleSteps{128},
                                          .speed = WobbleSpeed{5}}};
    const std::string text = textOf(wobbling);
    for (const char* field : {"\"wobble\": -60", "\"shape\": \"random\"", "\"sync\": false",
             "\"speed_steps\": 128", "\"speed_hz\": 0.05"})
        CHECK(text.find(field) != std::string::npos);
    CHECK(text.find("\"formatVersion\": " + std::to_string(filterWobbleVersion) + ",") != std::string::npos);
    CHECK(opened(text).preset == wobbling);
    const std::string usual = textOf({"Wob", TrackFilter{}});
    for (const char* name : {"wobble", "shape", "sync", "speed", "follow", "sidechain"})
        CHECK(usual.find(name) == std::string::npos);
}

TEST_CASE("the preset of a filter keeps Follow but not its Sidechain")
{
    const std::string text = textOf({"Wah", TrackFilter{.follow = Follow{70}, .sidechain = Sidechain{1}}});
    CHECK(text.find("\"follow\": 70") != std::string::npos);
    CHECK(text.find("sidechain") == std::string::npos);
    CHECK(opened(text).preset == NamedEffect{"Wah", TrackFilter{.follow = Follow{70}}});
}

TEST_CASE("the preset of a compressor has its Mix but not its Sidechain, and an older one without Mix has 100%")
{
    constexpr CompressorSidechain kick{1};
    const std::string without = textOf({"Tight", Compressor{.sidechain = kick}});
    CHECK(without == textOf({"Tight", Compressor{}}));
    CHECK(without.find("\"formatVersion\": " + std::to_string(compressorVersion) + ",") != std::string::npos);
    const OpenedEffect back = opened(without);
    CHECK(back.preset == NamedEffect{"Tight", Compressor{.mix = CompressorMix{100}}});
    CHECK_FALSE(back.report.keepOriginal());

    const std::string blended = textOf({"Tight", Compressor{.mix = CompressorMix{50}, .sidechain = kick}});
    CHECK(blended.find("\"formatVersion\": " + std::to_string(sidechainVersion) + ",") != std::string::npos);
    CHECK(opened(blended).preset == NamedEffect{"Tight", Compressor{.mix = CompressorMix{50}}});
    const std::string byHand = with(blended, "\"mix\": 50", "\"mix\": 50, \"sidechain\": 1");
    CHECK(opened(byHand).preset == NamedEffect{"Tight", Compressor{.mix = CompressorMix{50}}});

    const std::string cutAndAuto = textOf({"Tight",
        Compressor{.sidechain = kick, .bassCut = CompressorBassCut{120}, .autoGain = true}});
    CHECK(cutAndAuto.find("\"formatVersion\": " + std::to_string(bassCutVersion) + ",") != std::string::npos);
    CHECK(opened(cutAndAuto).preset
        == NamedEffect{"Tight", Compressor{.bassCut = CompressorBassCut{120}, .autoGain = true}});
}

TEST_CASE("the preset of a pumper or a gate has no Sidechain, so older apps open it too")
{
    CHECK(textOf({"Deep", Pumper{.sidechain = Sidechain{1}}}) == textOf({"Deep", Pumper{}}));
    CHECK(textOf({"Tight", Gate{.sidechain = Sidechain{1}}}) == textOf({"Tight", Gate{}}));
}

TEST_CASE("the preset of a tremolo keeps Steps, pattern length, and step levels at v31 and omits them when default")
{
    const std::string waveText = textOf({"Wave", Tremolo{}});
    CHECK(waveText.find("\"formatVersion\": " + std::to_string(tremoloVersion) + ",") != std::string::npos);
    CHECK(waveText.find("\"steps\"") == std::string::npos);
    CHECK(waveText.find("\"pattern_length\"") == std::string::npos);
    CHECK(waveText.find("\"step_levels\"") == std::string::npos);

    Tremolo stepped{};
    stepped.useSteps = true;
    stepped.patternLength = TremoloPatternLength::of12;
    stepped.stepLevels[0] = TremoloStepLevel{20};
    stepped.stepLevels[5] = TremoloStepLevel{80};
    const NamedEffect preset{"Trance gate", stepped};
    const std::string text = textOf(preset);
    CHECK(text.find("\"formatVersion\": " + std::to_string(tremoloStepsVersion) + ",") != std::string::npos);
    CHECK(text.find("\"steps\": true") != std::string::npos);
    CHECK(text.find("\"pattern_length\": 12") != std::string::npos);
    CHECK(text.find("\"step_levels\"") != std::string::npos);
    const OpenedEffect back = opened(text);
    CHECK_FALSE(back.report.keepOriginal());
    CHECK(back.preset == preset);
}

TEST_CASE("the preset of a pumper keeps a custom curve at v32 and stays at v20 without one")
{
    const std::string plainText = textOf({"Plain", Pumper{}});
    CHECK(plainText.find("\"formatVersion\": " + std::to_string(pumperVersion) + ",") != std::string::npos);
    CHECK(plainText.find("\"custom_curve\"") == std::string::npos);

    const NamedEffect custom{"Double dip", Pumper{.customCurve = doublePumperCurve()}};
    const std::string customText = textOf(custom);
    CHECK(customText.find("\"formatVersion\": " + std::to_string(pumperCurveVersion) + ",") != std::string::npos);
    CHECK(customText.find("\"custom_curve\"") != std::string::npos);
    const OpenedEffect back = opened(customText);
    CHECK_FALSE(back.report.keepOriginal());
    CHECK(back.preset == custom);
}

TEST_CASE("a preset of a newer version opens with what this one knows, and its file stays as it is")
{
    const std::string text = textOf({"Deep", Pumper{}});
    const std::string version = "\"formatVersion\": " + std::to_string(pumperVersion);
    CHECK(opened(with(text, version, "\"formatVersion\": 999")).report.newer);
    const OpenedEffect later = opened(with(text, "\"settings\": {", "\"settings\": {\"wobble\": 3,"));
    CHECK(later.preset == NamedEffect{"Deep", Pumper{}});
    CHECK(later.report.keepOriginal());
    CHECK(whyNot(with(text, "\"pumper\"", "\"wobbler\"")).kind == ErrorKind::newerVersion);
    const std::string oldest = "\"oldestReader\": " + std::to_string(effectFile.oldestReader);
    const std::string fromLater = with(text, version, "\"formatVersion\": 999");
    const std::string onlyForLater = with(fromLater, oldest, "\"oldestReader\": 999");
    CHECK(whyNot(onlyForLater).kind == ErrorKind::newerVersion);
}

TEST_CASE("a preset that another program has written wrong is repaired")
{
    const std::string text = textOf({"Deep", Delay{.volume = Volume{40}}});
    const OpenedEffect tooLoud = opened(with(text, "\"volume\": 40", "\"volume\": 4000"));
    CHECK(tooLoud.preset == NamedEffect{"Deep", Delay{.volume = Volume{100}}});
    CHECK(tooLoud.report.repairs.count() == 1);
    CHECK(opened(with(text, "\"Deep\"", "7")).preset.name == "Preset");
    const std::string longName(200, 'x');
    CHECK(opened(with(text, "\"Deep\"", '"' + longName + '"')).preset.name.size() == longestInstrumentName);
    CHECK(textOf({longName, Delay{}}).find(longName) == std::string::npos);
    CHECK(whyNot(with(text, "\"delay\"", "7")).kind == ErrorKind::damagedFile);
    CHECK(whyNot(text.substr(0, text.size() / 2)).kind == ErrorKind::damagedFile);
}

TEST_CASE("a preset, a sound and a song are never taken for each other")
{
    const std::string preset = textOf({"Deep", Pumper{}});
    const Instrument sound = makeNewSong().instruments[0];
    CHECK(whyNot(soundToText(sound, test::synthRules()).value()).kind == ErrorKind::notASongFile);
    CHECK(whyNot(songWith(Pumper{})).kind == ErrorKind::notASongFile);
    CHECK_FALSE(soundFromText(preset, test::synthRules()).ok());
    CHECK_FALSE(songFromText(preset, test::synthRules()).ok());
    CHECK_FALSE(effectToText({"Nothing", NoEffect{}}).ok());
}
