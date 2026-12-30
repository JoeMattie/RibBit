#include "synth/mix/GroupEffects.h"

#include "synth/mix/Limiter.h"
#include "synth/mix/ShortFade.h"
#include "tests/support/AllocationCount.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <optional>
#include <span>
#include <variant>
#include <vector>

using namespace iconsequence;

namespace {

constexpr double sampleRate = 48000;
constexpr double stepFrames = 6000;
constexpr int blockFrames = 160;
constexpr float rounding = 2e-7f;

using Sound = std::vector<float>;

/// All four tracks of each group together have a tone of their own, which goes on for ever.
float toneOf(std::size_t group, int frame)
{
    const double pitch = 110.0 * static_cast<double>(group + 1);
    return 0.2f * static_cast<float>(std::sin(2 * std::numbers::pi * pitch * frame / sampleRate + 0.1));
}

/// The four groups with a volume of 100%, and nothing else in the mix.
struct Groups {
    Groups() : effects(sampleRate, blockFrames), buffers(blockFrames) {}

    void play(const GroupPlaces& ofFirst, const GroupPlaces& ofLast, int blocks, bool firstSounds = true)
    {
        Song song;
        song.trackGroups[0].effects = ofFirst;
        song.trackGroups[3].effects = ofLast;
        effects.makeRoomFor(song);
        const HeardGroups wanted = groupEffectsOf(song);
        const TrackBlocks tracks = buffers.blocks(blockFrames);
        for (int block = 0; block < blocks; ++block) {
            for (std::size_t track = 0; track < tracks.size(); ++track)
                for (int frame = 0; frame < blockFrames; ++frame) {
                    const bool sounds = firstSounds || track >= tracksInPattern;
                    const float tone = sounds ? toneOf(track / tracksInPattern, frames() + frame) / 4 : 0;
                    tracks[track].left[frame] = tracks[track].right[frame] = tone;
                }
            const std::size_t before = left.size();
            left.resize(before + blockFrames);
            right.resize(left.size());
            const StereoBlock mix{std::span(left).subspan(before), std::span(right).subspan(before)};
            const std::size_t memory = allocationsOnThisThread();
            effects.begin(tracks, wanted, false);
            effects.letThrough(wanted, stepFrames, std::nullopt);
            if (!effects.isInUse())
                for (const StereoBlock& track : tracks)
                    add(mix, track);
            effects.addTo(mix);
            CHECK(allocationsOnThisThread() == memory);
        }
    }

    int frames() const { return static_cast<int>(left.size()); }

    GroupEffects effects;
    TrackBuffers buffers;
    Sound left, right;
};

/// What the first group should give: a chain that has had its sound from the start.
Sound expectedOf(const GroupPlaces& ofFirst, int blocksBefore, int blocksWith, int blocksAfter)
{
    EffectChain chain(sampleRate, blockFrames, Limiter::ceiling, Rack::group1);
    chain.makeRoomFor(ofFirst);
    Sound left(static_cast<std::size_t>((blocksBefore + blocksWith + blocksAfter) * blockFrames)), right;
    for (std::size_t frame = 0; frame < left.size(); ++frame)
        left[frame] = toneOf(0, static_cast<int>(frame));
    right = left;
    for (int block = 0; block < blocksBefore + blocksWith + blocksAfter; ++block) {
        const bool isThere = block >= blocksBefore && block < blocksBefore + blocksWith;
        chain.letThrough(StereoBlock{left, right}.part(block * blockFrames, blockFrames),
            chainOf(isThere ? ofFirst : GroupPlaces{}), stepFrames);
    }
    return left;
}

} // namespace

TEST_CASE("an effect that comes to four tracks while they sound fades in as on Master, and out again")
{
    const std::vector<Effect> kinds{Delay{.left = EchoSteps{1}, .right = EchoSteps{1}}, Reverb{},
        TrackFilter{.cutoff = Cutoff{300}}, Eq{}, Compressor{.threshold = CompressorThreshold{-36}},
        TubeDrive{.drive = TubeDriveAmount{70}}, Pumper{}, Gate{}, Tremolo{}, Amp{}, Fuzz{}, Crusher{},
        Distortion{}, RingMod{}, Chorus{}, Flanger{}, Maximizer{}, TinySpeaker{}, Stutter{}, Vinyl{}};
    REQUIRE(kinds.size() == std::variant_size_v<Effect> - 1);
    for (const Effect& kind : kinds) {
        CAPTURE(kind.index());
        const GroupPlaces effects{NoEffect{}, kind};
        Groups groups;
        groups.play({}, {}, 40);
        groups.play(effects, {}, 80);
        groups.play({}, {}, 80);
        Sound expected = expectedOf(effects, 40, 80, 80);
        // The other three have no effects, but wait for a maximizer. Their own test is in ExtraDelayTest.
        const auto isLate = std::holds_alternative<Maximizer>(kind);
        float furthest = 0;
        for (int frame = 0; frame < groups.frames(); ++frame) {
            if (isLate && frame >= 40 * blockFrames && frame < 130 * blockFrames)
                continue;
            float others = 0;
            for (std::size_t group = 1; group < 4; ++group)
                others += toneOf(group, frame);
            furthest = std::max(furthest, std::abs(groups.left[frame] - others - expected[frame]));
        }
        CHECK(furthest < 2 * rounding);
        CHECK(groups.effects.isInUse());
        groups.effects.startAfresh({});
        CHECK(groups.effects.isInUse()); // The groups still wait in there.
    }
}

TEST_CASE("nothing clicks when a maximizer comes to four tracks that sound, or goes, whatever is late already")
{
    const Maximizer calm{.loudness = MaximizerLoudness{0}};
    const auto steepest = [](const Sound& sound) {
        float most = 0;
        for (std::size_t frame = 1; frame < sound.size(); ++frame)
            most = std::max(most, std::abs(sound[frame] - sound[frame - 1]));
        return most;
    };
    Groups plain;
    plain.play({}, {}, 200);
    GroupPlaces before{}, ofLast{}, with{NoEffect{}, calm};
    int lateBefore = 0, lateWith = 144;
    SUBCASE("nothing") {}
    SUBCASE("nothing, and there is an EQ") { before = {Eq{}}; }
    SUBCASE("another group, as much") { ofLast[0] = calm, lateBefore = 144; }
    SUBCASE("another group, more") { ofLast = {calm, calm}, lateBefore = lateWith = 288; }
    SUBCASE("another group, less") { ofLast[2] = calm, with[2] = calm, lateBefore = 144, lateWith = 288; }
    with[0] = before[0];
    Groups groups;
    groups.play(before, ofLast, 40);
    groups.play(with, ofLast, 80);
    groups.play(before, ofLast, 80);
    const auto isLateBy = [&](int frames, int fromBlock, int toBlock) {
        float furthest = 0;
        for (int frame = fromBlock * blockFrames; frame < toBlock * blockFrames; ++frame)
            furthest = std::max(furthest, std::abs(groups.left[frame] - plain.left[frame - frames]));
        return furthest < 2 * rounding;
    };
    CHECK(isLateBy(lateBefore, 2, 40));
    CHECK(isLateBy(lateWith, 51, 120)); // After 20 ms and the longest wait before and after them.
    CHECK(isLateBy(lateBefore, 131, 200));
    groups.left.erase(groups.left.begin(), groups.left.begin() + lateBefore + 1);
    CHECK(steepest(groups.left) < 1.1f * steepest(plain.left));
}

TEST_CASE("a 4-track strip effect honors row Mix at 0%, 50%, and 100% with zero allocations")
{
    Groups dry;
    dry.play({TrackFilter{.isOn = false}}, {}, 20);
    for (const int mix : {0, 50, 100}) {
        CAPTURE(mix);
        const GroupPlaces effects{TrackFilter{.type = TrackFilter::Type::high, .cutoff = Cutoff{2000},
            .mix = EffectMix{mix}}};
        Groups groups;
        groups.play(effects, {}, 20);
        const Sound expectedFirst = expectedOf(effects, 0, 20, 0);
        float furthest = 0;
        for (int frame = 0; frame < groups.frames(); ++frame) {
            float others = 0;
            for (std::size_t group = 1; group < 4; ++group)
                others += toneOf(group, frame);
            furthest = std::max(furthest, std::abs(groups.left[frame] - others - expectedFirst[frame]));
        }
        CHECK(furthest < 2 * rounding);
        if (mix == 0)
            CHECK(groups.left == dry.left);
    }
}
