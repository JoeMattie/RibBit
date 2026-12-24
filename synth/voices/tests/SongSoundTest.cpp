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
Song busySong()
{
    Song song = makeNewSong();
    song.tempo = Tempo{280};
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

Sound playSong(const Song& song, double seconds, int blockFrames)
{
    const PlayableSong playable(std::make_shared<const Song>(song));
    SongPlayer player(sampleRate);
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
    const Sound whole = playSong(busySong(), 1, 1 << 20);
    for (const int blockFrames : {1, 37, 441, 512, 4096}) {
        CAPTURE(blockFrames);
        const Sound parts = playSong(busySong(), 1, blockFrames);
        CHECK(parts.left == whole.left);
        CHECK(parts.right == whole.right);
    }
}
