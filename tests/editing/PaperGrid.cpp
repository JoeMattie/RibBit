#include "tests/editing/PaperGrid.h"

#include <iterator>
#include <sstream>
#include <stdexcept>
#include <vector>

namespace iconsequence {

namespace {

constexpr std::array noteNames{"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
constexpr int pitchOfC0 = 36;

bool isIn(const SlotRect& rect, int track, int step)
{
    return track >= rect.track && track < rect.track + rect.tracks && step >= rect.step
        && step < rect.step + rect.steps;
}

} // namespace

PaperGrid::Cell PaperGrid::cellOf(const Slot& slot)
{
    if (const auto* note = std::get_if<Note>(&slot))
        return {'n', note->pitch.value(), note->instrument.value(), note->velocity.value(), note->glide};
    if (std::holds_alternative<Hold>(slot))
        return {.kind = 'h'};
    if (std::holds_alternative<PatternBreak>(slot))
        return {.kind = 'b'};
    return {};
}

PaperGrid PaperGrid::from(const Pattern& pattern)
{
    PaperGrid grid;
    for (int track = 0; track < 8; ++track)
        for (int step = 0; step < 32; ++step)
            grid.cells[track][step] = cellOf(pattern.at({track, step}));
    return grid;
}

template <typename Change>
void PaperGrid::eachNote(const SlotRect& rect, Change change)
{
    for (int track = 0; track < 8; ++track)
        for (int step = 0; step < 32; ++step)
            if (isIn(rect, track, step) && cells[track][step].kind == 'n')
                change(cells[track][step]);
}

PaperGrid::Followed PaperGrid::followedBy(int track, int step, const Slots& written) const
{
    int start = step;
    while (start >= 0 && cells[track][start].kind == 'h')
        --start;
    if (start < 0)
        return {Followed::Kind::patternBefore};
    if (cells[track][start].kind == 'n')
        return {Followed::Kind::note, start, written[track][start]};
    return {Followed::Kind::nothing};
}

void PaperGrid::settleTails(const PaperGrid& before, const Slots& written, const SlotRect* moved)
{
    // All marks are judged by the grid as the edit left it. One by one, a note put before two leftover marks
    // would only take the first away, and the second would follow nothing, as before.
    const PaperGrid after = *this;
    for (int track = 0; track < 8; ++track)
        for (int step = 0; step < 32; ++step) {
            if (after.cells[track][step].kind != 'h' || written[track][step])
                continue;
            const Followed was = before.followedBy(track, step, {});
            const Followed is = after.followedBy(track, step, written);
            const bool itsNoteMovedAway = moved && was.kind == Followed::Kind::note && isIn(*moved, track, was.step);
            const bool staysBehind = itsNoteMovedAway && is.kind == Followed::Kind::nothing;
            if (is != was && !staysBehind)
                cells[track][step] = {};
        }
}

void PaperGrid::write(SlotPosition position, const Slot& slot)
{
    const PaperGrid before = *this;
    Cell& cell = cells[position.track][position.step];
    const bool changesNote = cell.kind == 'n' && std::holds_alternative<Note>(slot);
    cell = cellOf(slot);
    Slots written{};
    written[position.track][position.step] = !changesNote; // A note that is only changed is still the same one.
    settleTails(before, written);
}

void PaperGrid::clear(const SlotRect& rect)
{
    const PaperGrid before = *this;
    empty(rect);
    settleTails(before, {});
}

void PaperGrid::empty(const SlotRect& rect)
{
    for (int track = 0; track < rect.tracks; ++track)
        for (int step = 0; step < rect.steps; ++step)
            cells[rect.track + track][rect.step + step] = {};
}

bool PaperGrid::isCopiedBy(const SlotBlock& block, const SlotRect& rect) const
{
    if (block.tracks != rect.tracks || block.steps != rect.steps || std::ssize(block.slots) != rect.tracks * rect.steps)
        return false;
    for (int track = 0; track < rect.tracks; ++track)
        for (int step = 0; step < rect.steps; ++step)
            if (cellOf(block.slots[track * rect.steps + step]) != cells[rect.track + track][rect.step + step])
                return false;
    return true;
}

void PaperGrid::paste(SlotPosition topLeft, const SlotBlock& block, bool gapsErase)
{
    const PaperGrid before = *this;
    Slots written{};
    for (int track = 0; track < block.tracks; ++track)
        for (int step = 0; step < block.steps; ++step) {
            const Cell cell = cellOf(block.slots.at(track * block.steps + step));
            const bool fallsOff = topLeft.track + track > 7 || topLeft.step + step > 31;
            if (fallsOff || (!gapsErase && cell.kind == ' '))
                continue;
            cells[topLeft.track + track][topLeft.step + step] = cell;
            written[topLeft.track + track][topLeft.step + step] = true;
        }
    settleTails(before, written);
}

void PaperGrid::drag(const SlotRect& rect, int tracksDown, int stepsRight, bool copies)
{
    SlotRect now = rect;
    for (; tracksDown > 0 && now.track + now.tracks < 8; --tracksDown)
        ++now.track;
    for (; tracksDown < 0 && now.track > 0; ++tracksDown)
        --now.track;
    for (; stepsRight > 0 && now.step + now.steps < 32; --stepsRight)
        ++now.step;
    for (; stepsRight < 0 && now.step > 0; ++stepsRight)
        --now.step;
    if (now == rect)
        return; // Letting go where the drag started changes nothing.

    const PaperGrid before = *this;
    Slots written{};
    if (!copies)
        empty(rect);
    for (int track = 0; track < rect.tracks; ++track)
        for (int step = 0; step < rect.steps; ++step) {
            const Cell& cell = before.cells[rect.track + track][rect.step + step];
            if (cell.kind == ' ')
                continue;
            cells[now.track + track][now.step + step] = cell;
            written[now.track + track][now.step + step] = true;
        }
    settleTails(before, written, copies ? nullptr : &rect);
}

bool PaperGrid::transpose(const SlotRect& rect, int semitones, int instrumentToLeaveAlone)
{
    const PaperGrid before = *this;
    bool allFit = true;
    eachNote(rect, [&](Cell& cell) {
        if (cell.instrument == instrumentToLeaveAlone)
            return;
        cell.pitch += semitones;
        allFit = allFit && cell.pitch >= 36 && cell.pitch <= 120;
    });
    if (!allFit)
        *this = before;
    return allFit;
}

void PaperGrid::rotateRight(const SlotRect& rect)
{
    for (int track = rect.track; track < rect.track + rect.tracks; ++track) {
        const Cell last = cells[track][rect.step + rect.steps - 1];
        for (int step = rect.step + rect.steps - 1; step > rect.step; --step)
            cells[track][step] = cells[track][step - 1];
        cells[track][rect.step] = last;
    }
}

void PaperGrid::rotateLeft(const SlotRect& rect)
{
    for (int track = rect.track; track < rect.track + rect.tracks; ++track) {
        const Cell first = cells[track][rect.step];
        for (int step = rect.step; step < rect.step + rect.steps - 1; ++step)
            cells[track][step] = cells[track][step + 1];
        cells[track][rect.step + rect.steps - 1] = first;
    }
}

void PaperGrid::setVelocity(const SlotRect& rect, int velocity)
{
    eachNote(rect, [=](Cell& cell) { cell.velocity = velocity; });
}

void PaperGrid::setGlide(const SlotRect& rect, bool glide)
{
    eachNote(rect, [=](Cell& cell) { cell.glide = glide; });
}

void PaperGrid::setInstrument(const SlotRect& rect, int instrument)
{
    eachNote(rect, [=](Cell& cell) { cell.instrument = instrument; });
}

bool PaperGrid::hold(SlotPosition cursor)
{
    const auto& track = cells[cursor.track];
    if (track[cursor.step].kind == 'b')
        return false;
    int step = cursor.step;
    if (track[step].kind != ' ') {
        step += lengthOf(cursor);
        if (step > 31 || track[step].kind != ' ' || hasBreak(step))
            return false; // A break on any track is the edge of the pattern for all of them.
    }
    write({cursor.track, step}, Hold{});
    return true;
}

bool PaperGrid::hasBreak(int step) const
{
    for (const auto& track : cells)
        if (track[step].kind == 'b')
            return true;
    return false;
}

int PaperGrid::roomFor(SlotPosition note) const
{
    int end = note.step + 1;
    while (end < 32 && !hasBreak(end) && cells[note.track][end].kind != 'n')
        ++end;
    return end - note.step;
}

int PaperGrid::lengthOf(SlotPosition slot) const
{
    int end = slot.step + 1;
    while (end < 32 && cells[slot.track][end].kind == 'h')
        ++end;
    return end - slot.step;
}

void PaperGrid::setLength(SlotPosition note, int steps)
{
    const PaperGrid before = *this;
    const int oldLength = lengthOf(note);
    const int length = steps < 1 ? 1 : steps < roomFor(note) ? steps : roomFor(note);
    Slots written{};
    for (int step = 1; step < oldLength; ++step)
        cells[note.track][note.step + step] = {};
    for (int step = 1; step < length; ++step) {
        cells[note.track][note.step + step] = {.kind = 'h'};
        written[note.track][note.step + step] = true;
    }
    settleTails(before, written);
}

void PaperGrid::copyWithTail(SlotPosition note, SlotPosition emptySlot)
{
    const PaperGrid before = *this;
    const int length = lengthOf(note) < roomFor(emptySlot) ? lengthOf(note) : roomFor(emptySlot);
    Slots written{};
    for (int step = 0; step < length; ++step) {
        cells[emptySlot.track][emptySlot.step + step] = before.cells[note.track][note.step + step];
        written[emptySlot.track][emptySlot.step + step] = true;
    }
    settleTails(before, written);
}

void writeTrack(Pattern& pattern, int track, const std::string& text)
{
    std::istringstream words(text);
    int step = 0;
    for (std::string word; words >> word; ++step) {
        Slot& slot = pattern.at({track, step});
        if (word == ".")
            slot = Empty{};
        else if (word == "stop" || word == "=")
            slot = Hold{};
        else if (word == "break")
            slot = PatternBreak{};
        else {
            Note note;
            note.glide = word.back() == '~';
            if (note.glide)
                word.pop_back();
            const int octave = word.back() - '0';
            word.pop_back();
            int semitone = 0;
            while (noteNames.at(semitone) != word)
                ++semitone;
            note.pitch = Pitch{pitchOfC0 + 12 * octave + semitone};
            slot = note;
        }
    }
}

std::string readTrack(const Pattern& pattern, int track, int steps)
{
    std::string text;
    for (int step = 0; step < steps; ++step) {
        const Slot& slot = pattern.at({track, step});
        if (step > 0)
            text += ' ';
        if (std::holds_alternative<Empty>(slot))
            text += '.';
        else if (std::holds_alternative<Hold>(slot))
            text += "stop";
        else if (std::holds_alternative<PatternBreak>(slot))
            text += "break";
        else {
            const Note& note = std::get<Note>(slot);
            const int above = note.pitch.value() - pitchOfC0;
            text += noteNames.at(above % 12) + std::to_string(above / 12) + (note.glide ? "~" : "");
        }
    }
    return text;
}

} // namespace iconsequence
