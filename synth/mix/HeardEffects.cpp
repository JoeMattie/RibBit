#include "synth/mix/HeardEffects.h"

#include "core/model/EffectControls.h"

#include <algorithm>
#include <type_traits>

namespace iconsequence {

namespace {

template <typename Setting>
HeardValue valueOf(Setting setting)
{
    return {static_cast<float>(setting.value())};
}

template <typename Setting>
HeardValue halvesOf(Setting setting)
{
    return {static_cast<float>(setting.value()) / 2};
}

NoEffect asHeard(const NoEffect& nothing)
{
    return nothing;
}

HeardEffect heardKind(const Effect& effect)
{
    return std::visit([](const auto& kind) { return HeardEffect(asHeard(kind)); }, effect);
}

template <typename Kind, typename Value>
Kind kindWith(Value Kind::*);

/// Some effects hear a number itself that the song has in halves or tenths.
template <int partsInOne, typename Value>
void writeTo(Value& setting, HeardValue value)
{
    if constexpr (std::is_same_v<Value, HeardValue>)
        setting = {value.now / partsInOne, value.slides};
    else if constexpr (requires { Value::at(0); }) // A time in steps, by its place in the list.
        setting = Value::at(static_cast<int>(value.now));
    else // A switch, a choice or the number of a track.
        setting = static_cast<Value>(static_cast<int>(value.now));
}

template <auto member, int partsInOne = 1>
void write(HeardEffect& effect, HeardValue value)
{
    if (auto* found = std::get_if<decltype(kindWith(member))>(&effect))
        writeTo<partsInOne>(found->*member, value);
}

template <std::size_t band, auto member, int partsInOne = 1>
void writeToBand(HeardEffect& effect, HeardValue value)
{
    if (auto* found = std::get_if<HeardEq>(&effect))
        writeTo<partsInOne>(found->bands[band].*member, value);
}

/// In the order of effectControls(). A test compares the two.
constexpr std::array<void (*)(HeardEffect&, HeardValue), effectControlCount> writers{
    write<&HeardDelay::isOn>,
    write<&HeardDelay::left>,
    write<&HeardDelay::right>,
    write<&HeardDelay::pingPong>,
    write<&HeardDelay::repeats>,
    write<&HeardDelay::highCut>,
    write<&HeardDelay::tape>,
    write<&HeardDelay::duck>,
    write<&HeardDelay::volume>,
    write<&HeardReverb::isOn>,
    write<&HeardReverb::length>,
    write<&HeardReverb::gap>,
    write<&HeardReverb::gapSteps>,
    write<&HeardReverb::gapSync>,
    write<&HeardReverb::lowCut>,
    write<&HeardReverb::highCut>,
    write<&HeardReverb::shimmer>,
    write<&HeardReverb::duck>,
    write<&HeardReverb::volume>,
    write<&HeardReverb::isFrozen>,
    write<&HeardFilter::isOn>,
    write<&HeardFilter::type>,
    write<&HeardFilter::slope>,
    write<&HeardFilter::cutoff>,
    write<&HeardFilter::resonance>,
    write<&HeardFilter::gain, 2>,
    write<&HeardFilter::wobble>,
    write<&HeardFilter::shape>,
    write<&HeardFilter::steps>,
    write<&HeardFilter::speed, 100>,
    write<&HeardFilter::sync>,
    write<&HeardFilter::follow>,
    write<&HeardFilter::sidechain>,
    write<&HeardFilter::mix>,
    write<&HeardEq::isOn>,
    writeToBand<0, &HeardEqBand::type>,
    writeToBand<0, &HeardEqBand::frequency>,
    writeToBand<0, &HeardEqBand::gain, 2>,
    writeToBand<0, &HeardEqBand::q, 10>,
    writeToBand<0, &HeardEqBand::slope>,
    writeToBand<0, &HeardEqBand::shift, 100>,
    writeToBand<0, &HeardEqBand::part>,
    writeToBand<0, &HeardEqBand::threshold>,
    writeToBand<1, &HeardEqBand::type>,
    writeToBand<1, &HeardEqBand::frequency>,
    writeToBand<1, &HeardEqBand::gain, 2>,
    writeToBand<1, &HeardEqBand::q, 10>,
    writeToBand<1, &HeardEqBand::slope>,
    writeToBand<1, &HeardEqBand::shift, 100>,
    writeToBand<1, &HeardEqBand::part>,
    writeToBand<1, &HeardEqBand::threshold>,
    writeToBand<2, &HeardEqBand::type>,
    writeToBand<2, &HeardEqBand::frequency>,
    writeToBand<2, &HeardEqBand::gain, 2>,
    writeToBand<2, &HeardEqBand::q, 10>,
    writeToBand<2, &HeardEqBand::slope>,
    writeToBand<2, &HeardEqBand::shift, 100>,
    writeToBand<2, &HeardEqBand::part>,
    writeToBand<2, &HeardEqBand::threshold>,
    writeToBand<3, &HeardEqBand::type>,
    writeToBand<3, &HeardEqBand::frequency>,
    writeToBand<3, &HeardEqBand::gain, 2>,
    writeToBand<3, &HeardEqBand::q, 10>,
    writeToBand<3, &HeardEqBand::slope>,
    writeToBand<3, &HeardEqBand::shift, 100>,
    writeToBand<3, &HeardEqBand::part>,
    writeToBand<3, &HeardEqBand::threshold>,
    writeToBand<4, &HeardEqBand::type>,
    writeToBand<4, &HeardEqBand::frequency>,
    writeToBand<4, &HeardEqBand::gain, 2>,
    writeToBand<4, &HeardEqBand::q, 10>,
    writeToBand<4, &HeardEqBand::slope>,
    writeToBand<4, &HeardEqBand::shift, 100>,
    writeToBand<4, &HeardEqBand::part>,
    writeToBand<4, &HeardEqBand::threshold>,
    write<&HeardEq::mix>,
    write<&HeardCompressor::isOn>,
    write<&HeardCompressor::threshold>,
    write<&HeardCompressor::ratio, 2>,
    write<&HeardCompressor::attack>,
    write<&HeardCompressor::release>,
    write<&HeardCompressor::gain, 2>,
    write<&HeardCompressor::mix>,
    write<&HeardCompressor::sidechain>,
    write<&HeardCompressor::bassCut>,
    write<&HeardCompressor::autoGain>,
    write<&HeardTubeDrive::isOn>,
    write<&HeardTubeDrive::drive>,
    write<&HeardTubeDrive::tone>,
    write<&HeardTubeDrive::cleanBass>,
    write<&HeardTubeDrive::volume, 2>,
    write<&HeardTubeDrive::mode>,
    write<&HeardTubeDrive::mix>,
    write<&HeardPumper::isOn>,
    write<&HeardPumper::depth>,
    write<&HeardPumper::steps>,
    write<&HeardPumper::speed, 10>,
    write<&HeardPumper::sync>,
    write<&HeardPumper::attack>,
    write<&HeardPumper::hold>,
    write<&HeardPumper::release>,
    write<&HeardPumper::shape>,
    write<&HeardPumper::shift>,
    write<&HeardPumper::sidechain>,
    write<&HeardPumper::bassOnly>,
    write<&HeardPumper::mix>,
    write<&HeardGate::isOn>,
    write<&HeardGate::threshold>,
    write<&HeardGate::attack>,
    write<&HeardGate::hold>,
    write<&HeardGate::release>,
    write<&HeardGate::range>,
    write<&HeardGate::sidechain>,
    write<&HeardGate::mix>,
    write<&HeardTremolo::isOn>,
    write<&HeardTremolo::steps>,
    write<&HeardTremolo::speed, 10>,
    write<&HeardTremolo::sync>,
    write<&HeardTremolo::useSteps>,
    write<&HeardTremolo::depth>,
    write<&HeardTremolo::shape>,
    write<&HeardTremolo::stereo>,
    write<&HeardTremolo::mix>,
    write<&HeardAmp::isOn>,
    write<&HeardAmp::model>,
    write<&HeardAmp::gain>,
    write<&HeardAmp::bass>,
    write<&HeardAmp::mid>,
    write<&HeardAmp::sweetSpot>,
    write<&HeardAmp::treble>,
    write<&HeardAmp::volume, 2>,
    write<&HeardAmp::box>,
    write<&HeardAmp::mic>,
    write<&HeardAmp::mix>,
    write<&HeardFuzz::isOn>,
    write<&HeardFuzz::drive>,
    write<&HeardFuzz::fuzz>,
    write<&HeardFuzz::octave>,
    write<&HeardFuzz::starve>,
    write<&HeardFuzz::tone>,
    write<&HeardFuzz::volume, 2>,
    write<&HeardFuzz::mix>,
    write<&HeardCrusher::isOn>,
    write<&HeardCrusher::bits>,
    write<&HeardCrusher::rate>,
    write<&HeardCrusher::jitter>,
    write<&HeardCrusher::tone>,
    write<&HeardCrusher::cleanBass>,
    write<&HeardCrusher::volume, 2>,
    write<&HeardCrusher::mix>,
    write<&HeardDistortion::isOn>,
    write<&HeardDistortion::gain>,
    write<&HeardDistortion::bass>,
    write<&HeardDistortion::treble>,
    write<&HeardDistortion::scoop>,
    write<&HeardDistortion::sweetSpot>,
    write<&HeardDistortion::volume, 2>,
    write<&HeardDistortion::magic>,
    write<&HeardDistortion::ball>,
    write<&HeardDistortion::sync>,
    write<&HeardDistortion::steps>,
    write<&HeardDistortion::speed, 10>,
    write<&HeardDistortion::mix>,
    write<&HeardRingMod::isOn>,
    write<&HeardRingMod::frequency>,
    write<&HeardRingMod::transpose>,
    write<&HeardRingMod::wave>,
    write<&HeardRingMod::direction>,
    write<&HeardRingMod::wobble>,
    write<&HeardRingMod::sync>,
    write<&HeardRingMod::steps>,
    write<&HeardRingMod::speed, 100>,
    write<&HeardRingMod::followNotes>,
    write<&HeardRingMod::mix>,
    write<&HeardChorus::isOn>,
    write<&HeardChorus::sync>,
    write<&HeardChorus::steps>,
    write<&HeardChorus::speed, 100>,
    write<&HeardChorus::depth>,
    write<&HeardChorus::voices>,
    write<&HeardChorus::stereo>,
    write<&HeardChorus::cleanBass>,
    write<&HeardChorus::warm>,
    write<&HeardChorus::mix>,
    write<&HeardFlanger::isOn>,
    write<&HeardFlanger::steps>,
    write<&HeardFlanger::speed, 100>,
    write<&HeardFlanger::sync>,
    write<&HeardFlanger::depth>,
    write<&HeardFlanger::delay, 10>,
    write<&HeardFlanger::feedback>,
    write<&HeardFlanger::stereo>,
    write<&HeardFlanger::mix>,
    write<&HeardFlanger::throughZero>,
    write<&HeardMaximizer::isOn>,
    write<&HeardMaximizer::loudness, 2>,
    write<&HeardMaximizer::ceiling, 2>,
    write<&HeardMaximizer::release>,
    write<&HeardTinySpeaker::isOn>,
    write<&HeardTinySpeaker::speaker>,
    write<&HeardTinySpeaker::size>,
    write<&HeardTinySpeaker::dirt>,
    write<&HeardTinySpeaker::battery>,
    write<&HeardTinySpeaker::noise>,
    write<&HeardTinySpeaker::volume, 10>,
    write<&HeardTinySpeaker::mix>,
    write<&HeardStutter::isOn>,
    write<&HeardStutter::length>,
    write<&HeardStutter::every>,
    write<&HeardStutter::chance>,
    write<&HeardStutter::pitch>,
    write<&HeardStutter::fade>,
    write<&HeardStutter::slowDown>,
    write<&HeardStutter::reverse>,
    write<&HeardStutter::hold>,
    write<&HeardStutter::chop>,
    write<&HeardStutter::mix>,
    write<&HeardVinyl::isOn>,
    write<&HeardVinyl::year>,
    write<&HeardVinyl::wear>,
    write<&HeardVinyl::crackle>,
    write<&HeardVinyl::warp>,
    write<&HeardVinyl::noise>,
    write<&HeardVinyl::mix>,
    write<&HeardVinyl::stop>,
};
static_assert(writers.back() != nullptr, "There is not one for each setting.");

void switchAs(const HeardEffect& from, HeardEffect& effect)
{
    std::visit(
        [&]<typename Kind>([[maybe_unused]] Kind& kind) {
            if constexpr (!std::is_same_v<Kind, NoEffect>)
                kind.isOn = isSwitchedOn(from);
        },
        effect);
    if (auto* reverb = std::get_if<HeardReverb>(&effect)) {
        const auto* before = std::get_if<HeardReverb>(&from);
        reverb->isFrozen = before != nullptr && before->isFrozen;
    }
}

} // namespace

bool addsSound(const HeardEffect& effect)
{
    const auto isHeard = [](const auto* kind) { return kind != nullptr && kind->isOn && kind->volume.now > 0; };
    return isHeard(std::get_if<HeardDelay>(&effect)) || isHeard(std::get_if<HeardReverb>(&effect));
}

HeardValue duckOf(const HeardEffect& effect)
{
    if (const auto* delay = std::get_if<HeardDelay>(&effect))
        return delay->duck;
    const auto* reverb = std::get_if<HeardReverb>(&effect);
    return reverb != nullptr ? reverb->duck : HeardValue{};
}

void writeToEffect(HeardEffect& effect, std::size_t control, HeardValue value)
{
    writers[control](effect, value);
}

HeardDelay asHeard(const Delay& delay)
{
    return {.left = delay.left,
        .right = delay.right,
        .repeats = valueOf(delay.repeats),
        .highCut = valueOf(delay.highCut),
        .volume = valueOf(delay.volume),
        .duck = valueOf(delay.duck),
        .pingPong = delay.pingPong,
        .tape = valueOf(delay.tape),
        .isOn = delay.isOn};
}

HeardReverb asHeard(const Reverb& reverb)
{
    return {.length = valueOf(reverb.length),
        .gapSync = reverb.gapSync,
        .gap = valueOf(reverb.gap),
        .gapSteps = valueOf(reverb.gapSteps),
        .lowCut = valueOf(reverb.lowCut),
        .highCut = valueOf(reverb.highCut),
        .volume = valueOf(reverb.volume),
        .duck = valueOf(reverb.duck),
        .shimmer = valueOf(reverb.shimmer),
        .isOn = reverb.isOn,
        .isFrozen = reverb.isFrozen};
}

HeardFilter asHeard(const TrackFilter& filter)
{
    return {.type = filter.type,
        .cutoff = valueOf(filter.cutoff),
        .resonance = valueOf(filter.resonance),
        .gain = halvesOf(filter.gain),
        .slope = filter.slope,
        .wobble = valueOf(filter.wobble),
        .shape = filter.shape,
        .sync = filter.sync,
        .steps = filter.steps,
        .speed = {static_cast<float>(filter.speed.value()) / 100},
        .follow = valueOf(filter.follow),
        .sidechain = filter.sidechain,
        .isOn = filter.isOn,
        .mix = valueOf(filter.mix)};
}

HeardEq asHeard(const Eq& eq)
{
    HeardEq heard{.bands = {}, .isOn = eq.isOn, .mix = valueOf(eq.mix)};
    std::ranges::transform(eq.bands, heard.bands.begin(), [](const EqBand& band) {
        return HeardEqBand{.type = band.type,
            .frequency = valueOf(band.frequency),
            .gain = {static_cast<float>(band.gain.value()) / 2},
            .q = {static_cast<float>(band.q.value()) / 10},
            .slope = band.slope,
            .shift = {static_cast<float>(band.shift.value()) / 100},
            .part = band.part,
            .threshold = {static_cast<float>(band.threshold ? band.threshold->value() : eqThresholdOff)}};
    });
    return heard;
}

HeardCompressor asHeard(const Compressor& compressor)
{
    return {.threshold = valueOf(compressor.threshold),
        .ratio = halvesOf(compressor.ratio),
        .attack = valueOf(compressor.attack),
        .release = valueOf(compressor.release),
        .gain = halvesOf(compressor.gain),
        .mix = valueOf(compressor.mix),
        .sidechain = compressor.sidechain,
        .bassCut = compressor.bassCut ? valueOf(*compressor.bassCut) : HeardValue{0},
        .autoGain = compressor.autoGain,
        .isOn = compressor.isOn};
}

HeardTubeDrive asHeard(const TubeDrive& drive)
{
    return {.drive = valueOf(drive.drive),
        .tone = valueOf(drive.tone),
        .cleanBass = drive.cleanBass ? valueOf(*drive.cleanBass) : HeardValue{0},
        .volume = halvesOf(drive.volume),
        .mode = drive.mode,
        .isOn = drive.isOn,
        .mix = valueOf(drive.mix)};
}

HeardPumper asHeard(const Pumper& pumper)
{
    return {.sync = pumper.sync,
        .steps = pumper.steps,
        .speed = {static_cast<float>(pumper.speed.value()) / 10},
        .depth = valueOf(pumper.depth),
        .attack = valueOf(pumper.attack),
        .hold = valueOf(pumper.hold),
        .release = valueOf(pumper.release),
        .shape = valueOf(pumper.shape),
        .shift = valueOf(pumper.shift),
        .sidechain = pumper.sidechain,
        .bassOnly = pumper.bassOnly ? valueOf(*pumper.bassOnly) : HeardValue{0},
        .isOn = pumper.isOn,
        .mix = valueOf(pumper.mix),
        .customCurve = pumper.customCurve};
}

HeardAmp asHeard(const Amp& amp)
{
    return {.gain = valueOf(amp.gain),
        .bass = valueOf(amp.bass),
        .mid = valueOf(amp.mid),
        .treble = valueOf(amp.treble),
        .volume = halvesOf(amp.volume),
        .sweetSpot = valueOf(amp.sweetSpot),
        .model = amp.model,
        .isOn = amp.isOn,
        .mix = valueOf(amp.mix),
        .box = amp.box,
        .mic = amp.mic};
}

HeardFuzz asHeard(const Fuzz& fuzz)
{
    return {.drive = valueOf(fuzz.drive),
        .fuzz = valueOf(fuzz.fuzz),
        .tone = valueOf(fuzz.tone),
        .volume = halvesOf(fuzz.volume),
        .isOn = fuzz.isOn,
        .mix = valueOf(fuzz.mix),
        .octave = valueOf(fuzz.octave),
        .starve = valueOf(fuzz.starve)};
}

HeardTinySpeaker asHeard(const TinySpeaker& pedal)
{
    return {.speaker = pedal.speaker,
        .size = valueOf(pedal.size),
        .dirt = valueOf(pedal.dirt),
        .battery = valueOf(pedal.battery),
        .noise = valueOf(pedal.noise),
        .volume = {static_cast<float>(pedal.volume.value()) / 10},
        .isOn = pedal.isOn,
        .mix = valueOf(pedal.mix)};
}

HeardCrusher asHeard(const Crusher& crusher)
{
    return {.bits = valueOf(crusher.bits),
        .rate = valueOf(crusher.rate),
        .jitter = valueOf(crusher.jitter),
        .tone = valueOf(crusher.tone),
        .cleanBass = crusher.cleanBass ? valueOf(*crusher.cleanBass) : HeardValue{0},
        .volume = halvesOf(crusher.volume),
        .isOn = crusher.isOn,
        .mix = valueOf(crusher.mix)};
}

HeardVinyl asHeard(const Vinyl& vinyl)
{
    return {.year = valueOf(vinyl.year),
        .wear = valueOf(vinyl.wear),
        .crackle = valueOf(vinyl.crackle),
        .warp = valueOf(vinyl.warp),
        .noise = valueOf(vinyl.noise),
        .mix = valueOf(vinyl.mix),
        .stop = vinyl.stop,
        .isOn = vinyl.isOn};
}

HeardDistortion asHeard(const Distortion& distortion)
{
    return {.gain = valueOf(distortion.gain),
        .bass = valueOf(distortion.bass),
        .treble = valueOf(distortion.treble),
        .scoop = valueOf(distortion.scoop),
        .sweetSpot = valueOf(distortion.sweetSpot),
        .volume = halvesOf(distortion.volume),
        .magic = valueOf(distortion.magic),
        .ball = distortion.ball,
        .sync = distortion.sync,
        .steps = distortion.steps,
        .speed = {static_cast<float>(distortion.speed.value()) / 10},
        .isOn = distortion.isOn,
        .mix = valueOf(distortion.mix)};
}

HeardRingMod asHeard(const RingMod& ringMod)
{
    return {.frequency = valueOf(ringMod.frequency),
        .transpose = valueOf(ringMod.transpose),
        .wave = valueOf(ringMod.wave),
        .direction = ringMod.direction,
        .wobble = valueOf(ringMod.wobble),
        .sync = ringMod.sync,
        .steps = ringMod.steps,
        .speed = {static_cast<float>(ringMod.speed.value()) / 100},
        .followNotes = ringMod.followNotes,
        .mix = valueOf(ringMod.mix),
        .isOn = ringMod.isOn};
}

HeardChorus asHeard(const Chorus& chorus)
{
    return {.sync = chorus.sync,
        .steps = chorus.steps,
        .speed = {static_cast<float>(chorus.speed.value()) / 100},
        .depth = valueOf(chorus.depth),
        .voices = valueOf(chorus.voices),
        .stereo = valueOf(chorus.stereo),
        .cleanBass = chorus.cleanBass ? valueOf(*chorus.cleanBass) : HeardValue{0},
        .warm = chorus.warm,
        .mix = valueOf(chorus.mix),
        .isOn = chorus.isOn};
}

HeardFlanger asHeard(const Flanger& flanger)
{
    return {.sync = flanger.sync,
        .steps = flanger.steps,
        .speed = {static_cast<float>(flanger.speed.value()) / 100},
        .depth = valueOf(flanger.depth),
        .delay = {static_cast<float>(flanger.delay.value()) / 10},
        .feedback = valueOf(flanger.feedback),
        .stereo = valueOf(flanger.stereo),
        .mix = valueOf(flanger.mix),
        .throughZero = flanger.throughZero,
        .isOn = flanger.isOn};
}

HeardMaximizer asHeard(const Maximizer& maximizer)
{
    return {.loudness = halvesOf(maximizer.loudness),
        .ceiling = halvesOf(maximizer.ceiling),
        .release = valueOf(maximizer.release),
        .isOn = maximizer.isOn};
}

HeardGate asHeard(const Gate& gate)
{
    return {.threshold = valueOf(gate.threshold),
        .attack = valueOf(gate.attack),
        .hold = valueOf(gate.hold),
        .release = valueOf(gate.release),
        .range = valueOf(gate.range),
        .sidechain = gate.sidechain,
        .isOn = gate.isOn,
        .mix = valueOf(gate.mix)};
}

HeardStutter asHeard(const Stutter& s)
{
    return {.isOn = s.isOn,
        .length = valueOf(s.length),
        .every = valueOf(s.every),
        .chance = valueOf(s.chance),
        .pitch = valueOf(s.pitch),
        .fade = valueOf(s.fade),
        .slowDown = valueOf(s.slowDown),
        .reverse = s.reverse,
        .hold = s.hold,
        .chop = s.chop,
        .mix = valueOf(s.mix)};
}

HeardTremolo asHeard(const Tremolo& tremolo)
{
    return {.sync = tremolo.sync,
        .steps = tremolo.steps,
        .speed = {static_cast<float>(tremolo.speed.value()) / 10},
        .depth = valueOf(tremolo.depth),
        .shape = valueOf(tremolo.shape),
        .stereo = valueOf(tremolo.stereo),
        .isOn = tremolo.isOn,
        .mix = valueOf(tremolo.mix),
        .useSteps = tremolo.useSteps,
        .patternLength = tremolo.patternLength,
        .stepLevels = tremolo.stepLevels};
}

void takeWaysIn(HeardRack& rack, const HeardRack& from)
{
    rack.mutedGroups = from.mutedGroups;
    for (std::size_t place = 0; place < rack.effects.size(); ++place) {
        if (!isOnSend(rack, place) && !makesEchoes(rack.effects[place]))
            continue;
        switchAs(from.effects[place], rack.effects[place]);
        for (std::size_t track = 0; track < rack.sends.size(); ++track)
            rack.sends[track][place] = from.sends[track][place];
    }
}

void takeWaysIn(std::span<HeardEffect> chain, HeardChain from)
{
    for (std::size_t place = 0; place < chain.size(); ++place)
        if (makesEchoes(chain[place]))
            switchAs(from[place], chain[place]);
}

void takeWaysIn(HeardGroups& groups, const HeardGroups& from)
{
    for (std::size_t group = 0; group < groups.size(); ++group)
        takeWaysIn(groups[group], from[group]);
}

HeardRack rackOf(const Song& song)
{
    HeardRack rack;
    std::ranges::transform(song.effects, rack.effects.begin(), heardKind);
    for (std::size_t track = 0; track < rack.sends.size(); ++track)
        std::ranges::transform(song.tracks[track].sends, rack.sends[track].begin(), valueOf<Volume>);
    rack.goals = song.effectGoals;
    rack.turnedAround = song.effectsTurnedAround;
    std::ranges::transform(song.trackGroups, rack.mutedGroups.begin(), &TrackGroupSettings::mute);
    return rack;
}

HeardMaster chainOf(const MasterPlaces& effects)
{
    HeardMaster chain;
    std::ranges::transform(effects, chain.begin(), heardKind);
    return chain;
}

HeardGroup chainOf(const GroupPlaces& effects)
{
    HeardGroup chain;
    std::ranges::transform(effects, chain.begin(), heardKind);
    return chain;
}

HeardGroups groupEffectsOf(const Song& song)
{
    HeardGroups groups;
    std::ranges::transform(
        song.trackGroups, groups.begin(), [](const TrackGroupSettings& group) { return chainOf(group.effects); });
    return groups;
}

} // namespace iconsequence
