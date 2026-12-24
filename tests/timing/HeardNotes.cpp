#include "tests/timing/HeardNotes.h"

#include <cstddef>

namespace iconsequence {

namespace {

const Note* glideNoteIn(const Slot& slot)
{
    const Note* note = std::get_if<Note>(&slot);
    return note && note->glide ? note : nullptr;
}

} // namespace

std::ostream& operator<<(std::ostream& out, const HeardNote& note)
{
    out << "track " << note.track << ", pitch " << note.note.pitch.value() << " from " << note.start;
    for (const HeardNote::Bend& bend : note.bends)
        out << ", bends to " << bend.to.pitch.value() << " at " << bend.frame;
    return note.end ? out << " to " << *note.end : out << " and still sounds";
}

std::vector<HeardNote> heardFrom(std::span<const reference::Expected> events)
{
    std::vector<HeardNote> heard;
    for (int track = 0; track < trackCount; ++track) {
        bool sounds = false;
        for (const reference::Expected& event : events) {
            if (event.track != track)
                continue;
            if (const Note* glide = glideNoteIn(event.slot); glide && sounds) {
                heard.back().bends.push_back({event.frame, *glide});
                continue;
            }
            if (sounds)
                heard.back().end = event.frame;
            const Note* note = std::get_if<Note>(&event.slot);
            sounds = note != nullptr;
            if (note)
                heard.push_back({.track = track, .start = event.frame, .note = *note});
        }
    }
    return heard;
}

std::vector<HeardNote> heardBySpec(std::span<const reference::PlayedStep> steps)
{
    std::vector<HeardNote> heard;
    for (int track = 0; track < trackCount; ++track) {
        const auto slotOf = [&](std::size_t index) -> const Slot& { return steps[index].slots[track]; };
        for (std::size_t index = 0; index < steps.size();) {
            const Note* note = std::get_if<Note>(&slotOf(index));
            if (!note) {
                ++index;
                continue;
            }
            HeardNote sound{.track = track, .start = steps[index].frame, .note = *note};
            for (++index; index < steps.size(); ++index) {
                if (const Note* glide = glideNoteIn(slotOf(index)))
                    sound.bends.push_back({steps[index].frame, *glide});
                else if (!std::holds_alternative<Hold>(slotOf(index)))
                    break;
            }
            if (index < steps.size())
                sound.end = steps[index].frame;
            heard.push_back(sound);
        }
    }
    return heard;
}

} // namespace iconsequence
