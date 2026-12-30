// A delay and a reverb of FX 1 to 8 that go into each other.

#include "synth/mix/EffectRack.h"

#include "synth/mix/Headroom.h"
#include "synth/mix/ShortFade.h"
#include "tests/support/AllocationCount.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <numbers>
#include <utility>
#include <vector>

using namespace iconsequence;

namespace {

constexpr double sampleRate = 48000;
constexpr int step = 6000;
constexpr int mostFrames = 512;
constexpr int moveFrames = 960; // 20 ms.
constexpr Reverb hall{.length = ReverbLength{2000}, .volume = Volume{80}};
constexpr Delay echo{.left = EchoSteps{1}, .right = EchoSteps{2}, .repeats = Repeats{40}, .volume = Volume{70}};
constexpr Delay duckedEcho{.left = echo.left,
    .right = echo.right,
    .repeats = echo.repeats,
    .volume = echo.volume,
    .duck = DuckAmount{100}};
/// It takes in what comes, but adds nothing. So only what goes through it is heard.
constexpr Delay unheard{.volume = Volume{0}};

constexpr int fx(int number)
{
    return number - 1;
}

struct TwoSides {
    std::vector<float> left;
    std::vector<float> right;
};

/// How a sound begins, so that each play() can go on where the one before stopped.
float tone(int frame)
{
    return 0.2f * static_cast<float>(std::sin(2 * std::numbers::pi * 220 * frame / sampleRate));
}

float steady(int)
{
    return 0.2f;
}

/// A rack that gets a sound from track 1 for a second. The other tracks are silent.
struct Rig {
    explicit Rig(const EffectPlaces& effects, std::vector<int> placesOfSound = {fx(1)})
    {
        song.effects = effects;
        for (const int place : placesOfSound)
            song.tracks[0].sends[static_cast<std::size_t>(place)] = Volume{100};
    }

    void goes(int from, EffectGoal goal) { song.effectGoals[static_cast<std::size_t>(from)] = goal; }

    void play(int frames)
    {
        for (int done = 0, blockFrames = 0; done < frames; done += blockFrames) {
            blockFrames = std::min(mostInBlock, frames - done);
            const TrackBlocks tracks = buffers.blocks(blockFrames);
            for (const StereoBlock& track : tracks)
                track.clear();
            for (std::size_t frame = 0; frame < tracks[0].left.size(); ++frame, ++played)
                tracks[0].left[frame] = tracks[0].right[frame] = played < framesOfSound ? sound(played) : 0;
            block.left.assign(tracks[0].left.size(), 0);
            block.right.assign(tracks[0].left.size(), 0);
            const HeardRack wanted = rackOf(song);
            const std::size_t before = allocationsOnThisThread();
            rack.addTo({block.left, block.right}, tracks, wanted, step);
            CHECK(allocationsOnThisThread() == before);
            heard.left.insert(heard.left.end(), block.left.begin(), block.left.end());
            heard.right.insert(heard.right.end(), block.right.begin(), block.right.end());
        }
    }

    float (*sound)(int) = tone;
    int framesOfSound = static_cast<int>(sampleRate);
    int played = 0;
    int mostInBlock = 100;
    Song song;
    EffectRack rack{sampleRate, mostFrames};
    TrackBuffers buffers{mostFrames};
    TwoSides block;
    TwoSides heard;
};

/// What the delay adds to this sound.
TwoSides echoesOf(TwoSides sound, const Delay& delay)
{
    TwoSides out{std::vector<float>(sound.left.size()), std::vector<float>(sound.right.size())};
    DelayEffect effect{sampleRate};
    effect.follow(asHeard(delay), step);
    effect.addTo({out.left, out.right}, {sound.left, sound.right});
    return out;
}

void add(TwoSides& to, const TwoSides& more)
{
    std::ranges::transform(to.left, more.left, to.left.begin(), std::plus{});
    std::ranges::transform(to.right, more.right, to.right.begin(), std::plus{});
}

float furthestApart(const std::vector<float>& one, const std::vector<float>& other)
{
    REQUIRE(one.size() == other.size());
    float most = 0;
    for (std::size_t frame = 0; frame < one.size(); ++frame)
        most = std::max(most, std::abs(one[frame] - other[frame]));
    return most;
}

float furthestApart(const TwoSides& one, const TwoSides& other)
{
    return std::max(furthestApart(one.left, other.left), furthestApart(one.right, other.right));
}

float loudestOf(const TwoSides& sound)
{
    return std::max(loudestSample(sound.left), loudestSample(sound.right));
}

TwoSides between(const TwoSides& sound, int from, int until)
{
    return {{sound.left.begin() + from, sound.left.begin() + until},
        {sound.right.begin() + from, sound.right.begin() + until}};
}

float steepest(const std::vector<float>& sound, std::size_t from)
{
    float most = 0;
    for (std::size_t frame = from + 1; frame < sound.size(); ++frame)
        most = std::max(most, std::abs(sound[frame] - sound[frame - 1]));
    return most;
}

constexpr float nothing = 1e-5f; // As much as rounding gives, of a sound that is louder than 0.05.

} // namespace

TEST_CASE("a reverb that goes into a delay is heard whole, and the delay adds the echoes of it")
{
    Rig alone{{hall}};
    alone.play(3 * 48000);
    REQUIRE(loudestOf(alone.heard) > 0.05f);
    TwoSides expected = alone.heard;
    add(expected, echoesOf(alone.heard, echo));

    for (const auto& [reverb, delay] : {std::pair(fx(1), fx(2)), {fx(8), fx(3)}}) {
        CAPTURE(reverb);
        EffectPlaces effects{};
        effects[static_cast<std::size_t>(reverb)] = hall;
        effects[static_cast<std::size_t>(delay)] = echo;
        Rig rig{effects, {reverb}};
        rig.goes(reverb, ToEffect{delay});
        rig.play(3 * 48000);
        CHECK(furthestApart(rig.heard, expected) < nothing);
        CHECK(furthestApart(rig.heard, alone.heard) > 0.01f);
    }
}

TEST_CASE("three effects in a row work in the order of their goals, whatever their places are")
{
    constexpr Delay second{.left = EchoSteps{3}, .right = EchoSteps{3}, .repeats = Repeats{0}};
    Rig alone{{hall}};
    alone.play(2 * 48000);
    TwoSides expected = alone.heard;
    add(expected, echoesOf(expected, echo));
    add(expected, echoesOf(expected, second));

    Rig rig{{second, Compressor{}, hall, echo}, {fx(3)}};
    rig.goes(fx(3), ToEffect{fx(4)});
    rig.goes(fx(4), ToEffect{fx(1)});
    rig.play(2 * 48000);
    CHECK(furthestApart(rig.heard, expected) < nothing);
}

TEST_CASE("an effect that is off lets what goes into it pass on, and what it holds rings out")
{
    Rig alone{{hall}};
    alone.play(48000);
    Delay off = echo;
    off.isOn = false;
    Rig rig{{hall, off}};
    rig.goes(fx(1), ToEffect{fx(2)});
    rig.play(48000);
    CHECK(furthestApart(rig.heard, alone.heard) < nothing);
}

TEST_CASE("what the tracks send to the goal stays as it is")
{
    Rig apart{{hall, echo}, {fx(1), fx(2)}};
    apart.play(48000);
    Rig alone{{hall}};
    alone.play(48000);
    add(apart.heard, echoesOf(alone.heard, echo));

    Rig rig{{hall, echo}, {fx(1), fx(2)}};
    rig.goes(fx(1), ToEffect{fx(2)});
    rig.play(48000);
    CHECK(furthestApart(rig.heard, apart.heard) < nothing);
}

TEST_CASE("nothing of the sound is lost while it goes over to another goal, or back")
{
    Rig alone{{hall}};
    alone.play(48000);
    const auto check = [&](const std::function<void(Rig&)>& change, const std::function<void(Rig&)>& changeBack) {
        Rig rig{{hall, unheard, unheard}};
        rig.play(12000);
        change(rig);
        rig.play(400); // In the middle of the way.
        changeBack(rig);
        rig.play(48000 - 12400);
        CHECK(furthestApart(rig.heard, alone.heard) < nothing);
    };
    const auto toDelay = [](Rig& rig) { rig.goes(fx(1), ToEffect{fx(2)}); };
    const auto toMaster = [](Rig& rig) { rig.goes(fx(1), ToMaster{}); };
    SUBCASE("to a delay") { check(toDelay, [](Rig&) {}); }
    SUBCASE("to a delay and back") { check(toDelay, toMaster); }
    SUBCASE("to a delay that is taken out")
    {
        check(toDelay, [&](Rig& rig) {
            toMaster(rig);
            rig.song.effects[1] = NoEffect{};
        });
    }
    SUBCASE("to a delay that goes on into another one")
    {
        check(toDelay, [](Rig& rig) { rig.goes(fx(2), ToEffect{fx(3)}); });
    }
}

TEST_CASE("a new goal fades in, so that no echo begins with a jump")
{
    constexpr Delay plain{.left = EchoSteps{1}, .right = EchoSteps{1}, .repeats = Repeats{0}, .volume = Volume{100}};
    Rig rig{{plain, plain}};
    rig.sound = steady;
    rig.framesOfSound = 10 * 48000;
    rig.play(4 * step);
    const std::size_t change = rig.heard.left.size();
    const float level = rig.heard.left.back();
    REQUIRE(level > 0.1f);

    SUBCASE("in")
    {
        rig.goes(fx(1), ToEffect{fx(2)});
        rig.play(4 * step);
        CHECK(rig.heard.left.back() == doctest::Approx(2 * level).epsilon(0.001));
        CHECK(steepest(rig.heard.left, change - 1) < 1.1f * level / moveFrames);
    }
    SUBCASE("and out")
    {
        rig.goes(fx(1), ToEffect{fx(2)});
        rig.play(4 * step);
        rig.goes(fx(1), ToMaster{});
        rig.play(4 * step);
        CHECK(rig.heard.left.back() == doctest::Approx(level).epsilon(0.001));
        CHECK(steepest(rig.heard.left, change - 1) < 1.1f * level / moveFrames);
    }
    SUBCASE("in, and then the first effect is taken out, whose end goes into the second one too")
    {
        rig.goes(fx(1), ToEffect{fx(2)});
        rig.play(4 * step);
        rig.goes(fx(1), ToMaster{});
        rig.song.effects[0] = NoEffect{};
        rig.play(4 * step);
        CHECK(rig.heard.left.back() == 0);
        CHECK(steepest(rig.heard.left, change - 1) < 1.1f * level / static_cast<float>(shortFadeFrames(sampleRate)));
    }
}

TEST_CASE("two effects that change their order at once cross over one after the other, and never go in a circle")
{
    Rig alone{{hall}};
    alone.play(48000);
    Rig rig{{hall, unheard}};
    rig.goes(fx(1), ToEffect{fx(2)});
    rig.play(12000);
    rig.goes(fx(1), ToMaster{});
    rig.goes(fx(2), ToEffect{fx(1)});
    rig.play(400);
    rig.goes(fx(2), ToMaster{});
    rig.goes(fx(1), ToEffect{fx(2)});
    rig.play(400);
    rig.goes(fx(1), ToMaster{});
    rig.goes(fx(2), ToEffect{fx(1)});
    rig.play(48000 - 12800);
    CHECK(furthestApart(rig.heard, alone.heard) < nothing);

    // The new order has come: a rack that never had another one plays the same.
    rig.song.effects = {echo, hall};
    rig.play(20 * 48000);
    Rig fresh{{echo, hall}, {fx(2)}};
    fresh.goes(fx(2), ToEffect{fx(1)});
    rig.song.tracks[0].sends[0] = Volume{0};
    rig.song.tracks[0].sends[1] = Volume{100};
    rig.play(5000);
    for (Rig* each : {&rig, &fresh}) {
        each->played = 0;
        each->heard = {};
        each->play(48000);
    }
    CHECK(loudestOf(fresh.heard) > 0.05f);
    CHECK(furthestApart(rig.heard, fresh.heard) < nothing);
}

TEST_CASE("the size of the blocks makes no difference while goals change")
{
    const auto play = [](int mostInBlock) {
        Rig rig{{hall, echo, echo}, {fx(1), fx(3)}};
        rig.mostInBlock = mostInBlock;
        rig.goes(fx(1), ToEffect{fx(2)});
        for (const auto& [frames, goals] : {std::pair(12000, EffectGoals{ToMaster{}, ToEffect{fx(1)}}),
                 {300, EffectGoals{ToEffect{fx(3)}, ToMaster{}, ToEffect{fx(2)}}},
                 {5000, EffectGoals{ToMaster{}, ToEffect{fx(3)}, ToEffect{fx(1)}}}, {24000, EffectGoals{}}}) {
            rig.play(frames);
            rig.song.effectGoals = goals;
        }
        rig.play(5000);
        return rig.heard;
    };
    const TwoSides whole = play(mostFrames);
    for (const int size : {1, 37, 441}) {
        CAPTURE(size);
        const TwoSides cut = play(size);
        CHECK(cut.left == whole.left);
        CHECK(cut.right == whole.right);
    }
}

TEST_CASE("an end takes the echoes of both effects, and the next song starts with its own goals")
{
    Rig rig{{hall, echo}};
    rig.goes(fx(1), ToEffect{fx(2)});
    rig.play(24000);
    CHECK(rig.rack.isRinging());
    std::vector<float> left(static_cast<std::size_t>(shortFadeFrames(sampleRate))), right(left);
    CHECK(rig.rack.leaveSong({left, right}, 1));
    CHECK(loudestSample(left) > 0.01f);
    CHECK_FALSE(rig.rack.isRinging());

    rig.goes(fx(1), ToMaster{});
    rig.played = 0;
    rig.heard = {};
    rig.play(24000);
    Rig alone{{hall}};
    alone.play(24000);
    CHECK(furthestApart(rig.heard, alone.heard) == 0);
}

constexpr int heldBack = 2400; // After 50 ms.
constexpr int soundEnds = 48000;

TEST_CASE("Duck holds back the echoes while a track plays into a delay, however little it sends, and then they come up")
{
    for (const int send : {100, 10}) {
        CAPTURE(send);
        Rig plain{{echo}}, ducked{{duckedEcho}};
        for (Rig* rig : {&plain, &ducked}) {
            rig->song.tracks[0].sends[0] = Volume{send};
            rig->play(soundEnds + step);
        }
        const auto shareIn = [&](int from, int until) {
            return loudestOf(between(ducked.heard, from, until)) / loudestOf(between(plain.heard, from, until));
        };
        CHECK(shareIn(heldBack, soundEnds) < 0.002f);
        CHECK(shareIn(soundEnds + 2000, soundEnds + step) > 0.3f);
    }
}

TEST_CASE("the echoes of a reverb are held back while somebody plays into that, and come up while it still rings")
{
    Rig alone{{hall}}, rig{{hall, duckedEcho}};
    rig.goes(fx(1), ToEffect{fx(2)});
    alone.play(soundEnds + 2 * step);
    rig.play(soundEnds + 2 * step);
    const auto apart = [&](int from, int until) {
        return furthestApart(between(rig.heard, from, until), between(alone.heard, from, until));
    };
    CHECK(apart(heldBack, soundEnds) < 0.001f);
    REQUIRE(loudestOf(between(alone.heard, soundEnds + step, soundEnds + 2 * step)) > 0.01f);
    CHECK(apart(soundEnds + step, soundEnds + 2 * step) > 0.01f);
}

TEST_CASE("back at 0%, Duck leaves every sample as it is")
{
    Rig plain{{echo}}, rig{{echo}};
    plain.play(soundEnds);
    rig.play(step);
    rig.song.effects[0] = duckedEcho;
    rig.play(2 * step);
    rig.song.effects[0] = echo;
    rig.play(soundEnds - 3 * step);
    const auto apart = [&](int from, int until) {
        return furthestApart(between(rig.heard, from, until), between(plain.heard, from, until));
    };
    CHECK(apart(step, 3 * step) > 0.05f);
    CHECK(apart(3 * step + moveFrames, soundEnds) == 0);
}

TEST_CASE("echoes that are held back do not get loud when their delay is taken out")
{
    Rig rig{{duckedEcho}};
    rig.play(2 * step);
    rig.song.effects[0] = NoEffect{};
    rig.play(1000);
    CHECK(loudestOf(between(rig.heard, heldBack, 2 * step + 1000)) < 0.001f);
}

TEST_CASE("a reversed goal whose other half closes in silence gives the same samples in blocks of any size")
{
    const auto render = [](int blockSize) {
        Rig rig{{TrackFilter{.cutoff = Cutoff{900}}, hall}, {fx(1), fx(2)}};
        rig.mostInBlock = blockSize;
        rig.song.effectsTurnedAround[fx(1)] = true;
        rig.goes(fx(2), ToEffect{fx(1)});
        rig.play(1000);
        rig.song.effects[fx(2)] = TrackFilter{.cutoff = Cutoff{1500}};
        rig.song.effectsTurnedAround[fx(2)] = true;
        rig.goes(fx(1), ToEffect{fx(2)});
        rig.goes(fx(2), ToMaster{});
        rig.play(2000);
        return rig.heard;
    };
    const TwoSides expected = render(512);
    CHECK(loudestOf(expected) > 0.01f);
    for (const int size : {1, 37, 441}) {
        CAPTURE(size);
        CHECK(furthestApart(render(size), expected) == 0);
    }
}
