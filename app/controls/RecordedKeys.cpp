#include "RecordedKeys.h"

#include <algorithm>
#include <iterator>
#include <utility>

namespace iconsequence {

bool RecordedKeys::isAnyHeld() const
{
    return std::ranges::any_of(keys, [](const Key& key) { return !key.up && !key.isLeaving; });
}

bool RecordedKeys::isAnyPlacedHeld() const
{
    return std::ranges::any_of(keys, [](const Key& key) { return key.track && !key.up && !key.isLeaving; });
}

bool RecordedKeys::hasNoteOn(int track, std::uint32_t visit) const
{
    return std::ranges::any_of(keys, [=](const Key& key) { return key.track == track && key.visit == visit; });
}

const RecordedKeys::Key* RecordedKeys::find(Press press) const
{
    const auto found = std::ranges::find(keys, press, &Key::press);
    return found != keys.end() ? &*found : nullptr;
}

std::vector<Press> RecordedKeys::allDown() const
{
    std::vector<Press> down;
    for (const Key& key : keys)
        if (!key.up)
            down.push_back(key.press);
    return down;
}

std::vector<RecordedKeys::Key> RecordedKeys::waiting() const
{
    std::vector<Key> found;
    std::ranges::copy_if(keys, std::back_inserter(found), [](const Key& key) { return !key.track; });
    return found;
}

void RecordedKeys::add(Press press, Pitch pitch, RecordedStart start, int trackOfCursor)
{
    const bool beginsChord = !isAnyHeld();
    const bool beginsNote = beginsChord || keys.back().visit != start.visit;
    if (beginsChord)
        cursorTrack = trackOfCursor;
    keys.push_back({.press = press, .pitch = pitch, .visit = start.visit,
                    .offset = start.offset, .beginsNote = beginsNote});
}

void RecordedKeys::placeTogether(Press press, int track)
{
    if (const auto found = std::ranges::find(keys, press, &Key::press); found != keys.end())
        found->track = track;
}

void RecordedKeys::placeOnTrack(Press press, int track)
{
    std::erase_if(keys, [&](const Key& other) { return other.press != press && other.track == track; });
    std::ranges::find(keys, press, &Key::press)->track = track;
}

std::vector<RecordedKeys::Placed> RecordedKeys::place(WaitingKeys::Keys group)
{
    std::ranges::stable_sort(group, [this](const auto& one, const auto& other) {
        const auto place = [this](const auto& key) { return std::pair(find(key.press)->visit, key.note.pitch); };
        return place(one) < place(other);
    });
    std::vector<Placed> placed;
    for (const auto& key : group) {
        const auto track = trackFor(*find(key.press));
        placed.push_back({key, track});
        if (track)
            placeOnTrack(key.press, *track);
    }
    return placed;
}

std::vector<int> RecordedKeys::tracksOfChord(const std::vector<Placed>& newest) const
{
    std::vector<int> tracks;
    for (const Placed& one : newest)
        if (one.track)
            tracks.push_back(*one.track);
    for (const Key& key : keys)
        if (key.track && !key.up && !key.isLeaving)
            tracks.push_back(*key.track);
    return tracks;
}

std::optional<int> RecordedKeys::trackFor(const Key& own) const
{
    const auto holdsSamePitch = [&own](const Key& other) {
        return other.track && other.pitch == own.pitch && !other.up && !other.isLeaving;
    };
    if (const auto same = std::ranges::find_if(keys, holdsSamePitch); same != keys.end())
        return same->track;
    // A key that is up keeps the slot of its note as long as there is another one for this key.
    for (const bool canReplaceNote : {false, true})
        for (int next = 0; next < ChordTracks::count; ++next) {
            const int track = ChordTracks::after(cursorTrack, next);
            const auto isInTheWay = [&](const Key& other) {
                const bool keepsTrack = !other.up || (!canReplaceNote && other.visit == own.visit);
                return other.track == track && !other.isLeaving && keepsTrack;
            };
            if (std::ranges::none_of(keys, isInTheWay))
                return track;
        }
    return std::nullopt;
}

void RecordedKeys::letGo(Press press, std::uint32_t visit)
{
    const auto found = std::ranges::find(keys, press, &Key::press);
    if (found == keys.end() || found->up)
        return;
    found->up = visit;
    found->lastRival = keys.back().press;
}

std::vector<RecordedKeys::Key> RecordedKeys::takeEnded()
{
    std::vector<Key> ended;
    for (Key& key : keys) {
        if (!key.track || !key.lastRival)
            continue;
        const auto isRival = [&key](const Key& other) { return !other.track && other.press <= *key.lastRival; };
        if (std::ranges::any_of(keys, isRival)) {
            key.isLeaving = true;
            continue;
        }
        key.lastRival.reset();
        ended.push_back(key);
    }
    const auto isDone = [](const Key& key) { return key.up && key.track && !key.lastRival; };
    if (std::ranges::all_of(keys, [&](const Key& key) { return isDone(key) || key.isLeaving; }))
        std::erase_if(keys, isDone);
    return ended;
}

void RecordedKeys::forget(Press press)
{
    std::erase_if(keys, [press](const Key& key) { return key.press == press; });
}

void RecordedKeys::leave(Press press)
{
    if (const auto found = std::ranges::find(keys, press, &Key::press); found != keys.end())
        found->isLeaving = true;
}

} // namespace iconsequence
