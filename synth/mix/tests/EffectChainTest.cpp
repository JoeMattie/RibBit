#include "synth/mix/EffectChain.h"

#include "synth/mix/ShortFade.h"
#include "tests/support/AllocationCount.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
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
    explicit Chain(const ChainPlaces& wanted) : effects(wanted) { ends.prepare(shortFadeFrames(sampleRate)); }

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

    ChainPlaces effects;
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
    const HeardChain wanted = chainOf({TrackFilter{.type = TrackFilter::Type::low, .cutoff = Cutoff{100}}});
    Sound left = steady(longestBlock, 0);
    Sound right = tone(longestBlock);
    chain.letThrough({left, right}, wanted, step);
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
    const ChainPlaces effects{strong, Eq{}, Reverb{}, Compressor{.threshold = CompressorThreshold{-12}}};
    const Sound loud = steady(2 * step, zeroDecibels);
    Chain unseen(effects), seen(effects);
    WatchedPlaces compressors, reverbs;
    WatchedSound sound;
    WatchedCompressor compressor;
    compressor.prepare(sampleRate);
    compressors.watch(true);
    reverbs.watch(true);
    sound.watch(effectPlaceCount + 1);
    compressor.watch(effectPlaceCount);
    seen.onScreen = {.sound = &sound, .compressors = &compressors, .compressor = &compressor, .reverbs = &reverbs};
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

TEST_CASE("the screen gets what comes out of a filter, too, and only while that one is watched")
{
    const ChainPlaces effects{strong, onlyHigh};
    Chain unseen(effects), seen(effects);
    WatchedSound sound;
    seen.onScreen.sound = &sound;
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

TEST_CASE("blocks of any size give the same sound")
{
    Eq eq;
    eq.bands[1].gain = EqGain{20};
    const auto playWith = [&](int blockFrames) {
        Chain chain({eq, oneStep, Reverb{}, strong});
        Sound sound = chain.play(tone(step), blockFrames);
        const auto goOn = [&] {
            const Sound more = chain.play(tone(3000), blockFrames);
            sound.insert(sound.end(), more.begin(), more.end());
        };
        chain.effects[1] = onlyHigh;
        goOn();
        chain.end(0.2f);
        chain.effects[3] = switchedOff(strong);
        goOn();
        chain.leaveSong(0.2f);
        chain.chain.startAfresh(false);
        goOn();
        return sound;
    };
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
    eq.bands[0] = {.type = EqBand::Type::shelf, .frequency = EqFrequency{200}, .gain = EqGain{EqGain::lowest}};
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
                                  switchedOff(eq)};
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
            CHECK(steepest(second) < 0.02f);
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
        HeardChain wanted = chainOf(chain.effects);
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
    const ChainPlaces effects{oneStep, NoEffect{}, NoEffect{}, Reverb{}};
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
    chain.makeRoomFor({strong, onlyHigh, Eq{}, NoEffect{}});
    CHECK(allocationsOnThisThread() == before);
    chain.makeRoomFor(effects);
    CHECK(allocationsOnThisThread() > before);
    CHECK((play() != tone(longestBlock)));
    before = allocationsOnThisThread();
    chain.makeRoomFor(effects);
    CHECK(allocationsOnThisThread() == before);
}
