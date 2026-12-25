#include "tests/editing/PaperGrid.h"

#include "tests/support/Songs.h"

#include <iterator>
#include <sstream>
#include <stdexcept>
#include <variant>
#include <vector>

namespace iconsequence {

namespace {

constexpr std::array noteNames{"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
constexpr int pitchOfC0 = 36;

} // namespace

PaperGrid::Cell PaperGrid::cellOf(const Slot& slot)
{
    if (const auto* note = std::get_if<Note>(&slot))
        return {'n', note->pitch.value(), note->instrument.value(), note->velocity.value(), note->glide};
    if (std::holds_alternative<Stop>(slot))
        return {.kind = 's'};
    if (std::holds_alternative<PatternBreak>(slot))
        return {.kind = 'b'};
    return {};
}

PaperGrid PaperGrid::from(const SlotGrid& slots)
{
    PaperGrid grid;
    for (int track = 0; track < 16; ++track)
        for (int step = 0; step < 32; ++step)
            grid.cells[track][step] = cellOf(slots.at({track, step}));
    return grid;
}

template <typename Change>
void PaperGrid::eachNote(const SlotRect& rect, Change change)
{
    for (int track = 0; track < 16; ++track)
        for (int step = 0; step < 32; ++step) {
            const bool inside = track >= rect.track && track < rect.track + rect.tracks && step >= rect.step
                && step < rect.step + rect.steps;
            if (inside && cells[track][step].kind == 'n')
                change(cells[track][step]);
        }
}

void PaperGrid::write(SlotPosition position, const Slot& slot)
{
    cells[position.track][position.step] = cellOf(slot);
}

void PaperGrid::clear(const SlotRect& rect)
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
    for (int track = 0; track < block.tracks; ++track)
        for (int step = 0; step < block.steps; ++step) {
            const Cell cell = cellOf(block.slots.at(track * block.steps + step));
            const bool fallsOff = topLeft.track + track > 15 || topLeft.step + step > 31;
            if (!fallsOff && (gapsErase || cell.kind != ' '))
                cells[topLeft.track + track][topLeft.step + step] = cell;
        }
}

void PaperGrid::drag(const SlotRect& rect, int tracksDown, int stepsRight, bool copies)
{
    SlotRect now = rect;
    for (; tracksDown > 0 && now.track + now.tracks < 16; --tracksDown)
        ++now.track;
    for (; tracksDown < 0 && now.track > 0; ++tracksDown)
        --now.track;
    for (; stepsRight > 0 && now.step + now.steps < 32; --stepsRight)
        ++now.step;
    for (; stepsRight < 0 && now.step > 0; ++stepsRight)
        --now.step;

    const PaperGrid before = *this;
    if (!copies)
        clear(rect);
    for (int track = 0; track < rect.tracks; ++track)
        for (int step = 0; step < rect.steps; ++step) {
            const Cell& cell = before.cells[rect.track + track][rect.step + step];
            if (cell.kind != ' ')
                cells[now.track + track][now.step + step] = cell;
        }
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

void writeTrack(Song& song, int place, int track, const std::string& text)
{
    std::istringstream words(text);
    int step = 0;
    for (std::string word; words >> word; ++step) {
        Slot& slot = slotIn(song, place, {track, step});
        if (word == ".")
            slot = Empty{};
        else if (word == "stop")
            slot = Stop{};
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

std::string readTrack(const SlotGrid& slots, int track, int steps)
{
    std::string text;
    for (int step = 0; step < steps; ++step) {
        const Slot& slot = slots.at({track, step});
        if (step > 0)
            text += ' ';
        if (std::holds_alternative<Empty>(slot))
            text += '.';
        else if (std::holds_alternative<Stop>(slot))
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
