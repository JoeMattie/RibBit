#include "WrittenChord.h"
#include "ArpKeys.h"

#include <algorithm>
#include <utility>

namespace iconsequence {

namespace {

SlotRect slotsOfChord(SlotPosition cursor)
{
    return {.track = ChordTracks::firstBeside(cursor.track),
            .step = cursor.step,
            .tracks = ChordTracks::count,
            .steps = 1};
}

/// The order in which they lie on the tracks.
void sortByPitch(auto& notes)
{
    std::ranges::sort(notes, {}, [](const auto& one) { return one.note.pitch.value(); });
}

} // namespace

WrittenChord::WrittenChord(int placeInSong, SlotPosition cursorNow, const SlotGrid& slots, bool isOneNote)
    : isArp(isOneNote), place(placeInSong), cursor(cursorNow), before(copySlots(slots, slotsOfChord(cursorNow)))
{
}

std::optional<int> WrittenChord::press(Press key, const Note& note, Press slidFrom,
                                      const ChordTracks& heldKeys)
{
    WrittenChord next = *this;
    if (const auto left = next.keys.extract(slidFrom)) {
        const auto isHeld = [&](const auto& other) { return other.second == left.mapped(); };
        if (std::ranges::none_of(next.keys, isHeld))
            std::erase_if(next.notes, [&](const auto& one) { return one.note.pitch == left.mapped(); });
    }

    auto same = std::ranges::find(next.notes, note.pitch, [](const auto& one) { return one.note.pitch; });
    if (same == next.notes.end()) {
        if (next.isFull())
            return std::nullopt;
        same = next.notes.insert(same, {.note = note, .soundsOn = std::nullopt});
    }
    same->note = note; // Its loudness and instrument can be others now.
    if (!same->soundsOn) {
        const auto own = isArp ? std::nullopt : heldKeys.trackOf(key);
        same->soundsOn = own ? own : next.newTrack(note.pitch, slidFrom, heldKeys);
    }
    if (!same->soundsOn)
        return std::nullopt;
    const int track = *same->soundsOn;
    next.keys.emplace(key, note.pitch);
    *this = std::move(next);
    return track;
}

void WrittenChord::addPad(Press press, const Note& note, int track)
{
    pads = true;
    notes.push_back({.note = note, .soundsOn = track});
    keys.emplace(press, note.pitch);
}

bool WrittenChord::add(const Note& note)
{
    const auto same = std::ranges::find(notes, note.pitch, [](const auto& one) { return one.note.pitch; });
    if (same != notes.end())
        same->note = note;
    else if (!isFull())
        notes.push_back({.note = note, .soundsOn = std::nullopt});
    else
        return false;
    return true;
}

std::optional<int> WrittenChord::trackFor(std::optional<Pitch> pitch, const ChordTracks& heldKeys) const
{
    if (!pitch)
        return newTrack(pitch, Press::none, heldKeys);
    const auto same = std::ranges::find(notes, *pitch, [](const auto& one) { return one.note.pitch; });
    return same != notes.end() && same->soundsOn ? same->soundsOn : newTrack(pitch, Press::none, heldKeys);
}

bool WrittenChord::hasNote(Pitch pitch) const
{
    return std::ranges::find(notes, pitch, [](const auto& one) { return one.note.pitch; }) != notes.end();
}

bool WrittenChord::isWholeHeld() const
{
    if (pads)
        return keys.size() == notes.size();
    return std::ranges::all_of(notes, [this](const auto& one) {
        return std::ranges::any_of(keys, [&](const auto& key) { return key.second == one.note.pitch; });
    });
}

SlotRect WrittenChord::box() const
{
    if (pads) {
        // A replacement hit can use a freed track away from the cursor, which stays inside the selection.
        int first = cursor.track;
        int last = cursor.track;
        for (const auto& pad : notes) {
            first = std::min(first, *pad.soundsOn);
            last = std::max(last, *pad.soundsOn);
        }
        return SlotRect::spanning({first, cursor.step}, {last, cursor.step});
    }
    const SlotRect row = slotsOfChord(cursor);
    const int tracks = isArp ? 1 : std::max(size(), 1);
    if (cursor.track + tracks > row.track + row.tracks)
        return row; // Its notes are on the last track of the row and on the first.
    return {.track = cursor.track, .step = cursor.step, .tracks = tracks, .steps = 1};
}

bool WrittenChord::letGo(Press key)
{
    keys.erase(key);
    return keys.empty();
}

/// For a pitch that has no track in this chord yet.
std::optional<int> WrittenChord::newTrack(std::optional<Pitch> pitch, Press slidFrom, const ChordTracks& heldKeys) const
{
    if (isArp)
        return cursor.track;
    const auto hasNote = [this](int track) {
        return std::ranges::any_of(notes, [track](const auto& one) { return one.soundsOn == track; });
    };
    return heldKeys.trackFor(pitch, cursor.track, slidFrom, hasNote);
}

void WrittenChord::takeVelocitiesFrom(const Song& song)
{
    const SlotRect all = slotsOfChord(cursor);
    const SlotBlock now = copySlots(slotsOf(song, song.order.at(static_cast<std::size_t>(place))), all);
    if (isArp) {
        const auto* written = std::get_if<Note>(&now.slots[static_cast<std::size_t>(cursor.track - all.track)]);
        for (auto& one : notes)
            one.note.velocity = written != nullptr ? written->velocity : one.note.velocity;
        return;
    }
    sortByPitch(notes);
    for (int index = 0; index < ChordTracks::count; ++index) {
        const auto slot = static_cast<std::size_t>(ChordTracks::after(cursor.track, index) - all.track);
        if (index >= size())
            before.slots[slot] = now.slots[slot];
        else if (const auto* note = std::get_if<Note>(&now.slots[slot]))
            notes[static_cast<std::size_t>(index)].note.velocity = note->velocity;
    }
}

std::vector<NewSlot> WrittenChord::slotsToWrite() const
{
    std::vector<NewSlot> slots;
    if (isArp && !isEmpty()) {
        std::vector<Pitch> pitches;
        for (const auto& one : notes)
            pitches.push_back(one.note.pitch);
        slots.push_back({cursor, noteOfKeys(notes.front().note, pitches)}); // The first key gives the velocity.
        return slots;
    }
    auto fromLowest = notes;
    sortByPitch(fromLowest);
    for (const auto& one : fromLowest) {
        const int track = ChordTracks::after(cursor.track, static_cast<int>(slots.size()));
        slots.push_back({{track, cursor.step}, one.note});
    }
    return slots;
}

Command WrittenChord::command() const
{
    // Pasting asks no questions, so it also puts back a note whose instrument is not in the song any more.
    const SlotRect all = slotsOfChord(cursor);
    const Command putBack = pasteSlots(place, {all.track, all.step}, before);
    const Command write = setSlots(place, slotsToWrite());
    return {write.label, place, [putBack, write](Song& song) {
                const Status status = putBack.change(song);
                return status ? write.change(song) : status;
            }};
}

} // namespace iconsequence
