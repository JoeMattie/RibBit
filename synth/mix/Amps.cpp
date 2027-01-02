#include "synth/mix/Amps.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace iconsequence {

namespace {

// In hertz. Between these two, Mid works at the start of Sweet spot.
constexpr double sweetAbove = 250;
constexpr double sweetBelow = 1100;

constexpr float usualMid = 50; // Of the slider, in percent. Sweet spot changes nothing there.
constexpr float loudNote = 0.06f; // Notes above it are evened out. It is 24 dB below what counts as 0 dB.
constexpr double secondsOfCalming = 0.3;
constexpr double secondsOfHold = 0.015;
constexpr double restSeconds = 0.2;

float gainOf(float decibels)
{
    constexpr float octavesPerDecibel = 0.16609640f;
    return std::exp2(octavesPerDecibel * decibels);
}

/// How much a tone control lets through. The ear hears even steps this way, and at 0 a little is left.
float opened(float percent)
{
    const float way = percent / 100;
    return 0.02f + 0.98f * way * way;
}

/// The share of the way that a filter goes in one moment.
float stepAt(double hertz, double momentsInSecond)
{
    return static_cast<float>(1 - std::exp(-2 * std::numbers::pi * hertz / momentsInSecond));
}

/// `awake` is 0 for a lane that rests, and 1 for the others.
void raise(Lanes& loudest, std::span<const Lanes> amped, std::span<const Lanes> amounts, const Lanes& awake)
{
    Lanes most = loudest;
    for (std::size_t frame = 0; frame < amped.size(); ++frame) {
        const Lanes amount = amounts[frame];
        const Lanes out = amped[frame];
        for (std::size_t lane = 0; lane < laneCount; ++lane)
            most[lane] = std::max(most[lane], amount[lane] * awake[lane] * std::abs(out[lane]));
    }
    loudest = most;
}

} // namespace

AmpKnobs::AmpKnobs(const AmpSliders& sliders, const AmpDesign& design, const AmpRates& rates, float voicingTrimDb)
{
    const float gain = sliders.gain / 100;
    evening = design.evening * gain * gain;
    firstGain = design.leastGain * std::pow(design.gainRange, gain);
    firstBias = design.leastBias + design.coldness * firstGain;
    firstRest = SoftBend::of(firstBias);
    secondGain = design.secondGain + design.secondMore * gain;

    // The three branches meet in one point. Each pulls it towards itself as hard as it is open, and the 1 pulls it back
    // to silence. So each of them takes something away from the others.
    bass = design.bassPull * opened(sliders.bass);
    mid = design.midPull * opened(sliders.mid);
    treble = design.treblePull * opened(sliders.treble);
    midChange = mid - design.midPull * opened(usualMid);
    const float pull = bass + mid + treble + 1;
    for (float* branch : {&bass, &mid, &treble, &midChange})
        *branch /= pull;

    const double higher = std::exp2(static_cast<double>(sliders.sweetSpot));
    aboveSweetSpot = stepAt(sweetBelow * higher, rates.momentsInSecond);
    belowSweetSpot = stepAt(sweetAbove * higher, rates.momentsInSecond);

    thirdGain = design.thirdGain + design.thirdMore * gain;
    loudness = voicingTrimDb == 0.0f ? gainOf(sliders.volume + sliders.makeup)
                                     : gainOf(sliders.volume + sliders.makeup + voicingTrimDb);
}

AmpRates::AmpRates(double sampleRate)
    : momentsInFrame(HigherRate::momentsInFrame(sampleRate))
    , momentsInSecond(static_cast<double>(momentsInFrame) * sampleRate)
    , framesOfRest(static_cast<int>(restSeconds * sampleRate))
    , framesOfHold(static_cast<int>(secondsOfHold * sampleRate))
    , calming(static_cast<float>(1 - std::exp(-1 / (secondsOfCalming * sampleRate))))
{
    const auto step = [this](double hertz) { return stepAt(hertz, momentsInSecond); };
    for (std::size_t model = 0; model < models.size(); ++model) {
        const AmpDesign& design = designOf(static_cast<Amp::Model>(model));
        models[model] = {.steps = {.thinned = step(design.thinnedBelow),
                             .firstRounded = step(design.firstRoundedAbove),
                             .coupled = step(design.coupledAbove),
                             .secondRounded = step(design.secondRoundedAbove),
                             .bass = step(design.bassBelow),
                             .aboveMid = step(design.midBelow),
                             .belowMid = step(design.midAbove),
                             .treble = step(design.trebleAbove)},
            .speaker = Loudspeaker::filtersFor(design.speaker, sampleRate)};
    }
    boxes[0] = Loudspeaker::filtersFor(boxDesignOf(Amp::Box::smallBox).speaker, sampleRate);
    boxes[1] = Loudspeaker::filtersFor(boxDesignOf(Amp::Box::open).speaker, sampleRate);
    boxes[2] = Loudspeaker::filtersFor(boxDesignOf(Amp::Box::wall).speaker, sampleRate);
    const Loudspeaker::Part dc = directDcBlocker();
    directBlocker = designFilter(dc.type, dc.hertz, dc.decibels, dc.q, sampleRate);
    mics[0] = Loudspeaker::filtersFor(micDesignOf(Amp::Mic::nearRim).filters, sampleRate);
    mics[1] = Loudspeaker::filtersFor(micDesignOf(Amp::Mic::farCenter).filters, sampleRate);
    mics[2] = Loudspeaker::filtersFor(micDesignOf(Amp::Mic::farRim).filters, sampleRate);
}

// Each filter takes a whole part of the stretch before the next one begins, and all of them work with copies. So the
// compiler knows that no result changes the next value to read. Only then does it take several lanes at once.

void Amps::letThrough(Stretch& stretch, std::span<const AmpPair> knobs, const AmpRates& rates)
{
    for (std::size_t start = 0; start < knobs.size();) {
        const AmpPair& first = knobs[start];
        for (Amplifier& amplifier : amplifiers)
            amplifier.follow(first);
        const auto isAnother = [&](const AmpPair& pair) { return pair.numbers != first.numbers; };
        const auto end = std::ranges::find_if(knobs.subspan(start), isAnother);
        const auto most = static_cast<std::size_t>(end - knobs.subspan(start).begin());
        std::array<Lanes, mostFrames> room;
        const std::size_t frames = rests.listen(std::span(stretch.sounds).subspan(start, most),
            std::span(stretch.inside).subspan(start, most), room, rates.framesOfRest, [&](std::size_t lane) {
                cleanRate.forget(lane);
                for (Amplifier& amplifier : amplifiers)
                    amplifier.startAnew(lane, first, stretch.inside[start][lane] != 0);
            });
        const std::span<const Lanes> heard = std::span(room).first(frames);
        std::array<Lanes, mostFrames> roomClean;
        const std::span<Lanes> cleanLate = std::span(roomClean).first(frames);
        cleanRate.letThrough(heard, cleanLate, rates.momentsInFrame, [](std::span<Lanes>) {});
        std::array<Lanes, mostFrames> roomThrough;
        const std::span<Lanes> through = std::span(roomThrough).first(frames);
        play(heard, through, knobs.subspan(start, frames), rates);

        const Lanes awake = rests.awake(rates.framesOfRest);
        for (std::size_t frame = 0; frame < frames; ++frame) {
            const Lanes before = stretch.sounds[start + frame];
            const Lanes inside = stretch.inside[start + frame];
            const Lanes amount = stretch.amounts[start + frame];
            const Lanes clean = cleanLate[frame];
            const Lanes amped = through[frame];
            Lanes result;
            for (std::size_t lane = 0; lane < laneCount; ++lane) {
                const float late = (1 - amount[lane]) * clean[lane] + amount[lane] * awake[lane] * amped[lane];
                const float mixed = (1 - inside[lane]) * heard[frame][lane] + inside[lane] * late;
                result[lane] = inside[lane] != 0 ? mixed : before[lane];
            }
            stretch.sounds[start + frame] = result;
        }
        if (stretch.loudest != nullptr)
            raise(*stretch.loudest, through, std::span(stretch.amounts).subspan(start, frames), awake);
        start += frames;
    }
}

void Amps::play(
    std::span<const Lanes> sounds, std::span<Lanes> through, std::span<const AmpPair> knobs, const AmpRates& rates)
{
    const auto isAlways = [&](float share) {
        return std::ranges::all_of(knobs, [share](const AmpPair& pair) { return pair.shareOfSecond == share; });
    };
    if (isAlways(0))
        return amplifiers[0].letThrough(sounds, through, knobs, rates);
    if (isAlways(1))
        return amplifiers[1].letThrough(sounds, through, knobs, rates);

    std::array<Lanes, mostFrames> room;
    const std::span<Lanes> throughSecond = std::span(room).first(sounds.size());
    amplifiers[0].letThrough(sounds, through, knobs, rates);
    amplifiers[1].letThrough(sounds, throughSecond, knobs, rates);
    for (std::size_t frame = 0; frame < sounds.size(); ++frame) {
        const float share = knobs[frame].shareOfSecond;
        const Lanes one = through[frame];
        const Lanes other = throughSecond[frame];
        Lanes both;
        for (std::size_t lane = 0; lane < laneCount; ++lane)
            both[lane] = (1 - share) * one[lane] + share * other[lane];
        through[frame] = both;
    }
}

void Amps::Amplifier::letThrough(
    std::span<const Lanes> sounds, std::span<Lanes> through, std::span<const AmpPair> knobs, const AmpRates& rates)
{
    const AmpVoicing voicing = knobs.front().voicings[place];
    std::array<Lanes, mostFrames> room;
    if (designOf(voicing.model).evening != 0) {
        const std::span<Lanes> evened = std::span(room).first(sounds.size());
        even(sounds, evened, knobs, rates);
        sounds = evened;
    }
    higherRate.letThrough(sounds, through, rates.momentsInFrame,
        [&](std::span<Lanes> moments) { glow(moments, knobs, rates); });
    // What still rings in the loudspeaker keeps the loudness that it came with. A low note with all Gain would thump
    // otherwise when Gain falls, because the loudness rises then.
    for (std::size_t frame = 0; frame < through.size(); ++frame) {
        Lanes louder = through[frame];
        for (float& sample : louder)
            sample *= knobs[frame].knobs[place].loudness;
        through[frame] = louder;
    }
    switch (voicing.box) {
    case Amp::Box::standard:
        speaker.letThrough(through, rates.of(voicing.model).speaker);
        break;
    case Amp::Box::smallBox:
    case Amp::Box::open:
    case Amp::Box::wall:
        speaker.letThrough(through, rates.of(voicing.box));
        break;
    case Amp::Box::direct:
        speaker.letThrough(through, std::span(&rates.directBlocker, 1));
        break;
    }
    if (voicing.mic != Amp::Mic::nearCenter)
        mic.letThrough(through, rates.of(voicing.mic));
}

void Amps::Amplifier::follow(const AmpPair& knobs)
{
    if (knobs.numbers[place] == number)
        return;
    number = knobs.numbers[place];
    for (std::size_t lane = 0; lane < laneCount; ++lane)
        startAnew(lane, knobs);
}

void Amps::Amplifier::startAnew(std::size_t lane, const AmpPair& knobs, bool keepPeak)
{
    higherRate.forget(lane);
    speaker.forget(lane);
    mic.forget(lane);
    for (Lanes* each :
        {&state.low, &state.first.rounded, &state.coupled, &state.second.rounded, &state.bass,
            &state.belowTreble, &state.midAndLower, &state.belowMid, &state.sweetAndLower, &state.belowSweet})
        (*each)[lane] = 0;
    if (!keepPeak) {
        loudest[lane] = 0;
        held[lane] = 0;
    }
    state.first.bend.startAt(lane, knobs.knobs[place].firstBias);
    state.second.bend.startAt(lane, designOf(knobs.voicings[place].model).secondBias);
    state.third.startAt(lane, 0);
}

/// It goes by the louder side of a track, so that no sound moves from one side to the other. It turns down at once, or
/// the start of a note would stick out, holds the peak for a moment so cycles of a note do not ripple into false tones,
/// and then comes back slowly, or it would bend the low notes.
void Amps::Amplifier::even(
    std::span<const Lanes> sounds, std::span<Lanes> evened, std::span<const AmpPair> knobs, const AmpRates& rates)
{
    Lanes now = loudest;
    std::array<int, laneCount> hold = held;
    for (std::size_t frame = 0; frame < sounds.size(); ++frame) {
        const float evening = knobs[frame].knobs[place].evening;
        const Lanes sound = sounds[frame];
        const Lanes before = now;
        const std::array<int, laneCount> beforeHold = hold;
        Lanes result;
        for (std::size_t lane = 0; lane < laneCount; ++lane) {
            const std::size_t otherSide = lane ^ 1u;
            const float soFar = std::max(before[lane], before[otherSide]);
            const float loud = std::max(std::abs(sound[lane]), std::abs(sound[otherSide]));
            const int left = std::max(beforeHold[lane], beforeHold[otherSide]);
            if (loud >= soFar) {
                now[lane] = loud;
                hold[lane] = rates.framesOfHold;
            } else if (left > 0) {
                now[lane] = soFar;
                hold[lane] = left - 1;
            } else {
                now[lane] = soFar - rates.calming * soFar;
                hold[lane] = 0;
            }
            const float over = now[lane] / loudNote;
            result[lane] = sound[lane] / (1 - evening + evening * std::sqrt(1 + over * over));
        }
        evened[frame] = result;
    }
    loudest = now;
    held = hold;
}

/// There are two or four moments for each of the knobs.
void Amps::Amplifier::glow(std::span<Lanes> moments, std::span<const AmpPair> knobs, const AmpRates& rates)
{
    const Amp::Model model = knobs.front().voicings[place].model;
    const AmpRates::Steps steps = rates.of(model).steps;
    const float thinning = designOf(model).thinning;
    const float secondBias = designOf(model).secondBias;
    const float secondRest = SoftBend::of(secondBias);
    State now = state;
    for (std::size_t frame = 0; frame < knobs.size(); ++frame) {
        const AmpKnobs all = knobs[frame].knobs[place];
        for (Lanes& moment : moments.subspan(rates.momentsInFrame * frame, rates.momentsInFrame)) {
            const Lanes sound = moment;
            Lanes result;
            for (std::size_t lane = 0; lane < laneCount; ++lane) {
                now.low[lane] += steps.thinned * (sound[lane] - now.low[lane]);
                const float thinned = sound[lane] - thinning * now.low[lane];
                now.first.rounded[lane] += steps.firstRounded * (thinned - now.first.rounded[lane]);
                const float intoFirst = all.firstGain * now.first.rounded[lane] + all.firstBias;
                const float warm = now.first.bend.next(lane, intoFirst) - all.firstRest;

                now.coupled[lane] += steps.coupled * (warm - now.coupled[lane]);
                now.second.rounded[lane] += steps.secondRounded * (warm - now.coupled[lane] - now.second.rounded[lane]);
                const float intoSecond = all.secondGain * now.second.rounded[lane] + secondBias;
                const float dirty = now.second.bend.next(lane, intoSecond) - secondRest;

                now.bass[lane] += steps.bass * (dirty - now.bass[lane]);
                now.belowTreble[lane] += steps.treble * (dirty - now.belowTreble[lane]);
                now.midAndLower[lane] += steps.aboveMid * (dirty - now.midAndLower[lane]);
                now.belowMid[lane] += steps.belowMid * (now.midAndLower[lane] - now.belowMid[lane]);
                now.sweetAndLower[lane] += all.aboveSweetSpot * (dirty - now.sweetAndLower[lane]);
                now.belowSweet[lane] += all.belowSweetSpot * (now.sweetAndLower[lane] - now.belowSweet[lane]);
                const float usual = now.midAndLower[lane] - now.belowMid[lane];
                const float sweet = now.sweetAndLower[lane] - now.belowSweet[lane];
                // The last part is exactly 0 while Sweet spot is at the start. Then all of Mid is in the second one.
                const float push = all.bass * now.bass[lane] + all.mid * usual
                    + all.treble * (dirty - now.belowTreble[lane]) + all.midChange * (sweet - usual);
                result[lane] = now.third.next(lane, all.thirdGain * push);
            }
            moment = result;
        }
    }
    state = now;
}

void Amps::skipSilence(std::size_t frames, const AmpRates& rates)
{
    for (Amplifier& amplifier : amplifiers)
        amplifier.skipSilence(frames, rates);
}

// The peak outlasts the speaker. By the time a row rests, its hold has ended.
void Amps::Amplifier::skipSilence(std::size_t frames, const AmpRates& rates)
{
    for (float& peak : loudest) {
        if (peak == 0)
            continue;
        for (std::size_t frame = 0; frame < frames; ++frame)
            peak -= rates.calming * peak;
        if (peak < 1e-6f)
            peak = 0;
    }
}

bool Amps::isSilent(const AmpRates& rates) const
{
    return rests.isAllAtRest(rates.framesOfRest);
}

} // namespace iconsequence
