#include "core/edit/Editor.h"
#include "core/edit/SlotCommands.h"
#include "synth/engine/SongPlayer.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <vector>

using namespace iconsequence;

TEST_CASE("a note placed in the grid is heard from its exact sample")
{
    Editor editor;
    const PatternId pattern = editor.song().order[0];
    REQUIRE(editor.apply(setSlot(pattern, {.track = 5, .step = 3}, Note{.pitch = Pitch{69}})).ok());

    for (const int blockSize : {1, 441, 512, 30000}) {
        CAPTURE(blockSize);
        std::vector<float> left(30000);
        std::vector<float> right(30000);
        const StereoBlock whole{left, right};
        const PlayableSong song(editor.snapshot());

        SongPlayer player(44100.0);
        player.play(startOfSong(editor.song()));
        for (int start = 0; start < whole.frames(); start += blockSize)
            player.render(song, whole.part(start, std::min(blockSize, whole.frames() - start)));

        // At 120 beats a minute a step is 5512.5 samples, so step 4 of the grid is due at 16537.5.
        const auto firstSound = std::ranges::find_if(left, [](float sample) { return sample != 0.0f; });
        CHECK(firstSound - left.begin() == 16538 + player.delayFrames());
        CHECK(left == right);
    }
}
