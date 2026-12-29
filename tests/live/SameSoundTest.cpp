// The same song always gives the same samples: in blocks of any size, played live or exported.

#include "core/model/Racks.h"
#include "export/render/NoTinyNumbers.h"
#include "export/render/SongRender.h"
#include "synth/mix/Mixer.h"
#include "tests/live/Performer.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <random>
#include <vector>

using namespace iconsequence;

namespace {

struct Sound {
    std::vector<float> left;
    std::vector<float> right;
    friend bool operator==(const Sound&, const Sound&) = default;
};

/// Plays the song once in a fresh engine, in blocks of these sizes. The silence at the start, which comes from
/// the delay of the limiter and of a Maximizer, is left out. `watched` is the place of an effect that a person looks
/// at.
Sound playLive(const Song& song,
    int frames,
    const std::function<int()>& nextBlockFrames,
    std::optional<int> watched = std::nullopt)
{
    const NoTinyNumbers asInTheApp; // Its sound thread calculates like this, and so does an export.
    LiveEngine engine;
    engine.prepare(44100, 512);
    engine.watchedSound().watch(watched);
    engine.setSong(std::make_shared<const Song>(song));
    engine.setOptions({.repeatSong = false});
    engine.play(startOfSong(song));
    Sound sound;
    int done = 0;
    while (done < frames + engine.delayFrames()) { // It knows the delay of the song once some of it has played.
        const int count = std::min(nextBlockFrames(), frames + engine.delayFrames() - done);
        for (std::vector<float>* side : {&sound.left, &sound.right})
            side->resize(static_cast<std::size_t>(done + count));
        engine.process(sound.left.data() + done, sound.right.data() + done, count);
        done += count;
    }
    for (std::vector<float>* side : {&sound.left, &sound.right})
        side->erase(side->begin(), side->end() - frames);
    return sound;
}

Sound exportSong(const Song& song)
{
    Sound sound;
    const auto receive = [&](StereoBlock block) -> Status {
        sound.left.insert(sound.left.end(), block.left.begin(), block.left.end());
        sound.right.insert(sound.right.end(), block.right.begin(), block.right.end());
        return Done{};
    };
    const Status status = renderSong(song, {}, receive);
    if (!status.ok())
        REQUIRE_MESSAGE(status.ok(), status.error().message);
    return sound;
}

/// Plays while the song, the tracks' keys and the playhead change at fixed samples.
Sound playWithChanges(unsigned seed, int blockFrames)
{
    std::mt19937 dice(seed);
    Song song = randomSong(dice);
    LiveEngine engine;
    engine.prepare(44100, 512);
    engine.setSong(std::make_shared<const Song>(song));
    engine.play(startOfSong(song));
    Sound sound;
    for (int part = 0; part < 12; ++part) {
        std::vector<float> left(7001);
        std::vector<float> right(7001);
        for (int start = 0; start < 7001; start += blockFrames)
            engine.process(left.data() + start, right.data() + start, std::min(blockFrames, 7001 - start));
        sound.left.insert(sound.left.end(), left.begin(), left.end());
        sound.right.insert(sound.right.end(), right.begin(), right.end());

        const Song other = randomSong(dice);
        song.tempo = other.tempo;
        song.instruments = other.instruments;
        song.tracks[static_cast<std::size_t>(part % trackCount)].volume = Volume{part * 9};
        song.tracks[static_cast<std::size_t>(part % trackCount)].sends = other.tracks[0].sends;
        song.effects = other.effects;
        song.effectGoals = other.effectGoals;
        song.effectsTurnedAround = other.effectsTurnedAround;
        song.masterEffects = other.masterEffects;
        song.trackGroups = other.trackGroups;
        engine.setSong(std::make_shared<const Song>(song));
        engine.keyDown(part % trackCount, Note{.pitch = Pitch{50 + part}, .glide = part % 2 == 0});
        engine.keyUp((part + 1) % trackCount);
        if (part % 4 == 3)
            engine.play({.place = 1, .step = 0});
    }
    return sound;
}

/// Two silent sounds would also be the same. Some random songs are very quiet, such as with an EQ on Master.
bool isHeard(const Sound& sound)
{
    return std::max(loudestSample(sound.left), loudestSample(sound.right)) > 0.0002f;
}

} // namespace

TEST_CASE("every buffer size gives the same bytes, also sizes that change all the time")
{
    for (unsigned seed = 1; seed <= 2; ++seed) {
        CAPTURE(seed);
        std::mt19937 dice(seed);
        const Song song = randomSong(dice);
        constexpr int frames = 60000;
        const Sound whole = playLive(song, frames, [] { return frames; });
        CHECK(isHeard(whole));
        for (const int blockFrames : {1, 37, 441, 512, 4096}) {
            CAPTURE(blockFrames);
            CHECK(playLive(song, frames, [=] { return blockFrames; }) == whole);
        }
        CHECK(playLive(song, frames, [&] { return 1 + static_cast<int>(dice() % 1500); }) == whole);
    }
}

TEST_CASE("every buffer size gives the same bytes while tempo, sounds, faders and keys change")
{
    for (unsigned seed = 21; seed <= 22; ++seed) {
        CAPTURE(seed);
        const Sound whole = playWithChanges(seed, 7001);
        CHECK(isHeard(whole));
        for (const int blockFrames : {1, 37, 441, 512, 4096}) {
            CAPTURE(blockFrames);
            CHECK(playWithChanges(seed, blockFrames) == whole);
        }
    }
}

TEST_CASE("a command that changes nothing does not start the last note again")
{
    // The note is on step 2, at sample 5513, and the first block ends 100 samples later.
    Song song = makeNewSong();
    song.patterns[0].at({0, 1}) = Note{};
    std::vector<std::vector<float>> recordings;
    for (const bool letsGoOfUnusedTrack : {false, true}) {
        LiveEngine engine;
        engine.prepare(44100, 512);
        engine.setSong(std::make_shared<const Song>(song));
        engine.play(startOfSong(song));
        std::vector<float> left(9000);
        std::vector<float> right(9000);
        engine.process(left.data(), right.data(), 5613);
        if (letsGoOfUnusedTrack)
            engine.keyUp(5);
        engine.process(left.data() + 5613, right.data() + 5613, 9000 - 5613);
        recordings.push_back(left);
    }
    CHECK(recordings[0] == recordings[1]);
}

TEST_CASE("an exported song is the sound that plays live, byte for byte")
{
    for (unsigned seed = 11; seed <= 14; ++seed) {
        CAPTURE(seed);
        std::mt19937 dice(seed);
        const Song song = randomSong(dice);
        const Sound exported = exportSong(song);
        REQUIRE_FALSE(exported.left.empty());
        CHECK(isHeard(exported));
        CHECK(playLive(song, static_cast<int>(exported.left.size()), [] { return 512; }) == exported);
    }
}

TEST_CASE("the flat EQ of a new song changes no sample, in blocks of any size, in a file and while somebody looks")
{
    const Effect eq = makeNewSong().masterEffects.front();
    REQUIRE(eq == Effect{Eq{}});
    for (unsigned seed = 31; seed <= 32; ++seed) {
        CAPTURE(seed);
        std::mt19937 dice(seed);
        Song plain = randomSong(dice);
        plain.masterEffects = {};
        Song withEq = plain;
        withEq.masterEffects.front() = eq;
        const Sound file = exportSong(plain);
        CHECK(isHeard(file));
        CHECK(exportSong(withEq) == file);

        constexpr int frames = 60000;
        const Sound expected = playLive(plain, frames, [] { return 512; });
        for (const int blockFrames : {1, 37, 441, 512, 4096}) {
            CAPTURE(blockFrames);
            for (const std::optional<int> watched : {std::optional<int>{}, std::optional{firstPlaceOf(Rack::master)}})
                CHECK(playLive(withEq, frames, [=] { return blockFrames; }, watched) == expected);
        }
    }
}

TEST_CASE("an EQ on Master changes no sample any more, soon after its last band has gone back to 0 dB")
{
    constexpr int rate = 44100, blockFrames = 441;
    Song flat = makeNewSong();
    flat.patterns[0].at({0, 0}) = Note{};
    flat.masterVolume = Volume{10}; // So the limiter has nothing to do.
    Song plain = flat, lifted = flat;
    plain.masterEffects = {};
    std::get<Eq>(lifted.masterEffects.front()).bands[2].gain = EqGain{12};
    const auto play = [&](const Song& before, const Song& between) {
        LiveEngine engine;
        engine.prepare(rate, blockFrames);
        engine.setSong(std::make_shared<const Song>(before));
        engine.play(startOfSong(before));
        std::vector<float> left(rate), right(rate);
        for (int start = 0; start < rate; start += blockFrames) {
            if (start == rate / 10)
                engine.setSong(std::make_shared<const Song>(between));
            if (start == rate / 5)
                engine.setSong(std::make_shared<const Song>(before));
            engine.process(left.data() + start, right.data() + start, blockFrames);
        }
        return left;
    };
    const auto expected = play(plain, plain), moved = play(flat, lifted);
    CHECK(moved != expected);
    const auto from = [](const std::vector<float>& sound, int frame) {
        return std::vector(sound.begin() + frame, sound.end());
    };
    constexpr int soonAfter = rate / 5 + rate / 20;
    CHECK(loudestSample(from(expected, soonAfter)) > 0);
    CHECK(from(moved, soonAfter) == from(expected, soonAfter));
}
