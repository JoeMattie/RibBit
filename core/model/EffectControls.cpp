#include "core/model/EffectControls.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <variant>

namespace iconsequence {

namespace {

template <typename Kind, typename Value>
Kind kindWith(Value Kind::*);
template <typename Kind, typename Value>
Value valueWith(Value Kind::*);

template <auto member>
constexpr EffectControl control(std::string_view kind,
    std::string_view setting,
    SlideBy slides,
    int partsInOne = 1,
    int songVersion = automatedSettingsVersion)
{
    using Kind = decltype(kindWith(member));
    using Value = decltype(valueWith(member));
    return {kind, setting, Value::lowest, Value::highest, slides, songVersion,
        [](const Effect& effect) {
            const auto* found = std::get_if<Kind>(&effect);
            return found ? std::optional((found->*member).value()) : std::nullopt;
        },
        [](Effect& effect, int value) {
            if (auto* found = std::get_if<Kind>(&effect))
                found->*member = Value::clamped(value);
        },
        partsInOne};
}

/// A setting of one of the bands of an EQ, which count from 0 here.
template <std::size_t band, auto member>
constexpr EffectControl ofBand(
    std::string_view setting, SlideBy slides, int partsInOne = 1, int songVersion = automatedBandsVersion)
{
    using Value = decltype(valueWith(member));
    return {"eq", setting, Value::lowest, Value::highest, slides, songVersion,
        [](const Effect& effect) {
            const auto* found = std::get_if<Eq>(&effect);
            return found ? std::optional((found->bands[band].*member).value()) : std::nullopt;
        },
        [](Effect& effect, int value) {
            if (auto* found = std::get_if<Eq>(&effect))
                found->bands[band].*member = Value::clamped(value);
        },
        partsInOne};
}

template <auto member>
constexpr EffectControl stepLength(std::string_view kind, std::string_view setting, int songVersion)
{
    using Kind = decltype(kindWith(member));
    using Value = decltype(valueWith(member));
    return {kind, setting, 0, Value::count - 1, SlideBy::jump, songVersion,
        [](const Effect& effect) {
            const auto* found = std::get_if<Kind>(&effect);
            return found ? std::optional((found->*member).place()) : std::nullopt;
        },
        [](Effect& effect, int value) {
            if (auto* found = std::get_if<Kind>(&effect))
                found->*member = Value::at(value);
        },
        1, {}, true};
}

constexpr std::array<std::string_view, 2> offAndOn{"off", "on"};
constexpr std::array<std::string_view, 3> filterTypes{"low", "band", "high"}; // As in TrackFilter::Type.
constexpr std::array<std::string_view, 2> filterSlopes{"12", "24"};           // As in TrackFilter::Slope.
constexpr std::array<std::string_view, 4> wobbleShapes{"sine", "ramp", "square", "random"}; // As in TrackFilter::Shape.
/// As in EqBand::Type.
constexpr std::array<std::string_view, 7> bandTypes{
    "off", "bell", "low_pass", "high_pass", "band_pass", "low_shelf", "high_shelf"};
constexpr std::array<std::string_view, 4> slopes{"12", "24", "36", "48"}; // As in EqBand::Slope.
constexpr std::array<std::string_view, 3> bandParts{"stereo", "middle", "sides"}; // As in EqBand::Part.
constexpr std::array<std::string_view, 2> distortionBalls{"roll", "shoot"}; // As in Distortion::Ball.
constexpr std::array<std::string_view, 3> ringModDirections{"both", "up", "down"}; // As in RingMod::Direction.
constexpr std::array<std::string_view, Amp::modelCount> ampModels{
    "british_crunch", "acoustic", "metal", "bass", "tiny_radio", "american_clean", "american_tweed", "british_chime"}; // As in Amp::Model.
constexpr std::array<std::string_view, Amp::boxCount> ampBoxes{"standard", "small", "open", "wall", "direct"}; // As in Amp::Box.
constexpr std::array<std::string_view, Amp::micCount> ampMics{"near_center", "near_rim", "far_center", "far_rim"}; // As in Amp::Mic.
constexpr std::array<std::string_view, TubeDrive::modeCount> tubeDriveModes{"tube", "tape", "transistor"}; // As in TubeDrive::Mode.

template <const auto& words>
constexpr int lastOf = static_cast<int>(words.size()) - 1;

template <auto member, const auto& words>
constexpr EffectControl choice(
    std::string_view kind, std::string_view setting, int songVersion = automatedSwitchesVersion)
{
    using Kind = decltype(kindWith(member));
    using Value = decltype(valueWith(member));
    return {kind, setting, 0, lastOf<words>, SlideBy::jump, songVersion,
        [](const Effect& effect) {
            const auto* found = std::get_if<Kind>(&effect);
            return found ? std::optional(static_cast<int>(found->*member)) : std::nullopt;
        },
        [](Effect& effect, int value) {
            if (auto* found = std::get_if<Kind>(&effect))
                found->*member = static_cast<Value>(std::clamp(value, 0, lastOf<words>));
        },
        1, words};
}

template <auto member>
constexpr EffectControl ofPumper(std::string_view setting, SlideBy slides, int partsInOne = 1)
{
    return control<member>("pumper", setting, slides, partsInOne, pumperVersion);
}

/// In hertz. 0 is Off.
constexpr EffectControl bassOnlyOfPumper{"pumper",
    "bass_only",
    0,
    PumperBass::highest,
    SlideBy::jump,
    pumperBassVersion,
    [](const Effect& effect) -> std::optional<int> {
        const auto* pumper = std::get_if<Pumper>(&effect);
        if (pumper == nullptr)
            return std::nullopt;
        return pumper->bassOnly ? pumper->bassOnly->value() : 0;
    },
    [](Effect& effect, int hertz) {
        if (auto* pumper = std::get_if<Pumper>(&effect))
            pumper->bassOnly = hertz > 0 ? std::optional(PumperBass::clamped(hertz)) : std::nullopt;
    }};

/// In hertz. 0 is Off.
constexpr EffectControl bassCutOfCompressor{"compressor",
    "bass_cut",
    0,
    CompressorBassCut::highest,
    SlideBy::octaves,
    bassCutVersion,
    [](const Effect& effect) -> std::optional<int> {
        const auto* compressor = std::get_if<Compressor>(&effect);
        if (compressor == nullptr)
            return std::nullopt;
        return compressor->bassCut ? compressor->bassCut->value() : 0;
    },
    [](Effect& effect, int hertz) {
        if (auto* compressor = std::get_if<Compressor>(&effect))
            compressor->bassCut = hertz > 0 ? std::optional(CompressorBassCut::clamped(hertz)) : std::nullopt;
    },
    1,
    {},
    false,
    false,
    CompressorBassCut::lowest};

/// In hertz. 0 is Off, as for Bass cut of the compressor.
constexpr EffectControl cleanBassOfTubeDrive{"tube_drive",
    "clean_bass",
    0,
    TubeDriveBass::highest,
    SlideBy::octaves,
    tubeDriveModesVersion,
    [](const Effect& effect) -> std::optional<int> {
        const auto* drive = std::get_if<TubeDrive>(&effect);
        if (drive == nullptr)
            return std::nullopt;
        return drive->cleanBass ? drive->cleanBass->value() : 0;
    },
    [](Effect& effect, int hertz) {
        if (auto* drive = std::get_if<TubeDrive>(&effect))
            drive->cleanBass = hertz > 0 ? std::optional(TubeDriveBass::clamped(hertz)) : std::nullopt;
    },
    1,
    {},
    false,
    false,
    TubeDriveBass::lowest};

/// In hertz. 0 is Off, as for Clean bass of the tube drive.
constexpr EffectControl cleanBassOfChorus{"chorus",
    "clean_bass",
    0,
    ChorusBass::highest,
    SlideBy::octaves,
    chorusVersion,
    [](const Effect& effect) -> std::optional<int> {
        const auto* chorus = std::get_if<Chorus>(&effect);
        if (chorus == nullptr)
            return std::nullopt;
        return chorus->cleanBass ? chorus->cleanBass->value() : 0;
    },
    [](Effect& effect, int hertz) {
        if (auto* chorus = std::get_if<Chorus>(&effect))
            chorus->cleanBass = hertz > 0 ? std::optional(ChorusBass::clamped(hertz)) : std::nullopt;
    },
    1,
    {},
    false,
    false,
    ChorusBass::lowest};

/// In hertz. 0 is Off, as for Bass only of the pumper.
constexpr EffectControl cleanBassOfCrusher{"crusher",
    "clean_bass",
    0,
    CrusherBass::highest,
    SlideBy::jump,
    crusherVersion,
    [](const Effect& effect) -> std::optional<int> {
        const auto* crusher = std::get_if<Crusher>(&effect);
        if (crusher == nullptr)
            return std::nullopt;
        return crusher->cleanBass ? crusher->cleanBass->value() : 0;
    },
    [](Effect& effect, int hertz) {
        if (auto* crusher = std::get_if<Crusher>(&effect))
            crusher->cleanBass = hertz > 0 ? std::optional(CrusherBass::clamped(hertz)) : std::nullopt;
    }};

template <std::size_t band, auto member, const auto& words>
constexpr EffectControl choiceOfBand(std::string_view setting, int songVersion)
{
    using Value = decltype(valueWith(member));
    return {"eq", setting, 0, lastOf<words>, SlideBy::jump, songVersion,
        [](const Effect& effect) {
            const auto* found = std::get_if<Eq>(&effect);
            return found ? std::optional(static_cast<int>(found->bands[band].*member)) : std::nullopt;
        },
        [](Effect& effect, int value) {
            if (auto* found = std::get_if<Eq>(&effect))
                found->bands[band].*member = static_cast<Value>(std::clamp(value, 0, lastOf<words>));
        },
        1, words};
}

template <auto member>
constexpr EffectControl ofTremolo(std::string_view setting, SlideBy slides, int partsInOne = 1)
{
    return control<member>("tremolo", setting, slides, partsInOne, tremoloVersion);
}

/// A note could change the first and the last band earlier than the others.
template <std::size_t band>
constexpr EffectControl typeOfBand(std::string_view setting)
{
    constexpr bool isAtAnEnd = band == 0 || band + 1 == Eq::bandCount;
    return choiceOfBand<band, &EqBand::type, bandTypes>(
        setting, isAtAnEnd ? automatedBandTypesVersion : eqTypesVersion);
}

template <std::size_t band>
constexpr EffectControl slopeOfBand(std::string_view setting)
{
    return choiceOfBand<band, &EqBand::slope, slopes>(setting, eqTypesVersion);
}

template <std::size_t band>
constexpr EffectControl partOfBand(std::string_view setting)
{
    return choiceOfBand<band, &EqBand::part, bandParts>(setting, eqPartVersion);
}

template <std::size_t band>
constexpr EffectControl thresholdOfBand(std::string_view setting)
{
    return {"eq", setting, eqThresholdOff, EqThreshold::highest, SlideBy::even, eqThresholdVersion,
        [](const Effect& effect) -> std::optional<int> {
            const auto* found = std::get_if<Eq>(&effect);
            if (found == nullptr)
                return std::nullopt;
            const auto& threshold = found->bands[band].threshold;
            return threshold ? threshold->value() : eqThresholdOff;
        },
        [](Effect& effect, int value) {
            if (auto* found = std::get_if<Eq>(&effect))
                found->bands[band].threshold = value <= eqThresholdOff
                    ? std::nullopt
                    : std::optional(EqThreshold::clamped(value));
        },
        1, {}, false, true};
}

constexpr std::array all{
    choice<&Delay::isOn, offAndOn>("delay", "on"),
    stepLength<&Delay::left>("delay", "left", automatedSettingsVersion),
    stepLength<&Delay::right>("delay", "right", automatedSettingsVersion),
    choice<&Delay::pingPong, offAndOn>("delay", "ping_pong", pingPongVersion),
    control<&Delay::repeats>("delay", "repeats", SlideBy::even),
    control<&Delay::highCut>("delay", "high_cut", SlideBy::octaves),
    control<&Delay::tape>("delay", "tape", SlideBy::even, 1, tapeVersion),
    control<&Delay::duck>("delay", "duck", SlideBy::even, 1, duckVersion),
    control<&Delay::volume>("delay", "volume", SlideBy::even),
    choice<&Reverb::isOn, offAndOn>("reverb", "on"),
    control<&Reverb::length>("reverb", "length_ms", SlideBy::even),
    control<&Reverb::gap>("reverb", "gap_ms", SlideBy::jump),
    control<&Reverb::gapSteps>("reverb", "gap_steps", SlideBy::jump, 10),
    choice<&Reverb::gapSync, offAndOn>("reverb", "gap_sync"),
    control<&Reverb::lowCut>("reverb", "low_cut", SlideBy::octaves),
    control<&Reverb::highCut>("reverb", "high_cut", SlideBy::octaves),
    control<&Reverb::shimmer>("reverb", "shimmer", SlideBy::even, 1, shimmerVersion),
    control<&Reverb::duck>("reverb", "duck", SlideBy::even, 1, shimmerVersion), // The notes for both came together.
    control<&Reverb::volume>("reverb", "volume", SlideBy::even),
    choice<&Reverb::isFrozen, offAndOn>("reverb", "freeze", freezeVersion),
    choice<&TrackFilter::isOn, offAndOn>("filter", "on"),
    choice<&TrackFilter::type, filterTypes>("filter", "type"),
    choice<&TrackFilter::slope, filterSlopes>("filter", "slope", filterSlopeVersion),
    control<&TrackFilter::cutoff>("filter", "cutoff", SlideBy::octaves),
    control<&TrackFilter::resonance>("filter", "resonance", SlideBy::even),
    control<&TrackFilter::gain>("filter", "gain", SlideBy::even, 2, filterGainVersion),
    control<&TrackFilter::wobble>("filter", "wobble", SlideBy::even, 1, filterWobbleVersion),
    choice<&TrackFilter::shape, wobbleShapes>("filter", "shape", filterWobbleVersion),
    stepLength<&TrackFilter::steps>("filter", "speed_steps", filterWobbleVersion),
    control<&TrackFilter::speed>("filter", "speed_hz", SlideBy::octaves, 100, filterWobbleVersion),
    choice<&TrackFilter::sync, offAndOn>("filter", "sync", filterWobbleVersion),
    control<&TrackFilter::follow>("filter", "follow", SlideBy::even, 1, filterFollowVersion),
    control<&TrackFilter::sidechain>("filter", "sidechain", SlideBy::jump, 1, filterFollowVersion),
    control<&TrackFilter::mix>("filter", "mix", SlideBy::even, 1, effectMixVersion),
    choice<&Eq::isOn, offAndOn>("eq", "on"),
    typeOfBand<0>("band.1.type"),
    ofBand<0, &EqBand::frequency>("band.1.frequency", SlideBy::octaves),
    ofBand<0, &EqBand::gain>("band.1.gain", SlideBy::even, 2),
    ofBand<0, &EqBand::q>("band.1.q", SlideBy::octaves, 10),
    slopeOfBand<0>("band.1.slope"),
    ofBand<0, &EqBand::shift>("band.1.shift", SlideBy::even, 1, eqTypesVersion),
    partOfBand<0>("band.1.part"),
    thresholdOfBand<0>("band.1.threshold"),
    typeOfBand<1>("band.2.type"),
    ofBand<1, &EqBand::frequency>("band.2.frequency", SlideBy::octaves),
    ofBand<1, &EqBand::gain>("band.2.gain", SlideBy::even, 2),
    ofBand<1, &EqBand::q>("band.2.q", SlideBy::octaves, 10),
    slopeOfBand<1>("band.2.slope"),
    ofBand<1, &EqBand::shift>("band.2.shift", SlideBy::even, 1, eqTypesVersion),
    partOfBand<1>("band.2.part"),
    thresholdOfBand<1>("band.2.threshold"),
    typeOfBand<2>("band.3.type"),
    ofBand<2, &EqBand::frequency>("band.3.frequency", SlideBy::octaves),
    ofBand<2, &EqBand::gain>("band.3.gain", SlideBy::even, 2),
    ofBand<2, &EqBand::q>("band.3.q", SlideBy::octaves, 10),
    slopeOfBand<2>("band.3.slope"),
    ofBand<2, &EqBand::shift>("band.3.shift", SlideBy::even, 1, eqTypesVersion),
    partOfBand<2>("band.3.part"),
    thresholdOfBand<2>("band.3.threshold"),
    typeOfBand<3>("band.4.type"),
    ofBand<3, &EqBand::frequency>("band.4.frequency", SlideBy::octaves),
    ofBand<3, &EqBand::gain>("band.4.gain", SlideBy::even, 2),
    ofBand<3, &EqBand::q>("band.4.q", SlideBy::octaves, 10),
    slopeOfBand<3>("band.4.slope"),
    ofBand<3, &EqBand::shift>("band.4.shift", SlideBy::even, 1, eqTypesVersion),
    partOfBand<3>("band.4.part"),
    thresholdOfBand<3>("band.4.threshold"),
    typeOfBand<4>("band.5.type"),
    ofBand<4, &EqBand::frequency>("band.5.frequency", SlideBy::octaves),
    ofBand<4, &EqBand::gain>("band.5.gain", SlideBy::even, 2),
    ofBand<4, &EqBand::q>("band.5.q", SlideBy::octaves, 10),
    slopeOfBand<4>("band.5.slope"),
    ofBand<4, &EqBand::shift>("band.5.shift", SlideBy::even, 1, eqTypesVersion),
    partOfBand<4>("band.5.part"),
    thresholdOfBand<4>("band.5.threshold"),
    control<&Eq::mix>("eq", "mix", SlideBy::even, 1, effectMixVersion),
    choice<&Compressor::isOn, offAndOn>("compressor", "on"),
    control<&Compressor::threshold>("compressor", "threshold", SlideBy::even),
    control<&Compressor::ratio>("compressor", "ratio", SlideBy::even, 2),
    control<&Compressor::attack>("compressor", "attack_ms", SlideBy::octaves),
    control<&Compressor::release>("compressor", "release_ms", SlideBy::octaves),
    control<&Compressor::gain>("compressor", "gain", SlideBy::even, 2),
    control<&Compressor::mix>("compressor", "mix", SlideBy::even, 1, automatedSidechainVersion),
    control<&Compressor::sidechain>("compressor", "sidechain", SlideBy::jump, 1, automatedSidechainVersion),
    bassCutOfCompressor,
    choice<&Compressor::autoGain, offAndOn>("compressor", "auto_gain", autoGainVersion),
    choice<&TubeDrive::isOn, offAndOn>("tube_drive", "on", tubeDriveVersion),
    control<&TubeDrive::drive>("tube_drive", "drive", SlideBy::even, 1, tubeDriveVersion),
    control<&TubeDrive::tone>("tube_drive", "tone", SlideBy::even, 1, tubeDriveVersion),
    cleanBassOfTubeDrive,
    control<&TubeDrive::volume>("tube_drive", "volume", SlideBy::even, 2, tubeDriveVersion),
    choice<&TubeDrive::mode, tubeDriveModes>("tube_drive", "mode", tubeDriveModesVersion),
    control<&TubeDrive::mix>("tube_drive", "mix", SlideBy::even, 1, effectMixVersion),
    choice<&Pumper::isOn, offAndOn>("pumper", "on", pumperVersion),
    ofPumper<&Pumper::depth>("depth", SlideBy::even),
    stepLength<&Pumper::steps>("pumper", "speed_steps", pumperVersion),
    ofPumper<&Pumper::speed>("speed_hz", SlideBy::octaves, 10),
    choice<&Pumper::sync, offAndOn>("pumper", "sync", pumperVersion),
    ofPumper<&Pumper::attack>("attack", SlideBy::even),
    ofPumper<&Pumper::hold>("hold", SlideBy::even),
    ofPumper<&Pumper::release>("release", SlideBy::even),
    ofPumper<&Pumper::shape>("shape", SlideBy::even),
    ofPumper<&Pumper::shift>("shift", SlideBy::even),
    control<&Pumper::sidechain>("pumper", "sidechain", SlideBy::jump, 1, pumperSidechainVersion),
    bassOnlyOfPumper,
    control<&Pumper::mix>("pumper", "mix", SlideBy::even, 1, effectMixVersion),
    choice<&Gate::isOn, offAndOn>("gate", "on", gateVersion),
    control<&Gate::threshold>("gate", "threshold", SlideBy::even, 1, gateVersion),
    control<&Gate::attack>("gate", "attack_ms", SlideBy::octaves, 1, gateVersion),
    control<&Gate::hold>("gate", "hold_ms", SlideBy::octaves, 1, gateVersion),
    control<&Gate::release>("gate", "release_ms", SlideBy::octaves, 1, gateVersion),
    control<&Gate::range>("gate", "range", SlideBy::even, 1, gateRangeVersion),
    control<&Gate::sidechain>("gate", "sidechain", SlideBy::jump, 1, gateSidechainVersion),
    control<&Gate::mix>("gate", "mix", SlideBy::even, 1, effectMixVersion),
    choice<&Tremolo::isOn, offAndOn>("tremolo", "on", tremoloVersion),
    stepLength<&Tremolo::steps>("tremolo", "speed_steps", tremoloVersion),
    ofTremolo<&Tremolo::speed>("speed_hz", SlideBy::octaves, 10),
    choice<&Tremolo::sync, offAndOn>("tremolo", "sync", tremoloVersion),
    choice<&Tremolo::useSteps, offAndOn>("tremolo", "steps", tremoloStepsVersion),
    ofTremolo<&Tremolo::depth>("depth", SlideBy::even),
    ofTremolo<&Tremolo::shape>("shape", SlideBy::even),
    ofTremolo<&Tremolo::stereo>("stereo", SlideBy::even),
    control<&Tremolo::mix>("tremolo", "mix", SlideBy::even, 1, effectMixVersion),
    choice<&Amp::isOn, offAndOn>("amp", "on", ampVersion),
    choice<&Amp::model, ampModels>("amp", "model", automatedAmpModelVersion),
    control<&Amp::gain>("amp", "gain", SlideBy::even, 1, ampVersion),
    control<&Amp::bass>("amp", "bass", SlideBy::even, 1, ampVersion),
    control<&Amp::mid>("amp", "mid", SlideBy::even, 1, ampVersion),
    control<&Amp::sweetSpot>("amp", "sweet_spot", SlideBy::octaves, 1, automatedSweetSpotVersion),
    control<&Amp::treble>("amp", "treble", SlideBy::even, 1, ampVersion),
    control<&Amp::volume>("amp", "volume", SlideBy::even, 2, ampVersion),
    choice<&Amp::box, ampBoxes>("amp", "box", ampCabMicVersion),
    choice<&Amp::mic, ampMics>("amp", "mic", ampCabMicVersion),
    control<&Amp::mix>("amp", "mix", SlideBy::even, 1, effectMixVersion),
    choice<&Fuzz::isOn, offAndOn>("fuzz", "on", fuzzVersion),
    control<&Fuzz::drive>("fuzz", "drive", SlideBy::even, 1, fuzzVersion),
    control<&Fuzz::fuzz>("fuzz", "fuzz", SlideBy::even, 1, fuzzVersion),
    control<&Fuzz::octave>("fuzz", "octave", SlideBy::even, 1, fuzzOctaveStarveVersion),
    control<&Fuzz::starve>("fuzz", "starve", SlideBy::even, 1, fuzzOctaveStarveVersion),
    control<&Fuzz::tone>("fuzz", "tone", SlideBy::even, 1, fuzzVersion),
    control<&Fuzz::volume>("fuzz", "volume", SlideBy::even, 2, fuzzVersion),
    control<&Fuzz::mix>("fuzz", "mix", SlideBy::even, 1, effectMixVersion),
    choice<&Crusher::isOn, offAndOn>("crusher", "on", crusherVersion),
    control<&Crusher::bits>("crusher", "bits", SlideBy::even, 1, crusherVersion),
    control<&Crusher::rate>("crusher", "rate_hz", SlideBy::octaves, 1, crusherVersion),
    control<&Crusher::jitter>("crusher", "jitter", SlideBy::even, 1, crusherVersion),
    control<&Crusher::tone>("crusher", "tone", SlideBy::even, 1, crusherVersion),
    cleanBassOfCrusher,
    control<&Crusher::volume>("crusher", "volume", SlideBy::even, 2, crusherVersion),
    control<&Crusher::mix>("crusher", "mix", SlideBy::even, 1, effectMixVersion),
    choice<&Distortion::isOn, offAndOn>("distortion", "on", distortionVersion),
    control<&Distortion::gain>("distortion", "gain", SlideBy::even, 1, distortionVersion),
    control<&Distortion::bass>("distortion", "bass", SlideBy::even, 1, distortionVersion),
    control<&Distortion::treble>("distortion", "treble", SlideBy::even, 1, distortionVersion),
    control<&Distortion::scoop>("distortion", "scoop", SlideBy::even, 1, distortionVersion),
    control<&Distortion::sweetSpot>("distortion", "sweet_spot", SlideBy::octaves, 1, distortionVersion),
    control<&Distortion::volume>("distortion", "volume", SlideBy::even, 2, distortionVersion),
    control<&Distortion::magic>("distortion", "magic", SlideBy::even, 1, distortionVersion),
    choice<&Distortion::ball, distortionBalls>("distortion", "ball", distortionVersion),
    choice<&Distortion::sync, offAndOn>("distortion", "sync", distortionVersion),
    stepLength<&Distortion::steps>("distortion", "speed_steps", distortionVersion),
    control<&Distortion::speed>("distortion", "speed_hz", SlideBy::octaves, 10, distortionVersion),
    control<&Distortion::mix>("distortion", "mix", SlideBy::even, 1, effectMixVersion),
    choice<&RingMod::isOn, offAndOn>("ring_mod", "on", ringModVersion),
    control<&RingMod::frequency>("ring_mod", "frequency_hz", SlideBy::octaves, 1, ringModVersion),
    control<&RingMod::transpose>("ring_mod", "transpose", SlideBy::even, 1, ringModVersion),
    control<&RingMod::wave>("ring_mod", "wave", SlideBy::even, 1, ringModVersion),
    choice<&RingMod::direction, ringModDirections>("ring_mod", "direction", ringModVersion),
    control<&RingMod::wobble>("ring_mod", "wobble", SlideBy::even, 1, ringModVersion),
    choice<&RingMod::sync, offAndOn>("ring_mod", "sync", ringModVersion),
    stepLength<&RingMod::steps>("ring_mod", "speed_steps", ringModVersion),
    control<&RingMod::speed>("ring_mod", "speed_hz", SlideBy::octaves, 100, ringModVersion),
    choice<&RingMod::followNotes, offAndOn>("ring_mod", "follow_notes", ringModVersion),
    control<&RingMod::mix>("ring_mod", "mix", SlideBy::even, 1, ringModVersion),
    choice<&Chorus::isOn, offAndOn>("chorus", "on", chorusVersion),
    choice<&Chorus::sync, offAndOn>("chorus", "sync", chorusVersion),
    stepLength<&Chorus::steps>("chorus", "speed_steps", chorusVersion),
    control<&Chorus::speed>("chorus", "speed_hz", SlideBy::octaves, 100, chorusVersion),
    control<&Chorus::depth>("chorus", "depth", SlideBy::even, 1, chorusVersion),
    control<&Chorus::voices>("chorus", "voices", SlideBy::even, 1, chorusVersion),
    control<&Chorus::stereo>("chorus", "stereo", SlideBy::even, 1, chorusVersion),
    cleanBassOfChorus,
    choice<&Chorus::warm, offAndOn>("chorus", "warm", chorusVersion),
    control<&Chorus::mix>("chorus", "mix", SlideBy::even, 1, chorusVersion),
    choice<&Flanger::isOn, offAndOn>("flanger", "on", flangerVersion),
    stepLength<&Flanger::steps>("flanger", "speed_steps", flangerVersion),
    control<&Flanger::speed>("flanger", "speed_hz", SlideBy::octaves, 100, flangerVersion),
    choice<&Flanger::sync, offAndOn>("flanger", "sync", flangerVersion),
    control<&Flanger::depth>("flanger", "depth", SlideBy::even, 1, flangerVersion),
    control<&Flanger::delay>("flanger", "delay_ms", SlideBy::octaves, 10, flangerVersion),
    control<&Flanger::feedback>("flanger", "feedback", SlideBy::even, 1, flangerVersion),
    control<&Flanger::stereo>("flanger", "stereo", SlideBy::even, 1, flangerVersion),
    control<&Flanger::mix>("flanger", "mix", SlideBy::even, 1, flangerVersion),
    choice<&Flanger::throughZero, offAndOn>("flanger", "through_zero", flangerVersion),
    choice<&Maximizer::isOn, offAndOn>("maximizer", "on", maximizerVersion),
    control<&Maximizer::loudness>("maximizer", "loudness", SlideBy::even, 2, maximizerVersion),
    control<&Maximizer::ceiling>("maximizer", "ceiling", SlideBy::even, 2, maximizerVersion),
    control<&Maximizer::release>("maximizer", "release_ms", SlideBy::octaves, 1, maximizerVersion),
    choice<&TinySpeaker::isOn, offAndOn>("tiny_speaker", "on", tinySpeakerVersion),
    choice<&TinySpeaker::speaker, speakerNames>("tiny_speaker", "speaker", tinySpeakerVersion),
    control<&TinySpeaker::size>("tiny_speaker", "size", SlideBy::even, 1, tinySpeakerVersion),
    control<&TinySpeaker::dirt>("tiny_speaker", "dirt", SlideBy::even, 1, tinySpeakerVersion),
    control<&TinySpeaker::battery>("tiny_speaker", "battery", SlideBy::even, 1, tinySpeakerVersion),
    control<&TinySpeaker::noise>("tiny_speaker", "noise", SlideBy::even, 1, tinySpeakerVersion),
    control<&TinySpeaker::volume>("tiny_speaker", "volume", SlideBy::even, 10, tinySpeakerVersion),
    control<&TinySpeaker::mix>("tiny_speaker", "mix", SlideBy::even, 1, tinySpeakerVersion),
    choice<&Stutter::isOn, offAndOn>("stutter", "on", stutterVersion),
    control<&Stutter::length>("stutter", "length", SlideBy::jump, 1, stutterVersion),
    control<&Stutter::every>("stutter", "every", SlideBy::jump, 1, stutterVersion),
    control<&Stutter::chance>("stutter", "chance", SlideBy::even, 1, stutterVersion),
    control<&Stutter::pitch>("stutter", "pitch", SlideBy::even, 1, stutterVersion),
    control<&Stutter::fade>("stutter", "fade", SlideBy::even, 1, stutterVersion),
    control<&Stutter::slowDown>("stutter", "slow_down", SlideBy::even, 1, stutterVersion),
    choice<&Stutter::reverse, offAndOn>("stutter", "reverse", stutterVersion),
    choice<&Stutter::hold, offAndOn>("stutter", "hold", stutterVersion),
    choice<&Stutter::chop, offAndOn>("stutter", "chop", stutterVersion),
    control<&Stutter::mix>("stutter", "mix", SlideBy::even, 1, stutterVersion),
    choice<&Vinyl::isOn, offAndOn>("vinyl", "on", vinylVersion),
    control<&Vinyl::year>("vinyl", "year", SlideBy::even, 1, vinylVersion),
    control<&Vinyl::wear>("vinyl", "wear", SlideBy::even, 1, vinylVersion),
    control<&Vinyl::crackle>("vinyl", "crackle", SlideBy::even, 1, vinylVersion),
    control<&Vinyl::warp>("vinyl", "warp", SlideBy::even, 1, vinylVersion),
    control<&Vinyl::noise>("vinyl", "noise", SlideBy::even, 1, vinylVersion),
    control<&Vinyl::mix>("vinyl", "mix", SlideBy::even, 1, vinylVersion),
    choice<&Vinyl::stop, offAndOn>("vinyl", "stop", vinylVersion),
};
static_assert(all.size() == effectControlCount); // Two branches that each add some need the sum of both.

} // namespace

ControlValue EffectControl::stored(int value) const
{
    if (canBeOff && value == lowest)
        return std::string("off");
    if (isStepLength)
        return WobbleSteps::at(value).inSteps();
    if (words.empty())
        return static_cast<double>(value) / partsInOne;
    return std::string(words[static_cast<std::size_t>(value)]);
}

std::optional<int> EffectControl::from(const ControlValue& stored) const
{
    if (const auto* word = std::get_if<std::string>(&stored)) {
        if (canBeOff && *word == "off")
            return lowest;
        const auto found = std::ranges::find(words, *word);
        return found == words.end() ? std::nullopt : std::optional(static_cast<int>(found - words.begin()));
    }
    const auto* number = std::get_if<double>(&stored);
    if (isStepLength) {
        const bool isInList = number && *number >= WobbleSteps::at(lowest).inSteps()
            && *number <= WobbleSteps::at(highest).inSteps();
        return isInList ? std::optional(WobbleSteps::nearest(*number).place()) : std::nullopt;
    }
    const double parts = number ? *number * partsInOne : 0.0;
    const int firstNumber = canBeOff ? lowest + 1 : lowest;
    const bool fits = number && words.empty() && parts >= firstNumber && parts <= highest;
    return fits ? std::optional(static_cast<int>(std::lround(parts))) : std::nullopt;
}

std::span<const EffectControl, effectControlCount> effectControls()
{
    return all;
}

std::optional<std::size_t> findEffectControl(std::string_view kind, std::string_view setting)
{
    const auto found = std::ranges::find_if(
        all, [&](const EffectControl& each) { return each.kind == kind && each.setting == setting; });
    return found == all.end() ? std::nullopt : std::optional(static_cast<std::size_t>(found - all.begin()));
}

} // namespace iconsequence
