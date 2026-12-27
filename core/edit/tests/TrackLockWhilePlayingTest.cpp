// Switching Instrument Track Lock Mode while a column plays.

#include "core/edit/Editor.h"
#include "core/edit/SlotCommands.h"
#include "core/edit/SongCommands.h"
#include "core/edit/TrackLockCommands.h"
#include "core/playback/Sequencer.h"
#include "tests/support/Songs.h"

#include <doctest/doctest.h>

#include <map>
#include <variant>
#include <vector>

using namespace iconsequence;

namespace {

/// Which instrument each track plays. Both count as on screen, from 1.
using Heard = std::map<int, int>;

/// Pattern 0 stands in the first and in the third row, and pattern 1 stands nowhere. Each has the same note on every step
/// of its first track. Track Lock is on, and the first four steps are over.
struct SharedPatternPlays {
    SharedPatternPlays()
    {
        change(switchTrackLockOn({}));
        sequencer.play({0, 0});
        REQUIRE(hearSteps(4) == Heard{{1, 1}, {9, 9}});
    }

    static Song song()
    {
        Song song = songOf({.id = patternWithNumber(0)});
        song.patterns.push_back({.id = patternWithNumber(1)});
        for (Pattern& pattern : song.patterns)
            pattern.slots.at(0).fill(Note{.pitch = Pitch{60 + shownNumber(pattern.id)}});
        song.order.at(0).at(2) = patternWithNumber(0);
        return song;
    }

    void change(const Command& command) { REQUIRE(editor.apply(command).ok()); }

    /// Every track may play only one instrument during these steps.
    Heard hearSteps(int steps)
    {
        events.clear();
        sequencer.render(editor.song(), steps * 6000, events);
        Heard heard;
        for (const NoteEvent& event : events)
            if (const auto* start = std::get_if<NoteStart>(&event.action))
                CHECK(heard.emplace(event.track + 1, start->note.instrument.value()).first->second
                    == start->note.instrument.value());
        return heard;
    }

    Editor editor{song()};
    Sequencer sequencer{48000}; // At 120 BPM, a step is 6000 samples long.
    std::vector<NoteEvent> events;
};

} // namespace

TEST_CASE("after Track Lock goes off, an edit is heard at once, and only in its own row")
{
    SharedPatternPlays session;
    session.change(switchTrackLockOff());
    session.hearSteps(1);
    SUBCASE("in the row that got the copy")
    {
        session.change(setInstrumentOfNotes(0, SlotRect::wholeTrack(8), InstrumentNumber{5}));
        CHECK(session.hearSteps(4) == Heard{{1, 1}, {9, 5}});
    }
    SUBCASE("in the row that kept the pattern")
    {
        session.change(setInstrumentOfNotes(0, SlotRect::wholeTrack(0), InstrumentNumber{5}));
        CHECK(session.hearSteps(4) == Heard{{1, 5}, {9, 9}});
    }
}

TEST_CASE("a row whose pattern was changed in the song plays its old one to the end when Track Lock goes off")
{
    SharedPatternPlays session;
    SUBCASE("another pattern")
    {
        session.change(setInOrder({0, 2}, patternWithNumber(1)));
        CHECK(session.hearSteps(1) == Heard{{1, 1}, {9, 9}});
        session.change(switchTrackLockOff());
        CHECK(session.hearSteps(stepCount - 5) == Heard{{1, 1}, {9, 9}});
        CHECK(session.hearSteps(1) == Heard{{1, 1}, {9, 9}});
        CHECK(std::get<NoteStart>(session.events.back().action).note.pitch == Pitch{61}); // Pattern 1.
        session.change(setInstrumentOfNotes(0, SlotRect::wholeTrack(8), InstrumentNumber{5}));
        CHECK(session.hearSteps(1) == Heard{{1, 1}, {9, 5}});
    }
    SUBCASE("moved to a row that was empty")
    {
        session.change(movePattern({0, 2}, {0, 1}));
        session.change(movePattern({0, 0}, {0, 3}));
        CHECK(session.hearSteps(1) == Heard{{1, 1}, {9, 9}});
        session.change(switchTrackLockOff());
        CHECK(session.hearSteps(stepCount - 5) == Heard{{1, 1}, {9, 9}});
        CHECK(session.hearSteps(1) == Heard{{5, 5}, {13, 13}});
    }
}
