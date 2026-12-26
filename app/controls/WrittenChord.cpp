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

std::optional<int> WrittenChord::press(Press key, const Note& note, Press slidFrom)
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
        same = next.notes.insert(same, {.note = note, .soundsOn = next.freeTrack()});
    }
    same->note = note; // Its loudness and instrument can be others now.
    const int track = same->soundsOn;
    next.keys.emplace(key, note.pitch);
    *this = std::move(next);
    return track;
}

Press WrittenChord::holderOf(Press key) const
{
    const auto found = keys.find(key);
    if (found == keys.end())
        return Press::none;
    const Pitch pitch = found->second;
    for (const auto& [other, held] : keys)
        if (other != key && held == pitch)
            return other;
    return Press::none;
}

bool WrittenChord::letGo(Press key)
{
    return keys.erase(key) > 0 && keys.empty();
}

/// The next one from the cursor's on that no note sounds on.
int WrittenChord::freeTrack() const
{
    int track = cursor.track;
    for (int next = 1; std::ranges::find(notes, track, &WrittenNote::soundsOn) != notes.end(); ++next)
        track = ChordTracks::after(cursor.track, next);
    return track;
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
