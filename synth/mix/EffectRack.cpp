#include "synth/mix/EffectRack.h"

#include "synth/mix/Headroom.h"
#include "synth/mix/HigherRate.h"
#include "synth/mix/ShortFade.h"

#include <algorithm>
#include <cmath>
#include <span>
#include <utility>
#include <variant>

namespace iconsequence {

namespace {

constexpr double moveSeconds = 0.02; // As for a fader.

StereoBlock twoSides(std::vector<float>& samples, int frames)
{
    const std::span<float> all(samples);
    const std::size_t half = all.size() / 2;
    return StereoBlock{all.first(half), all.last(half)}.part(0, frames);
}

using Amounts = std::array<HeardValue, trackCount>;

/// The loudest sample that any track lets into a place with these amounts.
float loudestOf(const TrackBlocks& tracks, const Amounts& amounts)
{
    float loudest = 0;
    for (std::size_t track = 0; track < tracks.size(); ++track)
        if (amounts[track].now > 0)
            loudest = std::max(loudest, amounts[track].now * tracks[track].loudest());
    return loudest;
}

template <typename Settings, typename Sound, typename... More>
void followIfWanted(Sound& sound, const HeardEffect& wanted, const Amounts& amounts, More... more)
{
    if (const auto* settings = std::get_if<Settings>(&wanted); settings && settings->isOn)
        sound.follow(*settings, amounts, more...);
    else
        sound.leave();
}

/// Lets the tracks through this effect, and tells its pictures.
void letThroughOnScreen(EffectRack::Passage& passage,
    std::size_t number,
    const HeardEffect& effect,
    const TrackBlocks& tracks,
    const Amounts& amounts,
    const std::optional<PlaceInPattern>& songPlace,
    const EffectsOnScreen& onScreen,
    const Sidechains& sidechains)
{
    const bool isCompressorOnScreen = onScreen.compressor != nullptr && onScreen.compressor->isWatched(number);
    // One that is switched off or taken out still lets go, but does nothing any more to what is heard.
    const bool showsSquash = onScreen.compressors != nullptr && squashes(effect) && isSwitchedOn(effect);
    const bool showsDoors = onScreen.gates != nullptr && isGateOn(effect);
    if (onScreen.loudnessIn != nullptr) {
        const float loudest = showsLoudnessIn(effect) ? loudestOf(tracks, amounts) : 0;
        onScreen.loudnessIn->show(number, loudest / fullLevel, loudest / fullLevel);
    }
    const bool showsPeak = onScreen.reverbs != nullptr && showsOutputPeak(effect);
    const bool showsEq =
        onScreen.eqs != nullptr && std::holds_alternative<HeardEq>(effect) && isSwitchedOn(effect);
    Squash squash;
    Opening opening;
    float loudest = 0;
    EqReaction eqReaction;
    passage.letThrough(tracks,
        songPlace,
        onScreen.sounds != nullptr ? onScreen.sounds->watchersOf(number) : SoundToScreen{},
        showsSquash ? &squash : nullptr,
        isCompressorOnScreen ? onScreen.compressor : nullptr,
        showsDoors ? &opening : nullptr,
        showsPeak ? outputPeakOf(effect, loudest) : PassagePeaks{},
        roundToShow(onScreen.rounds, number, effect),
        sidechains,
        showsEq ? &eqReaction : nullptr);
    if (onScreen.compressors != nullptr)
        onScreen.compressors->show(number, squash.most, squash.last);
    if (onScreen.gates != nullptr)
        onScreen.gates->show(number, opening.most, opening.last);
    if (onScreen.cutoffs != nullptr) {
        const float cutoff = passage.filter.cutoffNow();
        onScreen.cutoffs->show(number, cutoff, cutoff);
    }
    if (onScreen.flangerSweeps != nullptr) {
        const auto* flanger = std::holds_alternative<HeardFlanger>(effect) && isSwitchedOn(effect)
            ? passage.flanger.get()
            : nullptr;
        onScreen.flangerSweeps->show(number, 0, flanger != nullptr ? flanger->sweep() : 0);
    }
    if (showsPeak)
        onScreen.reverbs->show(number, loudest / fullLevel, loudest / fullLevel);
    if (onScreen.eqs != nullptr)
        onScreen.eqs->show(number, eqReaction);
    if (onScreen.stutters != nullptr && std::holds_alternative<HeardStutter>(effect))
        onScreen.stutters->show(number, isSwitchedOn(effect) ? passage.stutter.get() : nullptr);
    if (onScreen.bumperHits != nullptr) {
        const auto* dist = std::holds_alternative<HeardDistortion>(effect) && isSwitchedOn(effect)
            ? passage.distortion.get()
            : nullptr;
        onScreen.bumperHits->show(number, dist != nullptr ? dist->pinballFrame() : PinballFrame{});
    }
    if (onScreen.tremoloSteps != nullptr) {
        const auto* tremolo = std::get_if<HeardTremolo>(&effect);
        const std::int32_t step = tremolo != nullptr && tremolo->isOn && tremolo->useSteps
            ? passage.tremolo.activeStep()
            : tremoloStepInactive;
        onScreen.tremoloSteps->show(number, step);
    }
}

/// How many samples late the sound comes out of this effect on Send.
int framesLateOfEffect(const HeardEffect& effect, double sampleRate)
{
    if (const auto* flanger = std::get_if<HeardFlanger>(&effect))
        return flanger->isOn && flanger->throughZero ? FlangerEffect::throughZeroDelayFrames(sampleRate) : 0;
    if (std::holds_alternative<HeardCrusher>(effect))
        return static_cast<int>(Crushers::framesLate);
    return goesHigher(effect) ? HigherRate::framesLate : 0;
}

/// How many samples late the sound comes to this place from the effects that go into it, or where nothing is given, to
/// Master and to the groups. All that comes together there waits for the latest one.
int framesLateInto(const HeardRack& rack, std::optional<int> place, double sampleRate)
{
    int latest = 0;
    for (int from = 0; from < effectPlaceCount; ++from) {
        const auto index = static_cast<std::size_t>(from);
        if (!isOnSend(rack, index) || placeOf(rack.goals[index]) != place)
            continue;
        latest =
            std::max(latest, framesLateInto(rack, from, sampleRate) + framesLateOfEffect(rack.effects[index], sampleRate));
    }
    return latest;
}

/// Of each track with its group and everything after that.
std::array<float, trackCount> gainsOfTracks(float gain, const std::array<float, rowCount>& groupGains)
{
    std::array<float, trackCount> gains{};
    for (std::size_t track = 0; track < gains.size(); ++track)
        gains[track] = gain * groupGains[track / tracksInPattern];
    return gains;
}

} // namespace

int EffectRack::mostDelayFrames(double sampleRate)
{
    return effectPlaceCount * std::max({HigherRate::framesLate, static_cast<int>(Crushers::framesLate),
                                  FlangerEffect::throughZeroDelayFrames(sampleRate)});
}

TrackBlocks onFirstTrack(StereoBlock sound)
{
    TrackBlocks tracks;
    tracks.front() = sound;
    return tracks;
}

std::array<HeardValue, trackCount> allOfFirstTrack()
{
    return firstTrackAmount({1});
}

std::array<HeardValue, trackCount> firstTrackAmount(HeardValue amount)
{
    Amounts amounts;
    amounts.front() = amount;
    return amounts;
}

EffectRack::CopiesOfTracks::CopiesOfTracks(double rate)
    : passage(rate)
    , waitingToGoIn(rate, mostDelayFrames(rate))
    , waitingToGoOn(rate, mostDelayFrames(rate))
    , recent(rate)
{
}

void EffectRack::CopiesOfTracks::beginAnew(double rate)
{
    passage.resetInPlace(rate);
    waitingToGoIn.clear();
    waitingToGoOn.clear();
    recent.clear();
}

void EffectRack::makeRoomFor(const Song& song)
{
    echoes.makeRoomFor(song);
    for (std::size_t number = 0; number < places.size(); ++number) {
        if (std::holds_alternative<Stutter>(song.effects[number])) {
            places[number].passage.stutter.make(sampleRate, number, trackCount);
            places[number].copies.passage.stutter.make(sampleRate, number, 1);
        }
        if (std::holds_alternative<Vinyl>(song.effects[number])) {
            if (isOnSend(song, static_cast<int>(number))) {
                places[number].copies.passage.makeVinyl(sampleRate, 1);
            } else {
                places[number].passage.makeVinyl(sampleRate, trackCount);
                places[number].passageOfSongBefore.makeVinyl(sampleRate, trackCount);
            }
        } else if (std::holds_alternative<Distortion>(song.effects[number])) {
            places[number].passage.makeDistortion(sampleRate);
            places[number].passageOfSongBefore.makeDistortion(sampleRate);
            places[number].copies.passage.makeDistortion(sampleRate);
        } else if (std::holds_alternative<RingMod>(song.effects[number])) {
            places[number].passage.makeRingMod(sampleRate);
            places[number].passageOfSongBefore.makeRingMod(sampleRate);
            places[number].copies.passage.makeRingMod(sampleRate);
        } else if (std::holds_alternative<Chorus>(song.effects[number])) {
            places[number].passage.makeChorus(sampleRate, trackCount);
            places[number].passageOfSongBefore.makeChorus(sampleRate, trackCount);
            places[number].copies.passage.makeChorus(sampleRate, 1);
        } else if (std::holds_alternative<TinySpeaker>(song.effects[number])) {
            places[number].passage.makeSpeaker(sampleRate);
            places[number].passageOfSongBefore.makeSpeaker(sampleRate);
            places[number].copies.passage.makeSpeaker(sampleRate);
        } else if (std::holds_alternative<Flanger>(song.effects[number])) {
            places[number].passage.makeFlanger(sampleRate, false);
            places[number].passageOfSongBefore.makeFlanger(sampleRate, false);
            places[number].copies.passage.makeFlanger(sampleRate, true);
        }
    }
}

EffectRack::EffectRack(double sampleRateToUse, int mostFrames)
    : sampleRate(sampleRateToUse)
    , fadeFrames(shortFadeFrames(sampleRate))
    , moveFrames(static_cast<int>(moveSeconds * sampleRate))
    , incoming(2 * static_cast<std::size_t>(mostFrames))
    , sent(2 * static_cast<std::size_t>(mostFrames))
    , played(static_cast<std::size_t>(effectPlaceCount) * static_cast<std::size_t>(mostFrames))
    , ending(2 * static_cast<std::size_t>(fadeFrames))
    , silence(static_cast<std::size_t>(fadeFrames))
    , ways(mostFrames, fadeFrames)
    , echoes(sampleRate, mostFrames)
{
    for (int number = 0; number < effectPlaceCount; ++number)
        places.emplace_back(sampleRate);
}

void EffectRack::filter(const TrackBlocks& tracks,
    const TrackBlocks& earlier,
    const HeardRack& wanted,
    const std::optional<PlaceInPattern>& place,
    double stepFrames,
    const EffectsOnScreen& onScreen,
    const Sidechains& sidechains)
{
    const HeardEffect nothing{};
    bool isQuiet = true; // Nothing rings yet up to here. What rings in one place goes into all after it.
    for (std::size_t number = 0; number < places.size(); ++number) {
        Passage& passage = places[number].passage;
        const bool goesPast = changesCopies(wanted, number); // Then addTo() has the pictures of this place.
        const HeardEffect& effect = goesPast ? nothing : wanted.effects[number];
        const HeardValue mix = stripMixOf(effect);
        Amounts amounts;
        for (std::size_t track = 0; track < amounts.size(); ++track) {
            amounts[track] = shareOf(wanted.sends[track][number]);
            if (mix.now != 100.0f) {
                amounts[track].now *= mix.now / 100.0f;
                amounts[track].slides = amounts[track].slides || mix.slides;
            }
        }
        passage.follow(effect, amounts, stepFrames);
        if (isFirstBlock) {
            passage.arrivePreparedEffects();
            passage.arriveRingMod();
            passage.arriveChorus();
            passage.arriveFlanger();
        }
        if (startsAfresh)
            isQuiet = passage.arriveInSilence(isQuiet);
        letThroughOnScreen(passage,
            number,
            effect,
            tracks,
            amounts,
            place,
            goesPast ? EffectsOnScreen{} : onScreen,
            sidechains);
        const bool hasEchoes = echoesOnInsert(wanted, number);
        echoes.follow(number,
            hasEchoes ? effect : nothing,
            amounts,
            stepFrames,
            wanted.sendsAreQuick ? fadeFrames : moveFrames,
            isFirstBlock,
            startsAfresh && isQuiet);
        if (startsAfresh)
            isQuiet = echoes.arriveInSilence(number, isQuiet);
        echoes.letThrough(number, tracks, stepFrames, onScreen);
        places[number].passageOfSongBefore.letThrough(earlier, std::nullopt); // That song stands still.
        echoes.addEndsOfSongBefore(number, earlier);
    }
}

void EffectRack::Passage::follow(const HeardEffect& wanted, const Amounts& amounts, double stepFrames)
{
    followIfWanted<HeardFilter>(filter, wanted, amounts, stepFrames);
    followIfWanted<HeardEq>(eq, wanted, amounts);
    followIfWanted<HeardCompressor>(compressor, wanted, amounts);
    followIfWanted<HeardTubeDrive>(tubeDrive, wanted, amounts);
    followIfWanted<HeardPumper>(pumper, wanted, amounts, stepFrames);
    followIfWanted<HeardGate>(gate, wanted, amounts);
    followIfWanted<HeardTremolo>(tremolo, wanted, amounts, stepFrames);
    followIfWanted<HeardAmp>(amp, wanted, amounts);
    followIfWanted<HeardFuzz>(fuzz, wanted, amounts);
    followIfWanted<HeardCrusher>(crusher, wanted, amounts);
    if (auto* pedal = speaker.get())
        followIfWanted<HeardTinySpeaker>(*pedal, wanted, amounts);
    if (DistortionEffect* dist = distortion.get())
        followIfWanted<HeardDistortion>(*dist, wanted, amounts, stepFrames);
    if (RingModEffect* rm = ringMod.get())
        followIfWanted<HeardRingMod>(*rm, wanted, amounts, stepFrames);
    if (ChorusEffect* ch = chorus.get())
        followIfWanted<HeardChorus>(*ch, wanted, amounts, stepFrames);
    if (auto* repeat = stutter.get())
        followIfWanted<HeardStutter>(*repeat, wanted, amounts, stepFrames);
    if (FlangerEffect* effect = flanger.get())
        followIfWanted<HeardFlanger>(*effect, wanted, amounts, stepFrames);
    if (auto* record = vinyl.get())
        followIfWanted<HeardVinyl>(*record, wanted, amounts);
}

bool EffectRack::Passage::arriveInSilence(bool isQuiet)
{
    const auto arriveIfQuiet = [&](auto& effect) {
        if (isQuiet)
            effect.arrive();
    };
    isQuiet = isQuiet && filter.isSilent();
    arriveIfQuiet(filter);
    isQuiet = isQuiet && eq.isSilent();
    if (isQuiet)
        eq.startAfresh();
    arriveIfQuiet(eq);
    if (isQuiet || compressor.hearsNothing())
        compressor.startAfresh();
    arriveIfQuiet(compressor);
    isQuiet = isQuiet && tubeDrive.isSilent();
    arriveIfQuiet(tubeDrive);
    isQuiet = isQuiet && pumper.isSilent();
    if (isQuiet)
        pumper.startAfresh();
    arriveIfQuiet(pumper);
    if (isQuiet)
        gate.startAfresh();
    arriveIfQuiet(gate);
    arriveIfQuiet(tremolo);
    isQuiet = isQuiet && amp.isSilent();
    arriveIfQuiet(amp);
    isQuiet = isQuiet && fuzz.isSilent();
    arriveIfQuiet(fuzz);
    isQuiet = isQuiet && crusher.isSilent();
    arriveIfQuiet(crusher);
    isQuiet = isQuiet && speaker.isSilent();
    if (auto* pedal = speaker.get())
        arriveIfQuiet(*pedal);
    if (DistortionEffect* dist = distortion.get()) {
        isQuiet = isQuiet && dist->isSilent();
        if (isQuiet)
            dist->startAfresh();
        arriveIfQuiet(*dist);
    }
    if (RingModEffect* rm = ringMod.get()) {
        isQuiet = isQuiet && rm->isSilent();
        if (isQuiet)
            rm->startAfresh();
        arriveIfQuiet(*rm);
    }
    if (ChorusEffect* ch = chorus.get()) {
        isQuiet = isQuiet && ch->isSilent();
        if (isQuiet)
            ch->startAfresh();
        arriveIfQuiet(*ch);
    }
    if (FlangerEffect* effect = flanger.get()) {
        isQuiet = isQuiet && effect->isSilent();
        if (isQuiet)
            effect->startAfresh();
        arriveIfQuiet(*effect);
    }
    if (auto* record = vinyl.get()) {
        isQuiet = isQuiet && record->isSilent();
        if (isQuiet)
            record->startAfresh();
    }
    return isQuiet;
}

void EffectRack::Passage::letThrough(const TrackBlocks& tracks,
    const std::optional<PlaceInPattern>& place,
    SoundToScreen soundToScreen,
    Squash* shown,
    WatchedCompressor* watchedCompressor,
    Opening* shownDoors,
    PassagePeaks peaks,
    WatchedRound* shownRound,
    const Sidechains& sidechains,
    EqReaction* shownEq)
{
    // While one of these takes the place of another, both sound for a moment. The picture gets only the new one.
    const auto fuzzScreen = fuzz.hasLeft() ? SoundToScreen{} : std::exchange(soundToScreen, SoundToScreen{});
    const auto toScreenUnless = [&](bool isAnotherIn) { return isAnotherIn ? SoundToScreen{} : soundToScreen; };
    filter.letThrough(tracks, toScreenUnless(!eq.hasLeft() || !pumper.hasLeft()), place, sidechains);
    eq.letThrough(tracks, toScreenUnless(!filter.hasLeft() || !pumper.hasLeft()), shownEq);
    compressor.letThrough(tracks, shown, watchedCompressor, sidechains);
    tubeDrive.letThrough(tracks);
    pumper.letThrough(
        tracks, place, shown, shownRound, sidechains, toScreenUnless(!filter.hasLeft() || !eq.hasLeft()));
    gate.letThrough(tracks, shownDoors, sidechains);
    tremolo.letThrough(tracks, place);
    amp.letThrough(tracks, peaks.amp);
    fuzz.letThrough(tracks, fuzzScreen);
    crusher.letThrough(tracks);
    if (auto* pedal = speaker.get())
        pedal->letThrough(tracks, peaks.speaker);
    if (DistortionEffect* dist = distortion.get())
        dist->letThrough(tracks, place, sidechains);
    if (RingModEffect* rm = ringMod.get())
        rm->letThrough(tracks, place, sidechains);
    if (ChorusEffect* ch = chorus.get())
        ch->letThrough(tracks, place);
    if (auto* repeat = stutter.get())
        repeat->letThrough(tracks, place);
    if (FlangerEffect* effect = flanger.get())
        effect->letThrough(tracks, place);
    if (auto* record = vinyl.get())
        record->letThrough(tracks);
}

/// A pumper and a tremolo go by the song or its notes and not by the sound, so their gain stays as it is. A compressor
/// goes by all tracks together. So where a group is quieter, it lets go a little, with its Release. A filter with Follow
/// does the same.
void EffectRack::Passage::turnDown(float gain, const std::array<float, rowCount>& groupGains)
{
    const std::array<float, trackCount> gains = gainsOfTracks(gain, groupGains);
    filter.turnDown(gains, gain);
    eq.turnDown(gains, gain);
    compressor.turnDown(gain);
    tubeDrive.turnDown(gains);
    pumper.turnDown(gains);
    gate.turnDown(gains);
    amp.turnDown(gains);
    fuzz.turnDown(gains);
    crusher.turnDown(gains);
    if (auto* pedal = speaker.get())
        pedal->turnDown(gains);
    if (DistortionEffect* dist = distortion.get())
        dist->turnDown(gains);
    if (RingModEffect* rm = ringMod.get())
        rm->turnDown(gains);
    if (ChorusEffect* ch = chorus.get())
        ch->turnDown(gains);
    if (FlangerEffect* effect = flanger.get())
        effect->turnDown(gains);
    if (auto* record = vinyl.get())
        record->turnDown(gains);
}

void EffectRack::Passage::resetInPlace(double rate)
{
    stutter.clear();
    filter = FilterEffect(rate, levelOfZero);
    eq = EqEffect(rate, levelOfZero);
    compressor = CompressorEffect(rate, levelOfZero);
    tubeDrive = TubeDriveEffect(rate, levelOfZero);
    pumper = PumperEffect(rate);
    gate = GateEffect(rate, levelOfZero);
    tremolo = TremoloEffect(rate);
    amp = AmpEffect(rate, levelOfZero);
    fuzz = FuzzEffect(rate, levelOfZero);
    crusher = CrusherEffect(rate, levelOfZero);
    if (auto* pedal = speaker.get())
        *pedal = TinySpeakerEffect(rate, levelOfZero);
    if (DistortionEffect* dist = distortion.get())
        dist->reset();
    if (RingModEffect* rm = ringMod.get())
        rm->reset();
    if (ChorusEffect* ch = chorus.get())
        ch->reset();
    if (FlangerEffect* effect = flanger.get())
        effect->reset();
    if (auto* record = vinyl.get())
        record->reset();
}

void EffectRack::Passage::transferTo(
    Passage& before, double rate, float gain, const std::array<float, rowCount>& groupGains)
{
    before.filter = filter;
    before.eq = eq;
    before.compressor = compressor;
    before.tubeDrive = tubeDrive;
    before.pumper = pumper;
    before.gate = gate;
    before.tremolo = tremolo;
    before.amp = amp;
    before.fuzz = fuzz;
    before.crusher = crusher;
    if (auto* previous = before.speaker.get()) {
        if (auto* current = speaker.get())
            *previous = *current;
        else
            *previous = TinySpeakerEffect(rate, levelOfZero);
    }
    if (DistortionEffect* active = distortion.get(); active != nullptr && (!active->isSilent() || active->isAnyUsed())) {
        if (DistortionEffect* prev = before.distortion.get())
            *prev = *active;
    } else if (DistortionEffect* prev = before.distortion.get()) {
        prev->reset();
    }
    if (RingModEffect* active = ringMod.get(); active != nullptr && (!active->isSilent() || active->isAnyUsed())) {
        if (RingModEffect* prev = before.ringMod.get())
            *prev = *active;
    } else if (RingModEffect* prev = before.ringMod.get()) {
        prev->reset();
    }
    if (ChorusEffect* active = chorus.get(); active != nullptr && (!active->isSilent() || active->isAnyUsed())) {
        if (ChorusEffect* prev = before.chorus.get())
            prev->copyStateFrom(*active);
    } else if (ChorusEffect* prev = before.chorus.get()) {
        prev->reset();
    }
    if (auto* previous = before.vinyl.get()) {
        if (auto* active = vinyl.get())
            std::swap(*previous, *active);
    }
    if (FlangerEffect* active = flanger.get(); active != nullptr && (!active->isSilent() || active->isAnyUsed())) {
        if (FlangerEffect* prev = before.flanger.get())
            prev->copyStateFrom(*active);
    } else if (FlangerEffect* prev = before.flanger.get()) {
        prev->reset();
    }
    before.turnDown(gain, groupGains);
    resetInPlace(rate);
}

void EffectRack::Passage::forgetSound()
{
    filter.turnDown({}, 1);
    eq.turnDown({});
    pumper.turnDown({});
}

void EffectRack::addTo(StereoBlock out,
    const TrackBlocks& heard,
    const HeardRack& wanted,
    double stepFrames,
    const EffectsOnScreen& onScreen,
    const GroupsInMix& groups,
    const std::optional<PlaceInPattern>& place,
    const Sidechains& sidechains)
{
    for (std::size_t number = 0; number < places.size(); ++number) {
        follow(number, wanted, stepFrames);
        followSends(places[number], number, wanted);
    }
    for (int done = 0; done < out.frames();) {
        const int count = std::min(out.frames() - done, followGoals(wanted));
        const auto partOf = [&](StereoBlock whole) {
            return whole.frames() == 0 ? whole : whole.part(done, count);
        };
        TrackBlocks part;
        std::ranges::transform(heard, part.begin(), partOf);
        GroupsInMix partOfGroups;
        std::ranges::transform(groups.into, partOfGroups.into.begin(), partOf);
        std::ranges::transform(groups.tracks, partOfGroups.tracks.begin(), partOf);
        Sidechains partSidechains = sidechains;
        std::array<StepAhead, SidechainNotes::mostAhead> shiftedAhead;
        if (const int trailing = out.frames() - done - count; trailing > 0)
            for (SidechainSound& track : partSidechains.sounds)
                if (!track.empty()) {
                    const std::size_t keep = track.left.size() - static_cast<std::size_t>(trailing);
                    track = {track.left.first(keep), track.right.first(keep)};
                }
        if (done > 0) {
            partSidechains.notes.begin.reset();
            partSidechains.notes.velocity.fill(0);
            partSidechains.notes.pitch.fill(0);
            partSidechains.notes.pitchVelocity.fill(0);
            const std::size_t aheadCount = std::min(sidechains.notes.ahead.size(), shiftedAhead.size());
            for (std::size_t i = 0; i < aheadCount; ++i) {
                shiftedAhead[i] = sidechains.notes.ahead[i];
                shiftedAhead[i].framesUntil -= done;
            }
            partSidechains.notes.ahead = std::span(shiftedAhead).first(aheadCount);
        }
        addPartTo(out.part(done, count),
            part,
            stepFrames,
            onScreen,
            partOfGroups,
            place ? std::optional(place->later(done)) : std::nullopt,
            partSidechains);
        done += count;
        isFirstBlock = false;
    }
    startsAfresh = false;
}

void EffectRack::addPartTo(StereoBlock out,
    const TrackBlocks& heard,
    double stepFrames,
    const EffectsOnScreen& onScreen,
    const GroupsInMix& groups,
    const std::optional<PlaceInPattern>& songPlace,
    const Sidechains& sidechains)
{
    ways.begin(out.frames(), placesThatChangeCopies());
    const bool isAnyDucking = std::ranges::any_of(places, &Place::needsPlayed);
    for (std::size_t number = 0; isAnyDucking && number < places.size(); ++number)
        std::ranges::fill(playedInto(number, out.frames()), 0.0f);
    for (const std::size_t number : ways.order()) {
        Place& place = places[number];
        const std::span<float> playedHere = isAnyDucking ? playedInto(number, out.frames()) : std::span<float>{};
        // What is played into an effect that adds nothing is not heard in the next one either.
        const bool isPlayedHeard =
            addsSound(place.effect) || (place.changesCopies && isSwitchedOn(place.effect));
        if (isAnyDucking && !isPlayedHeard)
            passPlayedOn(number, out.frames());
        if (const auto others = ways.others(number); others && !place.entranceOfOthers.isStill())
            turnDown(*others, place.entranceOfOthers);
        if (place.changesCopies)
            letCopiesThrough(ways.soundOf(number, out),
                number,
                heard,
                onScreen,
                groups,
                songPlace,
                sidechains,
                isPlayedHeard ? playedHere : std::span<float>{});
        addEchoesTo(out, number, heard, stepFrames, onScreen, groups, playedHere);
        if (isAnyDucking && isPlayedHeard)
            passPlayedOn(number, out.frames());
        ways.sendOn(number, out, groups.into);
    }
    ways.addEndsTo(out, groups.into);
}

/// Only for a delay and a reverb on Send. For all others it says that there are none, or their pictures would stay.
void EffectRack::addEchoesTo(StereoBlock out,
    std::size_t number,
    const TrackBlocks& heard,
    double stepFrames,
    const EffectsOnScreen& onScreen,
    const GroupsInMix& groups,
    std::span<float> playedHere)
{
    if (echoes.standIn(number))
        return; // On Insert, filter() has done it.
    Place& place = places[number];
    // One that is switched off rings out, but its picture shows that it is off.
    const bool showsLoudness = onScreen.reverbs != nullptr && std::holds_alternative<HeardReverb>(place.effect)
        && isSwitchedOn(place.effect);
    float loudest = 0;
    const bool isOnScreen = onScreen.sends != nullptr && onScreen.sends->isWatched(number);
    LoudnessOfSides intoDelay;
    if (makesEchoes(place.effect)) {
        const StereoBlock in = twoSides(incoming, out.frames());
        const bool isUsed = collect(place, heard, groups.tracks, ways.others(number), in, playedHere);
        if (isOnScreen)
            showWhatGoesIn(*onScreen.sends, in, fullLevel, stepFrames / sampleRate);
        if (onScreen.delays != nullptr && std::holds_alternative<HeardDelay>(place.effect))
            intoDelay = in.loudestOfSides();
        if (isUsed || !place.isSilent() || place.needsPlayed())
            place.addTo(ways.soundOf(number, out), in, playedHere, stepFrames, showsLoudness ? &loudest : nullptr);
    }
    if (onScreen.reverbs != nullptr && !showsOutputPeak(place.effect))
        onScreen.reverbs->show(number, loudest / fullLevel, loudest / fullLevel);
    if (onScreen.delays != nullptr)
        onScreen.delays->show(number, intoDelay / fullLevel, place.delay.heldBack());
}

/// `sound` has what comes from other effects in it already. That goes through the effect too, and past it while it is
/// off. The copies of the tracks do not come in then.
void EffectRack::letCopiesThrough(StereoBlock sound,
    std::size_t number,
    const TrackBlocks& heard,
    const EffectsOnScreen& onScreen,
    const GroupsInMix& groups,
    const std::optional<PlaceInPattern>& songPlace,
    const Sidechains& sidechains,
    std::span<float> playedHere)
{
    Place& place = places[number];
    CopiesOfTracks& copies = place.copies;
    Sidechains busSidechains = sidechains;
    if (std::holds_alternative<HeardDistortion>(place.effect))
        busSidechains.framesLate += copies.waitingToGoIn.targetFrames();
    busSidechains.notes.velocity.fill(0);
    busSidechains.notes.pitch.fill(0);
    busSidechains.notes.pitchVelocity.fill(0);
    if (!place.isClosed()) {
        busSidechains.notes.onBus = true;
        std::uint8_t bestPitch = 0;
        std::uint8_t bestPitchVel = 0;
        for (std::size_t track = 0; track < trackCount; ++track) {
            const float send = std::max(place.sends[track].now(), place.sendsToOwnGroup[track].now());
            if (send <= 0.0f)
                continue;
            if (const std::uint8_t vel = sidechains.notes.velocity[track]; vel > 0) {
                const int scaled = static_cast<int>(std::lround(static_cast<float>(vel) * send));
                busSidechains.notes.velocity[track] = static_cast<std::uint8_t>(std::clamp(scaled, 1, 127));
            }
            if (const std::uint8_t pVel = sidechains.notes.pitchVelocity[track];
                pVel > 0 && sidechains.notes.pitch[track] > 0) {
                const int scaled = static_cast<int>(std::lround(static_cast<float>(pVel) * send));
                const auto clamped = static_cast<std::uint8_t>(std::clamp(scaled, 1, 127));
                if (clamped >= bestPitchVel) {
                    bestPitchVel = clamped;
                    bestPitch = sidechains.notes.pitch[track];
                }
            }
        }
        busSidechains.notes.pitch[0] = bestPitch;
        busSidechains.notes.pitchVelocity[0] = bestPitchVel;
    }
    const StereoBlock in = twoSides(incoming, sound.frames());
    collect(place, heard, groups.tracks, std::nullopt, in, playedHere);
    copies.waitingToGoIn.letThrough(in);
    add(sound, in);
    letThroughOnScreen(copies.passage,
        number,
        place.effect,
        onFirstTrack(sound),
        allOfFirstTrack(),
        songPlace,
        onScreen,
        busSidechains);
    copies.waitingToGoOn.letThrough(sound);
    copies.recent.take(sound);
}

/// How loud each frame is that somebody plays into this place, also through others. A reverb that rings into a delay is
/// not played, or the echoes would never come up over it.
std::span<float> EffectRack::playedInto(std::size_t place, int frames)
{
    const std::size_t most = played.size() / places.size();
    return std::span(played).subspan(place * most, static_cast<std::size_t>(frames));
}

void EffectRack::passPlayedOn(std::size_t from, int frames)
{
    for (std::size_t to = 0; to < places.size(); ++to)
        if (ways.goesTo(from, to))
            keepLouder(playedInto(to, frames), playedInto(from, frames));
}

void EffectRack::Place::addTo(StereoBlock out,
    StereoBlock in,
    std::span<const float> playedHere,
    double stepFrames,
    float* loudestOfReverb)
{
    if (const auto* settings = std::get_if<HeardDelay>(&effect)) {
        delay.follow(*settings, stepFrames);
        delay.addTo(out, in, playedHere);
    } else if (const auto* room = std::get_if<HeardReverb>(&effect)) {
        reverb.follow(*room, stepFrames);
        reverb.addTo(out, in, playedHere, loudestOfReverb);
    }
}

/// Also when Duck only begins now.
bool EffectRack::Place::needsPlayed() const
{
    return duckOf(effect).now > 0 || delay.needsPlayed() || reverb.needsPlayed();
}

void EffectRack::Place::addLastTo(StereoBlock out, StereoBlock nothing)
{
    delay.addTo(out, nothing);
    delay.clear();
    reverb.addTo(out, nothing);
    reverb.clear();
}

void EffectRack::follow(std::size_t number, const HeardRack& wanted, double stepFrames)
{
    Place& place = places[number];
    const HeardEffect nothing{};
    const HeardEffect& effect = echoesOnInsert(wanted, number) ? nothing : wanted.effects[number];
    const float opening = isSwitchedOn(effect) ? 1.0f : 0.0f;
    const bool changes = changesCopies(wanted, number);
    const bool isNew =
        !isFirstBlock && (effect.index() != place.effect.index() || changes != place.changesCopies);
    if (isFirstBlock) {
        place.entrance.jumpTo(opening);
        place.entranceOfOthers.jumpTo(1);
    } else if (isNew) {
        end(number);
        place.entrance.jumpTo(0);
    }
    const bool isUnheard = place.isClosed() && !ways.hasOthers(number);
    place.effect = effect;
    place.changesCopies = changes;
    place.entrance.moveTo(opening, fadeFrames);
    place.entranceOfOthers.moveTo(1, fadeFrames);
    if (changes)
        followCopies(number, wanted, stepFrames, isNew, isUnheard);
    if (startsAfresh && place.isSilent()) {
        place.delay.clear();
        place.reverb.clear();
    }
}

/// `isNew` says that the effect has only just come on Send, and `isUnheard` that nothing goes in so far.
void EffectRack::followCopies(
    std::size_t number, const HeardRack& wanted, double stepFrames, bool isNew, bool isUnheard)
{
    Place& place = places[number];
    CopiesOfTracks& copies = place.copies;
    if (isNew)
        copies.passage.follow(NoEffect{}, {}, stepFrames); // What comes from others went past until now.
    copies.passage.follow(place.effect, firstTrackAmount(shareOf(stripMixOf(place.effect))), stepFrames);
    if (isFirstBlock) {
        copies.passage.arrivePreparedEffects();
        copies.passage.arriveRingMod();
        copies.passage.arriveChorus();
        copies.passage.arriveFlanger();
    }
    const bool startsInSilence = startsAfresh && startInSilence[number];
    if (startsInSilence)
        place.entrance.arrive();
    if (startsInSilence || (isUnheard && copies.passage.isSilent()))
        copies.passage.arriveInSilence(true);
    const int framesLateIn = framesLateInto(wanted, static_cast<int>(number), sampleRate);
    const int framesLateOut = framesLateIn + framesLateOfEffect(place.effect, sampleRate);
    copies.waitingToGoIn.waitFor(framesLateIn);
    copies.waitingToGoOn.waitFor(framesLateInto(wanted, placeOf(wanted.goals[number]), sampleRate) - framesLateOut);
}

int EffectRack::framesLate(const HeardRack& wanted, double sampleRate)
{
    return framesLateInto(wanted, std::nullopt, sampleRate);
}

void EffectRack::followSends(Place& place, std::size_t number, const HeardRack& wanted)
{
    const auto follow = [&](SmoothGain& send, HeardValue amount) {
        // Nobody hears a jump while the place is closed, and later nothing may be left of the way there.
        if (isFirstBlock || startsAfresh || place.isClosed())
            send.jumpTo(amount.now);
        else
            send.follow(amount, wanted.sendsAreQuick ? fadeFrames : moveFrames);
    };
    const std::optional<int> group = groupAtTheEnd(wanted.goals, static_cast<int>(number));
    for (std::size_t track = 0; track < place.sends.size(); ++track) {
        const HeardValue amount = shareOf(wanted.sends[track][number]);
        const bool comesBack = group == rowOf(static_cast<int>(track));
        follow(place.sends[track], comesBack ? HeardValue{} : amount);
        follow(place.sendsToOwnGroup[track], comesBack ? amount : HeardValue{});
    }
}

/// The answer is as for EffectWays::follow().
int EffectRack::followGoals(const HeardRack& wanted)
{
    if (isFirstBlock)
        ways.jumpTo(wanted.goals, wanted.mutedGroups);
    return ways.follow(
        wanted.goals, wanted.mutedGroups, silentPlaces(), wanted.sendsAreQuick ? fadeFrames : moveFrames);
}

EffectWays::Places EffectRack::silentPlaces() const
{
    EffectWays::Places silent{};
    std::ranges::transform(places, silent.begin(), &Place::isQuiet);
    return silent;
}

EffectWays::Places EffectRack::placesThatChangeCopies() const
{
    EffectWays::Places there{};
    std::ranges::transform(places, there.begin(), &Place::changesCopies);
    return there;
}

bool EffectRack::goesToGroups(const EffectGoals& goals) const
{
    for (std::size_t group = 0; group < rowCount; ++group)
        if (ways.goesToGroup(group))
            return true;
    return std::ranges::any_of(goals, [](const EffectGoal& goal) { return std::holds_alternative<ToGroup>(goal); });
}

/// Adds up what the tracks send to this place and what comes from other effects. False when nobody sends anything.
/// `playedHere` is empty when no Duck wants it. It gets what the tracks send also while the place is closed, so that
/// echoes that ring out do not come up.
bool EffectRack::collect(Place& place,
    const TrackBlocks& heard,
    const TrackBlocks& beforeGroups,
    std::optional<StereoBlock> others,
    StereoBlock in,
    std::span<float> playedHere)
{
    in.clear();
    const bool isListening = !playedHere.empty();
    if (place.isClosed() && !isListening)
        return false;
    const StereoBlock ofTracks = twoSides(sent, in.frames());
    if (isListening)
        ofTracks.clear();
    bool isUsed = others.has_value();
    if (others)
        add(in, *others);
    const auto addFrom = [&](const StereoBlock& track, SmoothGain& send) {
        if (send.isStill() && send.now() == 0)
            return;
        isUsed = true;
        for (std::size_t frame = 0; frame < in.left.size(); ++frame) {
            const float now = send.next();
            in.left[frame] += now * track.left[frame];
            in.right[frame] += now * track.right[frame];
            if (isListening) {
                ofTracks.left[frame] += now * track.left[frame];
                ofTracks.right[frame] += now * track.right[frame];
            }
        }
    };
    for (std::size_t track = 0; track < heard.size(); ++track) {
        addFrom(heard[track], place.sends[track]);
        addFrom(beforeGroups[track], place.sendsToOwnGroup[track]);
    }
    if (isListening)
        keepLouder(playedHere, ofTracks);
    if (place.isClosed()) {
        in.clear();
        return false;
    }
    if (place.entrance.isStill())
        return isUsed;
    for (std::size_t frame = 0; frame < in.left.size(); ++frame) {
        const float now = place.entrance.next();
        in.left[frame] *= now;
        in.right[frame] *= now;
    }
    return isUsed;
}

bool EffectRack::end(StereoBlock last, const GroupBlocks& lastOfGroups)
{
    for (std::size_t number = 0; number < places.size(); ++number) {
        if (places[number].changesCopies)
            places[number].copies.passage.beginSteps(); // The copies go on, as the tracks do.
        else
            end(number);
        places[number].passage.beginSteps();
    }
    echoes.end();
    const bool isAnything = ways.hasEnds();
    ways.takeEnds(last, lastOfGroups, placesThatChangeCopies());
    return isAnything;
}

bool EffectRack::leaveSong(StereoBlock last,
    float masterGain,
    const std::array<float, rowCount>& groupGains,
    const GroupBlocks& lastOfGroups)
{
    for (std::size_t number = 0; number < places.size(); ++number)
        end(number);
    for (std::size_t number = 0; number < places.size(); ++number)
        if (std::exchange(places[number].changesCopies, false))
            ways.forgetEndsInto(number); // They are in its own end already.
    const bool isAnything = end(last, lastOfGroups);
    echoes.leaveSong(gainsOfTracks(masterGain, groupGains));
    for (Place& place : places)
        place.passage.transferTo(place.passageOfSongBefore, sampleRate, masterGain, groupGains);
    isFirstBlock = true;
    return isAnything;
}

/// Works out at once how the place goes on without any new sound, and fades that.
void EffectRack::end(std::size_t number)
{
    Place& place = places[number];
    if (!place.isQuiet()) {
        const StereoBlock last = twoSides(ending, fadeFrames);
        last.clear();
        if (place.changesCopies)
            place.copies.recent.goOn(last);
        else
            place.addLastTo(last, {silence, silence});
        place.entrance.jumpTo(0);
        fadeOut(last);
        ways.end(number, last);
    } else if (!place.changesCopies) {
        place.delay.clear();
        place.reverb.clear();
    }
    if (place.changesCopies) {
        place.copies.beginAnew(sampleRate);
        place.entranceOfOthers.jumpTo(0);
    }
}

void EffectRack::startAfresh()
{
    startsAfresh = true;
    const EffectWays::Places silent = silentPlaces();
    for (std::size_t number = 0; number < places.size(); ++number)
        startInSilence[number] =
            !isRingingInTracks() && ways.isQuietBefore(number, silent) && places[number].copies.isSilent();
}

bool EffectRack::goesBySteps() const
{
    return std::ranges::any_of(places, [](const Place& place) {
        return place.passage.goesBySteps() || (place.changesCopies && place.copies.passage.goesBySteps());
    });
}

bool EffectRack::isRingingInTracks() const
{
    return echoes.isRinging()
        || std::ranges::any_of(places, [](const Place& place) { return !place.passage.isSilent(); });
}

bool EffectRack::isRinging() const
{
    return ways.hasEnds() || isRingingInTracks()
        || std::ranges::any_of(places, [](const Place& place) { return !place.isSilent(); });
}

bool EffectRack::isSilent() const
{
    return !isRinging() && echoes.isSilent()
        && std::ranges::all_of(places, [](const Place& place) { return place.passageOfSongBefore.isSilent(); });
}

bool EffectRack::isAtRest() const
{
    return isSilent() && echoes.isAtRest() && std::ranges::all_of(places, [](const Place& place) {
        return place.passage.isAtRest() && place.delay.isAtRest() && place.reverb.isAtRest()
            && (!place.changesCopies || place.copies.isAtRest());
    });
}

} // namespace iconsequence
