#include "tests/live/Performer.h"

#include "synth/instruments/ControlTable.h"
#include "tests/support/Songs.h"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <utility>

namespace iconsequence {

namespace {

int pick(std::mt19937& dice, int low, int high)
{
    return low + static_cast<int>(dice() % static_cast<unsigned>(high - low + 1));
}

Note randomNote(std::mt19937& dice)
{
    // Instrument 5 never exists.
    return {Pitch{pick(dice, Pitch::lowest, Pitch::highest)}, InstrumentNumber{pick(dice, 1, 5)},
        Velocity{pick(dice, 1, 127)}, pick(dice, 0, 3) == 0};
}

Slot randomSlot(std::mt19937& dice, int step)
{
    const int kind = pick(dice, 0, 59);
    if (kind == 0 && step > 0) // A break on step 1 could leave nothing to play.
        return PatternBreak{};
    if (kind < 5)
        return Stop{};
    if (kind < 35)
        return randomNote(dice);
    return Empty{};
}

Instrument randomInstrument(std::mt19937& dice)
{
    Instrument instrument{.name = "Random", .controls = {}};
    for (const ControlInfo& info : controlTable())
        instrument.controls[std::string(info.id)] = toStore(info, valueAt(info, pick(dice, 0, 100) / 100.0));
    // So that the end is silent soon.
    instrument.controls["release"] = std::min(std::get<double>(instrument.controls["release"]), 300.0);
    return instrument;
}

/// So few steps and repeats that the end is silent soon.
Effect randomEffect(std::mt19937& dice)
{
    if (pick(dice, 0, 3) == 0)
        return NoEffect{};
    if (pick(dice, 0, 3) == 0)
        return TrackFilter{static_cast<TrackFilter::Type>(pick(dice, 0, 2)),
            Cutoff{pick(dice, 300, Cutoff::highest)}, Resonance{pick(dice, 0, 100)}, FilterGain{pick(dice, 0, 12)},
            static_cast<TrackFilter::Slope>(pick(dice, 0, 1)), Wobble{25 * pick(dice, -4, 4)},
            static_cast<TrackFilter::Shape>(pick(dice, 0, 3)), pick(dice, 0, 1) == 1,
            WobbleSteps::at(pick(dice, 0, WobbleSteps::count - 1)),
            WobbleSpeed{pick(dice, WobbleSpeed::lowest, WobbleSpeed::highest)}, Follow{50 * pick(dice, -2, 2)},
            Sidechain{pick(dice, 0, trackCount)}};
    if (pick(dice, 0, 3) == 0)
        return Compressor{CompressorThreshold{pick(dice, CompressorThreshold::lowest, CompressorThreshold::highest)},
            CompressorRatio{pick(dice, CompressorRatio::lowest, CompressorRatio::highest)},
            CompressorAttack{pick(dice, CompressorAttack::lowest, CompressorAttack::highest)},
            CompressorRelease{pick(dice, CompressorRelease::lowest, 300)}, CompressorGain{pick(dice, 0, 12)},
            CompressorMix{pick(dice, 0, 100)}, CompressorSidechain{pick(dice, 0, trackCount)}};
    if (pick(dice, 0, 3) == 0)
        return Pumper{pick(dice, 0, 1) == 1, PumperSteps::at(pick(dice, 0, PumperSteps::count - 1)),
            PumperSpeed{pick(dice, PumperSpeed::lowest, PumperSpeed::highest)},
            PumperDepth{pick(dice, PumperDepth::lowest, PumperDepth::highest)},
            PumperAttack{pick(dice, PumperAttack::lowest, PumperAttack::highest)},
            PumperHold{pick(dice, PumperHold::lowest, PumperHold::highest)},
            PumperRelease{pick(dice, PumperRelease::lowest, PumperRelease::highest)},
            PumperShape{pick(dice, PumperShape::lowest, PumperShape::highest)},
            PumperShift{pick(dice, PumperShift::lowest, PumperShift::highest)},
            Sidechain{pick(dice, 0, trackCount)},
            pick(dice, 0, 1) == 0 ? std::nullopt
                                  : std::optional(PumperBass{pick(dice, PumperBass::lowest, PumperBass::highest)})};
    if (pick(dice, 0, 3) == 0)
        return Gate{GateThreshold{pick(dice, GateThreshold::lowest, GateThreshold::highest)},
            GateAttack{pick(dice, GateAttack::lowest, GateAttack::highest)},
            GateHold{pick(dice, GateHold::lowest, 300)}, GateRelease{pick(dice, GateRelease::lowest, 300)},
            GateRange{pick(dice, GateRange::lowest, GateRange::highest)}, Sidechain{pick(dice, 0, trackCount)}};
    if (pick(dice, 0, 3) == 0)
        return Tremolo{pick(dice, 0, 1) == 1, TremoloSteps::at(pick(dice, 0, TremoloSteps::count - 1)),
            TremoloSpeed{pick(dice, TremoloSpeed::lowest, TremoloSpeed::highest)},
            TremoloDepth{pick(dice, TremoloDepth::lowest, TremoloDepth::highest)},
            TremoloShape{pick(dice, TremoloShape::lowest, TremoloShape::highest)},
            TremoloStereo{pick(dice, TremoloStereo::lowest, TremoloStereo::highest)}};
    if (pick(dice, 0, 3) == 0)
        return Crusher{CrusherBits{pick(dice, CrusherBits::lowest, CrusherBits::highest)},
            CrusherRate{pick(dice, CrusherRate::lowest, CrusherRate::highest)}, CrusherJitter{pick(dice, 0, 100)},
            CrusherTone{pick(dice, 0, 100)},
            pick(dice, 0, 1) == 0 ? std::nullopt
                                  : std::optional(CrusherBass{pick(dice, CrusherBass::lowest, CrusherBass::highest)}),
            CrusherVolume{pick(dice, CrusherVolume::lowest, CrusherVolume::highest)}};
    if (pick(dice, 0, 3) == 0)
        return Distortion{DistortionGain{pick(dice, 0, 100)}, DistortionBass{pick(dice, 0, 100)},
            DistortionTreble{pick(dice, 0, 100)}, DistortionScoop{pick(dice, -100, 100)},
            DistortionSweetSpot{pick(dice, DistortionSweetSpot::lowest, DistortionSweetSpot::highest)},
            DistortionVolume{pick(dice, DistortionVolume::lowest, DistortionVolume::highest)},
            DistortionMagic{pick(dice, 0, 100)},
            pick(dice, 0, 1) == 0 ? Distortion::Ball::roll : Distortion::Ball::shoot,
            pick(dice, 0, 1) == 1,
            DistortionSteps::at(pick(dice, 0, DistortionSteps::count - 1)),
            DistortionSpeed{pick(dice, DistortionSpeed::lowest, DistortionSpeed::highest)}};
    if (pick(dice, 0, 3) == 0)
        return RingMod{RingModFrequency{pick(dice, RingModFrequency::lowest, RingModFrequency::highest)},
            RingModTranspose{pick(dice, RingModTranspose::lowest, RingModTranspose::highest)},
            RingModWave{pick(dice, 0, 100)}, static_cast<RingMod::Direction>(pick(dice, 0, 2)),
            RingModWobble{pick(dice, 0, 100)}, pick(dice, 0, 1) == 1,
            RingModSteps::at(pick(dice, 0, RingModSteps::count - 1)),
            RingModSpeed{pick(dice, RingModSpeed::lowest, RingModSpeed::highest)}, pick(dice, 0, 1) == 1,
            RingModMix{pick(dice, 0, 100)}};
    if (pick(dice, 0, 3) == 0)
        return Chorus{pick(dice, 0, 1) == 1, ChorusSteps::at(pick(dice, 0, ChorusSteps::count - 1)),
            ChorusSpeed{pick(dice, ChorusSpeed::lowest, ChorusSpeed::highest)}, ChorusDepth{pick(dice, 0, 100)},
            ChorusVoices{pick(dice, 1, 8)}, ChorusStereo{pick(dice, 0, 100)},
            pick(dice, 0, 1) == 0 ? std::nullopt
                                  : std::optional(ChorusBass{pick(dice, ChorusBass::lowest, ChorusBass::highest)}),
            pick(dice, 0, 1) == 1, ChorusMix{pick(dice, 0, 100)}};
    if (pick(dice, 0, 3) == 0)
        return Flanger{pick(dice, 0, 1) == 1, FlangerSteps::at(pick(dice, 0, FlangerSteps::count - 1)),
            FlangerSpeed{pick(dice, FlangerSpeed::lowest, FlangerSpeed::highest)},
            FlangerDepth{pick(dice, 0, 100)},
            FlangerDelay{pick(dice, FlangerDelay::lowest, FlangerDelay::highest)},
            FlangerFeedback{pick(dice, FlangerFeedback::lowest, FlangerFeedback::highest)},
            FlangerStereo{pick(dice, 0, 100)}, FlangerMix{pick(dice, 0, 100)}, pick(dice, 0, 1) == 1};
    if (pick(dice, 0, 3) == 0) {
        Eq eq;
        for (EqBand& band : eq.bands)
            band = {static_cast<EqBand::Type>(pick(dice, 0, 6)), EqFrequency{pick(dice, 300, EqFrequency::highest)},
                EqGain{pick(dice, EqGain::lowest, 12)}, EqQ{pick(dice, EqQ::lowest, 40)},
                static_cast<EqBand::Slope>(pick(dice, 0, 3)), EqShift{pick(dice, -100, 100)}};
        return eq;
    }
    if (pick(dice, 0, 3) == 0)
        return TubeDrive{TubeDriveAmount{pick(dice, 0, 100)}, TubeDriveTone{pick(dice, 0, 100)},
            TubeDriveVolume{pick(dice, TubeDriveVolume::lowest, TubeDriveVolume::highest)}};
    if (pick(dice, 0, 3) == 0)
        return Amp{AmpGain{pick(dice, 0, 100)}, AmpBass{pick(dice, 0, 100)}, AmpMid{pick(dice, 0, 100)},
            AmpTreble{pick(dice, 0, 100)}, AmpVolume{pick(dice, AmpVolume::lowest, AmpVolume::highest)}};
    if (pick(dice, 0, 3) == 0)
        return Fuzz{FuzzDrive{pick(dice, 0, 100)}, FuzzAmount{pick(dice, 0, 100)}, FuzzTone{pick(dice, 0, 100)},
            FuzzVolume{pick(dice, FuzzVolume::lowest, FuzzVolume::highest)}};
    if (pick(dice, 0, 2) == 0)
        return Reverb{ReverbLength{pick(dice, ReverbLength::lowest, 600)}, pick(dice, 0, 1) == 1,
            ReverbGap{pick(dice, ReverbGap::lowest, ReverbGap::highest)}, ReverbGapSteps{pick(dice, 1, 5)},
            LowCut{pick(dice, LowCut::lowest, LowCut::highest)}, HighCut{pick(dice, HighCut::lowest, HighCut::highest)},
            Volume{pick(dice, 0, 100)}, DuckAmount{std::max(0, pick(dice, -100, 100))},
            ShimmerAmount{std::max(0, pick(dice, -100, 100))}};
    return Delay{EchoSteps{pick(dice, 1, 3)}, EchoSteps{pick(dice, 1, 3)}, Repeats{pick(dice, 0, 40)},
        HighCut{pick(dice, HighCut::lowest, HighCut::highest)}, Volume{pick(dice, 0, 100)},
        DuckAmount{std::max(0, pick(dice, -100, 100))}, pick(dice, 0, 1) == 1,
        TapeAmount{std::max(0, pick(dice, -100, 100))}};
}

/// A place of Master can also have a Maximizer, which lets all the rest wait a little.
Effect randomMasterEffect(std::mt19937& dice)
{
    if (pick(dice, 0, 2) == 0)
        return Maximizer{MaximizerLoudness{pick(dice, MaximizerLoudness::lowest, MaximizerLoudness::highest)},
            MaximizerCeiling{pick(dice, MaximizerCeiling::lowest, MaximizerCeiling::highest)},
            MaximizerRelease{pick(dice, MaximizerRelease::lowest, MaximizerRelease::highest)}, pick(dice, 0, 3) > 0};
    Effect effect = randomEffect(dice);
    if (auto* gate = std::get_if<Gate>(&effect)) // Higher up, the whole song could stay silent.
        gate->threshold = GateThreshold{std::min(gate->threshold.value(), -40)};
    return effect;
}

/// Some of those that usually stand on Insert are on Send, and the other way round. Each effect on Send goes to four
/// tracks, into another one of FX 1 to 8, where it can, or to Master.
void giveRandomGoals(Song& song, std::mt19937& dice)
{
    song.effectGoals = {};
    for (std::size_t place = 0; place < song.effects.size(); ++place)
        song.effectsTurnedAround[place] = !std::holds_alternative<NoEffect>(song.effects[place])
            && pick(dice, 0, isUsuallyOnSend(song.effects[place]) ? 2 : 1) == 0;
    for (int place = 0; place < effectPlaceCount; ++place) {
        const int number = pick(dice, 0, effectPlaceCount + rowCount - 1);
        const EffectGoal goal =
            number < effectPlaceCount ? EffectGoal{ToEffect{number}} : ToGroup{number - effectPlaceCount};
        if (canGoTo(song, place, goal))
            song.effectGoals[static_cast<std::size_t>(place)] = goal;
    }
}

} // namespace

Song randomSong(std::mt19937& dice)
{
    Song song = songWithFourPatterns();
    song.tempo = Tempo{pick(dice, Tempo::lowest, Tempo::highest)};
    song.shuffle = Shuffle{pick(dice, Shuffle::lowest, Shuffle::highest)};
    song.instruments.clear();
    for (int number = 0; number < 4; ++number)
        song.instruments.push_back(randomInstrument(dice));
    song.patterns.push_back({.id = PatternId{5}});
    song.order.push_back({.patterns = {PatternId{5}, std::nullopt, PatternId{2}, PatternId{5}}});
    song.order.push_back({.patterns = song.order[1].patterns});
    for (Pattern& pattern : song.patterns)
        for (int track = 0; track < tracksInPattern; ++track)
            for (int step = 0; step < stepCount; ++step)
                pattern.at({track, step}) = randomSlot(dice, step);
    for (int track = 0; track < trackCount; ++track)
        slotIn(song, 0, {track, 0}) = randomNote(dice);
    for (Effect& effect : song.effects)
        effect = randomEffect(dice);
    for (Effect& effect : song.masterEffects)
        if (pick(dice, 0, 1) == 0)
            effect = randomMasterEffect(dice);
    for (TrackGroupSettings& group : song.trackGroups)
        if (pick(dice, 0, 3) == 0)
            group.effects[static_cast<std::size_t>(pick(dice, 0, groupPlaceCount - 1))] = randomMasterEffect(dice);
    for (TrackSettings& track : song.tracks)
        track.sends.at(static_cast<std::size_t>(pick(dice, 0, effectPlaceCount - 1))) = Volume{pick(dice, 0, 100)};
    giveRandomGoals(song, dice);
    return song;
}

Performer::Performer(LiveEngine& engineToUse, unsigned seed, Wrap wrapToUse)
    : engine(engineToUse), dice(seed), wrap(wrapToUse), current(randomSong(dice))
{
    engine.setSong(wrap(current));
}

int Performer::between(int low, int high)
{
    return pick(dice, low, high);
}

void Performer::editSong()
{
    Pattern& pattern = current.patterns[static_cast<std::size_t>(between(0, 4))];
    TrackSettings& track = current.tracks[static_cast<std::size_t>(between(0, trackCount - 1))];
    const auto effectPlace = static_cast<std::size_t>(between(0, effectPlaceCount - 1));
    switch (between(0, 10)) {
    case 0: current.tempo = Tempo{between(Tempo::lowest, Tempo::highest)}; break;
    case 1: current.shuffle = Shuffle{between(Shuffle::lowest, Shuffle::highest)}; break;
    case 2: track.volume = Volume{between(0, 100)}; break;
    case 3: current.instruments[static_cast<std::size_t>(between(0, 3))] = randomInstrument(dice); break;
    case 4: std::reverse(current.order.begin(), current.order.end()); break;
    case 5: track.sends[effectPlace] = Volume{between(0, 100)}; break;
    case 6:
        current.effects[effectPlace] = randomEffect(dice);
        giveRandomGoals(current, dice);
        break;
    case 7: current.masterEffects[effectPlace] = randomMasterEffect(dice); break;
    case 8: {
        TrackGroupSettings& group = current.trackGroups[effectPlace % rowCount];
        group.volume = Volume{between(0, 100)};
        group.effects[effectPlace % groupPlaceCount] = between(0, 1) == 0 ? randomMasterEffect(dice) : NoEffect{};
        break;
    }
    default: {
        const int step = between(0, stepCount - 1);
        pattern.at({between(0, tracksInPattern - 1), step}) = randomSlot(dice, step);
    }
    }
    engine.setSong(wrap(current));
}

bool Performer::act()
{
    const int track = between(0, trackCount - 1);
    const PlayPosition place{.place = between(0, 2), .step = between(0, 31)};
    switch (between(0, 19)) {
    case 0: return engine.play(startOfSong(current));
    case 1: return engine.play(place);
    case 2: return between(0, 1) == 0 ? engine.jumpTo(place) : engine.jumpToPlace(between(0, 2));
    case 3: return between(0, 2) > 0 || engine.stop();
    case 4: return engine.setOptions({.loopPattern = between(0, 1) == 0, .repeatSong = between(0, 4) > 0});
    case 5:
    case 6:
    case 7: return engine.keyDown(track, randomNote(dice));
    case 8:
    case 9:
    case 10: return engine.keyUp(track);
    default: editSong(); return true;
    }
}

bool Performer::finish()
{
    bool allFit = engine.stop() && engine.setOptions({});
    for (int track = 0; track < trackCount; ++track)
        allFit = engine.keyUp(track) && allFit;
    return allFit;
}

} // namespace iconsequence
