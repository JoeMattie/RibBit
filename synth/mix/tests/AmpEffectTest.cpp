#include "synth/mix/AmpEffect.h"

#include "synth/mix/Headroom.h"
#include "synth/mix/tests/ThroughTracks.h"
#include "tests/support/AllocationCount.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <limits>
#include <numbers>
#include <random>
#include <span>
#include <string>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::throughtracks;

namespace {

/// A test names only the settings that it is about.
using Model = Amp::Model;
using Box = Amp::Box;
using Mic = Amp::Mic;

struct Settings {
    HeardValue gain{50};
    HeardValue bass{50};
    HeardValue mid{50};
    HeardValue treble{50};
    HeardValue volume{0};
    HeardValue sweetSpot{525};
    Amp::Model model = Amp::Model::britishCrunch;
    Amp::Box box = Amp::Box::standard;
    Amp::Mic mic = Amp::Mic::nearCenter;

    operator HeardAmp() const
    {
        return {.gain = gain,
            .bass = bass,
            .mid = mid,
            .treble = treble,
            .volume = volume,
            .sweetSpot = sweetSpot,
            .model = model,
            .box = box,
            .mic = mic};
    }
};

// Deterministic integer-derived noise in [-0.7, 0.7] so bit-for-bit reference checks never depend on std::mt19937 or
// float-hash portability.
float integerNoise(std::uint64_t seed)
{
    std::uint64_t z = seed + 0x9E3779B97F4A7C15ULL;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    z = z ^ (z >> 31);
    const std::int32_t signedVal = static_cast<std::int32_t>(z >> 32);
    return 0.7f * (static_cast<float>(signedVal) / 2147483648.0f);
}

// Pre-change copy of Amps / AmpEffect before Box and Mic existed. Compiled with the exact same toolchain and flags so
// Standard + Near center across all 8 amp models is verified bit-for-bit on every platform and build type.
namespace pre_cab_mic {

constexpr double sweetAbove = 250;
constexpr double sweetBelow = 1100;
constexpr float usualMid = 50;
constexpr float loudNote = 0.06f;
constexpr double secondsOfCalming = 0.3;
constexpr double secondsOfHold = 0.015;
constexpr double restSeconds = 0.2;
constexpr double makeupRise = 1400;

float gainOf(float decibels)
{
    constexpr float octavesPerDecibel = 0.16609640f;
    return std::exp2(octavesPerDecibel * decibels);
}

float opened(float percent)
{
    const float way = percent / 100;
    return 0.02f + 0.98f * way * way;
}

float stepAt(double hertz, double momentsInSecond)
{
    return static_cast<float>(1 - std::exp(-2 * std::numbers::pi * hertz / momentsInSecond));
}

struct RefAmpRates {
    explicit RefAmpRates(double sampleRate)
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
    }

    struct Steps {
        float thinned, firstRounded, coupled, secondRounded, bass, aboveMid, belowMid, treble;
    };
    struct OfModel {
        Steps steps;
        Loudspeaker::Filters speaker;
    };

    const OfModel& of(Amp::Model model) const { return models[static_cast<std::size_t>(model)]; }

    std::size_t momentsInFrame;
    double momentsInSecond;
    int framesOfRest;
    int framesOfHold;
    float calming;
    std::array<OfModel, Amp::modelCount> models;
};

struct RefAmpKnobs {
    RefAmpKnobs() = default;
    RefAmpKnobs(const AmpSliders& sliders, const AmpDesign& design, const RefAmpRates& rates)
    {
        const float gain = sliders.gain / 100;
        evening = design.evening * gain * gain;
        firstGain = design.leastGain * std::pow(design.gainRange, gain);
        firstBias = design.leastBias + design.coldness * firstGain;
        firstRest = SoftBend::of(firstBias);
        secondGain = design.secondGain + design.secondMore * gain;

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
        loudness = gainOf(sliders.volume + sliders.makeup);
    }

    float evening = 0, firstGain = 1, firstBias = 0, firstRest = 0, secondGain = 1;
    float bass = 0, mid = 0, treble = 0, midChange = 0, aboveSweetSpot = 0, belowSweetSpot = 0;
    float thirdGain = 1, loudness = 1;
};

struct RefAmpPair {
    std::array<Amp::Model, 2> models{};
    std::array<int, 2> numbers{};
    std::array<RefAmpKnobs, 2> knobs;
    float shareOfSecond = 0;
};

class RefAmps {
public:
    static constexpr std::size_t mostFrames = HigherRate::mostFrames;
    using Knobs = RefAmpPair;
    using Rates = RefAmpRates;

    struct Stretch {
        std::array<Lanes, mostFrames> sounds{};
        std::array<Lanes, mostFrames> inside{};
        std::array<Lanes, mostFrames> amounts{};
    };

    void letThrough(Stretch& stretch, std::span<const RefAmpPair> knobs, const RefAmpRates& rates)
    {
        for (std::size_t start = 0; start < knobs.size();) {
            const RefAmpPair& first = knobs[start];
            for (Amplifier& amplifier : amplifiers)
                amplifier.follow(first);
            const auto isAnother = [&](const RefAmpPair& pair) { return pair.numbers != first.numbers; };
            const auto end = std::ranges::find_if(knobs.subspan(start), isAnother);
            const auto most = static_cast<std::size_t>(end - knobs.subspan(start).begin());
            std::array<Lanes, mostFrames> room;
            const std::size_t frames = rests.listen(std::span(stretch.sounds).subspan(start, most),
                std::span(stretch.inside).subspan(start, most), room, rates.framesOfRest, [&](std::size_t lane) {
                    cleanRate.forget(lane);
                    for (Amplifier& amplifier : amplifiers)
                        amplifier.startAnew(lane, first);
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
            start += frames;
        }
    }

    bool isSilent(const RefAmpRates& rates) const { return rests.isAllAtRest(rates.framesOfRest); }

private:
    struct Tube {
        Lanes rounded{};
        SoftBend bend;
    };
    struct State {
        Lanes low{};
        Tube first;
        Lanes coupled{};
        Tube second;
        Lanes bass{}, belowTreble{}, midAndLower{}, belowMid{}, sweetAndLower{}, belowSweet{};
        SoftBend third;
    };

    class Amplifier {
    public:
        explicit Amplifier(std::size_t placeInPair) : place(placeInPair) {}

        void letThrough(std::span<const Lanes> sounds, std::span<Lanes> through, std::span<const RefAmpPair> knobs,
            const RefAmpRates& rates)
        {
            const Amp::Model model = knobs.front().models[place];
            std::array<Lanes, mostFrames> room;
            if (designOf(model).evening != 0) {
                const std::span<Lanes> evened = std::span(room).first(sounds.size());
                even(sounds, evened, knobs, rates);
                sounds = evened;
            }
            higherRate.letThrough(
                sounds, through, rates.momentsInFrame, [&](std::span<Lanes> moments) { glow(moments, knobs, rates); });
            for (std::size_t frame = 0; frame < through.size(); ++frame) {
                Lanes louder = through[frame];
                for (float& sample : louder)
                    sample *= knobs[frame].knobs[place].loudness;
                through[frame] = louder;
            }
            speaker.letThrough(through, rates.of(model).speaker);
        }

        void follow(const RefAmpPair& knobs)
        {
            if (knobs.numbers[place] == number)
                return;
            number = knobs.numbers[place];
            for (std::size_t lane = 0; lane < laneCount; ++lane)
                startAnew(lane, knobs);
        }

        void startAnew(std::size_t lane, const RefAmpPair& knobs)
        {
            higherRate.forget(lane);
            speaker.forget(lane);
            for (Lanes* each : {&loudest, &state.low, &state.first.rounded, &state.coupled, &state.second.rounded,
                     &state.bass, &state.belowTreble, &state.midAndLower, &state.belowMid, &state.sweetAndLower,
                     &state.belowSweet})
                (*each)[lane] = 0;
            held[lane] = 0;
            state.first.bend.startAt(lane, knobs.knobs[place].firstBias);
            state.second.bend.startAt(lane, designOf(knobs.models[place]).secondBias);
            state.third.startAt(lane, 0);
        }

    private:
        void even(std::span<const Lanes> sounds, std::span<Lanes> evened, std::span<const RefAmpPair> knobs,
            const RefAmpRates& rates)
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

        void glow(std::span<Lanes> moments, std::span<const RefAmpPair> knobs, const RefAmpRates& rates)
        {
            const Amp::Model model = knobs.front().models[place];
            const RefAmpRates::Steps steps = rates.of(model).steps;
            const float thinning = designOf(model).thinning;
            const float secondBias = designOf(model).secondBias;
            const float secondRest = SoftBend::of(secondBias);
            State now = state;
            for (std::size_t frame = 0; frame < knobs.size(); ++frame) {
                const RefAmpKnobs all = knobs[frame].knobs[place];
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
                        now.second.rounded[lane]
                            += steps.secondRounded * (warm - now.coupled[lane] - now.second.rounded[lane]);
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
                        const float push = all.bass * now.bass[lane] + all.mid * usual
                            + all.treble * (dirty - now.belowTreble[lane]) + all.midChange * (sweet - usual);
                        result[lane] = now.third.next(lane, all.thirdGain * push);
                    }
                    moment = result;
                }
            }
            state = now;
        }

        std::size_t place;
        int number = 0;
        Lanes loudest{};
        std::array<int, laneCount> held{};
        HigherRate higherRate;
        State state;
        Loudspeaker speaker;
    };

    void play(std::span<const Lanes> sounds, std::span<Lanes> through, std::span<const RefAmpPair> knobs,
        const RefAmpRates& rates)
    {
        const auto isAlways = [&](float share) {
            return std::ranges::all_of(knobs, [share](const RefAmpPair& pair) { return pair.shareOfSecond == share; });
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

    LaneRests rests;
    HigherRate cleanRate;
    std::array<Amplifier, 2> amplifiers{Amplifier(0), Amplifier(1)};
};

class ReferenceAmpEffect {
public:
    using Amounts = TracksInLanes<RefAmps>::Amounts;

    explicit ReferenceAmpEffect(double sampleRateToUse)
        : way(sampleRateToUse, fullLevel), mostRise(static_cast<float>(makeupRise / sampleRateToUse))
    {
        gain.jumpTo(settings.gain.now);
        bass.jumpTo(settings.bass.now);
        mid.jumpTo(settings.mid.now);
        treble.jumpTo(settings.treble.now);
        volume.jumpTo(settings.volume.now);
        sweetSpot.jumpTo(octavesOf(settings.sweetSpot).now);
        bringIn(settings.model);
        settled = knobsNow();
    }

    void follow(const HeardAmp& wanted, const Amounts& amounts)
    {
        if (wanted != settings) {
            settings = wanted;
            const int frames = way.framesOfMove();
            gain.follow(withinRange<AmpGain>(wanted.gain), frames);
            bass.follow(withinRange<AmpBass>(wanted.bass), frames);
            mid.follow(withinRange<AmpMid>(wanted.mid), frames);
            treble.follow(withinRange<AmpTreble>(wanted.treble), frames);
            volume.follow(withinRange<AmpVolume>(wanted.volume, 2), frames);
            sweetSpot.follow(octavesOf(wanted.sweetSpot), frames);
        }
        if (!way.isAnyUsed())
            arrive();
        way.follow(amounts);
    }

    void letThrough(const TrackBlocks& tracks)
    {
        const auto knobsOfNextFrame = [this] {
            if (!isStill()) {
                for (SmoothGain* value : {&gain, &bass, &mid, &treble, &volume, &sweetSpot})
                    value->next();
                if (shareOfSecond.isStill() && amplifiers[current].model != settings.model) {
                    current = 1 - current;
                    bringIn(settings.model);
                    shareOfSecond.moveTo(static_cast<float>(current), way.framesOfMove());
                }
                shareOfSecond.next();
                for (Amplifier& each : amplifiers)
                    each.makeup = std::min(makeupFor(each.model, gain.now()), each.makeup + mostRise);
                settled = knobsNow();
            }
            return settled;
        };
        way.letThrough(tracks, knobsOfNextFrame);
    }

private:
    struct Amplifier {
        Amp::Model model = Amp::Model::britishCrunch;
        int number = 0;
        float makeup = 0;
    };

    static HeardValue octavesOf(HeardValue hertzIn)
    {
        constexpr auto usual = static_cast<float>(Amp{}.sweetSpot.value());
        const HeardValue hertz = withinRange<AmpSweetSpot>(hertzIn);
        return {std::log2(hertz.now / usual), hertz.slides};
    }

    void arrive()
    {
        for (SmoothGain* value : {&gain, &bass, &mid, &treble, &volume, &sweetSpot})
            value->arrive();
        shareOfSecond.arrive();
        if (amplifiers[current].model != settings.model)
            bringIn(settings.model);
        amplifiers[current].makeup = makeupFor(settings.model, gain.now());
        settled = knobsNow();
        way.arrive();
    }

    bool isStill() const
    {
        return gain.isStill() && bass.isStill() && mid.isStill() && treble.isStill() && volume.isStill()
            && sweetSpot.isStill() && shareOfSecond.isStill() && amplifiers[current].model == settings.model
            && amplifiers[current].makeup >= makeupFor(settings.model, gain.now());
    }

    void bringIn(Amp::Model model)
    {
        amplifiers[current] = {
            .model = model, .number = amplifiers[current].number + 1, .makeup = makeupFor(model, gain.now())};
    }

    RefAmpPair knobsNow() const
    {
        RefAmpPair pair{.shareOfSecond = shareOfSecond.now()};
        for (const std::size_t place : {0u, 1u}) {
            const Amplifier& amplifier = amplifiers[place];
            pair.models[place] = amplifier.model;
            pair.numbers[place] = amplifier.number;
            if (pair.shareOfSecond == (place == 0 ? 1.0f : 0.0f))
                continue;
            pair.knobs[place] = RefAmpKnobs({.gain = gain.now(),
                                                .bass = bass.now(),
                                                .mid = mid.now(),
                                                .treble = treble.now(),
                                                .volume = volume.now(),
                                                .makeup = amplifier.makeup,
                                                .sweetSpot = sweetSpot.now()},
                designOf(amplifier.model), way.rates());
        }
        return pair;
    }

    TracksInLanes<RefAmps> way;
    HeardAmp settings = asHeard(Amp{});
    SmoothGain gain, bass, mid, treble, volume, sweetSpot;
    float mostRise;
    std::array<Amplifier, 2> amplifiers;
    std::size_t current = 0;
    SmoothGain shareOfSecond;
    RefAmpPair settled;
};

} // namespace pre_cab_mic

void run(AmpEffect& effect, Tracks& tracks, const Settings& settings, const Amounts& amounts)
{
    run(effect, tracks, [&](int) { effect.follow(settings, amounts); });
}

Sound afterwards(const Sound& sound, const std::function<void(AmpEffect&, int)>& follow, double rate = usualRate)
{
    return soundThrough(sound, follow, rate);
}

Sound afterwards(const Sound& sound, const Settings& settings, float amount = all, double rate = usualRate)
{
    const auto follow = [&](AmpEffect& effect, int) { effect.follow(settings, allTracks(amount)); };
    return afterwards(sound, follow, rate);
}

} // namespace

TEST_CASE("the amp hears its sliders as the song has them, and the volume in whole decibels")
{
    const Amp amp{.gain{10},
        .bass{20},
        .mid{30},
        .treble{40},
        .volume{-7},
        .sweetSpot = AmpSweetSpot{800},
        .model = Model::bass,
        .isOn = false,
        .box = Box::wall,
        .mic = Mic::farRim};
    CHECK(asHeard(amp)
        == HeardAmp{.gain = {10},
            .bass = {20},
            .mid = {30},
            .treble = {40},
            .volume = {-3.5f},
            .sweetSpot = {800},
            .model = Model::bass,
            .isOn = false,
            .box = Box::wall,
            .mic = Mic::farRim});
    CHECK(asHeard(Amp{}) == HeardAmp(Settings{}));
}

TEST_CASE("a track that does not go through the amps keeps its exact samples")
{
    AmpEffect effect(usualRate);
    Tracks tracks(9600);
    tracks.fillWithNoise(0.3f);
    const Sound before = tracks.everything();
    const auto isAsBefore = [&](std::size_t track) {
        const std::size_t place = 2 * track * static_cast<std::size_t>(tracks.frames);
        const std::span<const float> old = std::span(before).subspan(place, 2 * tracks.left(track).size());
        return std::ranges::equal(tracks.left(track), old.first(tracks.left(track).size()))
            && std::ranges::equal(tracks.right(track), old.last(tracks.left(track).size()));
    };

    SUBCASE("because its amount is 0")
    {
        run(effect, tracks, Settings{}, onlyTrack(5));
        CHECK_FALSE(isAsBefore(5));
    }
    SUBCASE("because the effect is gone") { run(effect, tracks, [&](int) { effect.leave(); }); }

    for (const std::size_t track : {0, 4, 6, 7, 15}) {
        CAPTURE(track);
        CHECK(isAsBefore(track));
    }
}

TEST_CASE("each track goes through by itself")
{
    const Sound sound = tone(Wave::saw, 2, 480, -6);
    const auto thirdTrack = [&](float levelOfOthers) {
        AmpEffect effect(usualRate);
        Tracks tracks(static_cast<int>(sound.size()));
        tracks.fillWithNoise(levelOfOthers);
        tracks.put(2, sound);
        run(effect, tracks, Settings{.gain{100}}, allTracks(all));
        return Sound(tracks.left(2).begin(), tracks.left(2).end());
    };
    CHECK(thirdTrack(0) == thirdTrack(1));
}

TEST_CASE("a sound comes out as soon as it goes in")
{
    for (const double rate : {44100.0, 48000.0, 88200.0, 96000.0, 192000.0}) {
        CAPTURE(rate);
        const Sound sound(static_cast<std::size_t>(rate / 10), 0.5f * fullLevel);
        const Sound after = afterwards(sound, Settings{}, all, rate);
        const float heard = 0.05f * loudest(after);
        const auto first = std::ranges::find_if(after, [=](float sample) { return std::abs(sample) > heard; });
        const auto late = static_cast<double>(first - after.begin()) / rate;
        MESSAGE("values: ", rate, " Hz, ", 1000 * late, " ms late");
        CHECK(late < 0.0002);
    }
}

TEST_CASE("Gain goes from clean to really dirty")
{
    const auto harmonicsAt = [](double decibels, float gain) {
        return harmonicsOf(afterwards(tone(Wave::sine, 4, 480, decibels), {.gain{gain}}), 4, 480, 9);
    };
    const auto values = [](const std::vector<double>& levels) {
        std::string text;
        for (const double level : levels)
            text += std::to_string(std::lround(level)) + " ";
        return text;
    };
    for (const double decibels : {-20.0, -6.0})
        for (const float gain : {0.0f, 25.0f, 50.0f, 75.0f, 100.0f})
            MESSAGE("values: ", decibels, " dB, Gain ", gain, ": ", values(harmonicsAt(decibels, gain)));

    const auto clean = harmonicsAt(-20, 0);
    CHECK(clean[1] < -30);
    CHECK(clean[2] < -55);
    const auto dirty = harmonicsAt(-6, 100);
    CHECK(dirty[1] > -14);
    CHECK(dirty[2] > -12);
    CHECK(dirty[4] > -14);
}

TEST_CASE("with the same Gain, a loud note is dirtier than a soft one")
{
    const auto thirdAt = [](double decibels) {
        return harmonicsOf(afterwards(tone(Wave::sine, 4, 480, decibels), Settings{}), 4, 480, 3)[2];
    };
    CHECK(thirdAt(-24) < thirdAt(-6) - 12);
}

TEST_CASE("Bass, Mid and Treble act on each other")
{
    // How much louder a quiet tone comes out than with all of them at 50%.
    const auto change = [](int hundreds, Settings settings) {
        settings.gain = {0};
        const Sound sound = tone(Wave::sine, hundreds, 480, -40);
        const double difference
            = loudnessOf(afterwards(sound, settings)) - loudnessOf(afterwards(sound, {.gain{0}}));
        MESSAGE("values: ", 100 * hundreds, " Hz, Bass ", settings.bass.now, ", Mid ", settings.mid.now, ", Treble ",
            settings.treble.now, ": ", difference, " dB");
        return difference;
    };
    CHECK(change(1, {.bass{100}}) > 3);
    CHECK(change(30, {.bass{100}}) < -1);
    CHECK(change(1, {.bass{0}}) < -6);
    CHECK(change(4, {.mid{0}}) < -5);
    CHECK(change(4, {.mid{100}}) > 3);
    CHECK(change(30, {.treble{100}}) > 5);
    CHECK(change(1, {.treble{100}}) < -1.5);
    CHECK(change(30, {.treble{0}}) < -6);

    for (const int hundreds : {1, 4, 30}) { // Something is left of everything.
        const double least = change(hundreds, {.bass{0}, .mid{0}, .treble{0}});
        CHECK(least < -10);
        CHECK(least > -40);
    }
}

TEST_CASE("Sweet spot says which tones Mid takes away or lifts")
{
    for (const double rate : {44100.0, 48000.0, 96000.0}) {
        CAPTURE(rate);
        // How much louder a quiet tone comes out than with Mid at 50%.
        const auto change = [&](int hundreds, float mid, float sweetSpot) {
            const Sound sound = tone(Wave::sine, hundreds, static_cast<int>(rate / 100), -40);
            const auto loudnessWith = [&](const Settings& settings) {
                return loudnessOf(afterwards(sound, settings, all, rate));
            };
            const double difference
                = loudnessWith({.gain{0}, .mid{mid}, .sweetSpot{sweetSpot}}) - loudnessWith({.gain{0}});
            MESSAGE("values: ", rate, " Hz, Mid ", mid, ", Sweet spot ", sweetSpot, " Hz, a tone of ", 100 * hundreds,
                " Hz: ", difference, " dB");
            return difference;
        };
        CHECK(change(2, 0, 200) < -8);
        CHECK(change(5, 0, 525) < -8);
        CHECK(change(20, 0, 2000) < -8);
        CHECK(change(5, 0, 2000) > -2);
        CHECK(change(20, 0, 525) > -2);
        CHECK(change(20, 0, 200) > -2);

        CHECK(change(2, 100, 200) > 6);
        CHECK(change(20, 100, 2000) > 6);
        CHECK(change(2, 100, 2000) < 0);
        CHECK(change(20, 100, 200) < 0);
    }
}

TEST_CASE("with Mid at 50%, Sweet spot changes not one sample")
{
    const Sound sound = tone(Wave::saw, 2, 480, -6, 20);
    const Sound usual = afterwards(sound, {.gain{80}, .bass{70}, .treble{30}});
    for (const float sweetSpot : {150.0f, 1000.0f, 4000.0f}) {
        CAPTURE(sweetSpot);
        CHECK(afterwards(sound, {.gain{80}, .bass{70}, .treble{30}, .sweetSpot{sweetSpot}}) == usual);
    }
}

TEST_CASE("the loudspeaker sounds the same at every sample rate")
{
    struct Place {
        double hertz;
        double decibels;
    };
    for (const double rate : {44100.0, 48000.0, 88200.0, 96000.0, 192000.0}) {
        CAPTURE(rate);
        const Loudspeaker::Filters filters = Loudspeaker::filtersFor(designOf(Model::britishCrunch).speaker, rate);
        for (const auto& [hertz, decibels] : {Place{40, -10.2}, {100, 3.8}, {400, -3.4}, {1000, 0.3}, {3000, 5.2},
                 {4000, 3.6}, {7000, -11.4}, {10000, -23.7}}) {
            double gain = 0;
            for (const EqCoefficients& filter : filters)
                gain += gainAt(filter, hertz, rate);
            MESSAGE("values: ", rate, " Hz, a tone of ", hertz, " Hz: ", gain, " dB");
            CHECK(std::abs(gain - decibels) < 0.3);

            Loudspeaker speaker;
            std::vector<Lanes> frames(static_cast<std::size_t>(rate / 2));
            for (std::size_t frame = 0; frame < frames.size(); ++frame)
                frames[frame][3]
                    = static_cast<float>(std::sin(2 * std::numbers::pi * hertz * static_cast<double>(frame) / rate));
            speaker.letThrough(frames, filters);
            Sound sound;
            for (const Lanes& frame : frames)
                sound.push_back(frame[3]);
            CHECK(std::abs(loudnessOf(sound) - 10 * std::log10(0.5) - gain) < 0.1);
        }
    }
}

TEST_CASE("high notes bring up next to no false tones, also with all Gain")
{
    double rate = 0;
    double more = 0; // At a high rate, the tubes work at two times that and no longer at four times.
    double highest = 0; // The highest note of all has the most of them.
    double highestAndLoudest = 0;
    SUBCASE("44.1 kHz") { rate = 44100, highest = -40, highestAndLoudest = -38; }
    SUBCASE("48 kHz") { rate = 48000, highest = -50, highestAndLoudest = -44; }
    SUBCASE("88.2 kHz") { rate = 88200, more = 10, highest = -38, highestAndLoudest = -31; }
    SUBCASE("96 kHz") { rate = 96000, more = 10, highest = -44, highestAndLoudest = -34; }
    const int stretch = static_cast<int>(rate / 100);
    const auto worst = [&](int hundreds, double decibels, float gain = 100) {
        double most = -200;
        for (const Wave wave : {Wave::sine, Wave::square, Wave::saw})
            for (const float bright : {50.0f, 100.0f}) {
                const Sound note = tone(wave, hundreds, stretch, decibels, 60);
                const Sound after = afterwards(note, {.gain{gain}, .treble{bright}}, all, rate);
                most = std::max(most, falseTones(after, hundreds, stretch, rate));
            }
        MESSAGE("values: ", rate, " Hz, Gain ", gain, ", a note of ", 100 * hundreds, " Hz at ", decibels,
            " dB: ", most, " dB");
        return most;
    };
    CHECK(worst(11, -6) < -70 + more);
    CHECK(worst(23, -6) < -65 + more);
    CHECK(worst(41, -6) < -60 + more);
    CHECK(worst(83, -6) < highest);
    CHECK(worst(23, 0) < -60 + more);
    CHECK(worst(83, 0) < highestAndLoudest);
    CHECK(worst(23, -6, 50) < -75 + more);
    CHECK(worst(83, -6, 50) < -80 + more);
}

TEST_CASE("Gain changes the sound and hardly the loudness")
{
    for (const Wave wave : {Wave::square, Wave::saw})
        for (const int times : {1, 2, 4, 9}) { // From 100 to 900 Hz.
            const Sound before = tone(wave, times, 480, -8, 60);
            for (const float gain : {0.0f, 25.0f, 50.0f, 75.0f, 100.0f}) {
                const double change = loudnessOf(afterwards(before, {.gain{gain}})) - loudnessOf(before);
                MESSAGE("values: wave ", static_cast<int>(wave), " ", 100 * times, " Hz, Gain ", gain, ": ", change);
                CHECK(std::abs(change) < 6); // The makeup fits our own sounds best, and not each plain wave.
            }
        }
}

TEST_CASE("more Gain never makes a quiet sound quieter by much")
{
    for (const double decibels : {-20.0, -30.0, -40.0}) {
        CAPTURE(decibels);
        const Sound before = tone(Wave::saw, 2, 480, decibels, 60);
        double loudestSoFar = -200;
        for (const float gain : {0.0f, 20.0f, 40.0f, 60.0f, 80.0f, 100.0f}) {
            CAPTURE(gain);
            const double loudness = loudnessOf(afterwards(before, {.gain{gain}})) - loudnessOf(before);
            MESSAGE("values: ", decibels, " dB, Gain ", gain, ": ", loudness);
            CHECK(loudness > -2);
            CHECK(loudness > loudestSoFar - 8);
            loudestSoFar = std::max(loudestSoFar, loudness);
        }
    }
}

TEST_CASE("Volume makes what goes through louder or quieter")
{
    const Sound sound = tone(Wave::sine, 4, 480, -6);
    const double usual = loudnessOf(afterwards(sound, Settings{}));
    for (const float volume : {-12.0f, 12.0f, 24.0f}) {
        CAPTURE(volume);
        CHECK(std::abs(loudnessOf(afterwards(sound, {.volume{volume}})) - usual - volume) < 0.01);
    }
}

TEST_CASE("no direct current comes out")
{
    for (const Wave wave : {Wave::sine, Wave::saw})
        for (const float gain : {20.0f, 60.0f, 100.0f}) {
            CAPTURE(static_cast<int>(wave));
            CAPTURE(gain);
            const Sound after = afterwards(tone(wave, 1, 480, 0, 200), {.gain{gain}});
            CHECK(inDecibels(std::abs(tonesOf(after, 480)[0]) / fullLevel) < -80);
        }
}

TEST_CASE("it says how loud the loudest of the amps is, without what goes past it, and that changes nothing")
{
    const Sound sound = tone(Wave::saw, 2, 480, -12, 20);
    const auto loudestWith = [&](const Amounts& amounts) {
        AmpEffect effect(usualRate), unseen(usualRate);
        Tracks tracks(static_cast<int>(sound.size())), same(tracks.frames);
        for (const std::size_t track : {2u, 9u}) {
            tracks.put(track, sound);
            same.put(track, sound);
        }
        float most = 0;
        for (int done = 0; done < tracks.frames; done += 480) {
            effect.follow(Settings{}, amounts);
            effect.letThrough(tracks.part(done, 480), &most);
            unseen.follow(Settings{}, amounts);
            unseen.letThrough(same.part(done, 480));
        }
        CHECK((tracks.everything() == same.everything()));
        return most;
    };
    const float alone = loudest(afterwards(sound, Settings{}));
    CHECK(loudestWith(onlyTrack(2)) == doctest::Approx(alone));
    CHECK(loudestWith(onlyTrack(2, 0.25f)) == doctest::Approx(0.25f * alone));
    Amounts both = onlyTrack(2, 0.25f);
    both[9] = {0.5f};
    CHECK(loudestWith(both) == doctest::Approx(0.5f * alone));
    CHECK(loudestWith({}) == 0);

    // The track beside it was turned down to nothing, and does not count for this one.
    AmpEffect effect(usualRate);
    Tracks tracks(static_cast<int>(sound.size()));
    tracks.put(9, sound);
    std::array<float, trackCount> gains;
    gains.fill(1);
    gains[8] = 0;
    effect.turnDown(gains);
    effect.follow(Settings{}, onlyTrack(9));
    float most = 0;
    effect.letThrough(tracks.part(0, tracks.frames), &most);
    CHECK(most == doctest::Approx(alone));
}

TEST_CASE("nothing comes out of silence, and it is silent again soon after the last sound")
{
    AmpEffect effect(usualRate);
    CHECK(effect.isSilent());
    Tracks nothing(480);
    int block = 0;
    const auto turnEverything = [&](int) {
        const float value = static_cast<float>(++block % 2 * 100);
        effect.follow(Settings{.gain{value}, .bass{100 - value}, .treble{value}, .volume{value / 10}}, allTracks(all));
    };
    run(effect, nothing, turnEverything);
    CHECK(loudest(nothing.everything()) == 0.0f);
    CHECK(effect.isSilent());

    Tracks tracks(4800);
    tracks.fillWithNoise(1);
    run(effect, tracks, Settings{.gain{100}}, allTracks(all));
    CHECK_FALSE(effect.isSilent());
    double seconds = 0;
    while (!effect.isSilent() && seconds < 10) {
        nothing = Tracks(480);
        run(effect, nothing, turnEverything);
        seconds += 0.01;
    }
    CHECK(seconds < 0.3);
    CHECK(loudest(nothing.left(0)) < 0.0001f); // Nobody hears where the last sound is cut off.
    run(effect, nothing = Tracks(480), turnEverything);
    CHECK(loudest(nothing.everything()) == 0.0f);
}

TEST_CASE("after a silence, a sound comes out as from a new amp")
{
    Sound sound = tone(Wave::saw, 3, 480, -3, 10);
    sound.erase(sound.begin()); // Its first sample is silent, and a new amp has to be ready for a loud one.
    Sound twice = sound;
    twice.resize(sound.size() + 14400);
    twice.insert(twice.end(), sound.begin(), sound.end());
    const Sound after = afterwards(twice, {.gain{90}, .mid{0}, .sweetSpot{2000}});
    CHECK(std::ranges::equal(std::span(after).first(sound.size()), std::span(after).last(sound.size())));
}

TEST_CASE("a track that leaves and comes back soon brings nothing along of what it played before")
{
    // Nothing has time to die away by itself.
    const Sound sound = tone(Wave::saw, 3, 480, -3, 10);
    const auto soundAfter = [&](float levelBefore) {
        Sound both(7200, 0.0f);
        for (std::size_t frame = 0; frame < both.size(); ++frame)
            both[frame] = levelBefore * sound[frame % sound.size()];
        both.insert(both.end(), sound.begin(), sound.end());
        const Sound after = afterwards(both, [](AmpEffect& effect, int frame) {
            const bool isIn = frame < 4800 || frame >= 7200;
            effect.follow(Settings{.gain{90}, .mid{0}, .sweetSpot{2000}}, allTracks(isIn ? all : 0.0f));
        });
        return Sound(after.end() - static_cast<std::ptrdiff_t>(sound.size()), after.end());
    };
    CHECK(soundAfter(1) == soundAfter(0));
}

TEST_CASE("nothing rings on in amps that all tracks have left")
{
    AmpEffect effect(usualRate);
    Tracks tracks(4800);
    tracks.fillWithNoise(1);
    run(effect, tracks, Settings{}, allTracks(all));
    Tracks more(1440);
    more.fillWithNoise(1);
    run(effect, more, [&](int) { effect.leave(); });
    CHECK(effect.isSilent());
}

TEST_CASE("nothing jumps when an amount or a setting changes, or when the effect is put in or taken out")
{
    Settings usual;
    Settings changed = usual;
    std::function<void(AmpEffect&, bool)> change = [&](AmpEffect& effect, bool isAfter) {
        effect.follow(isAfter ? changed : usual, allTracks(all));
    };

    float cornerOfSlide = 0.002f; // A straight slide of 20 ms has a small one where it begins and where it ends.
    SUBCASE("Gain up")
    {
        usual.gain = {0};
        changed.gain = {100};
    }
    SUBCASE("Gain down")
    {
        usual.gain = {100};
        changed.gain = {0};
    }
    SUBCASE("Bass, Mid and Treble")
    {
        usual = {.gain{80}, .bass{0}, .mid{100}, .treble{0}};
        changed = {.gain{80}, .bass{100}, .mid{0}, .treble{100}};
    }
    SUBCASE("Sweet spot")
    {
        usual = {.gain{80}, .mid{0}, .sweetSpot{150}};
        changed = {.gain{80}, .mid{0}, .sweetSpot{4000}};
    }
    SUBCASE("the model")
    {
        usual = {.gain{80}, .model = Model::bass};
        changed = {.gain{80}, .model = Model::metal};
    }
    SUBCASE("the model, twice within its fade")
    {
        usual = {.model = Model::tinyRadio};
        changed = {.model = Model::acoustic};
        change = [&](AmpEffect& effect, bool isAfter) {
            if (isAfter)
                effect.follow(Settings{.model = Model::metal}, allTracks(all));
            effect.follow(isAfter ? changed : usual, allTracks(all));
        };
    }
    SUBCASE("Volume")
    {
        changed.volume = {24};
        cornerOfSlide = 0.006f; // It gets a lot louder.
    }
    SUBCASE("everything")
    {
        usual = {.gain{10}, .bass{0}, .mid{100}, .treble{0}, .volume{-12}, .sweetSpot{4000}};
        changed = {.gain{90}, .bass{100}, .mid{0}, .treble{100}, .volume{24}, .sweetSpot{150}};
    }
    SUBCASE("the amount up")
    {
        change = [&](AmpEffect& effect, bool isAfter) {
            effect.follow(usual, allTracks(isAfter ? 1.0f : 0.0f));
        };
    }
    SUBCASE("the amount down")
    {
        change = [&](AmpEffect& effect, bool isAfter) {
            effect.follow(usual, allTracks(isAfter ? 0.0f : 1.0f));
        };
    }
    SUBCASE("a small amount")
    {
        change = [&](AmpEffect& effect, bool isAfter) {
            effect.follow(usual, allTracks(isAfter ? 0.02f : 0.0f));
        };
    }
    SUBCASE("put in")
    {
        change = [&](AmpEffect& effect, bool isAfter) {
            if (isAfter)
                effect.follow(usual, allTracks(all));
            else
                effect.leave();
        };
    }
    SUBCASE("taken out")
    {
        change = [&](AmpEffect& effect, bool isAfter) {
            if (isAfter)
                effect.leave();
            else
                effect.follow(usual, allTracks(all));
        };
    }

    // The change comes at different moments of the wave.
    const Sound sound = tone(Wave::sine, 1, 480, -6, 40);
    for (const int when : {4800, 4920, 5040, 5160}) {
        CAPTURE(when);
        AmpEffect effect(usualRate);
        Tracks tracks(static_cast<int>(sound.size()));
        tracks.put(0, sound);
        run(effect, tracks, [&](int frame) { change(effect, frame >= when); }, 120);
        const std::span<const float> after = tracks.left(0);
        const float usualCorner = std::max(sharpest(after.subspan(3000, 1000)), sharpest(after.last(4800)));
        const float cornerWithin = sharpest(after.subspan(4000, 4800));
        MESSAGE("values: corner ", cornerWithin / fullLevel, ", usually ", usualCorner / fullLevel);
        CHECK(cornerWithin < 1.5f * usualCorner + cornerOfSlide * fullLevel);
    }
}

TEST_CASE("a loud low note does not thump when Gain falls far in one step, and the new loudness is there soon")
{
    Settings usual{.gain{100}};
    Sound sound = tone(Wave::sine, 1, 480, -6, 40); // 100 Hz.
    SUBCASE("from all Gain") {}
    SUBCASE("from half of it")
    {
        usual.gain = {50};
    }
    SUBCASE("with a lot of Bass, and an even lower note")
    {
        usual = {.gain{100}, .bass{85}, .mid{40}, .treble{15}};
        sound = tone(Wave::sine, 1, 960, 0, 20);
    }
    Settings changed = usual;
    changed.gain = {0};

    for (int when = 4800; when < 5760; when += 120) { // At different moments of the wave.
        CAPTURE(when);
        AmpEffect effect(usualRate);
        Tracks tracks(static_cast<int>(sound.size()));
        tracks.put(0, sound);
        run(effect, tracks, [&](int frame) { effect.follow(frame < when ? usual : changed, allTracks(all)); }, 120);
        const auto loudestIn = [&](int start, int frames) {
            return loudest(tracks.left(0).subspan(static_cast<std::size_t>(start), static_cast<std::size_t>(frames)));
        };
        const float before = loudestIn(when - 1920, 1920);
        const float after = loudestIn(tracks.frames - 4800, 4800);
        const double thump = inDecibels(loudestIn(when, 4800) / std::max(before, after));
        const double soonAfter = inDecibels(loudestIn(when + 1440, 960) / after);
        MESSAGE("values: ", inDecibels(before / fullLevel), " dB before, ", inDecibels(after / fullLevel),
            " dB after, thump ", thump, " dB, soon after ", soonAfter, " dB");
        CHECK(thump < 2);
        CHECK(soonAfter > -1);
    }
}

TEST_CASE("what automation slides has arrived soon after its last value, and what a person moves takes longer")
{
    const auto soundAfter = [](int pieces, bool slides) {
        AmpEffect effect(usualRate);
        Settings settings;
        Amounts amounts{};
        for (int piece = 0; piece <= pieces; ++piece) { // In silence, so that only where it has got to is heard later.
            const float way = pieces == 0 ? 1 : static_cast<float>(piece) / static_cast<float>(pieces);
            settings = {.gain{80 * way, slides}, .bass{100 - 60 * way, slides}, .mid{70 * way, slides},
                .treble{20 + 60 * way, slides}, .volume{-6 * way, slides}, .sweetSpot{4000 - 3000 * way, slides}};
            amounts.fill({0.2f + 0.7f * way, slides});
            Tracks nothing(framesPerSlide);
            run(effect, nothing, [&](int) { effect.follow(settings, amounts); });
        }
        Tracks tracks(2400);
        tracks.fillWithNoise(0.3f);
        run(effect, tracks, [&](int) { effect.follow(settings, amounts); });
        return tracks.everything();
    };
    const Sound atRest = soundAfter(0, false);
    CHECK(soundAfter(100, true) == atRest);
    CHECK(soundAfter(100, false) != atRest);
}

TEST_CASE("while automation slides all sliders without a pause, the sound changes evenly")
{
    constexpr int slideFrames = 9600; // 200 ms up, and as long down again.
    const Sound sound = tone(Wave::sine, 1, 480, -6);
    const auto settingsAt = [](float way) {
        const bool slides = true;
        return Settings{.gain{100 * way, slides}, .bass{100 * way, slides}, .mid{100 - 100 * way, slides},
            .treble{100 * way, slides}, .volume{6 * way - 6, slides},
            .sweetSpot{150 * std::exp2(4.5f * way), slides}};
    };
    const auto soundIn = [&](int cut) { // Each piece of a slide comes in two blocks when there is a cut.
        AmpEffect effect(usualRate);
        Tracks tracks(static_cast<int>(sound.size()));
        tracks.put(0, sound);
        for (int done = 0; done < tracks.frames; done += framesPerSlide) {
            const int in = (done + framesPerSlide) % (2 * slideFrames);
            const float way = static_cast<float>(in < slideFrames ? in : 2 * slideFrames - in) / slideFrames;
            const int frames = std::min(framesPerSlide, tracks.frames - done);
            const int first = std::min(cut, frames);
            effect.follow(settingsAt(way), allTracks(all));
            if (first > 0)
                effect.letThrough(tracks.part(done, first));
            effect.follow(settingsAt(way), allTracks(all));
            if (first < frames)
                effect.letThrough(tracks.part(done + first, frames - first));
        }
        return Sound(tracks.left(0).begin(), tracks.left(0).end());
    };
    const Sound moving = soundIn(0);
    CHECK(moving == soundIn(17));

    float cornerAtRest = 0;
    for (const float way : {0.0f, 0.25f, 0.5f, 0.75f, 1.0f}) {
        const Sound still = afterwards(sound, settingsAt(way));
        cornerAtRest = std::max(cornerAtRest, sharpest(std::span(still).last(4800)));
    }
    CHECK(sharpest(moving) < 1.1f * cornerAtRest);
}

TEST_CASE("settings that change while no track goes through count at once")
{
    const auto soundAfter = [](const Settings& start) {
        AmpEffect effect(usualRate);
        Tracks tracks(19200);
        tracks.fillWithNoise(0.3f);
        run(effect, tracks, [&](int frame) {
            const bool isIn = frame < 4800 || frame >= 14400;
            effect.follow(frame < 9600 ? start : Settings{.gain{70}}, isIn ? allTracks(all) : Amounts{});
        });
        const std::span<const float> end = tracks.left(0).last(4800);
        return Sound(end.begin(), end.end());
    };
    CHECK(soundAfter({.gain{0}, .bass{0}, .mid{0}, .treble{0}, .volume{12}, .sweetSpot{4000}, .model = Model::metal})
        == soundAfter({.gain{70}}));
}

TEST_CASE("when a track gets quieter, the amps make it as dirty as before, and the track beside it does not change")
{
    constexpr float quieter = 0.25f; // A power of two, so that not even the last digit is another one.
    const Sound sound = tone(Wave::saw, 2, 480, -3, 20);
    const auto soundWith = [&](bool isQuieter) {
        AmpEffect effect(usualRate);
        Tracks tracks(static_cast<int>(sound.size()));
        tracks.put(0, sound);
        tracks.put(1, sound);
        const int half = tracks.frames / 2;
        effect.follow(Settings{.gain{90}}, allTracks(all));
        effect.letThrough(tracks.part(0, half));
        const TrackBlocks secondHalf = tracks.part(half, half);
        if (isQuieter) {
            std::array<float, trackCount> gains;
            gains.fill(1);
            gains[0] = quieter;
            effect.turnDown(gains);
            for (float& sample : secondHalf[0].left)
                sample *= quieter;
        }
        effect.letThrough(secondHalf);
        const auto endOf = [&](int track) {
            const std::span<const float> end = tracks.left(track).last(static_cast<std::size_t>(half));
            return Sound(end.begin(), end.end());
        };
        return std::array{endOf(0), endOf(1)};
    };
    auto expected = soundWith(false);
    REQUIRE(loudest(expected[1]) > 0);
    for (float& sample : expected[0])
        sample *= quieter;
    CHECK(soundWith(true) == expected);

    AmpEffect effect(usualRate);
    Tracks tracks(480);
    effect.turnDown({});
    run(effect, tracks, Settings{}, allTracks(all));
    CHECK(loudest(tracks.everything()) == 0.0f);
}

TEST_CASE("a broken sample leaves nothing behind")
{
    float broken = 0;
    SUBCASE("infinite") { broken = std::numeric_limits<float>::infinity(); }
    SUBCASE("infinite below 0") { broken = -std::numeric_limits<float>::infinity(); }
    SUBCASE("not a number") { broken = std::numeric_limits<float>::quiet_NaN(); }
    SUBCASE("as large as a number can be") { broken = std::numeric_limits<float>::max(); }

    AmpEffect effect(usualRate);
    Tracks tracks(4800);
    tracks.fillWithNoise(0.3f);
    tracks.left(0)[1000] = broken;
    run(effect, tracks, Settings{.gain{100}}, allTracks(all));
    CHECK(std::ranges::all_of(tracks.everything(), [](float sample) { return std::abs(sample) < 4; }));
}

TEST_CASE("a setting outside of its range counts as the end of the range")
{
    constexpr float notANumber = std::numeric_limits<float>::quiet_NaN();
    constexpr float infinite = std::numeric_limits<float>::infinity();
    const Sound sound = tone(Wave::saw, 2, 480, -6, 10);
    const auto isTheSame = [&](const Settings& wrong, const Settings& right) {
        return afterwards(sound, wrong) == afterwards(sound, right);
    };
    for (const float low : {-100.0f, -infinite, notANumber}) {
        CAPTURE(low);
        CHECK(isTheSame({.gain{low}}, {.gain{0}}));
        CHECK(isTheSame({.bass{low}}, {.bass{0}}));
        CHECK(isTheSame({.mid{low}}, {.mid{0}}));
        CHECK(isTheSame({.treble{low}}, {.treble{0}}));
        CHECK(isTheSame({.volume{low}}, {.volume{-12}}));
        CHECK(isTheSame({.mid{0}, .sweetSpot{low}}, {.mid{0}, .sweetSpot{150}}));
    }
    for (const float high : {500.0f, infinite}) {
        CAPTURE(high);
        CHECK(isTheSame({.gain{high}}, {.gain{100}}));
        CHECK(isTheSame({.bass{high}}, {.bass{100}}));
        CHECK(isTheSame({.mid{high}}, {.mid{100}}));
        CHECK(isTheSame({.treble{high}}, {.treble{100}}));
        CHECK(isTheSame({.volume{high}}, {.volume{24}}));
        CHECK(isTheSame({.mid{0}, .sweetSpot{10 * high}}, {.mid{0}, .sweetSpot{4000}}));
    }
}

TEST_CASE("an amount outside of its range counts as the end of the range, and does not stay")
{
    const Sound sound = tone(Wave::saw, 2, 480, -6, 20);
    const auto soundWith = [&](float amount, bool isFirst) { // From the start or from the middle on, and then half.
        const auto follow = [&](AmpEffect& effect, int frame) {
            const bool isOut = isFirst ? frame < 4800 : frame >= 2400 && frame < 4800;
            effect.follow(Settings{.gain{80}}, allTracks(isOut ? amount : 0.5f));
        };
        return afterwards(sound, follow);
    };
    constexpr float infinite = std::numeric_limits<float>::infinity();
    for (const bool isFirst : {true, false}) {
        CAPTURE(isFirst);
        for (const float low : {-3.0f, -infinite, std::numeric_limits<float>::quiet_NaN()}) {
            CAPTURE(low);
            CHECK(soundWith(low, isFirst) == soundWith(0, isFirst));
        }
        for (const float high : {5.0f, infinite}) {
            CAPTURE(high);
            CHECK(soundWith(high, isFirst) == soundWith(1, isFirst));
        }
    }
}

TEST_CASE("the loudest sounds stay within bounds at every sample rate")
{
    for (const double rate : {8000.0, 22050.0, 44100.0, 96000.0, 192000.0}) {
        CAPTURE(rate);
        std::mt19937 dice(1);
        AmpEffect effect(rate);
        Tracks tracks(static_cast<int>(rate / 2));
        tracks.fillWithNoise(1);
        const auto somewhere = [&](int) {
            const auto any = [&](int most) { return static_cast<float>(dice() % static_cast<unsigned>(most + 1)); };
            const Settings settings{.gain{any(100)}, .bass{any(100)}, .mid{any(100)}, .treble{any(100)},
                .volume{any(36) - 12}, .sweetSpot{150 + any(3850)},
                .model = static_cast<Model>(any(Amp::modelCount - 1))};
            effect.follow(settings, allTracks(any(4) / 4));
        };
        run(effect, tracks, somewhere, static_cast<int>(rate / 100));
        CHECK(loudest(tracks.everything()) < 32);
    }
}

TEST_CASE("blocks of any size give the same sound, also while everything changes")
{
    const auto soundIn = [](const std::function<int()>& blockSize) {
        std::mt19937 dice(3);
        AmpEffect effect(usualRate);
        Tracks tracks(96000);
        tracks.fillWithNoise(0.4f);
        std::size_t track = 0;
        for (const StereoBlock& block : tracks.blocks()) { // With pauses, long enough for some to fall silent.
            const int shift = static_cast<int>(track++) * 1777;
            for (int start = 6000 + shift; start + 18000 < tracks.frames; start += 40000)
                block.part(start, 18000).clear();
        }
        int done = 0;
        while (done < tracks.frames) {
            const auto any = [&](int most) { return static_cast<float>(dice() % static_cast<unsigned>(most + 1)); };
            const Settings settings{.gain{any(100)}, .bass{any(100)}, .mid{any(100)}, .treble{any(100)},
                .volume{any(36) - 12}, .sweetSpot{150 + any(3850)},
                .model = static_cast<Model>(any(Amp::modelCount - 1))};
            Amounts amounts{};
            const bool isUsed = dice() % 3 != 0;
            for (HeardValue& amount : amounts)
                amount.now = isUsed && dice() % 2 == 0 ? any(100) / 100 : 0.0f;
            const bool leaves = dice() % 4 == 0;
            const int next = std::min(tracks.frames, done + 1 + static_cast<int>(dice() % 3000));
            while (done < next) {
                const int frames = std::min(blockSize(), next - done);
                if (leaves)
                    effect.leave();
                else
                    effect.follow(settings, amounts);
                effect.letThrough(tracks.part(done, frames));
                done += frames;
            }
        }
        return tracks.everything();
    };
    const Sound inLargeBlocks = soundIn([] { return 4096; });
    CHECK(inLargeBlocks == soundIn([] { return 1; }));
    CHECK(inLargeBlocks == soundIn([dice = std::mt19937(5)]() mutable { return 1 + static_cast<int>(dice() % 700); }));
}

TEST_CASE("the amps take no memory on the sound thread")
{
    AmpEffect effect(usualRate);
    Tracks tracks(4800);
    tracks.fillWithNoise(0.3f);
    const TrackBlocks blocks = tracks.blocks();
    const std::size_t before = allocationsOnThisThread();
    effect.follow(Settings{}, allTracks(0.5f));
    effect.letThrough(blocks);
    effect.follow(Settings{.gain{100}, .treble{0}, .model = Model::acoustic, .box = Box::wall, .mic = Mic::farRim},
        allTracks(all));
    effect.letThrough(blocks);
    effect.follow(Settings{.gain{80}, .model = Model::britishCrunch, .box = Box::direct, .mic = Mic::nearRim},
        allTracks(all));
    effect.letThrough(blocks);
    const AmpEffect copy = effect;
    effect.leave();
    effect.letThrough(blocks);
    CHECK(effect.isSilent());
    CHECK(allocationsOnThisThread() == before);
    CHECK_FALSE(copy.isSilent());
}

TEST_CASE("Standard Box and Near center Mic match the pre-change Amp reference bit for bit across all 8 models")
{
    struct Case {
        Model model;
        double rate;
        int gain;
        int bass;
        int mid;
        int treble;
        int sweetSpot;
        int volume;
        float amount;
    };
    constexpr std::array<Case, 12> cases{{
        {Model::britishCrunch, 44100.0, 50, 50, 50, 50, 525, 0, 1.0f},
        {Model::acoustic, 48000.0, 65, 60, 40, 70, 800, 4, 0.75f},
        {Model::americanClean, 48000.0, 35, 55, 45, 65, 525, -4, 1.0f},
        {Model::americanTweed, 44100.0, 70, 65, 60, 45, 650, 2, 0.6f},
        {Model::britishChime, 88200.0, 60, 45, 55, 75, 1100, -2, 1.0f},
        {Model::metal, 96000.0, 90, 60, 35, 70, 400, -6, 0.85f},
        {Model::bass, 48000.0, 55, 80, 45, 30, 300, 6, 1.0f},
        {Model::tinyRadio, 192000.0, 75, 25, 85, 40, 1500, -8, 0.5f},
        {Model::britishCrunch, 96000.0, 100, 75, 20, 80, 2200, 12, 0.4f},
        {Model::metal, 44100.0, 0, 50, 50, 50, 525, 0, 1.0f},
        {Model::acoustic, 192000.0, 100, 40, 60, 50, 525, 0, 1.0f},
        {Model::bass, 88200.0, 85, 70, 50, 60, 525, -10, 0.9f},
    }};
    constexpr int frames = 1536;
    constexpr int block = 128;
    for (const Case& item : cases) {
        CAPTURE(static_cast<int>(item.model));
        CAPTURE(item.rate);
        Tracks actual(frames);
        Tracks expected(frames);
        for (std::size_t track = 0; track < trackCount; ++track) {
            const auto left = actual.left(track);
            const auto right = actual.right(track);
            for (int frame = 0; frame < frames; ++frame) {
                const auto place = static_cast<std::size_t>(frame);
                const std::uint64_t seed = (static_cast<std::uint64_t>(item.model) << 48)
                    | (static_cast<std::uint64_t>(track) << 40) | (static_cast<std::uint64_t>(frame) << 8);
                left[place] = fullLevel * integerNoise(seed ^ 0xA5A5A5A5ULL);
                right[place] = fullLevel * integerNoise(seed ^ 0x5A5A5A5AULL);
            }
            std::ranges::copy(left, expected.left(track).begin());
            std::ranges::copy(right, expected.right(track).begin());
        }

        AmpEffect effect(item.rate);
        pre_cab_mic::ReferenceAmpEffect reference(item.rate);
        const HeardAmp settings = asHeard(Amp{.gain = AmpGain{item.gain},
            .bass = AmpBass{item.bass},
            .mid = AmpMid{item.mid},
            .treble = AmpTreble{item.treble},
            .volume = AmpVolume{item.volume},
            .sweetSpot = AmpSweetSpot{item.sweetSpot},
            .model = item.model,
            .box = Box::standard,
            .mic = Mic::nearCenter});
        const Amounts amounts = allTracks(item.amount);
        for (int start = 0; start < frames; start += block) {
            const int count = std::min(block, frames - start);
            effect.follow(settings, amounts);
            reference.follow(settings, amounts);
            effect.letThrough(actual.part(start, count));
            reference.letThrough(expected.part(start, count));
        }

        const Sound actualOut = actual.everything();
        const Sound expectedOut = expected.everything();
        REQUIRE(actualOut.size() == expectedOut.size());
        std::size_t differingBits = 0;
        for (std::size_t sample = 0; sample < actualOut.size(); ++sample) {
            std::uint32_t actualBits = 0;
            std::uint32_t expectedBits = 0;
            std::memcpy(&actualBits, &actualOut[sample], sizeof(actualBits));
            std::memcpy(&expectedBits, &expectedOut[sample], sizeof(expectedBits));
            if (actualBits != expectedBits)
                ++differingBits;
        }
        CHECK(differingBits == 0);
    }
}

TEST_CASE("all 5 Box voicings and all 4 Mic voicings produce distinct frequency responses across sample rates")
{
    for (const double rate : {44100.0, 48000.0, 96000.0, 192000.0}) {
        CAPTURE(rate);
        const int stretch = static_cast<int>(rate / 100);
        const auto levelAt = [&](int hundreds, Box box, Mic mic) {
            const Sound note = tone(Wave::sine, hundreds, stretch, -40);
            return loudnessOf(afterwards(note, {.gain{0}, .box = box, .mic = mic}, all, rate));
        };

        // Box voicings:
        const double std100 = levelAt(1, Box::standard, Mic::nearCenter);
        const double small100 = levelAt(1, Box::smallBox, Mic::nearCenter);
        const double open100 = levelAt(1, Box::open, Mic::nearCenter);
        const double wall100 = levelAt(1, Box::wall, Mic::nearCenter);
        const double std800 = levelAt(8, Box::standard, Mic::nearCenter);
        const double small800 = levelAt(8, Box::smallBox, Mic::nearCenter);
        const double wall800 = levelAt(8, Box::wall, Mic::nearCenter);
        const double std5500 = levelAt(55, Box::standard, Mic::nearCenter);
        const double open5500 = levelAt(55, Box::open, Mic::nearCenter);
        const double wall5500 = levelAt(55, Box::wall, Mic::nearCenter);
        const double direct100 = levelAt(1, Box::direct, Mic::nearCenter);
        const double direct1000 = levelAt(10, Box::direct, Mic::nearCenter);
        const double direct9000 = levelAt(90, Box::direct, Mic::nearCenter);
        const double std9000 = levelAt(90, Box::standard, Mic::nearCenter);

        CHECK(small100 < std100 - 6.0);   // Small: tighter low end.
        CHECK(small800 > std800 + 3.0);   // Small: boxy woody midrange.
        CHECK(open100 < std100 - 3.0);    // Open: lighter sub-bass than Standard.
        CHECK(open100 > small100 + 2.0);  // Open: fuller low end than Small.
        CHECK(open5500 > std5500 + 5.0);  // Open: airier natural presence.
        CHECK(wall100 > std100 + 1.5);    // Wall: deep closed-back weight.
        CHECK(wall800 < std800 - 4.0);    // Wall: smooth upper-mid scoop.
        CHECK(wall5500 < std5500 - 3.0);  // Wall: thick closed-back top rolloff.
        CHECK(direct9000 > std9000 + 15.0); // Direct: cabinet rolloff bypassed.
        // Direct keeps the speaker stage flat relative to the tube chain across lows/mids/highs.
        CHECK(std::abs((direct9000 - direct1000) - (std9000 - levelAt(10, Box::standard, Mic::nearCenter))) > 15.0);
        CHECK(std::abs(direct100 - direct1000) < 12.0);

        // Mic voicings (all tested on Direct so the mic curve itself is measured cleanly):
        const double nc100 = levelAt(1, Box::direct, Mic::nearCenter);
        const double nr100 = levelAt(1, Box::direct, Mic::nearRim);
        const double fc100 = levelAt(1, Box::direct, Mic::farCenter);
        const double fr100 = levelAt(1, Box::direct, Mic::farRim);
        const double nc1500 = levelAt(15, Box::direct, Mic::nearCenter);
        const double fc1500 = levelAt(15, Box::direct, Mic::farCenter);
        const double nc4000 = levelAt(40, Box::direct, Mic::nearCenter);
        const double nr4000 = levelAt(40, Box::direct, Mic::nearRim);
        const double fc4000 = levelAt(40, Box::direct, Mic::farCenter);
        const double fr4000 = levelAt(40, Box::direct, Mic::farRim);

        CHECK(nr4000 < nc4000 - 5.0); // Near rim: darker highs.
        CHECK(nr100 > fc100 + 2.0);   // Near rim keeps more proximity bass than Far center.
        CHECK(fc100 < nc100 - 2.5);   // Far center: gentler proximity bass.
        CHECK(fc1500 > nc1500 + 2.0); // Far center: more open upper-mid balance.
        CHECK(fc4000 > nr4000 + 6.0); // Far center stays on-axis/clear vs Near rim.
        CHECK(fr100 < nc100 - 1.5);   // Far rim: stepped back, less proximity bass.
        CHECK(fr4000 < nr4000 - 1.0); // Far rim: softest, roundest tone.
        CHECK(fr4000 < nc4000 - 7.0);
    }
}

TEST_CASE("Box and Mic work across all 8 amp models with no DC offset and rough loudness matching")
{
    const Sound riff = tone(Wave::saw, 2, 480, -8, 40);
    for (const Model model : {Model::britishCrunch, Model::acoustic, Model::americanClean, Model::americanTweed,
             Model::britishChime, Model::metal, Model::bass, Model::tinyRadio}) {
        CAPTURE(static_cast<int>(model));
        const Sound baseline = afterwards(riff, {.gain{65}, .model = model, .box = Box::standard, .mic = Mic::nearCenter});
        for (const Box box : {Box::smallBox, Box::open, Box::wall, Box::direct}) {
            CAPTURE(static_cast<int>(box));
            const Sound out = afterwards(riff, {.gain{65}, .model = model, .box = box, .mic = Mic::nearCenter});
            CHECK(out != baseline);
            CHECK(loudest(out) < 32.0f * fullLevel);
        }
        for (const Mic mic : {Mic::nearRim, Mic::farCenter, Mic::farRim}) {
            CAPTURE(static_cast<int>(mic));
            const Sound out = afterwards(riff, {.gain{65}, .model = model, .box = Box::standard, .mic = mic});
            CHECK(out != baseline);
            CHECK(loudest(out) < 32.0f * fullLevel);
        }
        // Direct bypasses the speaker HPF, so its DC blocker must still suppress asymmetric tube DC below -80 dB.
        const Sound directDc = afterwards(
            tone(Wave::saw, 1, 480, 0, 200), {.gain{80}, .model = model, .box = Box::direct, .mic = Mic::nearCenter});
        CHECK(inDecibels(std::abs(tonesOf(directDc, 480)[0]) / fullLevel) < -80);
    }

    // Rough loudness matching on British crunch across all 5 Boxes and all 4 Mics.
    const double baseLoud = loudnessOf(afterwards(riff, {.gain{65}}));
    for (const Box box : {Box::smallBox, Box::open, Box::wall, Box::direct}) {
        CAPTURE(static_cast<int>(box));
        const double diff = loudnessOf(afterwards(riff, {.gain{65}, .box = box})) - baseLoud;
        CHECK(std::abs(diff) < 3.0);
    }
    for (const Mic mic : {Mic::nearRim, Mic::farCenter, Mic::farRim}) {
        CAPTURE(static_cast<int>(mic));
        const double diff = loudnessOf(afterwards(riff, {.gain{65}, .mic = mic})) - baseLoud;
        CHECK(std::abs(diff) < 3.0);
    }
}

TEST_CASE("Box and Mic add zero extra latency across all sample rates")
{
    for (const double rate : {44100.0, 48000.0, 88200.0, 96000.0, 192000.0}) {
        CAPTURE(rate);
        const Sound step(static_cast<std::size_t>(rate / 20), 0.5f * fullLevel);
        const auto measure = [&](Box box, Mic mic) {
            const Sound out = afterwards(step, {.gain{50}, .box = box, .mic = mic}, all, rate);
            const auto firstNonZero = std::ranges::find_if(out, [](float s) { return std::abs(s) > 0.0f; });
            const float threshold = 0.05f * loudest(out);
            const auto firstHeard = std::ranges::find_if(out, [=](float s) { return std::abs(s) > threshold; });
            return std::pair{static_cast<int>(firstNonZero - out.begin()),
                static_cast<double>(firstHeard - out.begin()) / rate};
        };
        const auto [baselineFirst, baselineLate] = measure(Box::standard, Mic::nearCenter);
        CHECK(baselineLate < 0.00025);
        for (const Box box : {Box::standard, Box::smallBox, Box::open, Box::wall, Box::direct}) {
            for (const Mic mic : {Mic::nearCenter, Mic::nearRim, Mic::farCenter, Mic::farRim}) {
                CAPTURE(static_cast<int>(box));
                CAPTURE(static_cast<int>(mic));
                const auto [first, late] = measure(box, mic);
                // Minimum-phase filters add 0 samples of delay: first nonzero sample matches exactly and rise stays < 0.25 ms.
                CHECK(first == baselineFirst);
                CHECK(late < 0.00025);
            }
        }
    }
}

TEST_CASE("switching Box and Mic while playing crossfades without clicks across 44.1 to 192 kHz")
{
    for (const double rate : {44100.0, 48000.0, 88200.0, 96000.0, 192000.0}) {
        CAPTURE(rate);
        const int stretch = static_cast<int>(rate / 100);
        const Sound sound = tone(Wave::sine, 1, stretch, -6, 40);
        const int switchAt = static_cast<int>(rate * 0.1);
        const int block = std::max(1, static_cast<int>(rate / 400));

        const std::vector<std::pair<Settings, Settings>> transitions{
            {{.gain{75}, .box = Box::standard}, {.gain{75}, .box = Box::wall}},
            {{.gain{75}, .box = Box::wall}, {.gain{75}, .box = Box::smallBox}},
            {{.gain{75}, .box = Box::smallBox}, {.gain{75}, .box = Box::direct}},
            {{.gain{75}, .box = Box::direct}, {.gain{75}, .box = Box::open}},
            {{.gain{75}, .mic = Mic::nearCenter}, {.gain{75}, .mic = Mic::farRim}},
            {{.gain{75}, .mic = Mic::farCenter}, {.gain{75}, .mic = Mic::nearRim}},
            {{.gain{75}, .model = Model::metal, .box = Box::wall, .mic = Mic::nearCenter},
                {.gain{75}, .model = Model::britishChime, .box = Box::open, .mic = Mic::farRim}},
        };

        for (std::size_t idx = 0; idx < transitions.size(); ++idx) {
            CAPTURE(idx);
            const auto& [before, after] = transitions[idx];
            AmpEffect effect(rate);
            Tracks tracks(static_cast<int>(sound.size()));
            tracks.put(0, sound);
            run(effect, tracks, [&](int frame) { effect.follow(frame < switchAt ? before : after, allTracks(all)); },
                block);
            const std::span<const float> out = tracks.left(0);
            const auto preLen = static_cast<std::size_t>(rate * 0.02);
            const auto preStart = static_cast<std::size_t>(rate * 0.06);
            const auto windowLen = static_cast<std::size_t>(rate * 0.10);
            const float usualCorner = std::max(sharpest(out.subspan(preStart, preLen)), sharpest(out.last(preLen)));
            const float cornerWithin = sharpest(out.subspan(static_cast<std::size_t>(switchAt - block), windowLen));
            CHECK(cornerWithin < 1.5f * usualCorner + 0.004f * fullLevel);
        }

        // Rapid double switch within one 20 ms fade settles cleanly to the final choice with no click.
        AmpEffect rapid(rate);
        Tracks tracks(static_cast<int>(sound.size()));
        tracks.put(0, sound);
        run(rapid, tracks,
            [&](int frame) {
                const Settings target = frame < switchAt
                    ? Settings{.gain{70}, .box = Box::standard, .mic = Mic::nearCenter}
                    : frame < switchAt + static_cast<int>(rate * 0.005)
                    ? Settings{.gain{70}, .box = Box::wall, .mic = Mic::nearRim}
                    : Settings{.gain{70}, .box = Box::smallBox, .mic = Mic::farRim};
                rapid.follow(target, allTracks(all));
            },
            block);
        const Sound steady = afterwards(sound, {.gain{70}, .box = Box::smallBox, .mic = Mic::farRim}, all, rate);
        const auto tail = static_cast<std::size_t>(rate * 0.05);
        double maxDiff = 0;
        for (std::size_t i = sound.size() - tail; i < sound.size(); ++i)
            maxDiff = std::max(maxDiff, std::abs(static_cast<double>(tracks.left(0)[i]) - steady[i]));
        CHECK(maxDiff < 0.001 * loudest(steady));
    }
}
