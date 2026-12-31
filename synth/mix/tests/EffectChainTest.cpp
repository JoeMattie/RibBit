#include "synth/mix/EffectChain.h"

#include "synth/mix/Limiter.h"
#include "synth/mix/ShortFade.h"
#include "tests/support/AllocationCount.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <numbers>
#include <utility>
#include <vector>

using namespace iconsequence;

namespace {

constexpr double sampleRate = 48000;
constexpr int step = 6000;
constexpr float zeroDecibels = 0.8f;
constexpr int longestBlock = 128;

constexpr Delay oneStep{.left = EchoSteps{1},
                        .right = EchoSteps{1},
                        .repeats = Repeats{0},
                        .highCut = HighCut{HighCut::highest},
                        .volume = Volume{100}};
constexpr TrackFilter onlyHigh{.type = TrackFilter::Type::high, .cutoff = Cutoff{2000}};
constexpr Compressor strong{.threshold = CompressorThreshold{-30}, .ratio = CompressorRatio{CompressorRatio::highest}};
constexpr TubeDrive dirty{.drive = TubeDriveAmount{80}};
constexpr Amp cranked{.gain = AmpGain{80}};
constexpr Fuzz torn{.drive = FuzzDrive{80}, .fuzz = FuzzAmount{60}};
constexpr Gate atHalf{.threshold = GateThreshold{-6}, .hold = GateHold{GateHold::lowest}}; ///< Opens over about 0.4.
constexpr Tremolo swaying{.steps = TremoloSteps{1}, .depth = TremoloDepth{100}, .shape = TremoloShape{100}};
constexpr Crusher rough{.bits = CrusherBits{2}, .rate = CrusherRate{3000}};
constexpr Crusher smallSteps{.bits = CrusherBits{8}, .rate = CrusherRate{8000}}; ///< With large ones, each is an edge.
constexpr Maximizer calm{.loudness = MaximizerLoudness{0}}; ///< Lets everything here pass as it is, but late.
constexpr Maximizer raised{.loudness = MaximizerLoudness{24}};
constexpr int late = 144; ///< Each Maximizer, and 3 ms.

template <typename Kind>
Effect switchedOff(Kind effect)
{
    effect.isOn = false;
    return effect;
}

using Sound = std::vector<float>;

Sound steady(int frames, float level = 0.5f)
{
    return Sound(static_cast<std::size_t>(frames), level);
}

Sound tone(int frames, float level = 0.5f)
{
    Sound sound;
    for (int frame = 0; frame < frames; ++frame)
        sound.push_back(level * static_cast<float>(std::sin(2 * std::numbers::pi * 220 * frame / sampleRate)));
    return sound;
}

struct Chain {
    explicit Chain(const MasterPlaces& wanted) : effects(wanted) { ends.prepare(shortFadeFrames(sampleRate)); }

    /// What comes out on the left side. The right one gets half as much. No new sound comes from the song before.
    Sound play(Sound left, int blockFrames = longestBlock)
    {
        chain.makeRoomFor(effects);
        Sound right = left;
        for (float& sample : right)
            sample /= 2;
        const StereoBlock all{left, right};
        Sound leftBefore = steady(all.frames(), 0);
        Sound rightBefore = leftBefore;
        const StereoBlock songBefore{leftBefore, rightBefore};
        const std::size_t before = allocationsOnThisThread();
        for (int start = 0; start < all.frames(); start += blockFrames) {
            const int frames = std::min(blockFrames, all.frames() - start);
            const StereoBlock block = all.part(start, frames);
            chain.letThrough(block, chainOf(effects), step, std::nullopt, onScreen);
            chain.letThroughOfSongBefore(songBefore.part(start, frames));
            add(block, songBefore.part(start, frames));
            ends.addTo(block);
        }
        CHECK(allocationsOnThisThread() == before);
        return left;
    }

    /// `soundThatEnds` is how loud what goes in was until now, if that ends too.
    void end(float soundThatEnds = 0)
    {
        finish(soundThatEnds, [this](auto... last) { return chain.end(last...); });
    }
    void leaveSong(float soundThatEnds = 0, float gain = 1)
    {
        finish(soundThatEnds, [this, gain](auto... last) { return chain.leaveSong(last..., gain); });
    }

    MasterPlaces effects;
    EffectsOnScreen onScreen;
    EffectChain chain{sampleRate, longestBlock, zeroDecibels};
    Leftovers ends;

private:
    template <typename Ending>
    void finish(float soundThatEnds, const Ending& carryOut)
    {
        Sound left = steady(shortFadeFrames(sampleRate), soundThatEnds);
        Sound right = left;
        const StereoBlock last{left, right};
        fadeOut(last);
        const std::size_t before = allocationsOnThisThread();
        if (carryOut(last, soundThatEnds != 0))
            add(ends.roomForAnother(), last);
        CHECK(allocationsOnThisThread() == before);
    }
};

float steepest(const Sound& sound)
{
    float most = 0;
    for (std::size_t frame = 1; frame < sound.size(); ++frame)
        most = std::max(most, std::abs(sound[frame] - sound[frame - 1]));
    return most;
}

float loudest(const Sound& sound)
{
    float most = 0;
    for (const float sample : sound)
        most = std::max(most, std::abs(sample));
    return most;
}

Sound comingLate(Sound sound, int frames = late)
{
    sound.insert(sound.begin(), static_cast<std::size_t>(frames), 0);
    sound.resize(sound.size() - static_cast<std::size_t>(frames));
    return sound;
}

/// What an effect by itself makes of the sound, as loud as 0 dB is here.
template <typename Changing, typename Settings>
Sound through(Changing effect, const Settings& settings, Sound left)
{
    std::array<HeardValue, trackCount> amounts;
    amounts[0] = {1};
    Sound right = left;
    for (float& sample : right)
        sample /= 2;
    TrackBlocks tracks;
    tracks[0] = {left, right};
    effect.follow(asHeard(settings), amounts);
    effect.letThrough(tracks);
    return left;
}

Sound filtered(Sound sound)
{
    return through(FilterEffect(sampleRate), onlyHigh, std::move(sound));
}

Sound squashed(Sound sound)
{
    return through(CompressorEffect(sampleRate, zeroDecibels), strong, std::move(sound));
}

} // namespace

TEST_CASE("a chain without effects changes no sample")
{
    Chain chain({});
    CHECK((chain.play(tone(step)) == tone(step)));
    CHECK(chain.chain.isAtRest());
    chain.effects = {switchedOff(oneStep), switchedOff(onlyHigh), switchedOff(strong), switchedOff(Reverb{})};
    chain.leaveSong();
    CHECK((chain.play(tone(step)) == tone(step)));
    CHECK(chain.chain.isAtRest());
}

TEST_CASE("the sound goes through all places, from the first to the last")
{
    const Sound sound = tone(step);
    const Sound filterFirst = squashed(filtered(sound));
    const Sound filterLast = filtered(squashed(sound));
    REQUIRE((filterFirst != filterLast));
    CHECK((Chain({onlyHigh, strong}).play(sound) == filterFirst));
    CHECK((Chain({NoEffect{}, onlyHigh, NoEffect{}, strong}).play(sound) == filterFirst));
    CHECK((Chain({NoEffect{}, NoEffect{}, strong, onlyHigh}).play(sound) == filterLast));
}

TEST_CASE("the sound goes through eight effects on Master, one after the other")
{
    using Sides = std::array<Sound, 2>;
    const auto playedThrough = [](const MasterPlaces& effects, Sides sides) {
        EffectChain chain(sampleRate, 2 * step, zeroDecibels);
        chain.makeRoomFor(effects);
        chain.letThrough({sides[0], sides[1]}, chainOf(effects), step);
        return sides;
    };
    Eq louder;
    louder.bands[1].gain = EqGain{12};
    const MasterPlaces eight{strong, dirty, onlyHigh, Reverb{}, torn, oneStep, louder, raised};
    const Sides sound{tone(2 * step), tone(2 * step, 0.2f)};
    Sides oneByOne = sound;
    for (const Effect& effect : eight) {
        const Sides before = std::exchange(oneByOne, playedThrough({effect}, oneByOne));
        REQUIRE((oneByOne != before));
    }
    CHECK((playedThrough(eight, sound) == oneByOne));
}

TEST_CASE("a tube drive and a fuzz make the whole sound dirty, by the level that the chain has for 0 dB")
{
    const Sound sound = tone(step);
    const Sound driven = through(TubeDriveEffect(sampleRate, zeroDecibels), dirty, sound);
    REQUIRE((driven != through(TubeDriveEffect(sampleRate, zeroDecibels / 2), dirty, sound)));
    CHECK((Chain({dirty}).play(sound) == driven));
    const Sound fuzzy = through(FuzzEffect(sampleRate, zeroDecibels), torn, sound);
    REQUIRE((fuzzy != through(FuzzEffect(sampleRate, zeroDecibels / 2), torn, sound)));
    CHECK((Chain({torn}).play(sound) == fuzzy));
    CHECK((Chain({onlyHigh, dirty}).play(sound)
           == through(TubeDriveEffect(sampleRate, zeroDecibels), dirty, filtered(sound))));
}

TEST_CASE("the whole sound goes through an amp, by the level that the chain has for 0 dB")
{
    const Sound sound = tone(step);
    const Sound amped = through(AmpEffect(sampleRate, zeroDecibels), cranked, sound);
    REQUIRE((amped != through(AmpEffect(sampleRate, zeroDecibels / 2), cranked, sound)));
    CHECK((Chain({cranked}).play(sound) == amped));
    CHECK((Chain({onlyHigh, cranked}).play(sound)
           == through(AmpEffect(sampleRate, zeroDecibels), cranked, filtered(sound))));
}

TEST_CASE("a crusher makes the whole sound rough, by the level that the chain has for 0 dB")
{
    const Sound sound = tone(step);
    const Sound crushed = through(CrusherEffect(sampleRate, zeroDecibels), rough, sound);
    REQUIRE((crushed != through(CrusherEffect(sampleRate, zeroDecibels / 2), rough, sound)));
    CHECK((Chain({rough}).play(sound) == crushed));
    CHECK((Chain({rough, onlyHigh}).play(sound) == filtered(crushed)));
}

TEST_CASE("a gate opens and shuts for the whole sound, by the level that the chain has for 0 dB")
{
    Sound sound = tone(step);
    const Sound quiet = tone(step, 0.1f);
    sound.insert(sound.end(), quiet.begin(), quiet.end());
    const Sound gated = through(GateEffect(sampleRate, zeroDecibels), atHalf, sound);
    REQUIRE(loudest(gated) == loudest(sound));
    REQUIRE(gated.back() == 0);
    REQUIRE((gated != through(GateEffect(sampleRate), atHalf, sound))); // As on a track, where 0 dB is lower.
    CHECK((Chain({atHalf}).play(sound) == gated));
    CHECK((Chain({NoEffect{}, atHalf, onlyHigh}).play(sound) == filtered(gated)));
}

TEST_CASE("a delay and a reverb leave the sound as it is and add to it, and the places after them change all of it")
{
    const Sound sound = tone(3 * step);
    const Sound withEchoes = Chain({oneStep}).play(sound);
    const Sound echoes = [&] {
        Sound rest = withEchoes;
        for (std::size_t frame = 0; frame < rest.size(); ++frame)
            rest[frame] -= sound[frame];
        return rest;
    }();
    CHECK(loudest({echoes.begin(), echoes.begin() + step}) == 0);
    CHECK(loudest({echoes.begin() + step, echoes.end()}) > 0.3f);
    CHECK((Chain({oneStep, strong}).play(sound) == squashed(withEchoes)));

    const Sound withRoom = Chain({Reverb{.gap = ReverbGap{100}}}).play(sound);
    CHECK((Sound(withRoom.begin(), withRoom.begin() + 4000) == Sound(sound.begin(), sound.begin() + 4000)));
    CHECK((withRoom != sound));
    CHECK((Chain({Reverb{.gap = ReverbGap{100}}, onlyHigh}).play(sound) == filtered(withRoom)));
}

TEST_CASE("both sides go through")
{
    EffectChain chain(sampleRate, longestBlock, zeroDecibels);
    const MasterPlaces onlyLow{TrackFilter{.type = TrackFilter::Type::low, .cutoff = Cutoff{100}}};
    Sound left = steady(longestBlock, 0);
    Sound right = tone(longestBlock);
    chain.letThrough({left, right}, chainOf(onlyLow), step);
    CHECK((left == steady(longestBlock, 0)));
    CHECK((right != tone(longestBlock)));
}

TEST_CASE("0 dB of a compressor is the level that the chain has for it")
{
    const auto levelAfter = [](float decibels) {
        Chain chain({Compressor{.threshold = CompressorThreshold{-12},
                                .ratio = CompressorRatio{4}, // 2:1
                                .gain = CompressorGain{0}}});
        return chain.play(steady(8 * step, zeroDecibels * std::pow(10.0f, decibels / 20))).back();
    };
    CHECK(levelAfter(-13) == doctest::Approx(zeroDecibels * std::pow(10.0f, -13.0f / 20)).epsilon(0.00001));
    CHECK(levelAfter(-4) == doctest::Approx(zeroDecibels * std::pow(10.0f, -8.0f / 20)).epsilon(0.002));
}

TEST_CASE("the screen gets what the effects do, in the places after those of the rack, and changes nothing")
{
    const MasterPlaces effects{strong, Eq{}, Reverb{}, Compressor{.threshold = CompressorThreshold{-12}}};
    const Sound loud = steady(2 * step, zeroDecibels);
    Chain unseen(effects), seen(effects);
    WatchedPlaces compressors, reverbs;
    WatchedSounds sounds;
    WatchedSound& sound = sounds.inLargeView;
    WatchedCompressor compressor;
    compressor.prepare(sampleRate);
    compressors.watch(true);
    reverbs.watch(true);
    sound.watch(effectPlaceCount + 1);
    compressor.watch(effectPlaceCount);
    seen.onScreen = {.sounds = &sounds, .compressors = &compressors, .compressor = &compressor, .reverbs = &reverbs};
    CHECK((seen.play(loud) == unseen.play(loud)));

    const SquashOfPlaces squash = compressors.take();
    CHECK(squash[effectPlaceCount] > 20);
    CHECK(squash[effectPlaceCount + 3] > 0);
    CHECK(std::ranges::count(squash, 0.0f) == allEffectPlaceCount - 2);
    const LoudnessOfPlaces loudness = reverbs.take();
    CHECK(loudness[effectPlaceCount + 2] > 0);
    CHECK(std::ranges::count(loudness, 0.0f) == allEffectPlaceCount - 1);
    const auto pieces = compressor.takeNew();
    REQUIRE_FALSE(pieces.empty());
    CHECK(pieces.back().before == doctest::Approx(1).epsilon(0.01));
    REQUIRE(sound.framesHeard() == loud.size());
    Sound left(256), right(256);
    sound.copyNewest({left, right});
    CHECK(left.back() == squashed(loud).back());

    std::get<Compressor>(seen.effects[0]).isOn = false;
    std::get<Reverb>(seen.effects[2]).isOn = false;
    seen.play(steady(longestBlock, zeroDecibels));
    CHECK(compressors.take()[effectPlaceCount] == 0);
    CHECK(reverbs.take() == LoudnessOfPlaces{}); // Although it still rings out.
}

TEST_CASE("the screen gets how far a gate is open, which changes no sound, and nothing while it is off")
{
    WatchedPlaces gates;
    gates.watch(true);
    Chain unseen({NoEffect{}, Gate{.threshold = GateThreshold{-6}, .attack = GateAttack{100}}}), seen(unseen.effects);
    seen.onScreen.gates = &gates;
    const Sound loud = steady(2400); // 50 ms.
    CHECK((seen.play(loud) == unseen.play(loud)));
    const OpeningOfPlaces openings = gates.take();
    CHECK(openings[effectPlaceCount + 1] == doctest::Approx(0.5).epsilon(0.01));
    CHECK(std::ranges::count(openings, 0.0f) == allEffectPlaceCount - 1);

    std::get<Gate>(seen.effects[1]).isOn = false;
    seen.play(steady(longestBlock));
    CHECK(gates.take() == OpeningOfPlaces{});
}

TEST_CASE("watching Ring mod reports its input until bypass and leaves the sound alone")
{
    WatchedPlaces loudness;
    loudness.watch(true);
    Chain unseen({RingMod{}}), seen(unseen.effects);
    seen.onScreen.loudnessIn = &loudness;
    const Sound loud = steady(longestBlock, zeroDecibels / 2);
    CHECK((seen.play(loud) == unseen.play(loud)));
    CHECK(loudness.take()[effectPlaceCount] == doctest::Approx(0.5));

    std::get<RingMod>(seen.effects[0]).isOn = false;
    seen.play(loud);
    CHECK(loudness.take() == LoudnessIntoPlaces{});
}

TEST_CASE_TEMPLATE("watching the input peak of Chorus or Crusher leaves the sound alone", Pedal, Chorus, Crusher)
{
    WatchedPlaces loudness;
    loudness.watch(true);
    Chain unseen({strong, Pedal{}}), seen(unseen.effects);
    seen.onScreen.loudnessIn = &loudness;
    const Sound loud = steady(longestBlock, zeroDecibels / 2);
    CHECK((seen.play(loud) == unseen.play(loud)));
    const Sound goingIn = Chain({strong}).play(loud);
    LoudnessIntoPlaces expected{};
    expected[effectPlaceCount + 1] = *std::ranges::max_element(goingIn) / zeroDecibels;
    CHECK(loudness.take() == expected);

    std::get<Pedal>(seen.effects[1]).isOn = false;
    seen.play(loud);
    CHECK(loudness.take() == LoudnessIntoPlaces{});
}

TEST_CASE("the screen gets how loud the sound is that goes into a Tube drive, which changes no sound")
{
    WatchedPlaces loudness;
    loudness.watch(true);
    Chain unseen({strong, dirty}), seen(unseen.effects);
    seen.onScreen.loudnessIn = &loudness;
    const Sound loud = steady(longestBlock, zeroDecibels / 2);
    CHECK((seen.play(loud) == unseen.play(loud)));
    const Sound goingIn = Chain({strong}).play(loud);
    LoudnessIntoPlaces expected{};
    expected[effectPlaceCount + 1] = *std::ranges::max_element(goingIn) / zeroDecibels;
    CHECK(loudness.take() == expected);

    std::get<TubeDrive>(seen.effects[1]).isOn = false;
    seen.play(loud);
    CHECK(loudness.take() == LoudnessIntoPlaces{});

    // Intake-flap loudness driver continues reporting identically across Tape, Transistor, and Clean bass.
    for (const TubeDrive::Mode mode : {TubeDrive::Mode::tube, TubeDrive::Mode::tape, TubeDrive::Mode::transistor}) {
        CAPTURE(static_cast<int>(mode));
        TubeDrive variant = dirty;
        variant.mode = mode;
        variant.cleanBass = TubeDriveBass{150};
        Chain variantChain({strong, variant});
        variantChain.onScreen.loudnessIn = &loudness;
        variantChain.play(loud);
        CHECK(loudness.take() == expected);
    }
}

TEST_CASE("the screen gets how loud each side of the sound is that goes into a delay, which changes no sound")
{
    WatchedDelays delays;
    delays.watch(true);
    Chain unseen({Reverb{}, NoEffect{}, oneStep}), seen(unseen.effects);
    seen.onScreen.delays = &delays;
    const Sound loud = steady(longestBlock, zeroDecibels / 2); // It is over before the reverb begins.
    CHECK((seen.play(loud) == unseen.play(loud)));
    LoudnessIntoDelays expected{};
    expected.left[effectPlaceCount + 2] = 0.5f;
    expected.right[effectPlaceCount + 2] = 0.25f;
    CHECK(delays.take() == expected);

    std::get<Delay>(seen.effects[2]).isOn = false;
    seen.play(steady(step));
    delays.take();
    seen.play(steady(longestBlock));
    CHECK(delays.take() == LoudnessIntoDelays{});

    std::get<Delay>(seen.effects[2]) = Delay{.duck = DuckAmount{60}};
    seen.play(steady(step));
    CHECK(delays.take().heldBack[effectPlaceCount + 2] == doctest::Approx(0.6).epsilon(0.01));
}

TEST_CASE("the screen gets what comes out of a filter, too, and only while that one is watched")
{
    const MasterPlaces effects{strong, onlyHigh};
    Chain unseen(effects), seen(effects);
    WatchedSounds sounds;
    WatchedSound& sound = sounds.inLargeView;
    seen.onScreen.sounds = &sounds;
    sound.watch(effectPlaceCount + 1);
    const Sound heard = seen.play(tone(step));
    CHECK((heard == unseen.play(tone(step))));
    CHECK(loudest(heard) > 0.0001f);
    REQUIRE(sound.framesHeard() == heard.size());
    Sound left(heard.size()), right(left);
    sound.copyNewest({left, right});
    CHECK((left == heard));

    sound.watch(1); // One in the rack.
    seen.play(tone(step));
    CHECK(sound.framesHeard() == heard.size());
}

TEST_CASE("the screen gets only the new effect as EQ, pumper, filter and Fuzz replace one another")
{
    WatchedSounds sounds;
    WatchedSound& sound = sounds.inLargeView;
    sound.watch(effectPlaceCount);
    Chain chain({Eq{}}), unseen({Eq{}});
    chain.onScreen.sounds = &sounds;
    std::uint64_t played = 0;
    for (const Effect& next :
        {Effect{Eq{}}, Effect{Pumper{}}, Effect{onlyHigh}, Effect{torn}, Effect{Pumper{}}, Effect{Eq{}}}) {
        chain.effects[0] = unseen.effects[0] = next;
        const Sound heard = chain.play(tone(step));
        CHECK((heard == unseen.play(tone(step))));
        played += heard.size();
        CHECK(sound.framesHeard() == played); // For a moment, both sound.
        Sound left(256);
        Sound right(256);
        sound.copyNewest({left, right});
        CHECK((left == Sound(heard.end() - 256, heard.end())));
    }
}

TEST_CASE("the screen gets how loud a reverb is as a part of 0 dB")
{
    WatchedPlaces reverbs;
    reverbs.watch(true);
    Chain chain({Reverb{}});
    chain.onScreen.reverbs = &reverbs;
    Sound sound = steady(step, 0);
    sound.front() = 0.5f;
    const Sound result = chain.play(sound);
    const float echoes = loudest(Sound(result.begin() + 1, result.end()));
    REQUIRE(echoes > 0);
    // It is that of the louder side, and this is the left one.
    CHECK(reverbs.take()[effectPlaceCount] == doctest::Approx(echoes / zeroDecibels).epsilon(0.05));
}

TEST_CASE("Tiny speaker reports its output without changing the sound")
{
    WatchedPlaces screen;
    screen.watch(true);
    Chain seen({TinySpeaker{}}), unseen(seen.effects);
    seen.onScreen.reverbs = &screen;
    const auto input = tone(step);
    const auto output = seen.play(input);
    CHECK(output == unseen.play(input));
    REQUIRE(loudest(output) != doctest::Approx(loudest(input)));
    CHECK(screen.take()[effectPlaceCount] == doctest::Approx(loudest(output) / zeroDecibels));
    std::get<TinySpeaker>(seen.effects[0]).isOn = false;
    seen.play(input);
    CHECK(screen.take() == LoudnessOfPlaces{});
}

TEST_CASE("the screen gets how loud an amp is as a part of 0 dB, and nothing while it is off")
{
    WatchedPlaces reverbs;
    reverbs.watch(true);
    Chain chain({NoEffect{}, Amp{.gain = AmpGain{0}}});
    chain.onScreen.reverbs = &reverbs;
    const float most = loudest(chain.play(tone(step))); // It is that of the louder side, and this is the left one.
    const LoudnessOfPlaces loudness = reverbs.take();
    CHECK(loudness[effectPlaceCount + 1] == doctest::Approx(most / zeroDecibels));
    CHECK(std::ranges::count(loudness, 0.0f) == allEffectPlaceCount - 1);

    std::get<Amp>(chain.effects[1]).isOn = false;
    chain.play(tone(longestBlock));
    CHECK(reverbs.take() == LoudnessOfPlaces{});
}

TEST_CASE("the screen gets how loud it is what goes into one delay or reverb of Master, behind the places before it")
{
    const Sound loud = steady(step, zeroDecibels);
    const Sound goingIn = squashed(loud);
    for (const Effect& effect : {Effect{oneStep}, Effect{Reverb{}}}) {
        CAPTURE(effect.index());
        const MasterPlaces effects{strong, effect, oneStep};
        Chain unseen(effects), seen(effects);
        WatchedSends watched;
        watched.prepare(sampleRate);
        watched.watch(effectPlaceCount + 1);
        seen.onScreen.sends = &watched;
        CHECK((seen.play(loud) == unseen.play(loud)));
        const auto pieces = watched.takeNew();
        REQUIRE(pieces.size() == 25);
        constexpr int framesInPiece = step / 25;
        for (int piece = 0; piece < 25; ++piece) {
            CAPTURE(piece);
            const auto first = goingIn.begin() + piece * framesInPiece;
            const float loudestIn = loudest(Sound(first, first + framesInPiece));
            const SentPiece& shown = pieces[static_cast<std::size_t>(piece)];
            CHECK(shown.left == doctest::Approx(loudestIn / zeroDecibels));
            CHECK(shown.right == doctest::Approx(loudestIn / zeroDecibels / 2));
            CHECK(shown.stepSeconds == doctest::Approx(step / sampleRate));
        }

        watched.watch(1); // One in the rack.
        seen.play(loud);
        CHECK(watched.takeNew().empty());
    }
}

TEST_CASE("while a delay or a reverb of Master is off, silence goes to the screen, also when it has rung out")
{
    for (const Effect& effect : {Effect{switchedOff(oneStep)}, Effect{switchedOff(Reverb{})}}) {
        CAPTURE(effect.index());
        Chain unseen({effect}), seen({effect});
        WatchedSends watched;
        watched.prepare(sampleRate);
        watched.watch(effectPlaceCount);
        seen.onScreen.sends = &watched;
        const Sound loud = steady(step, zeroDecibels);
        CHECK((seen.play(loud) == unseen.play(loud)));
        CHECK(seen.chain.isSilent());
        constexpr SentPiece silence{.stepSeconds = static_cast<float>(step / sampleRate)};
        CHECK(watched.takeNew() == std::vector<SentPiece>(25, silence));
    }
}

TEST_CASE("nothing goes to the screen from a place of Master that no delay and no reverb is in")
{
    Chain chain({strong, onlyHigh, NoEffect{}, calm});
    WatchedSends watched;
    watched.prepare(sampleRate);
    chain.onScreen.sends = &watched;
    for (int place = 0; place < masterPlaceCount; ++place) {
        CAPTURE(place);
        watched.watch(effectPlaceCount + place);
        chain.play(steady(step));
        CHECK(watched.takeNew().empty());
    }
}

TEST_CASE("blocks of any size give the same sound")
{
    Eq eq;
    eq.bands[1].gain = EqGain{20};
    Effect first = eq;
    const auto playWith = [&](int blockFrames) {
        Chain chain({first, oneStep, raised, strong});
        Sound sound = chain.play(tone(step), blockFrames);
        const auto goOn = [&] {
            const Sound more = chain.play(tone(3000), blockFrames);
            sound.insert(sound.end(), more.begin(), more.end());
        };
        chain.effects[1] = onlyHigh;
        chain.effects[2] = Reverb{};
        goOn();
        chain.effects[2] = raised;
        goOn();
        chain.end(0.2f);
        chain.effects[3] = switchedOff(strong);
        goOn();
        chain.leaveSong(0.2f);
        chain.chain.startAfresh(false);
        goOn();
        return sound;
    };
    SUBCASE("with an EQ") {}
    SUBCASE("with a tube drive") { first = dirty; }
    SUBCASE("with an amp") { first = cranked; }
    SUBCASE("with a fuzz") { first = torn; }
    SUBCASE("with a gate") { first = atHalf; }
    SUBCASE("with a tremolo") { first = swaying; }
    SUBCASE("with a crusher") { first = rough; }
    const Sound whole = playWith(longestBlock);
    for (const int blockFrames : {1, 37, 100})
        CHECK((playWith(blockFrames) == whole));
}

TEST_CASE("an effect that is switched off takes no echoes in any more, and the last ones ring out")
{
    Chain chain({oneStep});
    chain.play(steady(2 * step));
    chain.effects[0] = switchedOff(oneStep);
    const Sound after = chain.play(steady(2 * step));
    CHECK(after[step - 10] == doctest::Approx(1));
    CHECK(after.back() == doctest::Approx(0.5));
    CHECK(steepest(after) < 0.005f);
    CHECK(chain.chain.isSilent());
}

TEST_CASE("nothing jumps when an effect comes, goes, is switched over or makes way for another one")
{
    Eq eq;
    eq.bands[0] = {.type = EqBand::Type::lowShelf, .frequency = EqFrequency{200}, .gain = EqGain{EqGain::lowest}};
    const std::vector<Effect> all{NoEffect{},
                                  oneStep,
                                  switchedOff(oneStep),
                                  Reverb{},
                                  switchedOff(Reverb{}),
                                  onlyHigh,
                                  switchedOff(onlyHigh),
                                  strong,
                                  switchedOff(strong),
                                  eq,
                                  switchedOff(eq),
                                  dirty,
                                  switchedOff(dirty),
                                  cranked,
                                  switchedOff(cranked),
                                  torn,
                                  switchedOff(torn),
                                  atHalf,
                                  switchedOff(atHalf),
                                  Gate{.threshold = GateThreshold{0}}, // Nothing here opens it.
                                  swaying,
                                  switchedOff(swaying),
                                  smallSteps,
                                  switchedOff(smallSteps),
                                  calm,
                                  raised,
                                  switchedOff(raised)};
    for (std::size_t before = 0; before < all.size(); ++before)
        for (std::size_t after = 0; after < all.size(); ++after) {
            CAPTURE(before);
            CAPTURE(after);
            Chain chain({NoEffect{}, all[before]});
            const Sound first = chain.play(steady(2 * step));
            chain.effects[1] = all[after];
            Sound second = chain.play(steady(step));
            second.insert(second.begin(), first.back());
            // Without an echo that may begin one step later, or the start of a reverb, which are no clicks.
            second.resize(1000);
            // A Fuzz makes one of its own edges where a level falls. In a tone of 220 Hz, each is four times as steep.
            const bool isTorn = std::holds_alternative<Fuzz>(all[before]) || std::holds_alternative<Fuzz>(all[after]);
            CHECK(steepest(second) < (isTorn ? 0.04f : 0.02f));
        }
}

TEST_CASE("an end fades the echoes in 5 ms and lets the sound go on")
{
    Chain chain({oneStep});
    chain.play(steady(2 * step));
    bool isSameSong = false;
    SUBCASE("in the same song")
    {
        chain.end();
        isSameSong = true;
    }
    SUBCASE("because another song is opened")
    {
        chain.leaveSong();
    }
    const Sound after = chain.play(steady(step - 1));
    CHECK(after[0] > 0.95f);
    CHECK(steepest(after) < 0.005f);
    CHECK((Sound(after.begin() + 240, after.end()) == steady(step - 241)));
    if (isSameSong) // In another one, its first note begins here.
        CHECK(steepest(chain.play(steady(step))) < 0.005f);
}

TEST_CASE("what begins after an end or with another song sounds the same each time, also while a setting slides")
{
    const auto playAfter = [](int framesBefore, bool hasOtherSong) {
        Chain chain({Eq{}, oneStep});
        chain.play(steady(framesBefore, 0));
        if (hasOtherSong)
            chain.leaveSong();
        else
            chain.end();
        chain.chain.startAfresh(false);
        Sound left = tone(2 * step);
        Sound right = left;
        HeardMaster wanted = chainOf(chain.effects);
        for (int start = 0; start + framesPerSlide <= 2 * step; start += framesPerSlide) {
            std::get<HeardEq>(wanted[0]).bands[1].gain = {static_cast<float>(start) / 1000, start > 0};
            chain.chain.letThrough(StereoBlock{left, right}.part(start, framesPerSlide), wanted, step);
        }
        return left;
    };
    const Sound expected = playAfter(0, false);
    for (const int framesBefore : {1, 13, 100})
        for (const bool hasOtherSong : {false, true})
            CHECK((playAfter(framesBefore, hasOtherSong) == expected));
}

TEST_CASE("another song has its first echo from the first sample on")
{
    Chain chain({switchedOff(oneStep)});
    chain.play(steady(step));
    chain.effects[0] = oneStep;
    chain.leaveSong();
    const Sound first = chain.play(steady(2 * step));
    CHECK(first[step - 1] == 0.5f);
    CHECK(first[step + 10] == doctest::Approx(1).epsilon(0.01));
}

TEST_CASE("the end of what goes in, and of echoes, goes through the places after it")
{
    // Nothing of a steady sound is left behind the filter, so an end that goes past it would be a loud thump.
    const auto check = [](Chain& chain, float soundThatEnds) {
        CHECK(std::abs(chain.play(steady(4 * step, soundThatEnds)).back()) < 0.001f);
        SUBCASE("in the same song")
        {
            chain.end(soundThatEnds);
        }
        SUBCASE("because another song is opened")
        {
            chain.leaveSong(soundThatEnds);
        }
        const Sound after = chain.play(steady(step, 0));
        CHECK(steepest(after) < 0.01f);
        CHECK(loudest(after) < 0.05f);
        CHECK(loudest({after.begin() + 1000, after.end()}) == 0);
        CHECK(chain.chain.isSilent());
    };
    SUBCASE("what goes in")
    {
        Chain chain({NoEffect{}, onlyHigh});
        check(chain, 0.5f);
    }
    SUBCASE("echoes")
    {
        Chain chain({oneStep, onlyHigh});
        check(chain, 0.5f);
    }
}

TEST_CASE("an end is squashed as much as the sound before it")
{
    Chain chain({strong});
    const float before = chain.play(steady(4 * step)).back();
    chain.end(0.5f);
    const Sound after = chain.play(steady(step, 0));
    CHECK(after[0] == doctest::Approx(before).epsilon(0.02));
    CHECK(steepest(after) < 0.005f);
}

namespace {

void checkEndGoesInWithTheRest(const Effect& effect)
{
    const auto sidesOf = [](Sound left) {
        Sound right = left;
        for (float& sample : right)
            sample /= 2;
        return std::pair{std::move(left), std::move(right)};
    };
    auto [left, right] = sidesOf(steady(shortFadeFrames(sampleRate), 0.35f));
    const StereoBlock last{left, right};
    fadeOut(last);
    Sound together = steady(step, 0.15f);
    std::ranges::transform(left, together, together.begin(), std::plus{});
    Chain whole({NoEffect{}, effect, onlyHigh}), chain(whole.effects);
    whole.play(steady(step));
    chain.play(steady(step));
    const Sound expected = whole.play(together);

    SUBCASE("in the same song")
    {
        CHECK_FALSE(chain.chain.end(last, true));
        CHECK(chain.chain.isRinging());
        CHECK((chain.play(steady(step, 0.15f)) == expected));
    }
    SUBCASE("because another song is opened, with the fader of Master at a half")
    {
        CHECK_FALSE(chain.chain.leaveSong(last, true, 0.5f));
        CHECK_FALSE(chain.chain.isSilent());
        auto [goesOn, goesOnRight] = sidesOf(steady(step, 0.075f));
        const StereoBlock all{goesOn, goesOnRight};
        for (int start = 0; start < step; start += longestBlock)
            chain.chain.letThroughOfSongBefore(all.part(start, std::min(longestBlock, step - start)));
        float most = 0;
        for (std::size_t frame = 0; frame < expected.size(); ++frame)
            most = std::max(most, std::abs(goesOn[frame] - expected[frame] / 2));
        CHECK(most < 0.00005f); // What is left comes from rounding.
    }
}

} // namespace

TEST_CASE("an end goes into what needs the whole sound together with the sound that goes on")
{
    SUBCASE("a tube drive") // Each by itself would come out louder than its share of both, and that is a click.
    {
        checkEndGoesInWithTheRest(dirty);
    }
    SUBCASE("an amp") // For the same reason.
    {
        checkEndGoesInWithTheRest(cranked);
    }
    SUBCASE("a fuzz") // The same.
    {
        checkEndGoesInWithTheRest(torn);
    }
    SUBCASE("a crusher") // Its steps depend on the whole sound.
    {
        checkEndGoesInWithTheRest(rough);
    }
    SUBCASE("a gate") // The rest is too quiet to hold it open alone, so it would begin to shut too early.
    {
        checkEndGoesInWithTheRest(atHalf);
    }
}

TEST_CASE("what rings of the song before keeps the effects of that song, and the next one has its own at once")
{
    const auto ringing = [](Chain& chain, float level) {
        Sound left = steady(longestBlock, level);
        Sound right = left;
        chain.chain.letThroughOfSongBefore({left, right});
        return left;
    };
    Chain chain({strong});
    const float before = chain.play(steady(4 * step)).back();
    chain.effects = {Compressor{.threshold = CompressorThreshold{0}, .gain = CompressorGain{12}}};
    CHECK((ringing(chain, 0.5f) == steady(longestBlock, 0.5f))); // That is still the song before the first one.

    chain.leaveSong(0, 0.25f); // With the fader of Master at a quarter, so its notes come in like that.
    chain.chain.startAfresh(false);
    for (const float sample : ringing(chain, 0.125f))
        CHECK(sample == doctest::Approx(before / 4).epsilon(0.001));
    const Sound next = chain.play(steady(longestBlock, 0.1f));
    for (const float sample : next)
        CHECK(sample == doctest::Approx(0.1995).epsilon(0.001)); // 6 dB more.
}

TEST_CASE("at a new start an effect is there at once, but not while something still rings into it")
{
    const auto levelAtStart = [](const Effect& first, bool ringsBefore) {
        Chain chain({first});
        chain.play(steady(step, 0.01f));
        chain.play(steady(step / 2, 0));
        chain.effects[1] = Compressor{.threshold = CompressorThreshold{0}, .gain = CompressorGain{12}}; // 6 dB more.
        chain.chain.startAfresh(ringsBefore);
        return chain.play(steady(longestBlock, 0.1f)).back();
    };
    CHECK(levelAtStart(NoEffect{}, false) == doctest::Approx(0.1995).epsilon(0.001));
    CHECK(levelAtStart(NoEffect{}, true) < 0.12f);
    CHECK(levelAtStart(oneStep, false) < 0.14f);
}

TEST_CASE("a chain is silent once its echoes have rung out, and at rest once its compressor has let go")
{
    Chain chain({oneStep, Compressor{.threshold = CompressorThreshold{-36}, .release = CompressorRelease{2000}}});
    CHECK(chain.chain.isAtRest());
    chain.play(steady(step / 2));
    CHECK(chain.chain.isRinging());
    chain.play(steady(step / 2, 0));
    CHECK_FALSE(chain.chain.isSilent());
    chain.play(steady(2 * step, 0));
    CHECK(chain.chain.isSilent());
    CHECK_FALSE(chain.chain.isAtRest());
    for (int second = 0; second < 40 && !chain.chain.isAtRest(); ++second)
        chain.play(steady(8 * step, 0));
    CHECK(chain.chain.isAtRest());
}

TEST_CASE("a delay or a reverb without memory lets the sound go past, and gets its memory only once")
{
    EffectChain chain(sampleRate, longestBlock, zeroDecibels);
    const MasterPlaces effects{oneStep, NoEffect{}, NoEffect{}, Reverb{}};
    const auto play = [&] {
        Sound left = tone(longestBlock);
        Sound right = left;
        for (int block = 0; block < 100; ++block)
            chain.letThrough({left, right}, chainOf(effects), longestBlock);
        return left;
    };
    CHECK((play() == tone(longestBlock)));
    CHECK(chain.isSilent());

    std::size_t before = allocationsOnThisThread();
    chain.makeRoomFor(MasterPlaces{strong, onlyHigh, Eq{}});
    CHECK(allocationsOnThisThread() == before);
    chain.makeRoomFor(effects);
    CHECK(allocationsOnThisThread() > before);
    CHECK((play() != tone(longestBlock)));
    before = allocationsOnThisThread();
    chain.makeRoomFor(effects);
    CHECK(allocationsOnThisThread() == before);
}

TEST_CASE("each maximizer brings the sound 3 ms later, also while it is off")
{
    CHECK(EffectChain::mostDelayFrames(sampleRate, Rack::master) == masterPlaceCount * late);
    const std::vector<std::pair<MasterPlaces, int>> all{{{onlyHigh, oneStep}, 0},
        {{calm}, late},
        {{NoEffect{}, NoEffect{}, NoEffect{}, switchedOff(raised)}, late},
        {{switchedOff(raised), NoEffect{}, calm}, 2 * late},
        {{calm, calm, calm, calm}, 4 * late}};
    for (const auto& [effects, frames] : all) {
        CAPTURE(frames);
        Chain chain(effects);
        CHECK(chain.chain.delayFrames(chainOf(effects)) == frames);
        if (frames > 0)
            CHECK((chain.play(tone(step)) == comingLate(tone(step), frames)));
    }
}

TEST_CASE("a compressor or a gate hears its Sidechain as late as the sound comes to it from the places before")
{
    // How many frames after the kick the compressor in the last place begins to take anything away.
    const auto framesUntilDip = [](MasterPlaces effects) {
        constexpr int longestWait = 1000;
        constexpr int kick = 100;
        Compressor listening = strong;
        listening.sidechain = CompressorSidechain{1};
        effects.back() = listening;
        EffectChain chain{sampleRate, longestBlock, zeroDecibels};
        chain.makeRoomFor(effects);
        Sound levels = steady(longestWait + kick, 0);
        levels.resize(2 * levels.size(), 1);
        WatchedPlaces shown;
        shown.watch(true);
        for (int frame = 0; frame < kick + longestWait; ++frame) {
            float left = 0;
            float right = 0;
            Sidechains sidechains;
            const auto slice = std::span(levels).first(static_cast<std::size_t>(longestWait + frame + 1));
            sidechains.sounds.front() = {slice, slice};
            chain.letThrough(
                {{&left, 1}, {&right, 1}}, chainOf(effects), step, std::nullopt, {.compressors = &shown}, sidechains);
            if (shown.take().at(static_cast<std::size_t>(firstPlaceOf(Rack::master)) + effects.size() - 1) > 0)
                return frame - kick;
        }
        return -1;
    };
    // And how many after it a gate there begins to open.
    const auto framesUntilOpen = [](MasterPlaces effects) {
        constexpr int longestWait = 1000;
        constexpr int kick = 3000; // By then, the first sound is long through the places before.
        effects.back() = Gate{.sidechain = Sidechain{1}};
        EffectChain chain{sampleRate, longestBlock, zeroDecibels};
        chain.makeRoomFor(effects);
        Sound levels = steady(longestWait + kick, 0);
        levels.resize(2 * levels.size(), 1);
        for (int frame = 0; frame < kick + longestWait; ++frame) {
            float left = 0.1f;
            float right = 0.1f;
            Sidechains sidechains;
            const auto slice = std::span(levels).first(static_cast<std::size_t>(longestWait + frame + 1));
            sidechains.sounds.front() = {slice, slice};
            chain.letThrough({{&left, 1}, {&right, 1}}, chainOf(effects), step, std::nullopt, {}, sidechains);
            if (left != 0)
                return frame - kick;
        }
        return -1;
    };
    CHECK(framesUntilOpen({}) == 0);
    CHECK(framesUntilOpen({calm}) == late);
    CHECK(framesUntilDip({}) == 0);
    CHECK(framesUntilDip({calm}) == late);
    CHECK(framesUntilDip({switchedOff(calm), NoEffect{}, raised}) == 2 * late);
    CHECK(framesUntilDip({dirty}) == 3);
    CHECK(framesUntilDip({calm, torn}) == late + 3);
    CHECK(framesUntilDip({calm, rough}) == late + 4);
    CHECK(framesUntilDip({switchedOff(dirty), switchedOff(torn), switchedOff(rough), onlyHigh}) == 0);
}

TEST_CASE("a maximizer makes the sound louder up to its Ceiling, and Off lets it through as it is")
{
    Chain quiet({raised}); // 12 dB.
    CHECK(quiet.play(steady(step, 0.01f)).back() == doctest::Approx(0.0398).epsilon(0.001));
    Chain chain({raised});
    const Sound held = chain.play(tone(2 * step));
    CHECK(loudest(held) > 0.85f);
    CHECK(loudest(held) <= Limiter::ceiling);
    chain.effects[0] = switchedOff(raised);
    chain.play(tone(4 * step));
    CHECK(loudest(chain.play(tone(step))) == doctest::Approx(0.5).epsilon(0.001));
}

TEST_CASE("a maximizer changes what comes from the places before it, and the places after it change what it lets out")
{
    Chain before({oneStep, calm}), after({calm, onlyHigh});
    const Sound echoes = Chain({oneStep}).play(tone(3 * step, 0.2f));
    CHECK((before.play(tone(3 * step, 0.2f)) == comingLate(echoes)));
    CHECK((after.play(tone(step)) == filtered(comingLate(tone(step)))));
}

TEST_CASE("what waits in a maximizer comes out whole at an end and with another song, with the end behind it")
{
    for (const float gain : {1.0f, 0.25f}) {
        CAPTURE(gain);
        Chain without({oneStep}), with({oneStep, calm});
        Sound expected = without.play(tone(2 * step + 700, 0.2f));
        Sound heard = with.play(tone(2 * step + 700, 0.2f));
        const auto leave = [&](Chain& chain) {
            if (gain == 1.0f)
                chain.end(0.1f);
            else
                chain.leaveSong(0.1f, gain);
        };
        leave(without);
        leave(with);
        CHECK(with.ends.isEmpty()); // It waits behind the sound, not beside it.
        CHECK(with.chain.isRinging() == (gain == 1.0f));
        CHECK_FALSE(with.chain.isSilent());
        const Sound end = without.play(steady(step, 0)), lateEnd = with.play(steady(step, 0));
        expected.insert(expected.end(), end.begin(), end.end());
        heard.insert(heard.end(), lateEnd.begin(), lateEnd.end());
        expected = comingLate(expected);
        for (std::size_t frame = 0; frame < heard.size(); ++frame) {
            const bool hasLeft = frame >= heard.size() - step;
            REQUIRE(heard[frame] == doctest::Approx(hasLeft ? gain * expected[frame] : expected[frame]).epsilon(1e-5));
        }
        CHECK(with.chain.isSilent());
    }
}

TEST_CASE("an end waits for each maximizer after it")
{
    Chain chain({calm, calm});
    chain.play(steady(step));
    chain.end(0.5f);
    const Sound after = chain.play(steady(step, 0));
    CHECK(after[2 * late - 1] == 0.5f);
    CHECK(after[2 * late] == doctest::Approx(0.5).epsilon(0.01));
    CHECK(steepest(after) < 0.01f);
    CHECK(loudest({after.begin() + 2 * late + shortFadeFrames(sampleRate), after.end()}) == 0);
    CHECK(chain.chain.isSilent());
}

TEST_CASE("the next song has its own maximizer from its first sample on, and the one before keeps the last of its own")
{
    Chain chain({raised}), sameSong({raised});
    chain.play(tone(4 * step));
    sameSong.play(tone(4 * step));
    chain.effects[0] = Maximizer{.loudness = MaximizerLoudness{12}}; // 6 dB.
    chain.leaveSong();
    chain.chain.startAfresh(false);
    const Sound both = chain.play(tone(step, 0.05f));
    Chain fresh({Maximizer{.loudness = MaximizerLoudness{12}}});
    const Sound next = fresh.play(tone(step, 0.05f));
    const Sound last = sameSong.play(steady(step, 0));
    REQUIRE(loudest(last) > 0.5f);
    CHECK(std::equal(both.begin(), both.begin() + late, last.begin()));
    CHECK(std::equal(both.begin() + late, both.end(), next.begin() + late));
    CHECK(loudest(next) == doctest::Approx(0.0998).epsilon(0.001));
}

TEST_CASE("a song that comes right after two others hears nothing of the first one's maximizer")
{
    Chain chain({raised});
    chain.play(steady(4 * step));
    chain.leaveSong();
    chain.play(steady(late / 2, 0));
    chain.leaveSong();
    chain.chain.startAfresh(false);
    chain.effects[0] = calm;
    CHECK((chain.play(tone(step)) == comingLate(tone(step))));
}

TEST_CASE("blocks of any size give the same sound, also after a silence while a maximizer comes or goes")
{
    const std::vector<std::pair<Effect, Effect>> all{{NoEffect{}, calm}, {calm, NoEffect{}}, {onlyHigh, raised}};
    for (std::size_t each = 0; each < all.size(); ++each)
        for (const int silence : {100, late - 1, late, late + 20, 400}) {
            CAPTURE(each);
            CAPTURE(silence);
            Sound broken = tone(step);
            std::fill_n(broken.begin() + 300, silence, 0.0f);
            const auto playWith = [&](int blockFrames) {
                Chain chain({all[each].first});
                chain.play(tone(step), blockFrames);
                chain.effects[0] = all[each].second;
                return chain.play(broken, blockFrames);
            };
            const Sound whole = playWith(longestBlock);
            for (const int blockFrames : {1, 37, 100})
                CHECK((playWith(blockFrames) == whole));
        }
}

TEST_CASE("an end is whole when a maximizer that was taken out is gone before it")
{
    Chain chain({calm});
    chain.play(steady(step));
    chain.effects[0] = NoEffect{};
    chain.play(steady(860)); // Of the 960 that it takes to go.
    chain.end(0.5f);
    const Sound after = chain.play(steady(step, 0));
    CHECK(after[0] == doctest::Approx(0.5).epsilon(0.01));
    CHECK(steepest(after) < 0.01f);
    CHECK(after[110] > 0.2f);
    CHECK(chain.chain.isSilent());
}

TEST_CASE("a maximizer that comes back right after the last one has gone does not click")
{
    Chain chain({calm});
    chain.play(steady(step));
    chain.effects[0] = NoEffect{};
    const Sound first = chain.play(steady(960));
    chain.effects[0] = calm;
    Sound second = chain.play(steady(step));
    second.insert(second.begin(), first.back());
    CHECK(steepest(second) < 0.001f);
}

TEST_CASE("the screen gets how much a maximizer holds back, and nothing while it is off")
{
    WatchedPlaces places;
    places.watch(true);
    const Maximizer low{.loudness = MaximizerLoudness{0}, .ceiling = MaximizerCeiling{-24}};
    Chain chain({NoEffect{}, NoEffect{}, low});
    chain.onScreen.compressors = &places;
    chain.play(steady(4 * step));
    places.take(); // From silence, a steady sound begins with a higher peak between two samples.
    chain.play(steady(longestBlock));
    // From half of full scale, -6 dB, to -12 dB.
    CHECK(places.take()[effectPlaceCount + 2] == doctest::Approx(5.98).epsilon(0.01));
    std::get<Maximizer>(chain.effects[2]).isOn = false;
    places.take();
    chain.play(steady(longestBlock));
    CHECK(places.take() == SquashOfPlaces{});
}

TEST_CASE("a chain with a maximizer is silent soon after its last sound, and at rest once that has let go")
{
    Chain chain({Maximizer{.loudness = MaximizerLoudness{48}, .release = MaximizerRelease{1000}}});
    CHECK(chain.chain.isAtRest());
    chain.play(steady(step));
    CHECK(chain.play(steady(late - 1, 0)).back() != 0);
    CHECK(chain.chain.isRinging());
    const Sound after = chain.play(steady(800, 0));
    CHECK(after[0] != 0);
    CHECK(loudest({after.begin() + 1, after.end()}) == 0);
    CHECK(chain.chain.isSilent());
    CHECK_FALSE(chain.chain.isAtRest());
    for (int second = 0; second < 40 && !chain.chain.isAtRest(); ++second)
        chain.play(steady(8 * step, 0));
    CHECK(chain.chain.isAtRest());
}

TEST_CASE("on Master, Duck goes by the sound before all echoes, so they come up also while a reverb rings")
{
    constexpr int soundEnds = 4 * step;
    Delay ducked = oneStep;
    ducked.duck = DuckAmount{100};
    MasterPlaces without{};
    MasterPlaces with{ducked};
    SUBCASE("the delay is alone") {}
    SUBCASE("a reverb stands before it")
    {
        without = {Reverb{.length = ReverbLength{3000}}};
        with = {Reverb{.length = ReverbLength{3000}}, ducked};
    }
    Sound sound = tone(soundEnds);
    sound.resize(static_cast<std::size_t>(6 * step));
    const Sound expected = Chain(without).play(sound);
    const Sound heard = Chain(with).play(sound);
    const auto apart = [&](int from, int until) {
        float most = 0;
        for (auto frame = static_cast<std::size_t>(from); frame < static_cast<std::size_t>(until); ++frame)
            most = std::max(most, std::abs(heard[frame] - expected[frame]));
        return most;
    };
    CHECK(apart(step / 2, soundEnds) < 0.001f);
    CHECK(apart(soundEnds, soundEnds + step) > 0.1f);
}

TEST_CASE("row Mix blends 0% dry, 50% matched-latency wet, and 100% full wet without double-blending Compressor")
{
    const auto sine = [](int frames, double hertz, float level = 0.4f) {
        Sound s(static_cast<std::size_t>(frames));
        for (int i = 0; i < frames; ++i)
            s[static_cast<std::size_t>(i)] =
                level * static_cast<float>(std::sin(2 * std::numbers::pi * hertz * i / sampleRate));
        return s;
    };
    const auto rms = [](std::span<const float> part) {
        double sum = 0;
        for (const float v : part)
            sum += static_cast<double>(v) * v;
        return std::sqrt(sum / static_cast<double>(part.size()));
    };

    // 100% is sample-identical to default, 0% is sample-identical to dry, 50% is exact midpoint for zero-latency Filter.
    const Sound input = tone(step);
    const Sound fullWet = Chain({onlyHigh}).play(input);
    TrackFilter filter0 = onlyHigh;
    filter0.mix = EffectMix{0};
    TrackFilter filter50 = onlyHigh;
    filter50.mix = EffectMix{50};
    TrackFilter filter100 = onlyHigh;
    filter100.mix = EffectMix{100};
    CHECK((Chain({filter100}).play(input) == fullWet));
    CHECK((Chain({filter0}).play(input) == input));
    const Sound halfWet = Chain({filter50}).play(input);
    float maxDiff = 0;
    for (std::size_t i = 0; i < input.size(); ++i)
        maxDiff = std::max(maxDiff, std::abs(halfWet[i] - 0.5f * (input[i] + fullWet[i])));
    CHECK(maxDiff < 1e-5f);

    // Latency-bearing effects at 50% stay phase-aligned with no comb-filtering cancellation at half-wave frequencies.
    // Crusher (4 samples late -> 6000 Hz is a half-wave at 48 kHz):
    const Sound high6k = sine(4800, 6000.0);
    const Crusher cleanCrusher{.bits = CrusherBits{15}, .rate = CrusherRate{48000}, .tone = CrusherTone{100},
        .mix = EffectMix{50}};
    const Sound crushed50 = Chain({cleanCrusher}).play(high6k);
    const double crusherDropDb =
        20.0 * std::log10(rms(std::span(crushed50).last(2400)) / rms(std::span(high6k).last(2400)));
    CHECK(std::abs(crusherDropDb) < 0.15);

    // TubeDrive (HigherRate ~3 samples late -> 8000 Hz is a half-wave at 48 kHz):
    const Sound high8k = sine(4800, 8000.0);
    const TubeDrive cleanTube{.drive = TubeDriveAmount{0}, .tone = TubeDriveTone{100}, .volume = TubeDriveVolume{0},
        .mix = EffectMix{50}};
    const Sound tube50 = Chain({cleanTube}).play(high8k);
    const double tubeDropDb = 20.0 * std::log10(rms(std::span(tube50).last(2400)) / rms(std::span(high8k).last(2400)));
    CHECK(std::abs(tubeDropDb) < 0.15);

    // TubeDrive with Clean bass 150 Hz and Tape/Transistor modes stays latency- and phase-aligned at 50% Mix.
    const Sound cross150 = sine(9600, 150.0);
    for (const TubeDrive::Mode mode : {TubeDrive::Mode::tube, TubeDrive::Mode::tape, TubeDrive::Mode::transistor}) {
        CAPTURE(static_cast<int>(mode));
        const TubeDrive splitTube{.drive = TubeDriveAmount{0},
            .tone = TubeDriveTone{100},
            .volume = TubeDriveVolume{0},
            .mix = EffectMix{50},
            .cleanBass = TubeDriveBass{150},
            .mode = mode};
        const Sound splitHigh50 = Chain({splitTube}).play(high8k);
        const double highDropDb =
            20.0 * std::log10(rms(std::span(splitHigh50).last(2400)) / rms(std::span(high8k).last(2400)));
        CHECK(std::abs(highDropDb) < 0.15);
        const Sound splitCross50 = Chain({splitTube}).play(cross150);
        const double crossDropDb =
            20.0 * std::log10(rms(std::span(splitCross50).last(4800)) / rms(std::span(cross150).last(4800)));
        CHECK(std::abs(crossDropDb) < 0.15);
    }

    // Fuzz (HigherRate ~3 samples late -> 8000 Hz):
    const Fuzz cleanFuzz{.drive = FuzzDrive{0}, .fuzz = FuzzAmount{0}, .tone = FuzzTone{100}, .volume = FuzzVolume{0},
        .mix = EffectMix{50}};
    const Sound fuzz50 = Chain({cleanFuzz}).play(high8k);
    const double fuzzDropDb = 20.0 * std::log10(rms(std::span(fuzz50).last(2400)) / rms(std::span(high8k).last(2400)));
    CHECK(std::abs(fuzzDropDb) < 0.15);

    // Fuzz with Octave and Starve active preserves HigherRate latency alignment at 50% Mix.
    const Fuzz octaveStarve100{.drive = FuzzDrive{70},
        .fuzz = FuzzAmount{25},
        .tone = FuzzTone{60},
        .volume = FuzzVolume{0},
        .mix = EffectMix{100},
        .octave = FuzzOctave{80},
        .starve = FuzzStarve{75}};
    Fuzz octaveStarve50 = octaveStarve100;
    octaveStarve50.mix = EffectMix{50};
    const Sound fuzzWet100 = Chain({octaveStarve100}).play(high8k);
    const Sound fuzzMix50 = Chain({octaveStarve50}).play(high8k);
    const Fuzz unityFuzz{.drive = FuzzDrive{0}, .fuzz = FuzzAmount{0}, .tone = FuzzTone{100}, .volume = FuzzVolume{0},
        .mix = EffectMix{100}};
    const Sound dryFuzzHigherRate = Chain({unityFuzz}).play(high8k);
    float maxFuzzMixDiff = 0;
    for (std::size_t i = 2400; i < high8k.size(); ++i)
        maxFuzzMixDiff = std::max(maxFuzzMixDiff, std::abs(fuzzMix50[i] - 0.5f * (dryFuzzHigherRate[i] + fuzzWet100[i])));
    CHECK(maxFuzzMixDiff < 1e-4f);

    // Amp (HigherRate ~3 samples late -> Acoustic model passes 8000 Hz; dry matches HigherRate delay so 50% equals
    // the exact half-sum of HigherRate-delayed dry and 100% wet):
    const Amp acoustic100{.gain = AmpGain{0}, .model = Amp::Model::acoustic, .mix = EffectMix{100}};
    const Amp acoustic50{.gain = AmpGain{0}, .model = Amp::Model::acoustic, .mix = EffectMix{50}};
    const Sound amp100 = Chain({acoustic100}).play(high8k);
    const Sound amp50 = Chain({acoustic50}).play(high8k);
    // Clean TubeDrive at 100% passes through HigherRate with unity gain, giving the exact HigherRate-delayed dry signal.
    const TubeDrive unityHigherRate{.drive = TubeDriveAmount{0}, .tone = TubeDriveTone{100}, .volume = TubeDriveVolume{0},
        .mix = EffectMix{100}};
    const Sound dryHigherRate = Chain({unityHigherRate}).play(high8k);
    float maxAmpDiff = 0;
    for (std::size_t i = 2400; i < high8k.size(); ++i)
        maxAmpDiff = std::max(maxAmpDiff, std::abs(amp50[i] - 0.5f * (dryHigherRate[i] + amp100[i])));
    CHECK(maxAmpDiff < 1e-4f);

    // Amp Box and Mic choices add zero latency, so 50% Mix still equals the exact half-sum of HigherRate-delayed dry
    // and 100% wet across all non-default Boxes and Mics (including Far center and Far rim).
    for (const auto& [box, mic] : std::vector<std::pair<Amp::Box, Amp::Mic>>{
             {Amp::Box::smallBox, Amp::Mic::nearCenter}, {Amp::Box::open, Amp::Mic::nearRim},
             {Amp::Box::wall, Amp::Mic::farCenter}, {Amp::Box::direct, Amp::Mic::farRim}}) {
        CAPTURE(static_cast<int>(box));
        CAPTURE(static_cast<int>(mic));
        const Amp ampFull{
            .gain = AmpGain{0}, .model = Amp::Model::acoustic, .mix = EffectMix{100}, .box = box, .mic = mic};
        const Amp ampHalf{
            .gain = AmpGain{0}, .model = Amp::Model::acoustic, .mix = EffectMix{50}, .box = box, .mic = mic};
        const Sound wet100 = Chain({ampFull}).play(high8k);
        const Sound wet50 = Chain({ampHalf}).play(high8k);
        float voicingDiff = 0;
        for (std::size_t i = 2400; i < high8k.size(); ++i)
            voicingDiff = std::max(voicingDiff, std::abs(wet50[i] - 0.5f * (dryHigherRate[i] + wet100[i])));
        CHECK(voicingDiff < 1e-4f);
    }

    // Compressor (Shark Bite) and Chorus (Couch Co-Op) apply their own Mix once — no double dry/wet blend.
    Compressor halfComp = strong;
    halfComp.mix = CompressorMix{50};
    const Sound viaChain = Chain({halfComp}).play(input);
    const Sound direct = through(CompressorEffect(sampleRate, zeroDecibels), halfComp, input);
    CHECK((viaChain == direct));

    const Chorus halfChorus{.depth = ChorusDepth{65}, .voices = ChorusVoices{4}, .mix = ChorusMix{40}};
    const Sound chorusViaChain = Chain({halfChorus}).play(input);
    const Sound chorusDirect = through(ChorusEffect(sampleRate, zeroDecibels, 1), halfChorus, input);
    CHECK((chorusViaChain == chorusDirect));
}
