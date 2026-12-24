#include "synth/engine/SongPlayer.h"
#include "synth/voices/tests/Measure.h"
#include "tests/support/AllocationCount.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

using namespace iconsequence;
using namespace iconsequence::measure;

namespace {

/// Every track plays a new note on every step but the glides, as loud as it goes.
Song busySong(int beatsPerMinute = 280)
{
    Song song = makeNewSong();
    song.tempo = Tempo{beatsPerMinute};
    song.shuffle = Shuffle{100};
    song.instruments[0].controls = {{"volume", 2.0}, {"release", 10000.0}};
    for (int track = 0; track < trackCount; ++track) {
        song.tracks[static_cast<std::size_t>(track)].volume = Volume{100};
        for (int step = 0; step < stepCount; ++step)
            song.patterns[0].at({track, step}) =
                Note{.pitch = Pitch{36 + (track * 11 + step * 5) % 84}, .glide = step % 5 == 4};
    }
    return song;
}

struct Sound {
    std::vector<float> left;
    std::vector<float> right;
};

/// `framesBefore` is how long the player already runs when the song starts.
Sound playSong(const Song& song, double seconds, int blockFrames, int framesBefore = 0)
{
    const PlayableSong playable(std::make_shared<const Song>(song));
    SongPlayer player(sampleRate);
    std::vector<float> silence(static_cast<std::size_t>(2 * framesBefore));
    player.render(playable, {std::span(silence).first(silence.size() / 2), std::span(silence).last(silence.size() / 2)});
    player.play(startOfSong(song));

    const auto frames = static_cast<std::size_t>(framesIn(seconds));
    Sound sound{std::vector<float>(frames), std::vector<float>(frames)};
    const StereoBlock whole{sound.left, sound.right};
    const std::size_t before = allocationsOnThisThread();
    for (int start = 0; start < whole.frames(); start += blockFrames)
        player.render(playable, whole.part(start, std::min(blockFrames, whole.frames() - start)));
    CHECK(allocationsOnThisThread() == before);
    return sound;
}

} // namespace

TEST_CASE("one note at full velocity plays 18 dB below full scale")
{
    Song song = makeNewSong();
    song.patterns[0].at({0, 0}) = Note{};
    const Sound sound = playSong(song, 1, 512);
    CHECK(std::abs(decibels(powerOf(std::span(sound.left).subspan(4410))) + 18) < 0.2);
}

TEST_CASE("eight loud tracks stay below full scale")
{
    const Sound sound = playSong(busySong(), 5, 512);
    CHECK(peakOf(sound.left) <= 0.9701);
    CHECK(peakOf(sound.right) <= 0.9701);
    CHECK(powerOf(sound.left) > 0.1);
}

TEST_CASE("a song sounds the same with every buffer size, to the last bit")
{
    // The tempos put the notes and the glides on every place between two updates of the controls.
    for (const int beatsPerMinute : {133, 252, 280}) {
        const Song song = busySong(beatsPerMinute);
        const Sound whole = playSong(song, 0.5, 1 << 20);
        for (const int blockFrames : {1, 37, 512}) {
            CAPTURE(beatsPerMinute);
            CAPTURE(blockFrames);
            const Sound parts = playSong(song, 0.5, blockFrames);
            CHECK(parts.left == whole.left);
            CHECK(parts.right == whole.right);
        }
    }
}

TEST_CASE("a song sounds the same whenever it starts, to the last bit")
{
    const Sound whole = playSong(busySong(), 0.3, 512);
    for (int framesBefore = 1; framesBefore < 16; ++framesBefore) {
        CAPTURE(framesBefore);
        const Sound later = playSong(busySong(), 0.3, 512, framesBefore);
        CHECK(later.left == whole.left);
        CHECK(later.right == whole.right);
    }
}
