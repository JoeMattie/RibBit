// How it sounds when Instrument Track Lock Mode is switched while a column plays, together with edits, Undo and Redo.

#include "core/edit/tests/TrackLockCases.h"
#include "synth/engine/LiveEngine.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <memory>
#include <vector>

using namespace iconsequence;

namespace {

constexpr int mostFrames = 6000;
constexpr int slower = 4;

/// An engine that tells which tracks sound. It works at a low sample rate, because the test plays many columns.
class HeardEngine {
public:
    HeardEngine() { engine.prepare(48000 / slower, mostFrames / slower); }

    /// The peaks of as much time as this many samples take at 48,000 a second.
    Levels play(int framesAt48000)
    {
        const int frames = framesAt48000 / slower;
        engine.takeLevels();
        engine.process(left.data(), right.data(), frames);
        return engine.takeLevels();
    }

    LiveEngine engine;

private:
    std::vector<float> left = std::vector<float>(mostFrames / slower);
    std::vector<float> right = std::vector<float>(mostFrames / slower);
};

void checkSilenceAfterStop(HeardEngine& heard)
{
    REQUIRE(heard.engine.stop());
    heard.play(mostFrames);
    for (int part = 0; part < 4; ++part) {
        const Levels levels = heard.play(mostFrames);
        CHECK(levels.left == 0.0f);
        CHECK(levels.right == 0.0f);
        CHECK(std::ranges::all_of(levels.tracks, [](float level) { return level == 0.0f; }));
    }
}

} // namespace

TEST_CASE("after a Track Lock switch the same tracks sound as in the song without the mode, and none longer than the column")
{
    constexpr int longEnoughToFade = 1000;
    constexpr int middleOfNextColumn = stepCount + stepCount / 2;
    for (const TrackLockCase& lockCase : trackLockCases()) {
        for (const bool inOneBlock : {true, false}) {
            CAPTURE(lockCase.name);
            CAPTURE(inOneBlock);
            HeardEngine locked;
            HeardEngine plain;
            WithoutTrackLock withoutTrackLock;
            Editor editor{lockCase.song};
            editor.onChange = [&] {
                locked.engine.setSong(editor.snapshot());
                plain.engine.setSong(std::make_shared<const Song>(withoutTrackLock.of(editor.song())));
            };
            editor.onChange();
            for (const Act& act : lockCase.before)
                carryOut(act, editor);
            REQUIRE(locked.engine.play({lockCase.place, 0}));
            REQUIRE(plain.engine.play({lockCase.place, 0}));

            playThrough(lockCase, editor, inOneBlock, [&](int frames, int step) {
                if (step > middleOfNextColumn)
                    return;
                const int fading = std::min(frames, longEnoughToFade);
                locked.play(fading);
                const Levels heard = locked.play(frames - fading);
                Levels expected;
                if (step < stepCount) {
                    plain.play(fading);
                    expected = plain.play(frames - fading);
                }
                if (frames == fading)
                    return;
                CAPTURE(step);
                for (int track = 0; track < trackCount; ++track) {
                    CAPTURE(track);
                    const bool sounds = heard.tracks[track] > 0.0f;
                    // Without the mode, a track may play an instrument that the song has while its own is gone.
                    const bool hasInstrument = track < static_cast<int>(editor.song().instruments.size());
                    if (step < stepCount && hasInstrument)
                        CHECK(sounds == (expected.tracks[track] > 0.0f));
                    if (step == middleOfNextColumn && contains(lockCase.goOn, track))
                        CHECK(sounds);
                    if (step == middleOfNextColumn && contains(lockCase.haveEnded, track))
                        CHECK_FALSE(sounds);
                }
            });
            checkSilenceAfterStop(locked);
        }
    }
}
