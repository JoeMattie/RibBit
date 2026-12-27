// Which notes play when Undo goes back past a switch of Instrument Track Lock Mode in the middle of a column.

#include "core/edit/tests/TrackLockUndoCases.h"
#include "core/playback/Sequencer.h"

#include <doctest/doctest.h>

#include <array>
#include <string>
#include <variant>
#include <vector>

using namespace iconsequence;

namespace {

constexpr int halfStep = 3000; // At 120 BPM and 48,000 samples a second.

/// One line for each note and each stop of a column, so a difference is easy to read.
using ColumnText = std::string;

ColumnText lineOf(int step, int track, const Note* note)
{
    const std::string where = "step " + std::to_string(step) + " track " + std::to_string(track);
    if (!note)
        return where + " stop\n";
    return where + " pitch " + std::to_string(note->pitch.value()) + " instrument "
        + std::to_string(note->instrument.value()) + (note->glide ? " glide\n" : "\n");
}

/// What this place of the song holds.
ColumnText written(const Song& song, int place)
{
    const SlotGrid grid = slotsOf(song, song.order.at(static_cast<std::size_t>(place)));
    ColumnText text;
    for (int step = 0; step < stepCount; ++step)
        for (int track = 0; track < trackCount; ++track)
            if (const Slot& slot = grid.at({track, step}); !std::holds_alternative<Empty>(slot))
                text += lineOf(step, track, std::get_if<Note>(&slot));
    return text;
}

} // namespace

TEST_CASE("after Undo past a Track Lock switch the column goes on as last heard, and then the restored song plays")
{
    for (const TrackLockUndoCase& undoCase : trackLockUndoCases()) {
        for (const bool inOneBlock : {true, false}) {
            CAPTURE(undoCase.name);
            CAPTURE(inOneBlock);
            Editor editor{undoCase.song};
            for (const Command& command : undoCase.before)
                REQUIRE(editor.apply(command).ok());
            const ColumnText begun = written(editor.song(), undoCase.place);

            Sequencer sequencer{48000};
            sequencer.play({undoCase.place, 0});
            std::array<ColumnText, 2> heard;
            playThrough(undoCase, editor, inOneBlock, [&](int half) {
                std::vector<NoteEvent> events;
                sequencer.render(editor.song(), halfStep, events);
                for (const NoteEvent& event : events) {
                    REQUIRE(event.frame == 0);
                    const auto* start = std::get_if<NoteStart>(&event.action);
                    const Note* note = start ? &start->note : nullptr;
                    heard.at(half / (2 * stepCount)) += lineOf(half / 2 % stepCount, event.track, note);
                }
            });
            if (!(undoCase.isKnownLimit && inOneBlock))
                CHECK(heard[0] == begun);
            CHECK(heard[1] == written(editor.song(), undoCase.nextPlace));
        }
    }
}
