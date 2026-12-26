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
    std::optional<int> slidTrack;
    if (const auto left = next.keys.find(slidFrom); left != next.keys.end()) {
        const Pitch pitch = left->second;
        const auto noteOn = std::ranges::find(next.notes, pitch, [](const auto& one) { return one.note.pitch; });
        if (noteOn != next.notes.end())
            slidTrack = noteOn->soundsOn;
    }
    if (const auto left = next.keys.extract(slidFrom)) {
        const auto isHeld = [&](const auto& other) { return other.second == left.mapped(); };
        if (std::ranges::none_of(next.keys, isHeld))
            std::erase_if(next.notes, [&](const auto& one) { return one.note.pitch == left.mapped(); });
    }

    auto same = std::ranges::find(next.notes, note.pitch, [](const auto& one) { return one.note.pitch; });
    if (same == next.notes.end()) {
        if (next.notes.size() == ChordTracks::count)
            return std::nullopt;
        const auto track = next.freeTrack(slidTrack, slidFrom, heldKeys);
        if (!track)
            return std::nullopt;
        same = next.notes.insert(same, {.note = note, .soundsOn = *track});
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

std::optional<int> WrittenChord::handOver(Press from, Press to)
{
    const auto found = keys.find(from);
    if (found == keys.end())
        return std::nullopt;
    const Pitch pitch = found->second;
    keys.erase(found);
    keys.emplace(to, pitch);
    const auto noteOn = std::ranges::find(notes, pitch, [](const auto& one) { return one.note.pitch; });
    return noteOn == notes.end() ? std::nullopt : std::optional(noteOn->soundsOn);
}

bool WrittenChord::letGo(Press key)
{
    return keys.erase(key) > 0 && keys.empty();
}

/// The track a slide leaves first, if it is free; otherwise the next one from the cursor's on that neither a note nor
/// an older held key has.
std::optional<int> WrittenChord::freeTrack(std::optional<int> preferred, Press slidFrom,
                                           const ChordTracks& heldKeys) const
{
    const auto isTaken = [&](int track) {
        return std::ranges::find(notes, track, &WrittenNote::soundsOn) != notes.end()
            || heldKeys.holds(track, slidFrom);
    };
    if (preferred && !isTaken(*preferred))
        return preferred;
    for (int next = 0; next < ChordTracks::count; ++next) {
        const int track = ChordTracks::after(cursor.track, next);
        if (!isTaken(track))
            return track;
    }
    return std::nullopt;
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
