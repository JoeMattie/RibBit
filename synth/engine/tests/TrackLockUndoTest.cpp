// How it sounds when Undo goes back past a switch of Instrument Track Lock Mode in the middle of a column.

#include "core/edit/tests/TrackLockUndoCases.h"
#include "synth/engine/LiveEngine.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <variant>
#include <vector>

using namespace iconsequence;

namespace {

constexpr int halfStep = 3000; // At 120 BPM and 48,000 samples a second.

/// The instrument of the note that each track holds, or 0. The note ends with the next one on its track, with a stop, and
/// when its instrument is gone.
class HeldNotes {
public:
    void playStep(const SlotGrid& grid, int step, const Song& song)
    {
        for (int track = 0; track < trackCount; ++track) {
            const Slot& slot = grid.at({track, step});
            if (const auto* note = std::get_if<Note>(&slot))
                instruments.at(track) = note->instrument.value();
            else if (std::holds_alternative<Stop>(slot))
                instruments.at(track) = 0;
        }
        followInstruments(song);
    }

    void followInstruments(const Song& song)
    {
        for (int& instrument : instruments)
            if (instrument > static_cast<int>(song.instruments.size()))
                instrument = 0;
    }

    bool isHeld(int track) const { return instruments.at(track) != 0; }

private:
    std::array<int, trackCount> instruments{};
};

} // namespace

TEST_CASE("after Undo past a Track Lock switch no note sounds longer than in the column as it was last heard")
{
    for (const TrackLockUndoCase& undoCase : trackLockUndoCases()) {
        for (const bool inOneBlock : {true, false}) {
            CAPTURE(undoCase.name);
            CAPTURE(inOneBlock);
            LiveEngine engine;
            engine.prepare(48000, halfStep);
            Editor editor{undoCase.song};
            editor.onChange = [&] { engine.setSong(editor.snapshot()); };
            for (const Command& command : undoCase.before)
                REQUIRE(editor.apply(command).ok());
            const SlotGrid begun = slotsOf(editor.song(), editor.song().order.at(undoCase.place));
            REQUIRE(engine.play({undoCase.place, 0}));

            std::vector<float> left(halfStep);
            std::vector<float> right(halfStep);
            const auto levelsOf = [&](int frames) {
                engine.takeLevels();
                engine.process(left.data(), right.data(), frames);
                return engine.takeLevels();
            };
            HeldNotes held;
            playThrough(undoCase, editor, inOneBlock, [&](int half) {
                const int step = half / 2;
                const Song& song = editor.song();
                if (half % 2 == 0) {
                    const bool isNext = step >= stepCount;
                    held.playStep(isNext ? slotsOf(song, song.order.at(undoCase.nextPlace)) : begun, step % stepCount, song);
                    levelsOf(halfStep);
                    return;
                }
                held.followInstruments(song);
                levelsOf(halfStep / 2); // What ended may take this long to fade out.
                const Levels levels = levelsOf(halfStep / 2);
                if (undoCase.isKnownLimit && inOneBlock)
                    return;
                for (int track = 0; track < trackCount; ++track) {
                    CAPTURE(step);
                    CAPTURE(track);
                    CHECK((levels.tracks[track] > 0.0f) == held.isHeld(track));
                }
            });

            REQUIRE(engine.stop());
            levelsOf(halfStep);
            for (int half = 0; half < 8; ++half) {
                const Levels levels = levelsOf(halfStep);
                CHECK(levels.left == 0.0f);
                CHECK(levels.right == 0.0f);
                CHECK(std::ranges::all_of(levels.tracks, [](float level) { return level == 0.0f; }));
            }
        }
    }
}
