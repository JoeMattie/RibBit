#include "synth/mix/Amps.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace iconsequence {

namespace {

// In hertz.
constexpr double thinnedBelow = 180; // Less of this goes into the first tube, or low notes would flap.
constexpr double roundedAbove = 5500;
constexpr double coupledAbove = 40;
constexpr double bassBelow = 130;
constexpr double midAbove = 250;
constexpr double midBelow = 1100;
constexpr double trebleAbove = 1500;

constexpr float thinning = 0.6f;
constexpr float usualMid = 50; // Of the slider, in percent. Sweet spot changes nothing there.
// The bias of the first tube grows with its gain, or a loud sound would clip on both sides alike. With more of it, a
// quiet sound would no longer get out of the cold part of the tube, and all Gain would make it quieter.
constexpr float leastBias = 0.12f;
constexpr float coldness = 0.08f; // As a share of the level that counts as 0 dB.
constexpr float secondBias = 0.2f;
constexpr double restSeconds = 0.2;

/// What makeupFor() says at each tenth of the way of Gain. This is the middle of what our own sounds need with the
/// other sliders at 50% and the fader of their track at 60%.
constexpr std::array<float, 11> makeup{20.8f, 14.2f, 8.9f, 4.0f, 0.4f, -2.2f, -4.1f, -5.3f, -6.2f, -6.9f, -7.3f};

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

float makeupFor(float gain)
{
    const float place = gain / 100 * static_cast<float>(makeup.size() - 1);
    const auto before = std::min(static_cast<std::size_t>(place), makeup.size() - 2);
    return std::lerp(makeup[before], makeup[before + 1], place - static_cast<float>(before));
}

AmpKnobs::AmpKnobs(const AmpSliders& sliders, const AmpRates& rates)
{
    const float gain = sliders.gain / 100;
    firstGain = 0.4f * std::pow(75.0f, gain);
    firstBias = leastBias + coldness * firstGain;
    firstRest = SoftBend::of(firstBias);
    secondGain = 1 + 3 * gain;

    // The three branches meet in one point. Each pulls it towards itself as hard as it is open, and the 1 pulls it back
    // to silence. So each of them takes something away from the others.
    bass = 1.6f * opened(sliders.bass);
    mid = opened(sliders.mid);
    treble = 1.2f * opened(sliders.treble);
    midChange = mid - opened(usualMid);
    const float pull = bass + mid + treble + 1;
    for (float* branch : {&bass, &mid, &treble, &midChange})
        *branch /= pull;

    const double higher = std::exp2(static_cast<double>(sliders.sweetSpot));
    aboveSweetSpot = stepAt(midBelow * higher, rates.momentsInSecond);
    belowSweetSpot = stepAt(midAbove * higher, rates.momentsInSecond);

    thirdGain = 2.2f + 2 * gain;
    loudness = gainOf(sliders.volume + sliders.makeup);
}

AmpRates::AmpRates(double sampleRate)
    : momentsInFrame(HigherRate::momentsInFrame(sampleRate))
    , momentsInSecond(static_cast<double>(momentsInFrame) * sampleRate)
    , framesOfRest(static_cast<int>(restSeconds * sampleRate))
    , speaker(Loudspeaker::filtersFor(sampleRate))
{
    const auto step = [this](double hertz) { return stepAt(hertz, momentsInSecond); };
    steps = {.thinned = step(thinnedBelow),
        .rounded = step(roundedAbove),
        .coupled = step(coupledAbove),
        .bass = step(bassBelow),
        .aboveMid = step(midBelow),
        .belowMid = step(midAbove),
        .treble = step(trebleAbove)};
}

// Each filter takes a whole part of the stretch before the next one begins, and all of them work with copies. So the
// compiler knows that no result changes the next value to read. Only then does it take several lanes at once.

void Amps::letThrough(Stretch& stretch, std::span<const AmpKnobs> knobs, const AmpRates& rates)
{
    for (std::size_t start = 0; start < knobs.size();) {
        const std::size_t most = knobs.size() - start;
        std::array<Lanes, mostFrames> room;
        const std::size_t frames = rests.listen(std::span(stretch.sounds).subspan(start, most),
            std::span(stretch.amounts).subspan(start, most), room, rates.framesOfRest,
            [&](std::size_t lane) { startAnew(lane, knobs[start]); });
        const std::span<const Lanes> heard = std::span(room).first(frames);
        const std::span<const AmpKnobs> knobsNow = knobs.subspan(start, frames);
        std::array<Lanes, mostFrames> roomThrough;
        const std::span<Lanes> through = std::span(roomThrough).first(frames);
        higherRate.letThrough(heard, through, rates.momentsInFrame,
            [&](std::span<Lanes> moments) { glow(moments, knobsNow, rates); });
        // What still rings in the loudspeaker keeps the loudness that it came with. A low note with all Gain would
        // thump otherwise when Gain falls, because the loudness rises then.
        for (std::size_t frame = 0; frame < frames; ++frame) {
            Lanes louder = through[frame];
            for (float& sample : louder)
                sample *= knobsNow[frame].loudness;
            through[frame] = louder;
        }
        speaker.letThrough(through, rates.speaker);

        const Lanes awake = rests.awake(rates.framesOfRest);
        for (std::size_t frame = 0; frame < frames; ++frame) {
            const Lanes amount = stretch.amounts[start + frame];
            const Lanes clean = heard[frame];
            const Lanes amped = through[frame];
            Lanes result;
            for (std::size_t lane = 0; lane < laneCount; ++lane)
                result[lane] = (1 - amount[lane]) * clean[lane] + amount[lane] * awake[lane] * amped[lane];
            stretch.sounds[start + frame] = result;
        }
        if (stretch.loudest != nullptr)
            raise(*stretch.loudest, through, std::span(stretch.amounts).subspan(start, frames), awake);
        start += frames;
    }
}

void Amps::startAnew(std::size_t lane, const AmpKnobs& knobs)
{
    higherRate.forget(lane);
    speaker.forget(lane);
    for (Lanes* each : {&state.low, &state.first.rounded, &state.coupled, &state.second.rounded, &state.bass,
             &state.belowTreble, &state.midAndLower, &state.belowMid, &state.sweetAndLower, &state.belowSweet})
        (*each)[lane] = 0;
    state.first.bend.startAt(lane, knobs.firstBias);
    state.second.bend.startAt(lane, secondBias);
    state.third.startAt(lane, 0);
}

/// There are two or four moments for each of the knobs.
void Amps::glow(std::span<Lanes> moments, std::span<const AmpKnobs> knobs, const AmpRates& rates)
{
    State now = state;
    const AmpRates::Steps steps = rates.steps;
    const float secondRest = SoftBend::of(secondBias);
    for (std::size_t frame = 0; frame < knobs.size(); ++frame) {
        const AmpKnobs all = knobs[frame];
        for (Lanes& moment : moments.subspan(rates.momentsInFrame * frame, rates.momentsInFrame)) {
            const Lanes sound = moment;
            Lanes result;
            for (std::size_t lane = 0; lane < laneCount; ++lane) {
                now.low[lane] += steps.thinned * (sound[lane] - now.low[lane]);
                const float thinned = sound[lane] - thinning * now.low[lane];
                now.first.rounded[lane] += steps.rounded * (thinned - now.first.rounded[lane]);
                const float intoFirst = all.firstGain * now.first.rounded[lane] + all.firstBias;
                const float warm = now.first.bend.next(lane, intoFirst) - all.firstRest;

                now.coupled[lane] += steps.coupled * (warm - now.coupled[lane]);
                now.second.rounded[lane] += steps.rounded * (warm - now.coupled[lane] - now.second.rounded[lane]);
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

bool Amps::isSilent(const AmpRates& rates) const
{
    return rests.isAllAtRest(rates.framesOfRest);
}

} // namespace iconsequence
