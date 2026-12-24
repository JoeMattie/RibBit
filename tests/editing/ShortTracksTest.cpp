// Every edit of every track of four slots, compared with the grid kept by hand. A difference here is the
// shortest there is.

#include "core/edit/Editor.h"
#include "core/edit/NoteLengths.h"
#include "core/edit/SlotCommands.h"
#include "tests/editing/PaperGrid.h"

#include <doctest/doctest.h>

#include <array>
#include <string>

using namespace iconsequence;

namespace {

constexpr PatternId onlyPattern{1};
constexpr int slotsUsed = 4;

using DragCommand = Command (*)(PatternId, const SlotRect&, SlotDistance);
constexpr DragCommand copyByDragging = copySlots; // copySlots() without a distance only fills the clipboard.

const std::array contents{Slot{Empty{}}, Slot{Hold{}}, Slot{Note{}}, Slot{PatternBreak{}}};
constexpr int trackKinds = 4 * 4 * 4 * 4;

/// The four slots begin at `firstStep` of track 0. The other slots are empty, but for a break on another track.
Song songWith(int trackKind, int firstStep, bool breakBelow)
{
    Song song = makeNewSong();
    Pattern& pattern = song.patterns[0];
    for (int slot = 0; slot < slotsUsed; ++slot, trackKind /= 4)
        pattern.at({0, firstStep + slot}) = contents[trackKind % 4];
    if (breakBelow)
        pattern.at({1, firstStep + 2}) = PatternBreak{};
    return song;
}

/// Tries every edit on one pattern, each from the same start.
class Trial {
public:
    Trial(const Song& start, int first) : song(start), before(PaperGrid::from(start.patterns[0])), firstStep(first) {}

    void tryAll()
    {
        const Note typed{.pitch = Pitch{72}};
        for (int step = firstStep; step < firstStep + slotsUsed; ++step) {
            const SlotPosition here{0, step};
            for (const Slot& slot : {Slot{Empty{}}, Slot{Hold{}}, Slot{typed}, Slot{PatternBreak{}}})
                check("setSlot", step, setSlot(onlyPattern, here, slot),
                    [&](PaperGrid& paper) { paper.write(here, slot); });
            checkHold(here);
            for (int count = 1; firstStep + slotsUsed >= step + count; ++count)
                tryBlock({.track = 0, .step = step, .tracks = 1, .steps = count});
            if (std::holds_alternative<Note>(song.patterns[0].at(here)))
                tryNote(here);
        }
    }

private:
    void checkHold(SlotPosition here)
    {
        PaperGrid paper = before;
        const bool allowed = paper.hold(here);
        compare("addHold", here.step, addHold(onlyPattern, here), paper, allowed);
    }

    void tryBlock(const SlotRect& rect)
    {
        check("clearSlots", rect.step, clearSlots(onlyPattern, rect), [&](PaperGrid& paper) { paper.clear(rect); });
        for (int distance = -slotsUsed; distance <= slotsUsed; ++distance) {
            CAPTURE(rect.steps);
            CAPTURE(distance);
            check("moveSlots", rect.step, moveSlots(onlyPattern, rect, {0, distance}),
                [&](PaperGrid& paper) { paper.drag(rect, 0, distance, false); });
            check("copySlots", rect.step, copyByDragging(onlyPattern, rect, {0, distance}),
                [&](PaperGrid& paper) { paper.drag(rect, 0, distance, true); });
        }
    }

    void tryNote(SlotPosition note)
    {
        for (int length = 0; length <= slotsUsed + 1; ++length) {
            CAPTURE(length);
            check("setNoteLength", note.step, setNoteLength(onlyPattern, note, length),
                [&](PaperGrid& paper) { paper.setLength(note, length); });
        }
        for (int track = 0; track < 2; ++track)
            for (int step = firstStep; step < firstStep + slotsUsed; ++step) {
                const SlotPosition target{track, step};
                if (!std::holds_alternative<Empty>(song.patterns[0].at(target)))
                    continue;
                CAPTURE(track);
                CAPTURE(step);
                check("copyNoteWithTail", note.step, copyNoteWithTail(onlyPattern, note, target),
                    [&](PaperGrid& paper) { paper.copyWithTail(note, target); });
            }
    }

    template <typename Edit>
    void check(const std::string& name, int at, const Command& command, Edit edit)
    {
        PaperGrid paper = before;
        edit(paper);
        compare(name, at, command, paper, true);
    }

    void compare(const std::string& name, int at, const Command& command, const PaperGrid& paper, bool allowed)
    {
        Editor editor(song);
        const Status status = editor.apply(command);
        const Pattern& after = editor.song().patterns[0];
        if (status.ok() == allowed && PaperGrid::from(after) == paper)
            return;
        FAIL_CHECK(name << " at " << at << " of \"" << readTrack(song.patterns[0], 0, stepCount) << "\" leaves \""
                        << readTrack(after, 0, stepCount) << "\", message \""
                        << (status.ok() ? "" : status.error().message) << "\", and the spec "
                        << (allowed ? "wants something else" : "refuses it"));
    }

    Song song;
    PaperGrid before;
    int firstStep;
};

} // namespace

TEST_CASE("every edit of every short track leaves what the spec says, at both ends of the pattern")
{
    for (const int firstStep : {0, stepCount - slotsUsed})
        for (const bool breakBelow : {false, true})
            for (int trackKind = 0; trackKind < trackKinds; ++trackKind) {
                CAPTURE(breakBelow);
                Trial(songWith(trackKind, firstStep, breakBelow), firstStep).tryAll();
            }
}
