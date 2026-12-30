#include "synth/engine/LiveEngine.h"
#include "synth/engine/tests/GainsInSongRig.h"
#include "tests/support/AllocationCount.h"

#include <algorithm>
#include <cmath>
#include <span>

using namespace iconsequence;
using namespace iconsequence::test;

namespace {

constexpr Flanger classicJet{.sync = false,
    .speed = FlangerSpeed{80},
    .depth = FlangerDepth{75},
    .delay = FlangerDelay{15},
    .feedback = FlangerFeedback{65},
    .stereo = FlangerStereo{70},
    .mix = FlangerMix{50},
    .throughZero = false};

constexpr Flanger syncedTz{.sync = true,
    .steps = FlangerSteps{8},
    .speed = FlangerSpeed{35},
    .depth = FlangerDepth{85},
    .delay = FlangerDelay{15},
    .feedback = FlangerFeedback{-60},
    .stereo = FlangerStereo{100},
    .mix = FlangerMix{50},
    .throughZero = true};

Song onGroup(Song song, const Effect& effect)
{
    song.effects.fill(NoEffect{});
    song.trackGroups[0].effects[0] = effect;
    return song;
}

Song onMaster(Song song, const Effect& effect)
{
    song.effects.fill(NoEffect{});
    song.masterEffects[1] = effect;
    return song;
}

float loudest(std::span<const float> sound)
{
    float most = 0.0f;
    for (const float s : sound)
        most = std::max(most, std::abs(s));
    return most;
}

} // namespace

TEST_CASE("a song keeps every sample while flanger is off or no track goes through it")
{
    static_assert(sizeof(SongPlayer) <= 24 * 1024);
    CHECK(sizeof(SongPlayer) <= 24 * 1024);

    Song song = notesThrough(classicJet);
    Song dry = song;
    dry.effects.fill(NoEffect{});
    const Sound expected = soundOf(dry, 4 * step);
    REQUIRE(soundOf(song, 4 * step) != expected);
    REQUIRE(soundOf(onGroup(song, classicJet), 4 * step) != expected);
    REQUIRE(soundOf(onMaster(song, classicJet), 4 * step) != expected);

    constexpr Flanger off{.isOn = false};
    SUBCASE("off in rack") { song.effects[1] = off; }
    SUBCASE("off on group") { song = onGroup(song, off); }
    SUBCASE("off on Master") { song = onMaster(song, off); }
    SUBCASE("no track send") { song.tracks[0].sends[1] = Volume{0}; }
    SUBCASE("only another track")
    {
        song.tracks[0].sends[1] = Volume{0};
        song.tracks[1].sends[1] = Volume{100};
    }
    CHECK(soundOf(song, 4 * step) == expected);
}

TEST_CASE("each Play out of silence sounds identical through flanger across rack, group, and Master")
{
    Flanger pedal = classicJet;
    SUBCASE("classic jet") {}
    SUBCASE("synced through-zero") { pedal = syncedTz; }

    Song song = notesThrough(pedal);
    SUBCASE("in the rack") {}
    SUBCASE("on a group") { song = onGroup(song, pedal); }
    SUBCASE("on Master") { song = onMaster(song, pedal); }

    Playing playing(song);
    playing.play();
    const Sound first = playing.record(3 * step);
    REQUIRE(first != soundOf(notesThrough(NoEffect{}), 3 * step));
    playing.record(1234);
    playing.player.stop();
    playing.record(24 * step);
    REQUIRE(playing.player.isSilent());
    CHECK(playing.player.isAtRest());
    playing.play();
    CHECK(playing.record(3 * step) == first);
}

TEST_CASE("synced flanger matches deterministic song phase across mid-song jump and variable block sizes")
{
    Song song = notesThrough(syncedTz);
    song.instruments[0].controls = {{"waveform", "saw"}, {"cutoff", 10000.0}, {"release", 50.0}};
    for (int s = 0; s < stepCount; s += 2)
        slotIn(song, 0, {0, s}) = Note{.pitch = Pitch{48}};
    Column second = song.order[0];
    second.identity = Identity();
    song.order.push_back(second);

    const auto renderAll = [&](int blockSize, bool loop = false) {
        const PlayableSong playable(std::make_shared<const Song>(song));
        SongPlayer player(sampleRate, {.loopPattern = loop, .repeatSong = false});
        player.makeRoomFor(song);
        player.play(startOfSong(song));
        const int total = 2 * stepCount * step;
        Sound left(static_cast<std::size_t>(total), 0.0f);
        Sound right(static_cast<std::size_t>(total), 0.0f);
        for (int pos = 0; pos < total; pos += blockSize) {
            const int count = std::min(blockSize, total - pos);
            player.render(playable,
                {std::span(left).subspan(static_cast<std::size_t>(pos), static_cast<std::size_t>(count)),
                    std::span(right).subspan(static_cast<std::size_t>(pos), static_cast<std::size_t>(count))});
        }
        return std::pair{left, right};
    };

    const auto [l512, r512] = renderAll(512);
    const auto [l73, r73] = renderAll(73);
    const auto [l17, r17] = renderAll(17);
    CHECK(l73 == l512);
    CHECK(r73 == r512);
    CHECK(l17 == l512);
    CHECK(r17 == r512);

    const auto looped = renderAll(512, true);
    CHECK(renderAll(73, true) == looped);
    CHECK(renderAll(17, true) == looped);

    // Jumping directly to position 1, step 4 converges to the exact same phase as continuous playback.
    const PlayableSong playable(std::make_shared<const Song>(song));
    SongPlayer jumper(sampleRate, {.loopPattern = false, .repeatSong = false});
    jumper.makeRoomFor(song);
    jumper.play(PlayPosition{1, 4});
    const int framesAfterJump = 8 * step;
    Sound jL(static_cast<std::size_t>(framesAfterJump), 0.0f);
    Sound jR(static_cast<std::size_t>(framesAfterJump), 0.0f);
    for (int pos = 0; pos < framesAfterJump; pos += 73) {
        const int count = std::min(73, framesAfterJump - pos);
        jumper.render(playable,
            {std::span(jL).subspan(static_cast<std::size_t>(pos), static_cast<std::size_t>(count)),
                std::span(jR).subspan(static_cast<std::size_t>(pos), static_cast<std::size_t>(count))});
    }
    const std::size_t offset = static_cast<std::size_t>((stepCount + 4) * step);
    // After 2 steps (for feedback/delay history to settle), live jump and continuous playback converge tightly.
    const std::size_t settle = static_cast<std::size_t>(2 * step);
    float maxDiff = 0.0f;
    for (std::size_t i = settle; i < static_cast<std::size_t>(framesAfterJump); ++i) {
        maxDiff = std::max(maxDiff, std::abs(jL[i] - l512[offset + i]));
        maxDiff = std::max(maxDiff, std::abs(jR[i] - r512[offset + i]));
    }
    CHECK(maxDiff < 0.002f);
}

TEST_CASE("flanger renders with zero allocations on the sound thread including song switch")
{
    Song first = notesThrough(syncedTz);
    first.masterEffects[0] = classicJet;
    Song second = first;
    second.identity = Identity();
    second.effects[1] = Flanger{.feedback = FlangerFeedback{90}, .throughZero = false};

    const PlayableSong playFirst(std::make_shared<const Song>(first));
    const PlayableSong playSecond(std::make_shared<const Song>(second));
    SongPlayer player(sampleRate);
    player.makeRoomFor(first);
    player.makeRoomFor(second);
    player.play(startOfSong(first));

    std::vector<float> left(256), right(256);
    const StereoBlock block{left, right};
    const std::size_t before = allocationsOnThisThread();
    for (int i = 0; i < 40; ++i)
        player.render(playFirst, block);
    for (int i = 0; i < 40; ++i)
        player.render(playSecond, block);
    CHECK(allocationsOnThisThread() == before);
    CHECK(loudest(left) > 0.0f);
}
