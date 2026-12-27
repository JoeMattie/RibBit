// How it sounds when Instrument Track Lock Mode is switched while a column plays, together with edits, Undo and Redo.

#include "core/edit/tests/TrackLockCases.h"
#include "synth/engine/LiveEngine.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <memory>
#include <optional>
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

TEST_CASE("after a Track Lock switch the same tracks sound as without the mode, and none of their notes longer than the column")
{
    constexpr int longEnoughToFade = 1000;
    constexpr int middleOfNextColumn = stepCount + stepCount / 2;
    for (const TrackLockCase& lockCase : trackLockCases()) {
        for (const bool inOneBlock : {true, false}) {
            CAPTURE(lockCase.name);
            CAPTURE(inOneBlock);
            HeardEngine locked;
            HeardEngine plain; // Plays the first column as it is without the mode.
            HeardEngine fresh; // Begins with the next column.
            WithoutTrackLock withoutTrackLock;
            Editor editor{lockCase.song};
            editor.onChange = [&] {
                withoutTrackLock.notice(editor.snapshot());
                locked.engine.setSong(editor.snapshot());
                plain.engine.setSong(std::make_shared<const Song>(withoutTrackLock.of(editor.song())));
            };
            editor.onChange();
            for (const Act& act : lockCase.before)
                carryOut(act, editor);
            REQUIRE(locked.engine.play({lockCase.place, 0}));
            REQUIRE(plain.engine.play({lockCase.place, 0}));

            std::optional<Identity> lastSwitch = editor.song().trackLockSwitch;
            bool isSwitched = false; // If not, held notes go on into the next column.
            int lastStep = 0;
            bool hasEnded = false;
            playThrough(lockCase, editor, inOneBlock, [&](int frames, int step) {
                if (step > middleOfNextColumn)
                    return;
                isSwitched = isSwitched || editor.song().trackLockSwitch.value != lastSwitch;
                lastSwitch = editor.song().trackLockSwitch;
                const int fading = std::min(frames, longEnoughToFade);
                locked.play(fading);
                const PlayPosition position = locked.engine.playhead().position;
                if (!hasEnded && position.step < lastStep) {
                    hasEnded = true;
                    fresh.engine.setSong(editor.snapshot());
                    REQUIRE(fresh.engine.play(position));
                }
                lastStep = position.step;
                HeardEngine& expected = hasEnded ? fresh : plain;
                expected.play(fading);
                if (frames == fading)
                    return;
                const Levels heard = locked.play(frames - fading);
                const Levels wanted = expected.play(frames - fading);
                CAPTURE(step);
                for (int track = 0; track < trackCount; ++track) {
                    CAPTURE(track);
                    // Without the mode, a track may play an instrument that the song has while its own is gone.
                    const bool hasInstrument = track < static_cast<int>(editor.song().instruments.size());
                    if (hasEnded ? isSwitched : isExact(lockCase, inOneBlock) && hasInstrument)
                        CHECK((heard.tracks[track] > 0.0f) == (wanted.tracks[track] > 0.0f));
                }
            });
            CHECK(hasEnded);
            checkSilenceAfterStop(locked);
        }
    }
}
