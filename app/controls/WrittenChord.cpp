#include "WrittenChord.h"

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

} // namespace

WrittenChord::WrittenChord(int placeInSong, SlotPosition cursorNow, const SlotGrid& slots)
    : place(placeInSong), cursor(cursorNow), before(copySlots(slots, slotsOfChord(cursorNow)))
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
        if (next.notes.size() == ChordTracks::count)
            return std::nullopt;
        same = next.notes.insert(same, {.note = note, .soundsOn = std::nullopt});
    }
    same->note = note; // Its loudness and instrument can be others now.
    if (!same->soundsOn) {
        const auto own = heldKeys.trackOf(key);
        same->soundsOn = own ? own : next.freeTrack(slidFrom, heldKeys);
    }
    if (!same->soundsOn)
        return std::nullopt;
    const int track = *same->soundsOn;
    next.keys.emplace(key, note.pitch);
    *this = std::move(next);
    return track;
}

bool WrittenChord::add(const Note& note)
{
    const auto same = std::ranges::find(notes, note.pitch, [](const auto& one) { return one.note.pitch; });
    if (same != notes.end())
        same->note = note;
    else if (notes.size() < ChordTracks::count)
        notes.push_back({.note = note, .soundsOn = std::nullopt});
    else
        return false;
    return true;
}

std::optional<int> WrittenChord::trackFor(Pitch pitch, const ChordTracks& heldKeys) const
{
    const auto same = std::ranges::find(notes, pitch, [](const auto& one) { return one.note.pitch; });
    return same != notes.end() && same->soundsOn ? same->soundsOn : freeTrack(Press::none, heldKeys);
}

bool WrittenChord::hasNote(Pitch pitch) const
{
    return std::ranges::find(notes, pitch, [](const auto& one) { return one.note.pitch; }) != notes.end();
}

bool WrittenChord::isWholeHeld() const
{
    return std::ranges::all_of(notes, [this](const auto& one) {
        return std::ranges::any_of(keys, [&](const auto& key) { return key.second == one.note.pitch; });
    });
}

bool WrittenChord::letGo(Press key)
{
    keys.erase(key);
    return keys.empty();
}

/// The next track from the sliding key's on, or from the cursor's on, that neither a note nor an older held key has.
std::optional<int> WrittenChord::freeTrack(Press slidFrom, const ChordTracks& heldKeys) const
{
    const auto hasNote = [this](int track) {
        return std::ranges::any_of(notes, [track](const auto& one) { return one.soundsOn == track; });
    };
    return heldKeys.firstFree(heldKeys.trackOf(slidFrom).value_or(cursor.track), slidFrom, hasNote);
}

Command WrittenChord::command() const
{
    auto fromLowest = notes;
    std::ranges::sort(fromLowest, {}, [](const auto& one) { return one.note.pitch.value(); });
    std::vector<NewSlot> slots;
    for (const auto& one : fromLowest) {
        const int track = ChordTracks::after(cursor.track, static_cast<int>(slots.size()));
        slots.push_back({{track, cursor.step}, one.note});
    }
    // Pasting asks no questions, so it also puts back a note whose instrument is not in the song any more.
    const SlotRect all = slotsOfChord(cursor);
    const Command putBack = pasteSlots(place, {all.track, all.step}, before);
    const Command write = setSlots(place, std::move(slots));
    return {write.label, place, [putBack, write](Song& song) {
                const Status status = putBack.change(song);
                return status ? write.change(song) : status;
            }};
}

} // namespace iconsequence
